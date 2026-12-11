hl.plugin.load("/usr/lib/omarchy-hyprland-titlebars/titlebars.so")
if not hl.plugin.hyprbars then return end
hl.config({plugin={hyprbars={
    enabled=true, workspace_tag="demo", bar_height=30, bar_color="#1D1F1F",
    bar_padding=10, bar_button_padding=8, bar_precedence_over_border=true,
    bar_title_enabled=false, bar_app_icon=true, button_rounding=0, bar_buttons_alignment="right"
}}})
for _, shape in ipairs({"close", "tile", "maximize", "minimize"}) do
    hl.plugin.hyprbars.add_button({shape=shape,icon="x",bg_color="rgba(00000000)",fg_color="#eeeeee",size=20,action="echo " .. shape .. " >> " .. os.getenv("HOME") .. "/clicks"})
end
hl.window_rule({match={class=".*"},tag="+demo",float=true})
if io.open(os.getenv("HOME").."/override", "r") then
    hl.window_rule({match={class="hb-test"},["hyprbars:button_color"]="#00ffff"})
end
if io.open(os.getenv("HOME").."/layout", "r") then
    hl.window_rule({
        match={class="hb-test"},
        ["hyprbars:bar_height"]=44, ["hyprbars:bar_buttons_alignment"]="left",
        ["hyprbars:bar_padding"]=12, ["hyprbars:bar_button_padding"]=6,
        ["hyprbars:button_size"]=16, ["hyprbars:close_size"]=28,
        ["hyprbars:tile_hidden"]=true, ["hyprbars:close_fg_color"]="#ffcc00",
        ["hyprbars:button_hover_color"]="#ff0055", ["hyprbars:close_hover_color"]="#0055ff",
        ["hyprbars:title"]="WhatsApp", ["hyprbars:title_color"]="#22ff00",
        ["hyprbars:bar_text_size"]=14, ["hyprbars:bar_text_weight"]=700,
        ["hyprbars:bar_text_font"]="monospace", ["hyprbars:bar_text_align"]="center",
        ["hyprbars:bar_color"]="#112233", ["hyprbars:bar_app_icon"]=false,
    })
end

local logo = io.open(os.getenv("HOME").."/logo", "r")
if logo then
    local visible = logo:read("*l") == "true"
    logo:close()
    hl.window_rule({match={class="hb-test"}, ["hyprbars:show_icon"]=visible})
end
