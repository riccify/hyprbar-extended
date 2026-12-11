#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export ASSETS="$PWD/dist"
parent="$WAYLAND_DISPLAY"
[[ "$parent" = /* ]] || parent="$XDG_RUNTIME_DIR/$parent"
export XDG_RUNTIME_DIR=$(mktemp -d)
export HOME=$XDG_RUNTIME_DIR
echo "Results $HOME"
unset HYPRLAND_INSTANCE_SIGNATURE DISPLAY WAYLAND_DISPLAY SWAYSOCK
export XDG_CONFIG_HOME=$HOME/config XDG_CACHE_HOME=$HOME/cache XDG_STATE_HOME=$HOME/state
export HYPRLAND_NO_SD_VARS=1 HYPRLAND_NO_SD_NOTIFY=1 WAYLAND_DISPLAY="$parent"
export PATH="$HOME/bin:$HOME/.local/bin:$PATH"
mkdir -p "$HOME/bin" "$XDG_CACHE_HOME/hyprland" "$XDG_CONFIG_HOME/hypr"
config="$XDG_CONFIG_HOME/hypr/hyprland.lua"
if [[ ${1:-} != --online ]]; then
    mkdir -p "$HOME/previous"
    cp "$ASSETS/hyprbar-extended.so" "$HOME/previous/"
    sed "s/^    tag=.*/    tag='v0.0.1'/" "$ASSETS/install.sh" >"$HOME/previous/install.sh"
    (cd "$HOME/previous" && sha256sum hyprbar-extended.so install.sh >SHA256SUMS)
    cat > "$HOME/bin/curl" <<'STUB'
#!/usr/bin/env bash
set -eu
while [[ "$1" != https://github.com/* ]]; do shift; done
if [[ $1 == */v0.0.1/* ]]; then ASSETS="$HOME/previous"; fi
cp "$ASSETS/${1##*/}" "$3"
STUB
    chmod +x "$HOME/bin/curl"
fi
cat > "$config" <<'LUA'
hl.config({debug={enable_stdout_logs=true,disable_logs=false}})
package.loaded["default.hypr.omarchy"] = nil
package.preload["default.hypr.omarchy"] = function()
    hl.plugin.load("/usr/lib/omarchy-hyprland-titlebars/titlebars.so")
    if hl.plugin.hyprbars then
        hl.config({plugin={hyprbars={enabled=true, bar_height=30}}})
    end
end
require("default.hypr.omarchy")
-- User settings
LUA
cd "$HOME"
cp "$config" original
start() {
    unset HYPRLAND_INSTANCE_SIGNATURE
    Hyprland -c "$config" >"log-$1" 2>&1 &
    h=$!
    sleep 2
    kill -0 "$h"
    export HYPRLAND_INSTANCE_SIGNATURE=$(ls -t hypr |head -1)
    [[ -n "$HYPRLAND_INSTANCE_SIGNATURE" ]]
    hyprctl plugin list
    test -z "$(hyprctl configerrors)"
}
trap 'kill "$h" 2>/dev/null || true' EXIT
start original
if [[ ${1:-} != --online ]]; then
    echo "corrupt" >>previous/hyprbar-extended.so
    if bash previous/install.sh --local; then exit 1; fi
    cmp original "$config"
    cp "$ASSETS/hyprbar-extended.so" previous/
    bash previous/install.sh --local
    test "$(hyprbar-extended version)" = v0.0.1
    hyprbar-extended update
    test "$(hyprbar-extended version)" = "$(bash "$ASSETS/install.sh" version)"
else
    curl -fsSL https://github.com/riccify/hyprbar-extended/releases/latest/download/install.sh | bash
fi
hyprbar-extended version
hyprbar-extended update
[[ $(grep -c 'managed by hyprbar-extended' "$config") == 1 ]]
kill "$h"
wait "$h" || true
echo 'hl.window_rule({match={class="demo"},["hyprbars:button_color"]="#00ffff"})' >>"$config"
start restart
hyprctl -j plugin list |jq -e 'any(.[]; .name=="hyprbar-extended")'
if hyprbar-extended uninstall; then exit 1; fi
sleep 1
hyprctl -j plugin list |jq -e 'any(.[]; .name=="hyprbar-extended")'
test -z "$(hyprctl configerrors)"
sed -i '$d' "$config"
sleep .7
hyprbar-extended uninstall
cmp "$config" original
test ! -e "$HOME/.local/bin/hyprbar-extended"
test -z "$(hyprctl configerrors)"
echo "PASS installation, update, startup, uninstall"
