#include "Ui.hpp"
#include "Theme.hpp"
#include "Util.hpp"

#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace ui {

int* g_capturingKey = nullptr;

namespace {

struct Spring {
    float x, v;
};

std::unordered_map<ImGuiID, float> g_anims;
std::unordered_map<ImGuiID, Spring> g_springs;
float g_dt = 1.f / 60.f;
std::string g_search;    // lower case
std::vector<float> g_subX;

std::string lower(char const* s, char const* e = nullptr) {
    std::string out;
    for (char const* p = s; *p && (!e || p < e); ++p)
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));
    return out;
}

void tooltipFor(char const* tip) {
    if (tip && cfg().tooltips && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.f * sc(), 6.f * sc()));
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.f);
        ImGui::TextUnformatted(tip);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        ImGui::PopStyleVar();
    }
}

float pad() { return 6.f * sc(); }

// width a widget may use (leaves a small gap on the right)
float avail() { return util::maxv(ImGui::GetContentRegionAvail().x - pad(), 40.f); }

ImU32 withAlpha(ImU32 c, float mul) {
    unsigned a = (c >> IM_COL32_A_SHIFT) & 0xFF;
    a = static_cast<unsigned>(static_cast<float>(a) * util::clamp(mul, 0.f, 1.f));
    return (c & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
}

// dims everything that doesn't match the search
struct SearchDim {
    bool pushed = false;
    explicit SearchDim(char const* label) {
        if (searching() && !matches(label)) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.28f);
            pushed = true;
        }
    }
    ~SearchDim() {
        if (pushed) ImGui::PopStyleVar();
    }
};

}  // namespace

// ---------------------------------------------------------------------------

float sc() { return cfg().uiScale; }
float rowH() { return ImGui::GetFontSize() + 8.f * sc(); }
float dt() { return g_dt; }

void beginFrame(float d) { g_dt = util::clamp(d, 0.f, 0.1f); }

float anim(ImGuiID id, float target, float speed) {
    auto it = g_anims.find(id);
    if (it == g_anims.end()) {
        g_anims[id] = target;
        return target;
    }
    float m = cfg().animSpeed;
    if (m <= 0.01f) {
        it->second = target;
        return target;
    }
    float k = 1.f - std::exp(-speed * m * g_dt);
    it->second += (target - it->second) * k;
    if (std::fabs(target - it->second) < 0.0005f) it->second = target;
    return it->second;
}

void animSet(ImGuiID id, float value) { g_anims[id] = value; }

float spring(ImGuiID id, float target, float stiffness, float damping) {
    auto it = g_springs.find(id);
    if (it == g_springs.end()) {
        g_springs[id] = Spring{target, 0.f};
        return target;
    }
    float m = cfg().animSpeed;
    if (m <= 0.01f) {
        it->second = Spring{target, 0.f};
        return target;
    }
    Spring& s = it->second;
    // a few small steps keep it steady when the frame rate is low
    float total = g_dt * m;
    int steps = util::clamp(static_cast<int>(total / 0.008f) + 1, 1, 8);
    float h = total / static_cast<float>(steps);
    for (int i = 0; i < steps; i++) {
        float acc = (target - s.x) * stiffness - s.v * damping;
        s.v += acc * h;
        s.x += s.v * h;
    }
    if (std::fabs(target - s.x) < 0.0005f && std::fabs(s.v) < 0.001f) s = Spring{target, 0.f};
    return s.x;
}

void springSet(ImGuiID id, float value) { g_springs[id] = Spring{value, 0.f}; }

void setSearch(char const* t) { g_search = lower(t ? t : ""); }
bool searching() { return !g_search.empty(); }
bool matches(char const* label) {
    if (g_search.empty()) return true;
    return lower(label, labelEnd(label)).find(g_search) != std::string::npos;
}

// ---------------------------------------------------------------------------
//  Drawing helpers
// ---------------------------------------------------------------------------

char const* labelEnd(char const* s) {
    char const* e = std::strstr(s, "##");
    return e ? e : s + std::strlen(s);
}

void text(ImDrawList* dl, ImVec2 p, ImU32 col, char const* s, char const* e, float size) {
    if (!e) e = labelEnd(s);
    dl->AddText(nullptr, size > 0.f ? size : ImGui::GetFontSize(), p, col, s, e);
}

ImVec2 textSize(char const* s, char const* e, float size) {
    if (!e) e = labelEnd(s);
    float fs = ImGui::GetFontSize();
    ImVec2 r = ImGui::CalcTextSize(s, e);
    if (size > 0.f && fs > 0.f) {
        r.x *= size / fs;
        r.y *= size / fs;
    }
    return r;
}

void sketchRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float th, float rounding, uint32_t) {
    dl->AddRect(a, b, col, rounding, 0, util::minv(th, 1.5f * sc()));
}

void checkMark(ImDrawList* dl, ImVec2 c, float size, ImU32 col, float th, float progress) {
    ImVec2 p0(c.x - size * 0.55f, c.y + size * 0.02f), p1(c.x - size * 0.15f, c.y + size * 0.42f),
        p2(c.x + size * 0.6f, c.y - size * 0.45f);
    progress = util::clamp(progress, 0.f, 1.f);
    if (progress <= 0.f) return;
    float l1 = 0.35f;
    if (progress < l1) {
        float t = progress / l1;
        dl->AddLine(p0, ImVec2(p0.x + (p1.x - p0.x) * t, p0.y + (p1.y - p0.y) * t), col, th);
        return;
    }
    float t = (progress - l1) / (1.f - l1);
    ImVec2 pts[3] = {p0, p1, ImVec2(p1.x + (p2.x - p1.x) * t, p1.y + (p2.y - p1.y) * t)};
    dl->AddPolyline(pts, 3, col, 0, th);
}

void crossMark(ImDrawList* dl, ImVec2 c, float size, ImU32 col, float th) {
    float r = size * 0.5f;
    dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, th);
    dl->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x - r, c.y + r), col, th);
}

void hatch(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float spacing, float th, uint32_t) {
    // moving stripes (like a loading bar)
    float off = std::fmod(static_cast<float>(ImGui::GetTime()) * 20.f * sc(), spacing);
    dl->PushClipRect(a, b, true);
    float h = b.y - a.y;
    for (float x = a.x - h + off; x < b.x; x += spacing) dl->AddLine(ImVec2(x, b.y), ImVec2(x + h, a.y), col, th);
    dl->PopClipRect();
}

void gradientRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 left, ImU32 right) {
    dl->AddRectFilledMultiColor(a, b, left, right, right, left);
}

void logo(ImDrawList* dl, ImVec2 c, float size, float alpha) {
    // The Turbo logo (same as logo.png): an orange-to-pink rounded square, a bold
    // white "T" leaning forward, yellow speed lines and two yellow sparks.
    auto const& t = theme::live();
    float r = size * 0.5f;
    float a = alpha * ImGui::GetStyle().Alpha;
    auto C = [&](int R, int G, int B, float A = 1.f) { return IM_COL32(R, G, B, static_cast<int>(255.f * A * a)); };
    // logo.png points (336 x 336, middle at 168) -> screen
    auto P = [&](float x, float y) { return ImVec2(c.x + (x - 168.f) / 150.f * r, c.y + (y - 168.f) / 150.f * r); };
    float round = r * 0.44f;
    ImVec2 p0 = P(18.f, 18.f), p1 = P(318.f, 318.f);
    dl->AddRectFilled(ImVec2(p0.x, p0.y + size * 0.03f), ImVec2(p1.x, p1.y + size * 0.03f), C(0, 0, 0, 0.3f), round);
    ImU32 top = theme::col(t.accent, alpha), bot = theme::col(t.accent2, alpha);
    // rounded box with a top-to-bottom fade: top half, bottom half, and a soft middle band
    dl->AddRectFilled(p0, ImVec2(p1.x, c.y), top, round, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(ImVec2(p0.x, c.y), p1, bot, round, ImDrawFlags_RoundCornersBottom);
    dl->AddRectFilledMultiColor(ImVec2(p0.x, c.y - r * 0.45f), ImVec2(p1.x, c.y + r * 0.45f), top, top, bot, bot);
    dl->AddRectFilled(P(34.f, 30.f), P(302.f, 110.f), C(255, 255, 255, 0.16f), r * 0.33f);
    // speed lines
    ImU32 yl = C(255, 225, 74);
    float lw = r * 0.093f;
    dl->AddLine(P(51.f, 160.f), P(105.f, 160.f), yl, lw);
    dl->AddLine(P(63.f, 201.f), P(101.f, 201.f), yl, lw);
    dl->AddLine(P(75.f, 241.f), P(99.f, 241.f), yl, lw);
    // the T (shadow, then white)
    auto T = [&](float dx, float dy, ImU32 col) {
        dl->AddQuadFilled(P(113.5f + dx, 75.f + dy), P(263.5f + dx, 75.f + dy), P(254.2f + dx, 117.f + dy), P(104.2f + dx, 117.f + dy), col);
        dl->AddQuadFilled(P(160.4f + dx, 114.f + dy), P(205.4f + dx, 114.f + dy), P(171.7f + dx, 267.f + dy), P(126.7f + dx, 267.f + dy), col);
    };
    T(9.f, 9.f, C(122, 30, 18, 0.45f));
    T(0.f, 0.f, C(255, 255, 255));
    // sparks
    auto spark = [&](float x, float y, float big, float thin) {
        dl->AddQuadFilled(P(x, y - big), P(x + thin, y), P(x, y + big), P(x - thin, y), yl);
        dl->AddQuadFilled(P(x - big, y), P(x, y - thin), P(x + big, y), P(x, y + thin), yl);
    };
    spark(255.f, 250.f, 34.f, 9.f);
    spark(288.f, 213.f, 13.f, 4.f);
}

// ---------------------------------------------------------------------------
//  Hack rows
// ---------------------------------------------------------------------------

std::string bindText(char const* id) {
    if (!id) return {};
    auto const& b = cfg().binds;
    auto it = b.find(id);
    if (it == b.end() || it->second < 0) return {};
    return "[" + util::keyName(it->second) + "]";
}

bool hack(char const* id, char const* label, bool* v, char const* tip, std::function<void()> const& options) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(id ? id : label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = rowH();
    bool clicked = ImGui::InvisibleButton("##row", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    bool rclick = ImGui::IsItemClicked(ImGuiMouseButton_Right);
    tooltipFor(tip);

    // the little corner arrow opens the options
    bool hasOpts = static_cast<bool>(options) || id;
    float tri = 7.f * s;
    ImVec2 triB(p.x + w - 7.f * s, p.y + h - 3.f * s);
    bool onTri = hasOpts && hov && ImGui::GetMousePos().x > triB.x - tri * 2.2f;
    if (clicked && onTri) {
        clicked = false;
        rclick = true;
    }
    if (clicked && v) *v = !*v;
    if (clicked && !v) rclick = true;  // rows without on/off just open their options
    if (rclick && hasOpts) ImGui::OpenPopup("##opts");

    ImGuiID aid = ImGui::GetID("##a");
    float on = anim(aid, (v && *v) ? 1.f : 0.f, 16.f);
    float ho = anim(aid ^ 0x5151u, hov ? 1.f : 0.f, 18.f);
    float press = anim(aid ^ 0x7373u, held ? 1.f : 0.f, 30.f);

    // background: a light wash on hover, accent tint when on
    if (ho > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), withAlpha(theme::col(t.text), 0.05f * ho + 0.04f * press));
    if (on > 0.01f)
        gradientRect(dl, p, ImVec2(p.x + w, p.y + h), theme::col(t.accent, 0.13f * on), theme::col(t.accent, 0.f));
    // ON bar on the right side
    float barW = 3.f * s;
    ImVec2 b0(p.x + w - barW, p.y + 1.f * s), b1(p.x + w, p.y + h - 1.f * s);
    dl->AddRectFilled(b0, b1, theme::col(t.field));
    if (on > 0.01f) {
        float mid = (b0.y + b1.y) * 0.5f, half = (b1.y - b0.y) * 0.5f * on;
        dl->AddRectFilled(ImVec2(b0.x, mid - half), ImVec2(b1.x, mid + half), theme::col(theme::mix(t.accent, t.accent2, 0.3f)));
    }
    // label (slides a hair to the right when hovered)
    Col tc = theme::mix(t.textDim, t.text, util::maxv(on, ho * 0.55f));
    float fs = ImGui::GetFontSize();
    float tx = p.x + 8.f * s + ho * 2.f * s;
    dl->PushClipRect(p, ImVec2(p.x + w - 18.f * s, p.y + h), true);
    text(dl, ImVec2(tx, p.y + (h - fs) * 0.5f), theme::col(tc), label);
    // keybind tag after the name
    std::string bt = bindText(id);
    if (!bt.empty()) {
        ImVec2 ls = textSize(label);
        text(dl, ImVec2(tx + ls.x + 6.f * s, p.y + (h - fs * 0.8f) * 0.5f), theme::col(t.textDim, 0.9f), bt.c_str(), nullptr,
             fs * 0.8f);
    }
    dl->PopClipRect();
    // corner arrow
    if (hasOpts) {
        Col ac = onTri ? t.accent : theme::mix(t.textDim, t.text, on * 0.6f);
        dl->AddTriangleFilled(ImVec2(triB.x, triB.y - tri), triB, ImVec2(triB.x - tri, triB.y), theme::col(ac, 0.85f));
    }

    // options popup
    if (hasOpts) {
        ImGui::SetNextWindowSizeConstraints(ImVec2(230.f * s, 0.f), ImVec2(380.f * s, 520.f * s));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.f * s, 8.f * s));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.f * s, 4.f * s));
        if (ImGui::BeginPopup("##opts")) {
            // title strip
            auto* pdl = ImGui::GetWindowDrawList();
            ImVec2 tp = ImGui::GetCursorScreenPos();
            float tw = ImGui::GetContentRegionAvail().x;
            text(pdl, tp, theme::col(t.accent), label);
            ImGui::Dummy(ImVec2(tw, fs + 2.f * s));
            pdl->AddLine(ImVec2(tp.x, tp.y + fs + 3.f * s), ImVec2(tp.x + tw, tp.y + fs + 3.f * s), theme::col(t.accent, 0.4f), 1.f);
            ImGui::Dummy(ImVec2(1.f, 3.f * s));
            if (tip) note(tip);
            if (options) options();
            if (id) bindRow(id);
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
    }
    ImGui::PopID();
    return clicked;
}

bool action(char const* label, char const* tip) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = rowH();
    bool clicked = ImGui::InvisibleButton("##act", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    tooltipFor(tip);
    ImGuiID aid = ImGui::GetID("##aa");
    float ho = anim(aid, hov ? 1.f : 0.f, 18.f);
    float flash = anim(aid ^ 0x99u, held ? 1.f : 0.f, held ? 40.f : 6.f);
    if (ho > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), withAlpha(theme::col(t.text), 0.05f * ho));
    if (flash > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::col(t.accent, 0.35f * flash));
    float fs = ImGui::GetFontSize();
    // little "play" arrow on the left
    float ax = p.x + 9.f * s, ay = p.y + h * 0.5f;
    dl->AddTriangleFilled(ImVec2(ax, ay - 3.5f * s), ImVec2(ax + 5.f * s, ay), ImVec2(ax, ay + 3.5f * s),
                          theme::col(theme::mix(t.textDim, t.accent, ho)));
    text(dl, ImVec2(p.x + 19.f * s + ho * 2.f * s, p.y + (h - fs) * 0.5f), theme::col(theme::mix(t.textDim, t.text, 0.55f + 0.45f * ho)),
         label);
    ImGui::PopID();
    return clicked;
}

void bindRow(char const* id) {
    auto& binds = cfg().binds;
    auto it = binds.find(id);
    if (it == binds.end()) it = binds.emplace(id, -1).first;
    spacing(2);
    keybind("Keybind##bindrow", &it->second);
}

// ---------------------------------------------------------------------------
//  Widgets
// ---------------------------------------------------------------------------

void spacing(float h) { ImGui::Dummy(ImVec2(1.f, h * sc())); }

void section(char const* title) {
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::Dummy(ImVec2(1.f, 4.f * s));
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float fs = ImGui::GetFontSize() * 0.85f;
    ImVec2 ts = textSize(title, nullptr, fs);
    text(dl, ImVec2(p.x + 2.f * s, p.y), theme::col(t.accent), title, nullptr, fs);
    float ly = p.y + fs * 0.55f;
    dl->AddLine(ImVec2(p.x + ts.x + 8.f * s, ly), ImVec2(p.x + w, ly), theme::col(t.accent, 0.25f), 1.f);
    ImGui::Dummy(ImVec2(w, fs + 3.f * s));
}

bool toggle(char const* label, bool* v, char const* tip) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float h = ImGui::GetFontSize() + 6.f * s;
    bool clicked = ImGui::InvisibleButton("##tg", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    if (clicked) *v = !*v;
    tooltipFor(tip);
    ImGuiID id = ImGui::GetID("##tga");
    float on = anim(id, *v ? 1.f : 0.f, 18.f);
    float ho = anim(id ^ 0x33u, hov ? 1.f : 0.f, 18.f);
    float box = ImGui::GetFontSize() - 1.f * s;
    ImVec2 b0(p.x + 2.f * s, p.y + (h - box) * 0.5f), b1(b0.x + box, b0.y + box);
    dl->AddRectFilled(b0, b1, theme::col(theme::mix(t.field, t.accent, on)), 2.f * s);
    dl->AddRect(b0, b1, theme::col(theme::mix(t.textDim, t.accent, util::maxv(on, ho)), 0.9f), 2.f * s, 0, 1.f * s);
    if (on > 0.02f) checkMark(dl, ImVec2((b0.x + b1.x) * 0.5f, (b0.y + b1.y) * 0.5f), box * 0.62f, theme::col(t.accentText), 1.8f * s, on);
    float fs = ImGui::GetFontSize();
    dl->PushClipRect(p, ImVec2(p.x + w, p.y + h), true);
    text(dl, ImVec2(b1.x + 7.f * s, p.y + (h - fs) * 0.5f), theme::col(theme::mix(t.textDim, t.text, util::maxv(on, 0.6f + 0.4f * ho))), label);
    dl->PopClipRect();
    ImGui::PopID();
    return clicked;
}

namespace {

// a full-width bar with "label: value" in the middle, drag to change
template <class T>
bool sliderBar(char const* label, T* v, T mn, T mx, char const* fmt, char const* tip) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float h = ImGui::GetFontSize() + 8.f * s;
    ImGuiID id = ImGui::GetID("##sl");
    bool changed = false;

    // Ctrl+click or double-click = type a number
    static ImGuiID s_editing = 0;
    if (s_editing == id) {
        ImGui::SetNextItemWidth(w);
        ImGui::SetKeyboardFocusHere();
        bool done;
        if constexpr (std::is_same_v<T, int>) done = ImGui::InputInt("##edit", v, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue);
        else done = ImGui::InputFloat("##edit", v, 0.f, 0.f, fmt, ImGuiInputTextFlags_EnterReturnsTrue);
        if (done || (!ImGui::IsItemActive() && ImGui::IsMouseClicked(0) && !ImGui::IsItemHovered())) s_editing = 0;
        if (ImGui::IsItemDeactivated()) s_editing = 0;
        if (*v < mn) *v = mn;
        if (*v > mx) *v = mx;
        ImGui::PopID();
        return true;
    }

    ImGui::InvisibleButton("##sl", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    bool act = ImGui::IsItemActive();
    if (hov && (ImGui::IsMouseDoubleClicked(0) || (ImGui::GetIO().KeyCtrl && ImGui::IsMouseClicked(0)))) s_editing = id;
    if (act) {
        float f = util::clamp((ImGui::GetIO().MousePos.x - p.x) / w, 0.f, 1.f);
        T nv;
        if constexpr (std::is_same_v<T, int>) nv = mn + static_cast<int>(std::round(f * static_cast<float>(mx - mn)));
        else nv = mn + f * (mx - mn);
        if (nv != *v) {
            *v = nv;
            changed = true;
        }
    }
    if (hov && !act && ImGui::GetIO().MouseWheel != 0.f) {
        float wheel = ImGui::GetIO().MouseWheel;
        if constexpr (std::is_same_v<T, int>) *v = util::clamp(*v + (wheel > 0 ? 1 : -1), mn, mx);
        else *v = util::clamp(*v + wheel * (mx - mn) * 0.01f, mn, mx);
        changed = true;
    }
    if (!act) tooltipFor(tip ? tip : "Drag to change. Double-click to type a number.");

    float f = mx > mn ? util::clamp(static_cast<float>(*v - mn) / static_cast<float>(mx - mn), 0.f, 1.f) : 0.f;
    float shown = anim(id, f, 22.f);
    float ho = anim(id ^ 0x11u, (hov || act) ? 1.f : 0.f, 18.f);
    float r = 2.f * s;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::col(t.field), r);
    if (shown > 0.001f) {
        ImVec2 f1(p.x + w * shown, p.y + h);
        gradientRect(dl, p, f1, theme::col(t.accent, 0.8f + 0.2f * ho), theme::col(t.accent2, 0.8f + 0.2f * ho));
        dl->AddRectFilled(ImVec2(f1.x - 2.f * s, p.y), f1, theme::col(t.text, 0.85f));
    }
    char vb[64];
    if constexpr (std::is_same_v<T, int>) std::snprintf(vb, sizeof(vb), "%d", *v);
    else std::snprintf(vb, sizeof(vb), fmt, *v);
    std::string txt = std::string(label, labelEnd(label)) + ": " + vb;
    ImVec2 ts = textSize(txt.c_str());
    dl->PushClipRect(p, ImVec2(p.x + w, p.y + h), true);
    ImVec2 tp(p.x + (w - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f);
    dl->AddText(ImVec2(tp.x + 1.f, tp.y + 1.f), IM_COL32(0, 0, 0, static_cast<int>(150 * ImGui::GetStyle().Alpha)), txt.c_str());
    dl->AddText(tp, theme::col(t.text), txt.c_str());
    dl->PopClipRect();
    ImGui::PopID();
    return changed;
}

}  // namespace

bool sliderFloat(char const* label, float* v, float mn, float mx, char const* fmt, char const* tip) {
    return sliderBar<float>(label, v, mn, mx, fmt ? fmt : "%.2f", tip);
}

bool sliderInt(char const* label, int* v, int mn, int mx, char const* tip) { return sliderBar<int>(label, v, mn, mx, "%d", tip); }

bool inputFloat(char const* label, float* v, float mn, float mx, char const* fmt) {
    SearchDim dim(label);
    float s = sc();
    float w = avail();
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float fs = ImGui::GetFontSize();
    float lw = util::minv(textSize(label).x + 10.f * s, w * 0.55f);
    text(dl, ImVec2(p.x + 2.f * s, p.y + 3.f * s), theme::col(t.text), label);
    ImGui::SetCursorScreenPos(ImVec2(p.x + lw, p.y));
    ImGui::SetNextItemWidth(w - lw);
    ImGui::PushID(label);
    bool ch = ImGui::InputFloat("##in", v, 0.f, 0.f, fmt);
    ImGui::PopID();
    if (ch) *v = util::clamp(*v, mn, mx);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + fs + 6.f * s + 2.f * s));
    ImGui::Dummy(ImVec2(1.f, 0.f));
    return ch;
}

bool button(char const* label, ImVec2 size, bool highlight) {
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float full = avail();
    float w = size.x > 0.f ? size.x : (size.x < 0.f ? full : util::minv(textSize(label).x + 20.f * s, full));
    float h = size.y > 0.f ? size.y : ImGui::GetFontSize() + 9.f * s;
    bool clicked = ImGui::InvisibleButton("##b", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    ImGuiID id = ImGui::GetID("##ba");
    float ho = anim(id, hov ? 1.f : 0.f, 18.f);
    float pr = anim(id ^ 0x21u, held ? 1.f : 0.f, 30.f);
    float r = 2.f * s;
    float inset = pr * 1.f * s;
    ImVec2 a(p.x + inset, p.y + inset), b(p.x + w - inset, p.y + h - inset);
    if (highlight) {
        gradientRect(dl, a, b, theme::col(t.accent, 0.85f + 0.15f * ho), theme::col(t.accent2, 0.85f + 0.15f * ho));
    } else {
        dl->AddRectFilled(a, b, theme::col(theme::mix(t.field, t.accent, 0.22f * ho + 0.3f * pr)), r);
        dl->AddRect(a, b, theme::col(t.accent, 0.25f + 0.45f * ho), r, 0, 1.f);
    }
    ImVec2 ts = textSize(label);
    dl->PushClipRect(a, b, true);
    text(dl, ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), theme::col(highlight ? t.accentText : t.text), label);
    dl->PopClipRect();
    ImGui::PopID();
    return clicked;
}

bool keybind(char const* label, int* key) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float h = ImGui::GetFontSize() + 8.f * s;
    float bw = util::clamp(w * 0.45f, 70.f * s, 160.f * s);
    ImVec2 b0(p.x + w - bw, p.y + 1.f * s), b1(p.x + w, p.y + h - 1.f * s);
    bool changed = false;
    ImGui::PushID(label);
    ImGui::SetCursorScreenPos(b0);
    bool pressed = ImGui::InvisibleButton("##kb", ImVec2(b1.x - b0.x, b1.y - b0.y));
    bool hov = ImGui::IsItemHovered();
    if (pressed) g_capturingKey = (g_capturingKey == key) ? nullptr : key;
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        *key = -1;
        if (g_capturingKey == key) g_capturingKey = nullptr;
        changed = true;
    }
    if (hov && cfg().tooltips) ImGui::SetTooltip("Click, then press a key.\nRight-click = no key.");
    ImGuiID id = ImGui::GetID("##kba");
    ImGui::PopID();
    bool capturing = g_capturingKey == key;
    float ca = anim(id, capturing ? 1.f : 0.f, 14.f);
    float ho = anim(id ^ 0x4B4Bu, hov ? 1.f : 0.f, 18.f);
    float pulse = capturing ? (0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 8.f)) : 0.f;
    dl->AddRectFilled(b0, b1, theme::col(theme::mix(t.field, t.accent, util::clamp(0.18f * ho + ca * (0.3f + 0.4f * pulse), 0.f, 1.f))), 2.f * s);
    dl->AddRect(b0, b1, theme::col(t.accent, 0.3f + 0.5f * util::maxv(ho, ca)), 2.f * s, 0, 1.f);
    std::string txt = capturing ? std::string("press a key...") : util::keyName(*key);
    ImVec2 ts = textSize(txt.c_str());
    dl->PushClipRect(b0, b1, true);
    text(dl, ImVec2((b0.x + b1.x - ts.x) * 0.5f, (b0.y + b1.y - ts.y) * 0.5f), theme::col(t.text), txt.c_str());
    dl->PopClipRect();
    float fs = ImGui::GetFontSize();
    dl->PushClipRect(p, ImVec2(b0.x - 4.f * s, p.y + h), true);
    text(dl, ImVec2(p.x + 2.f * s, p.y + (h - fs) * 0.5f), theme::col(t.text), label);
    dl->PopClipRect();
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(w, h));
    return changed;
}

bool combo(char const* label, int* idx, char const* const* items, int count, char const* tip) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    if (*idx < 0 || *idx >= count) *idx = 0;
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float h = ImGui::GetFontSize() + 8.f * s;
    bool changed = false;
    bool pressed = ImGui::InvisibleButton("##cb", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    tooltipFor(tip);
    if (pressed) ImGui::OpenPopup("##pop");
    bool open = ImGui::IsPopupOpen("##pop");
    ImGui::SetNextWindowPos(ImVec2(p.x, p.y + h + 2.f * s));
    ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0.f), ImVec2(w + 120.f * s, 340.f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4.f * s, 4.f * s));
    if (ImGui::BeginPopup("##pop")) {
        for (int i = 0; i < count; i++) {
            bool sel = (i == *idx);
            if (ImGui::Selectable(items[i], sel)) {
                *idx = i;
                changed = true;
            }
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGuiID id = ImGui::GetID("##cba");
    ImGui::PopID();
    float ho = anim(id, (hov || open) ? 1.f : 0.f, 18.f);
    float oa = anim(id ^ 0x1u, open ? 1.f : 0.f, 16.f);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::col(theme::mix(t.field, t.accent, 0.15f * ho)), 2.f * s);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), theme::col(t.accent, 0.2f + 0.4f * ho), 2.f * s, 0, 1.f);
    float fs = ImGui::GetFontSize();
    std::string txt = std::string(label, labelEnd(label));
    if (!txt.empty()) txt += ": ";
    txt += items[*idx];
    dl->PushClipRect(p, ImVec2(p.x + w - 18.f * s, p.y + h), true);
    text(dl, ImVec2(p.x + 6.f * s, p.y + (h - fs) * 0.5f), theme::col(t.text), txt.c_str(), txt.c_str() + txt.size());
    dl->PopClipRect();
    ImVec2 c(p.x + w - 10.f * s, p.y + h * 0.5f);
    float d = 3.5f * s * (1.f - 2.f * oa);
    dl->AddTriangleFilled(ImVec2(c.x - 4.f * s, c.y - d * 0.6f), ImVec2(c.x + 4.f * s, c.y - d * 0.6f), ImVec2(c.x, c.y + d * 0.9f),
                          theme::col(t.accent));
    return changed;
}

bool segmented(char const* idl, int* v, char const* const* items, int count) {
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(idl);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float h = ImGui::GetFontSize() + 9.f * s;
    float cw = w / static_cast<float>(count);
    bool changed = false;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::col(t.field), 2.f * s);
    ImGuiID id = ImGui::GetID("##seg");
    float pos = anim(id, static_cast<float>(*v), 16.f);
    ImVec2 s0(p.x + pos * cw + 1.f * s, p.y + 1.f * s), s1(s0.x + cw - 2.f * s, p.y + h - 1.f * s);
    gradientRect(dl, s0, s1, theme::col(t.accent), theme::col(t.accent2));
    for (int i = 0; i < count; i++) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + cw * static_cast<float>(i), p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##sg", ImVec2(cw, h)) && *v != i) {
            *v = i;
            changed = true;
        }
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        float closeness = 1.f - util::clamp(std::fabs(pos - static_cast<float>(i)), 0.f, 1.f);
        ImVec2 ts = textSize(items[i]);
        Col tc = theme::mix(hov ? t.text : t.textDim, t.accentText, closeness);
        dl->PushClipRect(ImVec2(p.x + cw * i, p.y), ImVec2(p.x + cw * (i + 1), p.y + h), true);
        text(dl, ImVec2(p.x + cw * i + (cw - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), theme::col(tc), items[i]);
        dl->PopClipRect();
    }
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(w, h));
    ImGui::PopID();
    return changed;
}

bool colorEdit(char const* label, Col* c) {
    SearchDim dim(label);
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = avail();
    float h = ImGui::GetFontSize() + 6.f * s;
    bool pressed = ImGui::InvisibleButton("##ce", ImVec2(w, h));
    if (pressed) ImGui::OpenPopup("##cp");
    bool changed = false;
    if (ImGui::BeginPopup("##cp")) {
        float f[4] = {c->r, c->g, c->b, c->a};
        if (ImGui::ColorPicker4("##pick", f, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview)) {
            *c = Col{f[0], f[1], f[2], f[3]};
            changed = true;
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    float sw = h * 1.6f;
    ImVec2 s0(p.x + w - sw, p.y + 2.f * s), s1(p.x + w, p.y + h - 2.f * s);
    dl->AddRectFilled(s0, s1, theme::col(*c), 2.f * s);
    dl->AddRect(s0, s1, theme::col(t.text, 0.5f), 2.f * s, 0, 1.f);
    float fs = ImGui::GetFontSize();
    text(dl, ImVec2(p.x + 2.f * s, p.y + (h - fs) * 0.5f), theme::col(t.text), label);
    return changed;
}

bool inputText(char const* label, char* buf, size_t size, char const* hint, bool password) {
    SearchDim dim(label);
    float s = sc();
    float w = avail();
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float fs = ImGui::GetFontSize() * 0.85f;
    text(dl, ImVec2(p.x + 2.f * s, p.y), theme::col(t.textDim), label, nullptr, fs);
    ImGui::Dummy(ImVec2(w, fs + 1.f * s));
    ImGui::SetNextItemWidth(w);
    ImGui::PushID(label);
    ImGuiInputTextFlags fl = password ? ImGuiInputTextFlags_Password : 0;
    bool ch = hint ? ImGui::InputTextWithHint("##it", hint, buf, size, fl) : ImGui::InputText("##it", buf, size, fl);
    ImGui::PopID();
    return ch;
}

void note(char const* txt) {
    auto const& t = theme::live();
    float w = avail();
    ImGui::PushStyleColor(ImGuiCol_Text, theme::vec(t.textDim));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 2.f * sc());
    ImGui::TextUnformatted(txt);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

void status(int level, char const* label, char const* detail) {
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = sc();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float fs = ImGui::GetFontSize();
    float r = fs * 0.36f;
    ImVec2 c(p.x + r + 3.f * s, p.y + fs * 0.5f + 2.f * s);
    Col kc = level == 2 ? rgb(80, 220, 120) : (level == 1 ? rgb(255, 200, 60) : rgb(255, 80, 80));
    dl->AddCircleFilled(c, r, theme::col(kc));
    ImU32 ink = IM_COL32(20, 20, 20, 255);
    if (level == 2) checkMark(dl, c, r * 1.2f, ink, 1.6f * s);
    else if (level == 0) crossMark(dl, c, r * 0.9f, ink, 1.6f * s);
    else dl->AddCircleFilled(c, r * 0.3f, ink);
    text(dl, ImVec2(c.x + r + 6.f * s, p.y + 2.f * s), theme::col(t.text), label);
    ImGui::Dummy(ImVec2(avail(), fs + 4.f * s));
    if (detail && *detail) {
        ImGui::Indent(r * 2.f + 9.f * s);
        note(detail);
        ImGui::Unindent(r * 2.f + 9.f * s);
    }
}

bool subBegin(char const* id, bool open) {
    if (!open) return false;
    float x = 10.f * sc();
    ImGui::Indent(x);
    g_subX.push_back(x);
    (void)id;
    return true;
}

void subEnd() {
    if (g_subX.empty()) return;
    ImGui::Unindent(g_subX.back());
    g_subX.pop_back();
}

float rowEnter(float* slideX) {
    if (slideX) *slideX = 0.f;
    return 1.f;
}

}  // namespace ui
