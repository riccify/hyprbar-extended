# Hyprbar Extended

Customize title bars and button icons per window in Hyprland. Based on
[Hyprbars by Hypr Development](https://github.com/hyprwm/hyprland-plugins/tree/83a30fa111e92514d155b8fdf158f820246a3c42/hyprbars).
Tested on Hyprland 0.57.2. The plugin namespace remains `hyprbars`.

See [window rules](#window-rules) for Lua examples and [local build](#local-build) for compilation.

![image](https://github.com/user-attachments/assets/184a66b9-eb91-4f6f-8953-b265a2735939)

## Config

All config options are in `plugin:hyprbars`:

```
plugin {
    hyprbars {
        # example config
        bar_height = 20

        # example buttons (R -> L)
        # hyprbars-button = color, size, on-click
        hyprbars-button = rgb(ff4040), 10, 󰖭, hyprctl dispatch killactive
        hyprbars-button = rgb(eeee11), 10, , hyprctl dispatch fullscreen 1

        # cmd to run on double click of the bar
        on_double_click = hyprctl dispatch fullscreen 1
    }
}
```

| property | type | description | default |
| --- | --- | --- | --- |
`workspace_tag` | string | When set, only floating windows with this tag show a bar. | empty
`button_rounding` | int | Button background corner radius. A negative value draws circles. | -1
`enabled` | bool | whether to enable the bars |
`bar_color` | color | bar's background color
`bar_height` | int | bar's height | `15`
`bar_blur` | bool | whether to blur the bar. Also requires the global blur to be enabled.
`col.text` | color | bar's title text color
`bar_title_enabled` | bool | whether to render the title | `true`
`bar_text_size` | int | bar's title text font size | `10`
`bar_text_weight` | font weight | bar's title text weight. Named (`thin`, `light`, `normal`, `medium`, `semibold`, `bold`, `ultrabold`, `heavy`, ...) or integer 100-1000 | `400`
`bar_text_font` | str | bar's title text font | `Sans`
`bar_text_align` | left, center | bar's title text alignment | `center`
`bar_buttons_alignment` | right, left | bar's buttons alignment | `right`
`bar_part_of_window` | bool | whether the bar is a part of the main window (if it is, stuff like shadows render around it)
`bar_precedence_over_border` | bool | whether the bar should have a higher priority than the border (border will be around the bar)
`bar_padding` | int | left / right edge padding | `7`
`bar_button_padding` | int | padding between the buttons | `5`
`icon_on_hover` | bool | whether the icons show on mouse hovering over the buttons | `false`
`buttons_on_hover` | bool | whether the buttons are only drawn while the cursor is over the bar | `false`
`inactive_button_color` | col | buttons bg color when window isn't focused
`on_double_click` | str | command to run on double click of the bar (not on a button)

## Buttons Config

Use the `hyprbars-button` keyword.

```ini
hyprbars-button = bgcolor, size, icon, on-click, fgcolor
```

Please note it _has_ to be inside `plugin { hyprbars { } }`.

For Lua config, use `hl.config` for plugin options and
`hl.plugin.hyprbars.add_button` for buttons:

```lua
hl.config({
    plugin = {
        hyprbars = {
            bar_height = 20,
            on_double_click = "hyprctl dispatch fullscreen 1",
        },
    },
})

hl.plugin.hyprbars.add_button({
    id = "close",
    bg_color = "rgb(ff4040)",
    fg_color = "rgb(ffffff)",
    size = 10,
    icon = "X",
    action = "hyprctl dispatch 'hl.dsp.window.close()'",
})

hl.plugin.hyprbars.add_button({
    id = "maximize",
    bg_color = "rgb(eeee11)",
    fg_color = "rgb(000000)",
    size = 10,
    icon = "_",
    action = [[hyprctl dispatch 'hl.dsp.window.fullscreen({ mode = "maximized", action = "toggle" })']],
})
```

`hl.plugin.hyprbars.set_title` shows a title of your choosing in a window's bar
in place of the window's own. It takes a window or a window selector, and the
title; leaving the title out shows the window's own title again. From a script,
call it through `hyprctl eval`:

```bash
hyprctl eval 'hl.plugin.hyprbars.set_title("address:0x55d1a2b3c4d0", "Notes")'
hyprctl eval 'hl.plugin.hyprbars.set_title("address:0x55d1a2b3c4d0")'
```

## Window rules

Each window inherits the global settings. Matching rules override individual
values and the defaults return when the rule stops matching.

```lua
hl.window_rule({
    match = { class = "brave-web.whatsapp.com__-Default" },
    ["hyprbars:bar_color"] = "#1D1F1F",
    ["hyprbars:title_color"] = "rgb(e9edef)",
    ["hyprbars:bar_height"] = 32,
    ["hyprbars:button_color"] = "#707878",
    ["hyprbars:close_color"] = "#ff5f57",
    ["hyprbars:close_fg_color"] = "#181818",
    ["hyprbars:close_hover_color"] = "#ff8078",
    ["hyprbars:close_size"] = 16,
    ["hyprbars:minimize_color"] = "#febc2e",
    ["hyprbars:maximize_hidden"] = true,
})
```

Prefix each setting with `hyprbars:`.

| Setting | Values |
| --- | --- |
| `no_bar`, `enabled` | Boolean. `no_bar = true` hides the bar even if enabled. |
| `bar_color`, `title_color`, `inactive_button_color` | Color |
| `button_color` | Icon color for all buttons, including unnamed buttons. Individual icon colors such as `close_fg_color` take precedence. Backgrounds stay unchanged. |
| `bar_height` | 1–4096 |
| `bar_padding`, `bar_button_padding` | 0–4096 |
| `bar_text_font`, `bar_text_size`, `bar_text_weight` | Font name, size 1–512, numeric weight 100–1000 |
| `bar_text_align`, `bar_buttons_alignment` | Title uses left or center. Buttons use left or right. |
| `bar_title_enabled`, `bar_blur`, `bar_part_of_window`, `bar_precedence_over_border` | Boolean |
| `icon_on_hover`, `buttons_on_hover` | Boolean |
| `on_double_click` | Command |

Button and double-click commands can use `%WINDOW%` for the target window address, including the `0x` prefix.

### Button rules

Give a button an optional `id` in `add_button` as shown above. Use lowercase
letters and digits. The names `bar` and `title` are reserved. If omitted,
the plugin uses `shape` when supplied. Buttons without either field inherit
the common icon color when set. Define custom buttons before their rules.
The IDs `close`, `minimize`, `maximize` and `tile` are registered at startup.
Rules style existing buttons and leave their actions unchanged.

| Suffix | Effect |
| --- | --- |
| `_color` | Button background |
| `_fg_color` | Icon color |
| `_hover_color` | Background under the pointer. An inactive button color takes precedence. |
| `_size` | Diameter from 1 to 512. Choose a size that fits the bar. |
| `_hidden` | Set to true to remove the button and its click target. |

### Local build

Run `make` in this directory with a C++23 compiler, pkg-config and headers
matching the running Hyprland build. The output is `hyprbars.so`.
Omarchy's packaged `titlebars.so` uses the same plugin namespace and adds
features such as app icons. Load only one implementation
per session. Building this directory leaves the installed plugin unchanged.
