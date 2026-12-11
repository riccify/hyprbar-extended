#include "styles.hpp"
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowMetadata.hpp>
#include <hyprland/src/desktop/rule/windowRule/WindowRuleEffectContainer.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/plugins/HookSystem.hpp>
#include <hyprutils/utils/ScopeGuard.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/pass/PassElement.hpp>
#include <hyprland/src/config/lua/bindings/LuaBindingsInternal.hpp>
#include <dlfcn.h>
#include <fstream>
#include <set>
#include <openssl/sha.h>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace {
using namespace Extended;
using Guard = Hyprutils::Utils::CScopeGuard;
using Submit = decltype(&Render::IHyprRenderer::addPassElement);
using Position = void (*)(CDecorationPositioner*, PHLWINDOW);
using Name = std::string (*)(const std::string&);
constexpr auto library = "/usr/lib/omarchy-hyprland-titlebars/titlebars.so";
HANDLE owner = nullptr;
void* module = nullptr;
decltype(g_pOmarchyFloatingGlobalState)* state = nullptr;
CFunctionHook *submitHook = nullptr, *positionHook = nullptr, *boxHook = nullptr;
CHyprSignalListener reload, opening, closing, updating;
std::map<uint16_t, std::string> registered;
Name appName = nullptr, appIcon = nullptr;
void (*renderTitle)(Bar*, const Vector2D&, float) = nullptr;
Vector2D (*relativeCursor)(Bar*) = nullptr;
bool (*inputValid)(Bar*) = nullptr;

struct Window {
    PHLWINDOWREF window;
    WP<Bar> bar;
    std::shared_ptr<Style> style;
    std::optional<std::string> label;
    using Handler = std::function<void(void*)>;
    std::vector<std::pair<WP<Hyprutils::Signal::CSignalListener>, Handler>> handlers;

    ~Window() {
        for (auto& [weak, original] : handlers)
            if (auto l = weak.lock()) l->m_fHandler = std::move(original);
    }
};
using Key = Desktop::View::CWindow*;
std::map<Key, std::unique_ptr<Window>> windows;

std::shared_ptr<Style> lookup(const PHLWINDOW& w) {
    auto it = windows.find(w.get());
    return it != windows.end() && it->second->window.lock() == w ? it->second->style : nullptr;
}

bool insideBar(Bar* bar) {
    const auto p = relativeCursor(bar);
    return p.x >= 0 && p.y >= 0 && p.x < bar->m_bAssignedBox.w && p.y < bar->m_bAssignedBox.h && inputValid(bar);
}

// Keep the original listeners and their ordering. Only the matching window's
// callbacks see its sizes/actions, including touch and the top resize band.
void wrapInput(Window& entry, const CHyprSignalListener& listener, bool movement = false) {
    if (!listener) return;
    entry.handlers.emplace_back(listener, listener->m_fHandler);
    listener->m_fHandler = [weak = entry.window, original = listener->m_fHandler, movement](void* args) {
        const auto style = lookup(weak.lock());
        if (!style || !*state) return original(args);
        // Focusing the window can remove its last active rule during this event.
        const auto forward = original;
        Scope scope(**state, style.get());
        if (movement && style->hoverOnly) {
            if (auto bar = style->bar.lock()) {
                const bool now = insideBar(bar.get());
                if (now != style->inside) {
                    style->inside = now;
                    bar->damageEntire();
                }
            }
        }
        forward(args);
    };
}

void refresh(PHLWINDOW w, bool force = false, const std::optional<std::string>* label = nullptr) {
    if (!w || !state || !*state || !g_pDecorationPositioner) return;
    RuleSet rules;
    for (const auto& [id, prop] : w->m_ruleApplicator->m_otherProps.props) {
        auto key = registered.find(id);
        if (key != registered.end() && prop) rules.values[key->second] = prop->effect;
    }
    auto& entry = windows[w.get()];
    if (entry && (entry->window.lock() != w || !entry->bar)) entry.reset();
    if (entry && label) entry->label = *label;
    if (label && *label) rules.values["title"] = **label;
    else if (entry && entry->label) rules.values["title"] = *entry->label;
    if (!entry && rules.values.empty()) {
        windows.erase(w.get());
        return;
    }
    if (!entry) {
        for (auto& weak : (*state)->bars) {
            auto bar = weak.lock();
            if (!bar || bar->m_pWindow.lock() != w) continue;
            entry = std::make_unique<Window>();
            entry->window = w;
            if (label) entry->label = *label;
            entry->bar = bar;
            wrapInput(*entry, bar->m_pMouseButtonCallback);
            wrapInput(*entry, bar->m_pMouseMoveCallback, true);
            wrapInput(*entry, bar->m_pTouchDownCallback);
            wrapInput(*entry, bar->m_pTouchUpCallback);
            wrapInput(*entry, bar->m_pTouchMoveCallback);
            break;
        }
    }
    if (!entry) {
        windows.erase(w.get());
        return;
    }
    if (!force && entry->style && entry->style->rules.values == rules.values) return;
    auto bar = entry->bar.lock();
    if (rules.values.empty())
        windows.erase(w.get());
    else {
        Scope defaults(**state, nullptr);
        entry->style = std::make_shared<Style>(**state, bar, std::move(rules));
    }
    bar->m_bTitleColorChanged = true;
    bar->m_iconTexByScale.clear();
    bar->m_iButtonHoverState = 0;
    g_pDecorationPositioner->repositionDeco(bar.get());
    bar->damageEntire();
}

void refreshAll() {
    if (!state || !*state) return;
    const auto bars = (*state)->bars;
    for (const auto& weak : bars)
        if (auto b = weak.lock()) refresh(b->m_pWindow.lock(), true);
}

void position(CDecorationPositioner* self, PHLWINDOW window) {
    auto original = reinterpret_cast<Position>(positionHook->m_original);
    if (!*state) return original(self, window);
    auto style = lookup(window);
    Scope scope(**state, style.get());
    original(self, window);
}

// Hyprland queries bar_part_of_window separately when calculating shadows.
CBox includedBox(CDecorationPositioner* self, PHLWINDOW window) {
    using Box = CBox (*)(CDecorationPositioner*, PHLWINDOW);
    auto original = reinterpret_cast<Box>(boxHook->m_original);
    if (!*state) return original(self, window);
    auto style = lookup(window);
    Scope scope(**state, style.get());
    return original(self, window);
}

// Prepopulate the native scale cache under Omarchy's own title key. No
// changes to the window's actual title, selectors, or other decorations.
void prepareTitle(Style& style, Bar& bar, float scale) {
    auto w = bar.m_pWindow.lock();
    if (!w || !style.title || style.title->empty() || !(*state)->config.barTitleEnabled->value()) return;
    const auto& id = w->metadata().appID();
    auto key = appName(id);
    if (key.empty()) key = w->metadata().title();
    auto icon = (*state)->config.barAppIcon->value() ? appIcon(id) : "";
    if (icon != bar.m_szIcon) {
        bar.m_szIcon = icon;
        bar.m_iconTexByScale.clear();
        bar.m_bTitleColorChanged = true;
    }
    if (bar.m_bWindowSizeChanged || bar.m_bTitleColorChanged || key != bar.m_szLastTitle)
        bar.m_titleTexByScale.clear();
    auto& tex = bar.m_titleTexByScale[std::lround(scale * 100)];
    if (!tex || !tex->m_texID) {
        bar.m_szLastTitle = *style.title;
        renderTitle(&bar, bar.m_bAssignedBox.size() * scale, scale);
        tex = bar.m_pTextTex;
    }
    bar.m_szLastTitle = std::move(key);
    bar.m_bTitleColorChanged = bar.m_bWindowSizeChanged = false;
}

class StyledBar final : public IPassElement {
  public:
    StyledBar(UP<IPassElement> original, std::shared_ptr<Style> style) : original(std::move(original)), style(std::move(style)) {}
    const char* passName() override { return original->passName(); }
    ePassElementType type() override { return original->type(); }
    bool needsLiveBlur(Render::CRenderContext& ctx) override {
        if (!*state) return false;
        Scope scope(**state, style.get());
        return original->needsLiveBlur(ctx);
    }
    bool needsPrecomputeBlur(Render::CRenderContext& ctx) override { return original->needsPrecomputeBlur(ctx); }
    std::optional<CBox> boundingBox(Render::CRenderContext& ctx) override { return original->boundingBox(ctx); }
    std::vector<UP<IPassElement>> draw(Render::CRenderContext& ctx) override {
        auto bar = style->bar.lock();
        auto monitor = ctx.m_data.pMonitor.lock();
        if (!bar || !monitor || !*state) return {};
        Scope scope(**state, style.get());
        auto& buttons = (*state)->buttons;
        Buttons hidden;
        if (style->hoverOnly && !insideBar(bar.get())) hidden.swap(buttons);
        Guard restore([&] { if (!hidden.empty()) hidden.swap(buttons); });
        prepareTitle(*style, *bar, monitor->m_scale);
        // Keep Omarchy's native highlight and change the face beneath it.
        std::optional<std::pair<size_t, CHyprColor>> saved;
        for (size_t i = 0; i < buttons.size() && i < 32; ++i) {
            if ((bar->m_iButtonHoverState & (1u << i)) && style->hover[i]) {
                saved.emplace(i, buttons[i].bgcol);
                buttons[i].bgcol = CHyprColor{static_cast<uint64_t>(*style->hover[i])};
                break;
            }
        }
        Guard reset([&] { if (saved) buttons[saved->first].bgcol = saved->second; });
        return original->draw(ctx);
    }
  private:
    UP<IPassElement> original;
    std::shared_ptr<Style> style;
};

void submit(Render::CRenderContext& ctx, UP<IPassElement>&& element) {
    auto original = reinterpret_cast<Submit>(submitHook->m_original);
    if (element && element->type() == EK_CUSTOM && std::string_view(element->passName()) == "COmarchyFloatingBarPassElement") {
        if (auto style = lookup(ctx.m_data.currentWindow.lock())) {
            if (style->rules.flag("enabled") == false) return;
            return original(ctx, makeUnique<StyledBar>(std::move(element), style));
        }
    }
    original(ctx, std::move(element));
}

void registerRule(const std::string& field) {
    auto name = "hyprbars:" + field;
    if (Desktop::Rule::windowEffects()->get(std::string_view(name)))
        throw std::runtime_error(name + " is already registered");
    registered.emplace(Desktop::Rule::windowEffects()->registerEffect(std::move(name)), field);
}

int setTitle(lua_State* L) {
    const auto w = Config::Lua::Bindings::Internal::windowFromLuaSelectorOrObject(L, 1, "hl.plugin.hyprbars.set_title");
    if (!w) return Config::Lua::Bindings::Internal::configError(L, "set_title: expected a window");
    std::optional<std::string> label;
    if (!lua_isnoneornil(L, 2)) label = luaL_checkstring(L, 2);
    refresh(w, true, &label);
    return 0;
}

void cleanup() {
    opening.reset();
    closing.reset();
    updating.reset();
    reload.reset();
    auto old = std::move(windows);
    windows.clear();
    if (submitHook) HyprlandAPI::removeFunctionHook(owner, submitHook);
    if (positionHook) HyprlandAPI::removeFunctionHook(owner, positionHook);
    if (boxHook) HyprlandAPI::removeFunctionHook(owner, boxHook);
    submitHook = positionHook = boxHook = nullptr;
    for (auto& [key, entry] : old) {
        if (entry) {
            if (auto bar = entry->bar.lock(); bar && g_pDecorationPositioner) {
                bar->m_bTitleColorChanged = true;
                bar->m_iButtonHoverState = 0;
                g_pDecorationPositioner->repositionDeco(bar.get());
                bar->damageEntire();
            }
        }
    }
    old.clear();
    for (const auto& [id, name] : registered) Desktop::Rule::windowEffects()->unregisterEffect(id);
    registered.clear();
    if (module) dlclose(module);
    module = nullptr;
    state = nullptr;
}

void setup() {
    if (std::string(__hyprland_api_get_hash()) != __hyprland_api_get_client_hash())
        throw std::runtime_error("Mismatched Hyprland headers");
    // Private ABI. Refuse untested builds even if the symbol names match.
    std::ifstream file(library, std::ios::binary);
    std::string contents{std::istreambuf_iterator<char>(file), {}};
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(contents.data()), contents.size(), hash);
    std::string digest;
    for (auto byte : hash)
        digest += std::format("{:02x}", byte);
    if (digest != "1e781bf66e2f261e6fb05bb233969766778964bf3296094b4bd7668a77565257")
        throw std::runtime_error("Unsupported Omarchy titlebars build");
    module = dlopen(library, RTLD_NOLOAD | RTLD_NOW);
    if (!module)
        throw std::runtime_error("Load Omarchy titlebars first");
    state = static_cast<decltype(state)>(dlsym(module, "g_pOmarchyFloatingGlobalState"));
    if (!state || !*state)
        throw std::runtime_error("Omarchy titlebars is not ready");
    appName = reinterpret_cast<Name>(dlsym(module, "_Z14omarchyAppNameRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE"));
    appIcon = reinterpret_cast<Name>(dlsym(module, "_Z14omarchyAppIconRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE"));
    relativeCursor = reinterpret_cast<decltype(relativeCursor)>(dlsym(module, "_ZN23COmarchyFloatingHyprBar19cursorRelativeToBarEv"));
    inputValid = reinterpret_cast<decltype(inputValid)>(dlsym(module, "_ZN23COmarchyFloatingHyprBar12inputIsValidEv"));
    renderTitle = reinterpret_cast<decltype(renderTitle)>(dlsym(module, "_ZN23COmarchyFloatingHyprBar14renderBarTitleERKN9Hyprutils4Math8Vector2DEf"));
    auto update = dlsym(RTLD_DEFAULT, "_ZN21CDecorationPositioner14onWindowUpdateEN9Hyprutils6Memory14CSharedPointerIN7Desktop4View7CWindowEEE");
    auto box = dlsym(RTLD_DEFAULT, "_ZN21CDecorationPositioner23getBoxWithIncludedDecosEN9Hyprutils6Memory14CSharedPointerIN7Desktop4View7CWindowEEE");
    if (!box || !appName || !appIcon || !relativeCursor || !inputValid || !renderTitle || !update)
        throw std::runtime_error("Incompatible titlebar API");
    for (auto key : keys) registerRule(key);
    std::set<std::string> ids{"close", "tile", "maximize", "minimize"};
    for (const auto& button : (*state)->buttons) {
        const auto& id = button.shape;
        if (!id.empty() && id != "bar" && id != "button" && id != "title" &&
            id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") == std::string::npos)
            ids.insert(id);
    }
    for (auto& id : ids)
        for (auto suffix : {"_color", "_fg_color", "_hover_color", "_size", "_hidden"})
            registerRule(std::string(id) + suffix);

    submitHook = HyprlandAPI::createFunctionHook(owner, reinterpret_cast<void*>(&Render::IHyprRenderer::addPassElement), reinterpret_cast<void*>(&submit));
    positionHook = HyprlandAPI::createFunctionHook(owner, update, reinterpret_cast<void*>(&position));
    boxHook = HyprlandAPI::createFunctionHook(owner, box, reinterpret_cast<void*>(&includedBox));
    if (!submitHook || !positionHook || !boxHook || !submitHook->hook() || !positionHook->hook() || !boxHook->hook())
        throw std::runtime_error("Could not install Hyprland hooks");
    auto& events = Event::bus()->m_events;
    reload = events.config.reloaded.listen(refreshAll);
    opening = events.window.open.listen([](PHLWINDOW w) { refresh(w, true); });
    updating = events.window.updateRules.listen([](PHLWINDOW w) { refresh(w); });
    closing = events.window.close.listen([](PHLWINDOW w) { windows.erase(w.get()); });
    if (!HyprlandAPI::addLuaFunction(owner, "hyprbars", "set_title", setTitle))
        throw std::runtime_error("Cannot register hyprbars.set_title");
    // During a cold start Hyprland creates its positioner after loading plugins.
    if (g_pDecorationPositioner) refreshAll();
    HyprlandAPI::reloadConfig();
}
}

APICALL EXPORT std::string PLUGIN_API_VERSION() { return HYPRLAND_API_VERSION; }
APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    owner = handle;
    try {
        setup();
    } catch (...) {
        cleanup();
        throw;
    }
    return {"hyprbar-extended", "Window rules for Omarchy titlebars", "riccify", "0.2.2"};
}
APICALL EXPORT void PLUGIN_EXIT() { cleanup(); }
