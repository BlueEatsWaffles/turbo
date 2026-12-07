#include "Theme.hpp"
#include "Util.hpp"

#include <cmath>

namespace theme {

namespace {

ThemeColors make(Col accent, Col accent2, Col panel = rgb(32, 32, 36, 0.97f), Col field = rgb(22, 22, 25),
                 Col text = rgb(255, 255, 255), Col dim = rgb(128, 128, 136), Col accentText = rgb(20, 14, 10)) {
    ThemeColors t;
    t.panel = panel;
    t.field = field;
    t.outline = rgb(0, 0, 0);
    t.text = text;
    t.textDim = dim;
    t.accent = accent;
    t.accent2 = accent2;
    t.accentText = accentText;
    return t;
}

ThemeColors g_live = turboColors();
bool g_snapped = false;

}  // namespace

std::vector<Preset> const& presets() {
    static std::vector<Preset> const list = {
        {"Turbo (orange)", turboColors()},
        {"Classic teal", make(rgb(77, 191, 156), rgb(56, 150, 120), rgb(41, 41, 41, 0.97f), rgb(28, 28, 28))},
        {"Sunset", make(rgb(255, 170, 40), rgb(255, 90, 40))},
        {"Lava", make(rgb(255, 70, 40), rgb(170, 20, 30), rgb(30, 22, 22, 0.97f), rgb(20, 14, 14))},
        {"Grape", make(rgb(170, 110, 255), rgb(110, 60, 220), rgb(30, 28, 38, 0.97f), rgb(20, 18, 27), rgb(255, 255, 255),
                       rgb(135, 128, 150), rgb(255, 255, 255))},
        {"Ocean", make(rgb(40, 170, 255), rgb(30, 90, 230), rgb(26, 30, 38, 0.97f), rgb(16, 20, 27), rgb(255, 255, 255),
                       rgb(120, 130, 148), rgb(255, 255, 255))},
        {"Lime", make(rgb(150, 230, 60), rgb(60, 190, 90), rgb(28, 32, 28, 0.97f), rgb(18, 22, 18))},
        {"Bubblegum", make(rgb(255, 120, 200), rgb(255, 80, 140), rgb(36, 28, 34, 0.97f), rgb(24, 18, 23))},
        {"Gold", make(rgb(255, 215, 70), rgb(230, 150, 30), rgb(30, 28, 24, 0.97f), rgb(20, 19, 15))},
        {"Ice", make(rgb(160, 230, 255), rgb(100, 180, 255), rgb(28, 32, 38, 0.97f), rgb(18, 22, 28))},
        {"Mono", make(rgb(235, 235, 235), rgb(170, 170, 170), rgb(24, 24, 24, 0.97f), rgb(14, 14, 14))},
        {"Light", make(rgb(255, 122, 26), rgb(255, 61, 110), rgb(240, 240, 244, 0.98f), rgb(222, 222, 228),
                       rgb(25, 25, 30), rgb(140, 140, 150), rgb(255, 255, 255))},
    };
    return list;
}

int customIndex() { return static_cast<int>(presets().size()); }

char const* nameOf(int index) {
    if (index >= 0 && index < customIndex()) return presets()[static_cast<size_t>(index)].name;
    return "Custom";
}

ThemeColors const& colorsOf(int index) {
    if (index >= 0 && index < customIndex()) return presets()[static_cast<size_t>(index)].c;
    return cfg().custom;
}

ThemeColors const& live() { return g_live; }

Col mix(Col const& a, Col const& b, float t) {
    t = util::clamp(t, 0.f, 1.f);
    return Col{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

Col hsv(float h, float s, float v, float a) {
    float r, g, b;
    ImGui::ColorConvertHSVtoRGB(h - std::floor(h), s, v, r, g, b);
    return Col{r, g, b, a};
}

ImU32 col(Col const& c, float alpha) {
    float a = c.a * alpha * (ImGui::GetCurrentContext() ? ImGui::GetStyle().Alpha : 1.f);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, util::clamp(a, 0.f, 1.f)));
}

ImVec4 vec(Col const& c, float alpha) { return ImVec4(c.r, c.g, c.b, c.a * alpha); }

static ThemeColors target() {
    ThemeColors t = colorsOf(cfg().themeIndex);
    auto const& c = cfg();
    t.panel.a *= c.windowAlpha;
    if (c.rainbowAccent) {
        float h = static_cast<float>(ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0) * c.accentSpeed;
        t.accent = hsv(h, 0.75f, 1.f);
        t.accent2 = hsv(h + 0.12f, 0.8f, 1.f);
        t.accentText = rgb(15, 15, 15);
    }
    return t;
}

void snapToTarget() {
    g_live = target();
    g_snapped = true;
}

void update(float dt) {
    if (!g_snapped) snapToTarget();
    ThemeColors t = target();
    // rainbow follows right away, a new theme fades in over ~0.3 s
    float k = cfg().rainbowAccent ? 1.f : util::clamp(dt * 9.f, 0.f, 1.f);
    auto step = [&](Col& a, Col const& b) { a = mix(a, b, k); };
    step(g_live.panel, t.panel);
    step(g_live.field, t.field);
    step(g_live.outline, t.outline);
    step(g_live.text, t.text);
    step(g_live.textDim, t.textDim);
    step(g_live.accent, t.accent);
    step(g_live.accent2, t.accent2);
    step(g_live.accentText, t.accentText);
}

void applyStyle() {
    auto& st = ImGui::GetStyle();
    auto const& t = g_live;
    float s = cfg().uiScale;
    st.FontScaleMain = s;
    st.WindowPadding = ImVec2(0.f, 0.f);
    st.WindowRounding = 0.f;
    st.WindowBorderSize = 0.f;
    st.FrameRounding = 2.f * s;
    st.FramePadding = ImVec2(6.f * s, 3.f * s);
    st.ItemSpacing = ImVec2(4.f * s, 2.f * s);
    st.ItemInnerSpacing = ImVec2(4.f * s, 4.f * s);
    st.PopupRounding = 2.f * s;
    st.PopupBorderSize = 1.f;
    st.ScrollbarSize = 6.f * s;
    st.ScrollbarRounding = 3.f * s;
    st.GrabRounding = 2.f * s;
    st.GrabMinSize = 8.f * s;
    st.ChildRounding = 0.f;
    st.TabRounding = 0.f;
    auto* c = st.Colors;
    c[ImGuiCol_Text] = vec(t.text);
    c[ImGuiCol_TextDisabled] = vec(t.textDim);
    c[ImGuiCol_WindowBg] = vec(t.panel);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(t.panel.r, t.panel.g, t.panel.b, 1.f);
    c[ImGuiCol_Border] = vec(t.accent, 0.6f);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = vec(t.field);
    c[ImGuiCol_FrameBgHovered] = vec(mix(t.field, t.accent, 0.15f));
    c[ImGuiCol_FrameBgActive] = vec(mix(t.field, t.accent, 0.25f));
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = vec(t.accent, 0.5f);
    c[ImGuiCol_ScrollbarGrabHovered] = vec(t.accent, 0.75f);
    c[ImGuiCol_ScrollbarGrabActive] = vec(t.accent);
    c[ImGuiCol_CheckMark] = vec(t.accent);
    c[ImGuiCol_SliderGrab] = vec(t.accent);
    c[ImGuiCol_SliderGrabActive] = vec(t.accent2);
    c[ImGuiCol_Button] = vec(t.field);
    c[ImGuiCol_ButtonHovered] = vec(mix(t.field, t.accent, 0.3f));
    c[ImGuiCol_ButtonActive] = vec(t.accent);
    c[ImGuiCol_Header] = vec(mix(t.field, t.accent, 0.35f));
    c[ImGuiCol_HeaderHovered] = vec(mix(t.field, t.accent, 0.5f));
    c[ImGuiCol_HeaderActive] = vec(t.accent);
    c[ImGuiCol_Separator] = vec(t.textDim, 0.3f);
    c[ImGuiCol_TextSelectedBg] = vec(t.accent, 0.4f);
    c[ImGuiCol_NavHighlight] = vec(t.accent);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.5f);
}

}  // namespace theme
