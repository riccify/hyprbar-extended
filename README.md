# Hyprbar Extended

Per-window overrides for [Omarchy Titlebars](https://github.com/omacom/omarchy-hyprland-titlebars).
Omarchy continues to draw the bars, icons and hover highlights. A window
without an override keeps its Omarchy appearance and input handling.

**Experimental.** Tested on x86-64 with Hyprland 0.57.2 and the Omarchy
`omarchy-hyprland-titlebars 0.7.4-1.1` package. This add-on uses internal
interfaces. It checks the Hyprland build and the exact installed titlebars
library digest. After an update, review the interfaces and rerun the nested
tests before changing the pins.

## Build and try

Use GCC with C++23, make, pkg-config, curl, OpenSSL and the development
headers matching the running Hyprland. The Makefile downloads two pinned
headers from Omarchy and checks their SHA-256 digests. For an offline build
pass `TITLEBARS_HEADERS=/path/to/omarchy-hyprland-titlebars` to make.

```bash
make
hyprctl plugin list
hyprctl plugin load "$PWD/hyprbar-extended.so"
hyprctl configerrors
```

Load the packaged Omarchy titlebars plugin first. The earlier standalone
`hyprbars.so` conflicts with it. To end a test, remove add-on-only rules
from your config, then run `hyprctl plugin unload "$PWD/hyprbar-extended.so"`.
Unload the add-on before unloading Omarchy titlebars. Rebuild only after
unloading the binary, or load a separate copy for testing.

## Example

In Omarchy's Lua config, set just the properties you want to change.

```lua
o.window("brave-web.whatsapp.com__-Default", {
    ["hyprbars:bar_color"] = "#1D1F1F",
    ["hyprbars:bar_height"] = 34,
    ["hyprbars:title"] = "WhatsApp",
    ["hyprbars:title_color"] = "#e9edef",
    ["hyprbars:button_color"] = "#e9edef",
    ["hyprbars:button_size"] = 18,
    ["hyprbars:button_hover_color"] = "#36454a",
    ["hyprbars:close_hover_color"] = "#b43342",
})
```

## Window rules

Prefix each field with `hyprbars:`. Omarchy handles `bar_color`,
`title_color` and `no_bar` directly. Its floating-window, tag and
client-side decoration policies still apply.

| Field | Effect |
| --- | --- |
| `button_color` | Foreground of every button symbol |
| `button_bg_color` | Button backgrounds |
| `button_hover_color` or `hover_color` | Background beneath Omarchy's native hover tint |
| `button_size` | All button sizes, 1–512 logical pixels. Choose a size that fits the bar. |
| `button_rounding`, `button_border_size`, `button_border_color` | Corner radius (−1 for a circle), border width and color |
| `inactive_button_color`, `bar_color_inactive` | Unfocused button backgrounds and bar color, subject to Omarchy's own color priorities |
| `bar_height` | 1–4096 logical pixels |
| `bar_padding`, `bar_button_padding` | Edge and inter-button spacing, 0–4096 |
| `bar_buttons_alignment` | `left` or `right` |
| `title` | Custom label. Enables the title unless explicitly disabled. An empty string hides it. |
| `bar_title_enabled`, `bar_app_icon` | Show the title or application icon |
| `bar_text_font`, `bar_text_size`, `bar_text_weight` | Font family, size 1–512 and weight 100–1000 or a name such as `bold` |
| `bar_text_align` | `left` or `center` |
| `enabled`, `bar_blur`, `bar_part_of_window`, `bar_precedence_over_border` | Boolean settings |
| `icon_on_hover`, `buttons_on_hover` | Show symbols when hovering a button, or show the buttons only while hovering the bar |
| `on_double_click` | Command. Omarchy expands `%WINDOW%` to the window address. |

Individual button settings take priority over common window settings.
Use Omarchy's `shape` names `close`, `minimize`, `maximize` and `tile`.
Additional lowercase alphanumeric shapes present at add-on load are also
recognized. The original Omarchy `add_button` function uses `shape` for identification.

| Example | Effect |
| --- | --- |
| `close_fg_color` | X symbol color |
| `close_color` | X button background |
| `close_hover_color` | Hover background below the native tint |
| `close_size` | X button size and click target |
| `tile_hidden` | Remove the tile button from layout and input |

For a temporary title, call
`hl.plugin.hyprbars.set_title("address:0x1234", "Notes")` with the actual
window address. Omit the label to restore the matching rule or Omarchy's
default. The application window's own title remains unchanged.

## Tests and implementation

Run `bash tests/test.sh` inside Wayland with foot, grim, jq and ImageMagick.
It opens a nested Hyprland using an isolated runtime and config. Pixel checks
expect a 2× output. The script prints the directory containing screenshots
and logs. Optionally set `CLICK_TEST` to a test client that sends a left
click at the current cursor position on the nested Wayland display.

The add-on uses Hyprland render and layout hooks and scopes Omarchy's
button data and typed configuration readers to the current window.
Input callbacks run with the same settings. Each styled window owns its
icon texture cache. This depends on synchronous processing and the private
layouts of both projects. Always test new builds in a nested session.
