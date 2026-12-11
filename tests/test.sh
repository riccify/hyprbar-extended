#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
addon="$(dirname "$PWD")/hyprbar-extended.so"
config="$PWD/test.lua"
parent="$WAYLAND_DISPLAY"
[[ "$parent" = /* ]] || parent="$XDG_RUNTIME_DIR/$parent"
export XDG_RUNTIME_DIR=$(mktemp -d)
echo "Results $XDG_RUNTIME_DIR"
unset HYPRLAND_INSTANCE_SIGNATURE DISPLAY WAYLAND_DISPLAY SWAYSOCK
export HOME=$XDG_RUNTIME_DIR
export XDG_CONFIG_HOME=$HOME/config XDG_CACHE_HOME=$HOME/cache XDG_STATE_HOME=$HOME/state
export HYPRLAND_NO_SD_VARS=1 HYPRLAND_NO_SD_NOTIFY=1
export WAYLAND_DISPLAY="$parent"
cd "$HOME"
mkdir -p "$XDG_CACHE_HOME/hyprland" "$HOME/.cache/hyprland"
export XDG_DATA_HOME="$HOME/data"
mkdir -p "$XDG_DATA_HOME/applications"
cat > "$XDG_DATA_HOME/applications/hb-test.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Test
StartupWMClass=hb-test
Icon=/usr/share/icons/hicolor/48x48/apps/foot.png
DESKTOP
Hyprland -c "$config" >h.log 2>&1 &
h=$!
trap 'kill "$h" 2>/dev/null || true' EXIT
sleep 2
export HYPRLAND_INSTANCE_SIGNATURE=$(ls hypr |head -1)
test -n "$HYPRLAND_INSTANCE_SIGNATURE"
test -z "$(hyprctl configerrors)"
export WAYLAND_DISPLAY=$(ls wayland-*|grep -v lock|head -1)
test -n "$WAYLAND_DISPLAY"
foot -a hb-test sleep 50 >ft.log 2>&1 &
foot -a control sleep 50 >fc.log 2>&1 &
sleep 1
for app in hb-test control; do
    y=80
    if [[ "$app" == control ]]; then y=230; fi
    hyprctl dispatch "hl.dsp.window.resize({window='class:$app',x=300,y=80,relative=false})"
    hyprctl dispatch "hl.dsp.window.move({window='class:$app',x=60,y=$y,relative=false})"
done
sleep 1
hyprctl -j clients |jq '.[]|[.class,.at,.size,.tags]'
hyprctl -j monitors |jq '.[]|[.width,.height,.scale]'
capture() {
    hyprctl dispatch 'hl.dsp.cursor.move({x=100,y=100})'
    sleep .4
    grim "$1.png"
    hyprctl dispatch 'hl.dsp.cursor.move({x=340,y=65})'
    sleep .4
    grim "$1-hover.png"
    hyprctl dispatch 'hl.dsp.cursor.move({x=340,y=215})'
    sleep .4
    grim "$1-control.png"
}
capture before
touch override
hyprctl plugin load "$addon"
sleep .8
hyprctl plugin list
test -z "$(hyprctl configerrors)"
capture after
for setting in false true; do
    echo "$setting" >logo
    hyprctl reload
    sleep .8
    test -z "$(hyprctl configerrors)"
    grim "logo-$setting.png"
done
rm logo
touch layout
hyprctl reload
sleep 1
hyprctl configerrors
test -z "$(hyprctl configerrors)"
hyprctl dispatch 'hl.dsp.cursor.move({x=100,y=100})'
sleep .35
grim layout.png
hyprctl dispatch 'hl.dsp.cursor.move({x=85,y=58})'
sleep .35
grim layout-hover.png
if [[ -n "${CLICK_TEST:-}" ]]; then "$CLICK_TEST"; sleep .3; fi
hyprctl dispatch 'hl.dsp.cursor.move({x=114,y=58})'
sleep .35
grim layout-max.png
if [[ -n "${CLICK_TEST:-}" ]]; then "$CLICK_TEST"; sleep .3; test "$(cat clicks)" = $'close\nmaximize'; fi
hyprctl eval 'hl.plugin.hyprbars.set_title("class:hb-test","Demo")'
sleep .3
grim label.png
hyprctl eval 'hl.plugin.hyprbars.set_title("class:hb-test")'
sleep .3
grim label-reset.png
rm layout
rm override
hyprctl reload
sleep .8
test -z "$(hyprctl configerrors)"
capture cleared
hyprctl plugin unload "$addon"
sleep .8
test -z "$(hyprctl configerrors)"
capture restored

# Compare RGB, ignoring differences in the screenshot's alpha channel format.
scale=$(hyprctl -j monitors | jq -r '.[0].scale')
[[ "$scale" == 2 ]] || { echo "Pixel checks expect a 2x monitor"; exit 1; }
pixels() {
    magick "$1.png" -crop "$2" +repage -depth 8 rgb:- | sha256sum
}
# Only the application logo changes. Global icon visibility is enabled.
[[ "$(pixels after-control 360x60+120+100)" != "$(pixels logo-false 360x60+120+100)" ]]
[[ "$(pixels after-control 600x60+120+100)" == "$(pixels logo-true 600x60+120+100)" ]]
[[ "$(pixels logo-true 240x60+480+100)" == "$(pixels logo-false 240x60+480+100)" ]]
for mode in '' -hover -control; do
    for stage in after cleared restored; do
        [[ "$(pixels before$mode 600x60+120+400)" == "$(pixels "$stage$mode" 600x60+120+400)" ]]
    done
    for stage in cleared restored; do
        [[ "$(pixels before$mode 600x60+120+100)" == "$(pixels "$stage$mode" 600x60+120+100)" ]]
    done
done
# Sample the interior of the close button, away from the mouse and strokes.
[[ "$(pixels after 5x5+663+113)" != "$(pixels after-hover 5x5+663+113)" ]]
[[ "$(pixels before 5x5+663+413)" != "$(pixels before-control 5x5+663+413)" ]]
magick after.png -crop 600x60+120+100 -format %c histogram:info: | grep '#00FFFF'
# A 44px bar with custom title, common icon color and close override.
magick layout.png -crop 600x88+120+72 +repage -format %c histogram:info: >colors
for color in 112233 22FF00 00FFFF FFCC00; do grep -q "#$color" colors; done
[[ "$(pixels layout 600x60+120+400)" == "$(pixels before 600x60+120+400)" ]]
[[ "$(pixels layout 5x5+149+98)" != "$(pixels layout-hover 5x5+149+98)" ]]
[[ "$(pixels layout 5x5+216+106)" != "$(pixels layout-max 5x5+216+106)" ]]
[[ "$(pixels label 238x80+300+76)" != "$(pixels layout-max 238x80+300+76)" ]]
[[ "$(pixels label-reset 238x80+300+76)" == "$(pixels layout-max 238x80+300+76)" ]]
echo "PASS: app logo, colors, title, size, alignment, hover, control window, reload and unload"
