#pragma once
#include <barDeco.hpp>
#include <hyprland/src/config/shared/parserUtils/ParserUtils.hpp>
#include <charconv>
#include <variant>
#include <list>

namespace Extended {
using Bar = COmarchyFloatingHyprBar;
using State = SOmarchyFloatingGlobalState;
using Buttons = std::vector<SOmarchyFloatingHyprButton>;
using Integer = Config::INTEGER;
using Rules = std::map<std::string, std::string>;

inline constexpr auto keys = std::to_array<const char*>({
    "button_color", "button_size", "button_hover_color", "hover_color", "button_bg_color",
    "bar_height", "bar_padding", "bar_button_padding", "bar_buttons_alignment", "bar_precedence_over_border",
    "bar_part_of_window", "bar_blur", "bar_title_enabled", "bar_text_font", "bar_text_size", "bar_text_weight",
    "bar_text_align", "bar_app_icon", "show_icon", "title", "enabled", "on_double_click", "inactive_button_color",
    "bar_color_inactive", "icon_on_hover", "buttons_on_hover", "button_rounding", "button_border_color", "button_border_size"
});

struct RuleSet {
    Rules values;
    std::optional<std::string> get(const std::string& key) const {
        auto it = values.find(key);
        if (it == values.end())
            return {};
        return it->second;
    }
    std::optional<Integer> number(const std::string& key, int low, int high) const {
        if (auto s = get(key)) {
            Integer n{};
            auto end = s->data() + s->size();
            auto [p, ec] = std::from_chars(s->data(), end, n);
            if (ec == std::errc{} && p == end && n >= low && n <= high)
                return n;
        }
        return {};
    }
    std::optional<bool> flag(const std::string& key) const {
        auto s = get(key);
        if (s == "true" || s == "on" || s == "yes" || s == "1") return true;
        if (s == "false" || s == "off" || s == "no" || s == "0") return false;
        return {};
    }
    std::optional<Integer> color(const std::string& key) const {
        if (auto s = get(key); s && !s->empty()) {
            if (auto c = Config::ParserUtils::parseColor(*s))
                return *c;
        }
        return {};
    }
};

// Redirect only the plugin's typed readers, never write Hyprland's config
// storage. Slots and their values keep stable addresses for the style lifetime.
struct Binding {
    void* const*& reader;
    std::variant<Integer, bool, std::string, Config::CFontWeightConfigValueData> value;
    void* ptr;
    void* const* alternate;
    template<class T>
    Binding(void* const*& reader, T v) : reader(reader), value(std::move(v)),
        ptr(&std::get<T>(value)), alternate(&ptr) {
        if constexpr (std::is_same_v<T, Config::CFontWeightConfigValueData>)
            ptr = static_cast<Config::IComplexConfigValue*>(&std::get<T>(value));
    }
    Binding(const Binding&) = delete;
    void toggle() { std::swap(reader, alternate); }
};

struct Style {
    RuleSet rules;
    WP<Bar> bar;
    std::list<Binding> bindings;
    Buttons buttons;
    std::vector<std::optional<Integer>> hover;
    std::optional<std::string> title;
    bool hoverOnly = false;
    bool inside = false;

    template<class Field, class T>
    void bind(const Field& field, std::optional<T> v) {
        if (v) bindings.emplace_back(field->m_val.m_p, *v);
    }

    Style(State& state, const SP<Bar>& deco, RuleSet input) : rules(std::move(input)), bar(deco) {
        auto& c = state.config;
        title = rules.get("title");
        auto enabled = rules.flag("bar_title_enabled");
        if (title) enabled = !title->empty() && enabled.value_or(true);
        bind(c.barTitleEnabled, enabled);
        bind(c.enabled, rules.flag("enabled"));
        bind(c.barHeight, rules.number("bar_height", 1, 4096));
        bind(c.barPadding, rules.number("bar_padding", 0, 4096));
        bind(c.barButtonPadding, rules.number("bar_button_padding", 0, 4096));
        bind(c.barTextSize, rules.number("bar_text_size", 1, 512));
        bind(c.barTextFont, rules.get("bar_text_font"));
        auto weight = rules.number("bar_text_weight", 100, 1000);
        if (auto name = rules.get("bar_text_weight"); name && !weight) {
            const auto& weights = Config::CFontWeightConfigValueData::WEIGHTS;
            if (weights.contains(*name)) weight = weights.at(*name);
        }
        if (weight)
            bindings.emplace_back(c.barTextWeight->m_val.m_p, Config::CFontWeightConfigValueData(*weight));
        if (auto align = rules.get("bar_text_align"); align == "left" || align == "center")
            bind(c.barTextAlign, align);
        if (auto align = rules.get("bar_buttons_alignment"); align == "left" || align == "right")
            bind(c.barButtonsAlignment, align);
        bind(c.barBlur, rules.flag("bar_blur"));
        bind(c.barAppIcon, rules.flag("show_icon").or_else([&] { return rules.flag("bar_app_icon"); }));
        bind(c.barPrecedenceOverBorder, rules.flag("bar_precedence_over_border"));
        bind(c.barPartOfWindow, rules.flag("bar_part_of_window"));
        bind(c.iconOnHover, rules.flag("icon_on_hover"));
        bind(c.onDoubleClick, rules.get("on_double_click"));
        bind(c.inactiveButtonColor, rules.color("inactive_button_color"));
        bind(c.inactiveBarColor, rules.color("bar_color_inactive"));
        bind(c.buttonRounding, rules.number("button_rounding", -1, 512));
        bind(c.buttonBorderSize, rules.number("button_border_size", 0, 256));
        bind(c.buttonBorderColor, rules.color("button_border_color"));
        hoverOnly = rules.flag("buttons_on_hover").value_or(false);

        const auto size = rules.number("button_size", 1, 512);
        const auto fg = rules.color("button_color");
        const auto bg = rules.color("button_bg_color");
        auto highlight = rules.color("button_hover_color");
        if (!highlight) highlight = rules.color("hover_color");
        for (auto b : state.buttons) {
            const auto& id = b.shape;
            if (!id.empty() && rules.flag(id + "_hidden").value_or(false)) continue;
            auto foreground = rules.color(id + "_fg_color");
            auto background = rules.color(id + "_color");
            auto over = rules.color(id + "_hover_color");
            if (!foreground) foreground = fg;
            if (!background) background = bg;
            if (foreground) {
                b.userfg = true;
                b.fgcol = CHyprColor{static_cast<uint64_t>(*foreground)};
            }
            if (background) b.bgcol = CHyprColor{static_cast<uint64_t>(*background)};
            b.size = rules.number(id + "_size", 1, 512).value_or(size.value_or(b.size));
            b.iconTex.clear();
            buttons.emplace_back(std::move(b));
            hover.emplace_back(over ? over : highlight);
        }
    }
};

// Omarchy reads the same configuration in layout, rendering and input.
// A nested call (e.g. layout recalculation during draw) may target another window.
class Scope {
    inline static Style* current = nullptr;
    Style* previous = current;
    State& state;
    void toggle(Style* style) {
        if (!style) return;
        for (auto& binding : style->bindings) binding.toggle();
        state.buttons.swap(style->buttons);
    }
  public:
    Scope(State& state, Style* next) : state(state) {
        if (current == next) return;
        toggle(current);
        current = next;
        toggle(current);
    }
    ~Scope() {
        if (previous == current) return;
        toggle(current);
        current = previous;
        toggle(current);
    }
    Scope(const Scope&) = delete;
};
}
