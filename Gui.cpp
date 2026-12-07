// Turbo's menu: Mega Hack-style windows you can drag around, one per category.
#include "Gui.hpp"
#include "Bot.hpp"
#include "Clips.hpp"
#include "Config.hpp"
#include "Ghost.hpp"
#include "Hacks.hpp"
#include "Import.hpp"
#include "NewHacks.hpp"
#include "Overlay.hpp"
#include "Paths.hpp"
#include "Photo.hpp"
#include "Practice.hpp"
#include "Predict.hpp"
#include "Render.hpp"
#include "StartPos.hpp"
#include "Stats.hpp"
#include "Theme.hpp"
#include "Tweaks.hpp"
#include "Ui.hpp"
#include "Util.hpp"
#include "Visuals.hpp"
#include "WinPaths.hpp"

#include <Geode/Geode.hpp>
#include <imgui-cocos.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

using namespace geode::prelude;

namespace gui {

namespace {

constexpr char const* kVersion = "v1.00";

bool g_open = false;
float g_openT = 0.f;       // 0 = closed, 1 = open
double g_openedAt = 0.0;   // when the menu was opened (windows drop in one after another)
float g_saveTimer = 0.f;
char g_search[64] = "";
bool g_askNaming = false;   // Pathfinder won: typing a name for the run
char g_askName[128] = "";

std::vector<std::string> g_macros;
bool g_macrosDirty = true;
int g_selMacro = -1;
bool g_importScanned = false;
std::string g_importSel;
bool g_autoChecked = false;

float g_winH[WinCount] = {};   // measured window heights (for the automatic layout)
int g_dragWin = -1;
bool g_dragMoved = false;

char const* const kFontNames[] = {"ImGui pixel font", "Segoe UI Semibold", "Segoe UI Bold", "Verdana Bold",
                                  "Consolas Bold", "Arial Bold"};
char const* const kFontFiles[] = {"", "seguisb.ttf", "segoeuib.ttf", "verdanab.ttf", "consolab.ttf", "arialbd.ttf"};
constexpr int kFontCount = 6;

std::string fontPath(int idx) {
    if (idx <= 0 || idx >= kFontCount) return {};
    char win[MAX_PATH] = {};
    UINT n = GetWindowsDirectoryA(win, MAX_PATH);
    std::string base = (n > 0 && n < MAX_PATH) ? std::string(win) : std::string("C:\\Windows");
    return base + "\\Fonts\\" + kFontFiles[idx];
}

ImVec2 v2(float x, float y) { return ImVec2(x, y); }

void openFolder(std::filesystem::path const& p) {
    std::error_code ec;
    std::filesystem::create_directories(p, ec);
    render::openFolder(util::pathStr(p));
}

void botStatusCard() {
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = ui::sc();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = util::maxv(ImGui::GetContentRegionAvail().x - 8.f * s, 50.f);
    float h = 58.f * s;
    ImGui::Dummy(ImVec2(w, h));

    auto st = bot::state();
    auto const& m = bot::macro();
    ImVec2 a = p, b(p.x + w, p.y + h);
    dl->AddRectFilled(a, b, theme::col(t.field), 2.f * s);
    ui::sketchRect(dl, a, b, theme::col(t.outline), 1.f * s * 0.8f, 2.f * s, 0xB07u);

    float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 5.f);
    Col dot = st == bot::State::Record ? rgb(255, 70, 70) : (st == bot::State::Play ? rgb(80, 220, 120) : t.textDim);
    float dotA = st == bot::State::Idle ? 0.7f : (0.55f + 0.45f * pulse);
    ImVec2 dc(a.x + 22.f * s, a.y + h * 0.5f);
    dl->AddCircleFilled(dc, 9.f * s, theme::col(dot, dotA));
    dl->AddCircle(dc, 9.f * s, theme::col(t.outline), 0, 2.f * s);

    char const* title = st == bot::State::Record ? "RECORDING" : (st == bot::State::Play ? "PLAYING" : "IDLE");
    float fs = ImGui::GetFontSize();
    ui::text(dl, v2(a.x + 42.f * s, a.y + 8.f * s), theme::col(t.text), title, nullptr, fs * 1.25f);

    char buf[200];
    auto pl = hacks::playLayer();
    uint32_t f = pl ? bot::frame(pl) : 0u;
    if (st == bot::State::Idle) {
        if (m.inputs.empty() && m.fixes.empty())
            std::snprintf(buf, sizeof(buf), "No macro loaded");
        else
            std::snprintf(buf, sizeof(buf), "Loaded: %zu clicks, %zu fixes, %.1fs%s%s", m.inputs.size(), m.fixes.size(),
                          bot::lastFrame() / 240.0, m.level.empty() ? "" : "  -  ", m.level.c_str());
    } else if (st == bot::State::Record) {
        std::snprintf(buf, sizeof(buf), "Frame %u   -   %zu clicks   -   %zu fixes", f, m.inputs.size(), m.fixes.size());
    } else {
        std::snprintf(buf, sizeof(buf), "Frame %u of %u", f, bot::lastFrame());
    }
    dl->PushClipRect(a, b, true);
    ui::text(dl, v2(a.x + 42.f * s, a.y + 10.f * s + fs * 1.3f), theme::col(t.textDim), buf);
    dl->PopClipRect();
}

std::string lowerStr(std::string s) {
    for (auto& ch : s) ch = static_cast<char>((ch >= 'A' && ch <= 'Z') ? ch - 'A' + 'a' : ch);
    return s;
}

void importSection() {
    auto& c = cfg();
    float s = ui::sc();
    ui::section("Macros from other bots");
    ui::note("Play macros made with Eclipse (.gdr2), Mega Hack, xdBot, zBot or Prism (.gdr), "
             "yBot 2 (.ybot) and ToastyReplay (.ttr). They're found by themselves. "
             "You can also drop the files into the macros folder (the Folder button above).");
    if (!g_importScanned) {
        g_importScanned = true;
        imports::scan();
    }
    ui::inputText("Search##impsearch", c.importSearch, sizeof(c.importSearch), "level or file name");

    float gap = ImGui::GetStyle().ItemSpacing.x;
    float bw = (ImGui::GetContentRegionAvail().x - 8.f * s - gap * 2.f) / 3.f;
    auto loadSel = [&](bool play) {
        if (g_importSel.empty()) {
            overlay::toast("Pick a macro in the list first.", overlay::Warn);
            return;
        }
        std::string sum, err;
        if (!imports::load(g_importSel, sum, err)) {
            overlay::toast(err, overlay::Bad);
            return;
        }
        overlay::toast("Loaded " + sum, overlay::Good);
        if (play) bot::startPlay();
    };
    if (ui::button(imports::scanning() ? "Looking...##imprescan" : "Look again##imprescan", v2(bw, 0))) imports::scan();
    ImGui::SameLine();
    if (ui::button("Load##impload", v2(bw, 0))) loadSel(false);
    ImGui::SameLine();
    if (ui::button("Load & Play##impplay", v2(bw, 0), true)) loadSel(true);

    auto all = imports::found();
    std::string q = lowerStr(c.importSearch);
    int shown = 0, matches = 0;
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    for (size_t i = 0; i < all.size(); i++) {
        auto const& f = all[i];
        if (!q.empty() && lowerStr(f.name).find(q) == std::string::npos && lowerStr(f.bot).find(q) == std::string::npos)
            continue;
        matches++;
        if (shown >= 80) continue;
        shown++;
        ImGui::PushID(static_cast<int>(i) + 5000);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = util::maxv(ImGui::GetContentRegionAvail().x - 8.f * s, 50.f);
        float h = ImGui::GetFontSize() + 10.f * s;
        bool clicked = ImGui::InvisibleButton("##imp", v2(w, h));
        bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetTooltip("%s", f.path.c_str());
        bool sel = (g_importSel == f.path);
        if (clicked) g_importSel = f.path;
        if (hov && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            g_importSel = f.path;
            loadSel(false);
        }
        ImGuiID id = ImGui::GetID("##imp");
        float sa = ui::anim(id, sel ? 1.f : 0.f, 14.f);
        float ha = ui::anim(id ^ 0x77u, hov ? 1.f : 0.f, 14.f);
        if (sa + ha > 0.01f)
            dl->AddRectFilled(p, v2(p.x + w, p.y + h), theme::col(theme::mix(t.field, t.accent, sa * 0.35f), 0.5f * ha + sa),
                              2.f * s * 0.6f);
        ImVec2 tagSize = ui::textSize(f.bot.c_str());
        float tagX = p.x + w - 8.f * s - tagSize.x;
        dl->PushClipRect(p, v2(tagX - 8.f * s, p.y + h), true);
        ui::text(dl, v2(p.x + 10.f * s + ha * 3.f * s, p.y + 5.f * s), theme::col(t.text), f.name.c_str());
        dl->PopClipRect();
        ui::text(dl, v2(tagX, p.y + 5.f * s), theme::col(t.textDim), f.bot.c_str());
        ImGui::PopID();
    }
    if (imports::scanning() && all.empty()) {
        ui::note("Looking for macros on your PC...");
    } else if (all.empty()) {
        ui::note("No macros from other bots found yet. Drop .gdr / .gdr2 / .ybot / .ttr files into the macros "
                 "folder and press Look again.");
    } else if (matches > shown) {
        char b[96];
        std::snprintf(b, sizeof(b), "Showing %d of %d. Type in Search to find more.", shown, matches);
        ui::note(b);
    } else if (matches == 0) {
        ui::note("Nothing matches your search.");
    }
    ui::sliderInt("Frame offset", &c.importOffset, -5, 5,
                  "If a macro from another bot dies right away, try -1 or +1, then load it again.");
    ui::inputText("Also look in folder", c.importDir, sizeof(c.importDir), "C:\\my macros");
}

void tabBot() {
    auto& c = cfg();
    float s = ui::sc();
    ui::section("Bot type");
    ui::note("Works on platformer levels too: left, right and jump are all recorded, and the replay bot keeps your sideways speed exact.");
    static char const* modes[] = {"Macro bot", "Replay bot"};
    ui::segmented("##botmode", &c.botMode, modes, 2);
    ui::note(c.botMode == 0
                 ? "Macro bot: saves only your clicks. Small files. On some levels it can drift a tiny bit."
                 : "Replay bot: saves your clicks AND where the player is. During playback it puts the player back "
                   "in the right spot, so it never drifts.");

    ui::section("Controls");
    botStatusCard();
    ui::spacing(4);
    float gap = ImGui::GetStyle().ItemSpacing.x;
    float bw = (ImGui::GetContentRegionAvail().x - 8.f * s - gap * 2.f) / 3.f;
    float bh = ui::rowH() * 1.25f;
    auto st = bot::state();
    if (ui::button("Record##botrec", v2(bw, bh), st == bot::State::Record)) bot::startRecord();
    ImGui::SameLine();
    if (ui::button("Play##botplay", v2(bw, bh), st == bot::State::Play)) bot::startPlay();
    ImGui::SameLine();
    if (ui::button("Stop##botstop", v2(bw, bh))) bot::stop();

    if (c.botMode == 1)
        ui::sliderInt("Fix player every N ticks", &c.fixInterval, 1, 60,
                      "1 = most accurate. Bigger number = smaller file.");
    ui::toggle("Block my clicks while playing", &c.blockInputOnPlay, "So you can't mess up the macro by accident.");
    ui::toggle("Stop when the level is beaten", &c.autoStopAtEnd);
    ui::toggle("Make a video while playing", &c.rAutoWithBot, "Starts the Video Maker when you press Play.");

    ui::section("Macro library");
    ui::inputText("Name##macroname", c.macroName, sizeof(c.macroName), "type a name");
    float bw4 = (ImGui::GetContentRegionAvail().x - 8.f * s - gap * 3.f) / 4.f;
    std::string err;
    if (ui::button("Save##msave", v2(bw4, 0))) {
        if (bot::save(c.macroName, err)) overlay::toast(std::string("Saved \"") + c.macroName + "\"", overlay::Good);
        else overlay::toast(err, overlay::Bad);
        g_macrosDirty = true;
    }
    ImGui::SameLine();
    if (ui::button("Load##mload", v2(bw4, 0))) {
        if (bot::load(c.macroName, err)) overlay::toast(std::string("Loaded \"") + c.macroName + "\"", overlay::Good);
        else overlay::toast(err, overlay::Bad);
    }
    ImGui::SameLine();
    if (ui::button("Delete##mdel", v2(bw4, 0))) {
        if (bot::remove(c.macroName)) overlay::toast(std::string("Deleted \"") + c.macroName + "\"", overlay::Info);
        g_macrosDirty = true;
        g_selMacro = -1;
    }
    ImGui::SameLine();
    if (ui::button("Folder##mfolder", v2(bw4, 0))) render::openFolder(util::pathStr(bot::folder()));

    if (g_macrosDirty) {
        g_macros = bot::list();
        g_macrosDirty = false;
    }
    if (g_macros.empty()) {
        ui::note("No saved macros yet. Record one, give it a name and press Save.");
    } else {
        auto* dl = ImGui::GetWindowDrawList();
        auto const& t = theme::live();
        for (int i = 0; i < static_cast<int>(g_macros.size()); i++) {
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            float w = util::maxv(ImGui::GetContentRegionAvail().x - 8.f * s, 50.f);
            float h = ImGui::GetFontSize() + 10.f * s;
            bool clicked = ImGui::InvisibleButton("##m", v2(w, h));
            bool hov = ImGui::IsItemHovered();
            if (clicked) {
                g_selMacro = i;
                std::snprintf(c.macroName, sizeof(c.macroName), "%s", g_macros[static_cast<size_t>(i)].c_str());
            }
            if (hov && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (bot::load(g_macros[static_cast<size_t>(i)], err)) overlay::toast("Macro loaded", overlay::Good);
                else overlay::toast(err, overlay::Bad);
            }
            ImGuiID id = ImGui::GetID("##m");
            float sel = ui::anim(id, g_selMacro == i ? 1.f : 0.f, 14.f);
            float ha = ui::anim(id ^ 0x77u, hov ? 1.f : 0.f, 14.f);
            if (sel + ha > 0.01f)
                dl->AddRectFilled(p, v2(p.x + w, p.y + h), theme::col(theme::mix(t.field, t.accent, sel * 0.35f), 0.5f * ha + sel),
                                  2.f * s * 0.6f);
            // little page icon
            ImVec2 ic(p.x + 14.f * s, p.y + h * 0.5f);
            dl->AddRect(v2(ic.x - 5.f * s, ic.y - 7.f * s), v2(ic.x + 5.f * s, ic.y + 7.f * s), theme::col(t.text), 1.5f * s, 0, 1.5f * s);
            ui::text(dl, v2(p.x + 28.f * s + ha * 3.f * s, p.y + 5.f * s), theme::col(t.text), g_macros[static_cast<size_t>(i)].c_str());
            ImGui::PopID();
        }
        ui::note("Click = pick, double-click = load.");
    }

    importSection();

}

// ---------------------------------------------------------------------------
//  Tab: Pathfinder (a bot that beats the level by itself)
// ---------------------------------------------------------------------------
std::string g_predictSaved;  // where the last file went

std::string clockStr(double secs) {
    if (secs < 0.0) secs = 0.0;
    int t = static_cast<int>(secs);
    char b[32];
    if (t >= 3600) std::snprintf(b, sizeof(b), "%d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60);
    else std::snprintf(b, sizeof(b), "%d:%02d", t / 60, t % 60);
    return b;
}

std::string bigNum(long long n) {
    std::string s = std::to_string(n < 0 ? 0 : n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
    return s;
}

void predictCard() {
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    float s = ui::sc();
    float slide = 0.f;
    float en = ui::rowEnter(&slide);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = util::maxv(ImGui::GetContentRegionAvail().x - 8.f * s, 50.f);
    float fs = ImGui::GetFontSize();
    float h = fs * 2.6f + 46.f * s;
    ImGui::Dummy(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * util::clamp(en * 1.5f, 0.f, 1.f));

    auto ph = predictor::phase();
    bool act = predictor::active();
    bool done = !act && predictor::hasResult();
    bool failed = !act && !done && ph == predict::Phase::Failed;
    auto st = predictor::stats();
    float time = static_cast<float>(ImGui::GetTime());
    ImVec2 a(p.x + slide, p.y), b(p.x + slide + w, p.y + h);
    float R = 2.f * s;

    // little shadow, box, pencil outline
    dl->AddRectFilled(ImVec2(a.x + 4.f * s, a.y + 5.f * s), ImVec2(b.x + 4.f * s, b.y + 5.f * s), theme::col(t.outline, 0.3f), R);
    dl->AddRectFilled(a, b, theme::col(t.field), R);
    ui::sketchRect(dl, a, b, theme::col(t.outline), 1.f * s * 0.85f, R, 0x9E1Du);

    // crystal ball that wobbles while the bot thinks
    float bob = act ? std::sin(time * 3.2f) * 3.f * s : 0.f;
    ImVec2 bc(a.x + 32.f * s, a.y + 30.f * s + bob);
    float br = 16.f * s;
    Col ballCol = done ? rgb(90, 220, 130) : (failed ? rgb(240, 90, 90) : t.accent);
    float glow = act ? 0.35f + 0.25f * std::sin(time * 5.f) : 0.2f;
    dl->AddCircleFilled(bc, br * 1.35f, theme::col(ballCol, glow * 0.5f));
    dl->AddCircleFilled(bc, br, theme::col(ballCol, 0.85f));
    dl->AddCircle(bc, br, theme::col(t.outline), 0, 2.4f * s);
    if (act) {  // swirl inside the ball
        for (int i = 0; i < 3; i++) {
            float ang = time * 2.4f + static_cast<float>(i) * 2.094f;
            ImVec2 q(bc.x + std::cos(ang) * br * 0.5f, bc.y + std::sin(ang) * br * 0.5f);
            dl->AddCircleFilled(q, 2.6f * s, theme::col(t.accentText, 0.8f));
        }
    } else if (done) {
        ui::checkMark(dl, bc, br * 0.9f, theme::col(t.accentText), 2.6f * s);
    } else if (failed) {
        ui::crossMark(dl, bc, br * 0.8f, theme::col(t.accentText), 2.6f * s);
    } else {
        dl->AddCircleFilled(ImVec2(bc.x - br * 0.35f, bc.y - br * 0.35f), br * 0.22f, theme::col(t.accentText, 0.7f));
    }
    dl->AddLine(ImVec2(bc.x - br * 0.9f, bc.y + br + 4.f * s), ImVec2(bc.x + br * 0.9f, bc.y + br + 4.f * s), theme::col(t.outline), 3.f * s);

    // title + one line of details
    char const* title = "Ready";
    std::string detail;
    char buf[200];
    if (act && ph == predict::Phase::Verifying) {
        title = "Double-checking...";
        detail = "Playing the run from 0% to make sure it really works.";
    } else if (act) {
        int dots = static_cast<int>(time * 3.f) % 4;
        static char const* const thinking[] = {"Thinking", "Thinking.", "Thinking..", "Thinking..."};
        title = thinking[dots];
        std::snprintf(buf, sizeof(buf), "%sBest %.1f%%   -   %s tries   -   %s backtracks",
                      predictor::twoPlayer() ? "2 players   -   " : "", st.bestPercent, bigNum(st.decisions).c_str(),
                      bigNum(st.backtracks).c_str());
        detail = buf;
    } else if (done) {
        title = "Beat it!";
        std::snprintf(buf, sizeof(buf), "%zu clicks, found in %s. Save it below.", predictor::result().inputs.size(),
                      clockStr(predictor::elapsed()).c_str());
        detail = buf;
    } else if (failed) {
        title = "Gave up";
        detail = predictor::message();
    } else if (!hacks::playLayer()) {
        title = "Open a level";
        detail = "Go into any level, then press the big button.";
    } else {
        detail = "Press the big button and the bot plays this level by itself.";
    }
    float tx = a.x + 62.f * s;
    dl->PushClipRect(a, b, true);
    ui::text(dl, ImVec2(tx, a.y + 9.f * s), theme::col(t.text), title, nullptr, fs * 1.25f);
    if (act) {
        std::string tm = clockStr(predictor::elapsed());
        ImVec2 ts = ui::textSize(tm.c_str());
        ui::text(dl, ImVec2(b.x - 12.f * s - ts.x, a.y + 12.f * s), theme::col(t.textDim), tm.c_str());
    }
    ui::text(dl, ImVec2(tx, a.y + 13.f * s + fs * 1.3f), theme::col(t.textDim), detail.c_str());
    dl->PopClipRect();

    // progress bar (hatched like pencil shading)
    float pct = done ? 100.f : predictor::percentDone();
    float shown = ui::anim(ImGui::GetID("##predbar"), pct / 100.f, 6.f);
    ImVec2 g0(tx, b.y - 20.f * s), g1(b.x - 74.f * s, b.y - 9.f * s);
    dl->AddRectFilled(g0, g1, theme::col(t.panel), 4.f * s);
    if (shown > 0.003f) {
        ImVec2 f1(g0.x + (g1.x - g0.x) * util::clamp(shown, 0.f, 1.f), g1.y);
        dl->AddRectFilled(g0, f1, theme::col(t.accent, 0.9f), 4.f * s);
        ui::hatch(dl, g0, f1, theme::col(t.accentText, 0.25f), 6.f * s, 1.2f * s, 0x4A7Cu);
    }
    ui::sketchRect(dl, g0, g1, theme::col(t.outline), 2.f * s, 4.f * s, 0x4A7Du);
    std::snprintf(buf, sizeof(buf), "%.0f%%", pct);
    ImVec2 ps = ui::textSize(buf);
    ui::text(dl, ImVec2(b.x - 12.f * s - ps.x, (g0.y + g1.y) * 0.5f - fs * 0.5f), theme::col(t.text), buf);
    ImGui::PopStyleVar();
}

void predictSaved(bool ok, std::string const& path, std::string const& err) {
    if (ok) {
        g_predictSaved = path;
        overlay::toast("Saved to " + path, overlay::Good);
    } else {
        overlay::toast(err, overlay::Bad);
    }
}

void tabPredict() {
    auto& c = cfg();
    float s = ui::sc();
    float gap = ImGui::GetStyle().ItemSpacing.x;
    bool act = predictor::active();
    auto pl = hacks::playLayer();

    ui::note("Pathfinder finds a way through the level all by itself. It tries, dies, goes back a bit "
             "(backtracking) and tries again until it wins. If it took a wrong turn it goes back further "
             "and tries another path. It uses practice mode while it thinks and never uses speedhack.");
    predictCard();
    ui::spacing(4);

    float bh = ui::rowH() * 1.6f;
    if (!act) {
        if (ui::button("Find the path!##pgo", v2(-1.f, bh), true)) {
            if (!pl) {
                overlay::toast("Open a level first, then press Find the path!", overlay::Warn);
            } else if (predictor::start(pl)) {
                g_predictSaved.clear();
                if (g_open) toggle();  // close the menu so you can watch
            }
        }
    } else {
        if (ui::button("Stop thinking##pstop", v2(-1.f, bh), true)) predictor::stop(true);
        ui::note("You can close the menu and watch. Your clicks are blocked until it's done.");
    }

    ui::section("How should it click?");
    static char const* const timings[] = {"Early", "Normal", "Late"};
    if (act) {
        ui::note("Stop the bot first to change this.");
    } else {
        ui::segmented("##ptiming", &c.predictTiming, timings, 3);
    }
    static char const* const timingNotes[] = {
        "Early: clicks as soon as it safely can. Looks quick and snappy.",
        "Normal: clicks in the middle of the safe window. The safest choice.",
        "Late: waits until the very last safe moment. Looks risky and cool.",
    };
    ui::note(timingNotes[util::clamp(c.predictTiming, 0, 2)]);

    ui::section("Smarts");
    ui::sliderInt("Look-ahead after a click", &c.predictMargin, 8, 90,
                  "How far (in ticks) the bot checks that a click is really safe.\n"
                  "Bigger = smarter on hard parts, but slower.");
    ui::toggle("Double-check from the start", &c.predictVerify,
               "When it wins, it plays the whole run again from 0% to make sure it works.\nKeep this on!");
    ui::toggle("Show the bot thinking", &c.predictShow, "Shows how far the bot got while it thinks.");
    ui::sliderInt("Thinking speed", &c.predictBudget, 4, 60,
                  "Milliseconds of thinking per frame.\nBigger = finds the run faster, but the game gets choppy.");

    ui::section("Save the run");
    if (!predictor::hasResult()) {
        ui::note("When the bot beats the level, you can save it here.");
    } else {
        char info[200];
        std::snprintf(info, sizeof(info), "Run for \"%s\": %zu clicks.", predictor::levelName().c_str(),
                      predictor::result().inputs.size());
        ui::note(info);
        if (!c.predictName[0]) std::snprintf(c.predictName, sizeof(c.predictName), "%s", predictor::defaultName().c_str());
        ui::inputText("File name##pname", c.predictName, sizeof(c.predictName), predictor::defaultName().c_str());
        static char const* const formats[] = {"GDR (.gdr) - works in other bots", "Turbo (.tbm) - this menu"};
        ui::combo("File type", &c.predictFormat, formats, 2,
                  ".gdr works in Mega Hack, xdBot, zBot, Prism, ToastyReplay and this menu.");

        std::string name = c.predictName;
        std::string err, path;
        float bw = (ImGui::GetContentRegionAvail().x - 8.f * s - gap * 2.f) / 3.f;
        if (ui::button("Save as macro##psavelib", v2(bw, 0), true)) {
            bool ok = predictor::saveToLibrary(name, err);
            if (ok) {
                g_macrosDirty = true;
                std::snprintf(c.macroName, sizeof(c.macroName), "%s", util::safeFileName(name).c_str());
                g_predictSaved = "your macro library (Replay window)";
                overlay::toast("Saved! It's in the Replay window's macro list.", overlay::Good);
            } else {
                overlay::toast(err, overlay::Bad);
            }
        }
        ImGui::SameLine();
        if (ui::button("Save to Downloads##psavedl", v2(bw, 0))) {
            bool ok = predictor::saveToFolder(winpaths::downloads(), name, c.predictFormat, path, err);
            predictSaved(ok, path, err);
        }
        ImGui::SameLine();
        if (ui::button("Watch it##pwatch", v2(bw, 0))) {
            if (predictor::watch() && g_open) toggle();
        }

        ui::inputText("Your folder##pdir", c.predictDir, sizeof(c.predictDir), "C:\\my bot runs");
        float bw2 = (ImGui::GetContentRegionAvail().x - 8.f * s - gap) / 2.f;
        if (ui::button("Save to my folder##psavedir", v2(bw2, 0))) {
            bool ok = predictor::saveToFolder(c.predictDir, name, c.predictFormat, path, err);
            predictSaved(ok, path, err);
        }
        ImGui::SameLine();
        if (ui::button("Open my folder##popendir", v2(bw2, 0))) {
            if (c.predictDir[0]) render::openFolder(c.predictDir);
            else overlay::toast("Type a folder first.", overlay::Warn);
        }
        if (ui::button("Make a video of it##pvideo", v2(-1.f, 0))) {
            bool old = c.rAutoWithBot;
            c.rAutoWithBot = true;  // the Video Maker starts with the playback
            bool ok = predictor::watch();
            c.rAutoWithBot = old;
            if (ok && g_open) toggle();
        }
        if (!g_predictSaved.empty()) {
            std::string m = "Last saved to: " + g_predictSaved;
            ui::note(m.c_str());
        }
    }

    ui::section("Good to know");
    ui::note("- Works on normal and 2-player levels (each player gets its own clicks).\n"
             "- Platformer levels aren't supported by Pathfinder yet (the macro bot in the Replay window can record and play them).\n"
             "- Short levels take seconds. Extreme demons can take a long time: turn Thinking speed up and let it run.\n"
             "- It can only beat levels that are possible at 240 ticks a second.\n"
             "- It's in practice mode, so nothing gets saved to your stats.\n"
             "- When it wins it asks if you want to save the run, then plays it for you.");
}


void ffmpegReport(render::Report const& r) {
    ui::status(r.ffmpegFound ? 2 : 0, "FFmpeg (needed for this renderer!)",
               r.ffmpegFound ? r.ffmpegPath.c_str() : "Not found. You need to install it - steps below.");
    if (r.ffmpegFound && !r.version.empty()) ui::status(2, "FFmpeg version", r.version.c_str());
    if (r.ffmpegFound) {
        for (int i = 0; i < render::kEncCount; i++) {
            bool cpu = (i == 0 || i == 4);
            ui::status(r.enc[i] ? 2 : (cpu ? 0 : 1), render::kEncLabels[i],
                       r.enc[i] ? "works on this PC" : (cpu ? "missing - get a full FFmpeg build" : "not available (optional)"));
        }
    }
}

void builtinReport(render::Report const& r) {
    ui::status(r.builtinOk ? 2 : 0, "Windows video encoder (built in)",
               r.builtinOk ? "ready - nothing to install" : "not found. Use the FFmpeg renderer instead.");
    ui::status(r.builtinGpu ? 2 : 1, "Graphics card encoding",
               r.builtinGpu ? "yes - extra fast" : "no - your CPU will do it (still works)");
}

// Video quality: either a simple quality setting or an exact bitrate.
void bitrateRows(bool ffmpeg) {
    auto& c = cfg();
    static char const* const modes[] = {"Quality", "Bitrate"};
    ui::segmented("##ratemode", &c.rRateMode, modes, 2);
    if (c.rRateMode == 0) {
        if (ffmpeg) {
            ui::sliderInt("Quality (lower = better)", &c.rQuality, 0, 51, "18 looks great. 0 = perfect but huge files.");
        } else {
            static char const* const q[] = {"Low", "Medium", "High"};
            ui::combo("Quality##bq", &c.rBQuality, q, 3, "Higher = nicer video, bigger file.");
        }
        return;
    }
    ui::sliderFloat("Bitrate", &c.rBitrate, 1.f, 1000.f, "%.1f Mbps",
                    "How much data each second of video gets. More = sharper video and a bigger file.\n"
                    "1080p 60 FPS: 8-12 is good, 20-40 is great. YouTube likes 12+.\n"
                    "4K: 50-100. 8K or 240+ FPS: 200-500. 1000 = almost perfect (giant files).");
    float s = ui::sc();
    float gap = ImGui::GetStyle().ItemSpacing.x;
    static float const presets[] = {6.f, 12.f, 25.f, 50.f, 100.f, 200.f, 350.f, 500.f, 1000.f};
    static char const* const names[] = {"6 Mbps",   "12 Mbps",  "25 Mbps",  "50 Mbps",  "100 Mbps",
                                        "200 Mbps", "350 Mbps", "500 Mbps", "1000 Mbps"};
    float bw = (ImGui::GetContentRegionAvail().x - 8.f * s - gap * 2.f) / 3.f;
    for (int i = 0; i < 9; i++) {
        if (i % 3) ImGui::SameLine();
        ImGui::PushID(i + 900);
        if (ui::button(names[i], v2(bw, 0), std::fabs(c.rBitrate - presets[i]) < 0.05f)) c.rBitrate = presets[i];
        ImGui::PopID();
    }
    char b[160];
    std::snprintf(b, sizeof(b), "About %.0f MB for each minute of video.%s", static_cast<double>(c.rBitrate) * 7.5,
                  (!ffmpeg && c.rBitrate > 300.f) ? "\nThe built-in renderer stops at 300 Mbps." : "");
    ui::note(b);
}

// Instant replay: records in the background, the clip key saves the last bit as a video
void instantReplay() {
    auto& c = cfg();
    float s = ui::sc();
    float gap = ImGui::GetStyle().ItemSpacing.x;
    ui::section("Instant replay");
    ui::toggle("Record in the background", &c.clipOn,
               "Turbo keeps recording the game. Press the clip key to save the last bit as a video. Great for "
               "completions: no OBS needed, and it's light on slower PCs.");
    if (ui::subBegin("##clipsub", c.clipOn)) {
        ui::keybind("Clip key (save the last bit)", &c.clipKey);
        static char const* const keep[] = {"30 sec", "1 min", "2 min", "5 min"};
        ui::segmented("##clipkeep", &c.clipKeep, keep, 4);
        static char const* const res[] = {"480p", "720p", "1080p"};
        ui::segmented("##clipres", &c.clipRes, res, 3);
        static char const* const fps[] = {"30 FPS", "60 FPS"};
        ui::segmented("##clipfps", &c.clipFps, fps, 2);
        if (c.lightMode && (c.clipRes > 1 || c.clipFps > 0)) ui::note("Light mode is on, so clips stay at 720p, 30 FPS.");
        ui::toggle("Game sound", &c.clipGame, "The music, sound effects and click sounds.");
        if (c.clipGame) ui::sliderFloat("Game volume", &c.clipGameVol, 0.f, 2.f, "%.1fx");
        ui::toggle("Microphone", &c.clipMic, "Records your mic too (your default Windows microphone), so your clicks can be heard.");
        if (c.clipMic) ui::sliderFloat("Mic volume", &c.clipMicVol, 0.f, 3.f, "%.1fx");
        std::string st = clips::status();
        ui::status(clips::recording() ? 2 : (c.clipOn ? 1 : 0), st.c_str(), "");
        if (ui::button("Open clips folder##clipdir", v2((ImGui::GetContentRegionAvail().x - gap) / 2.f, 0))) {
            std::error_code ec;
            std::filesystem::create_directories(util::u8path(clips::folder()), ec);
            render::openFolder(clips::folder());
        }
        ImGui::SameLine();
        if (ui::button("Save a clip now##clipnow", v2(-1.f, 0), true)) clips::save();
        ui::note("Clips are the real game in real time (without the Turbo menu). "
                 "If a hack like noclip is on, the clip gets a red \"CHEATS ON\" stamp.");
        ui::subEnd();
    }
    (void)s;
}

void tabRender() {
    auto& c = cfg();
    float s = ui::sc();
    auto r = render::report();
    if (!g_autoChecked) {
        g_autoChecked = true;
        render::runCheck();
    }
    bool ffm = (c.rEngine == render::FFmpeg);

    ui::section("Pick a renderer");
    static char const* const engines[] = {"FFmpeg  (best)", "Built-in  (fast)"};
    if (render::active()) {
        ui::note("Stop the video first to switch renderer.");
    } else {
        ui::segmented("##engine", &c.rEngine, engines, 2);
    }
    ui::note(ffm ? "FFmpeg: best quality, any size up to 8K, up to 1000 FPS, and it adds the level's music. "
                   "You must install FFmpeg (free). The game looks slow while it renders - that's normal, "
                   "the video comes out perfectly smooth."
                 : "Built-in: uses Windows' own video maker, so there is nothing to install, and it records "
                   "while you play at normal speed. But it's worse: lower quality, no music, and the video is "
                   "the size of your game window.");

    ui::section("Setup report (what you need)");
    if (r.checking || !r.checked) {
        ui::note("Checking your PC...");
    } else {
        if (ffm) ffmpegReport(r);
        else builtinReport(r);
        ui::status(r.outputOk ? 2 : 0, "Output folder", r.outputDir.c_str());
        if (ffm) {
            if (auto pl = hacks::playLayer()) {
                std::string song = render::songPath(pl);
                ui::status(song.empty() ? 1 : 2, "This level's song",
                           song.empty() ? "not found - the video will be silent (optional)" : song.c_str());
            } else {
                ui::status(1, "Level song", "open a level to check it");
            }
        }
    }
    float gap = ImGui::GetStyle().ItemSpacing.x;
    if (ffm) {
        float bw = (ImGui::GetContentRegionAvail().x - 8.f * s - gap * 2.f) / 3.f;
        if (ui::button("Check again##rcheck", v2(bw, 0))) render::runCheck();
        ImGui::SameLine();
        if (ui::button("Open mod folder##rmod", v2(bw, 0))) render::openFolder(render::saveDirStr());
        ImGui::SameLine();
        if (ui::button("Get FFmpeg##rget", v2(bw, 0))) render::openUrl("https://ffmpeg.org/download.html#build-windows");

        if (r.checked && !r.ffmpegFound) {
            ui::note("How to install FFmpeg (it's free):\n"
                     "1. Press \"Get FFmpeg\". Pick a Windows build (gyan.dev or BtbN).\n"
                     "2. Download the \"essentials\" .zip and unzip it.\n"
                     "3. Press \"Open mod folder\" and copy bin\\ffmpeg.exe into it.\n"
                     "   (Or paste the full path to ffmpeg.exe in the box below.)\n"
                     "4. Press \"Check again\". The red X should turn into a green tick.\n"
                     "No time for that? Pick the Built-in renderer above.");
        }
        ui::inputText("FFmpeg path (optional)", c.ffmpegPath, sizeof(c.ffmpegPath), "auto-detect");
    } else {
        if (ui::button("Check again##rcheck2", v2(-1.f, 0))) render::runCheck();
    }

    ui::section("Video");
    if (ffm) {
        // the list is in size order; the saved number keeps "Custom" at 4 so old settings still work
        static char const* const res[] = {"1280 x 720 (720p)",  "1920 x 1080 (1080p)", "2560 x 1440 (1440p)",
                                          "3840 x 2160 (4K)",   "5120 x 2880 (5K)",    "7680 x 4320 (8K)",
                                          "Custom"};
        static int const resId[] = {0, 1, 2, 3, 5, 6, 4};
        int shown = 1;
        for (int i = 0; i < 7; i++)
            if (resId[i] == c.rResIdx) shown = i;
        if (ui::combo("Size", &shown, res, 7, "Bigger = sharper, but slower to make and a bigger file."))
            c.rResIdx = resId[util::clamp(shown, 0, 6)];
        if (ui::subBegin("##ressub", c.rResIdx == 4)) {
            ui::sliderInt("Width", &c.rW, 256, 8192);
            ui::sliderInt("Height", &c.rH, 256, 8192);
            ui::subEnd();
        }
        if (c.rResIdx == 5 || c.rResIdx == 6 || (c.rResIdx == 4 && (c.rW > 3840 || c.rH > 2160)))
            ui::note("Huge video! It takes a lot longer to make. Graphics-card H.264 can't go this big, "
                     "so pick H.265 or a CPU encoder (it switches for you if you forget).");
        static char const* const fps[] = {"30 FPS",  "60 FPS",  "120 FPS", "144 FPS",
                                          "240 FPS", "360 FPS", "480 FPS", "Custom"};
        ui::combo("Frame rate", &c.rFpsIdx, fps, 8);
        if (ui::subBegin("##fpssub", c.rFpsIdx == 7)) {
            ui::sliderInt("FPS", &c.rFpsCustom, 10, 1000);
            ui::subEnd();
        }
        int vf = render::fpsFor(c.rFpsIdx);
        if (vf > 240)
            ui::note("GD moves 240 times a second, so above 240 FPS some frames are copies of the last one. "
                     "It works, but it won't look smoother than 240.");

        std::vector<std::string> encLabels;
        std::vector<char const*> encPtrs;
        for (int i = 0; i < render::kEncCount; i++) {
            std::string l = render::kEncLabels[i];
            if (r.checked && !r.enc[i]) l += "  (not on this PC)";
            encLabels.push_back(l);
        }
        for (auto const& l : encLabels) encPtrs.push_back(l.c_str());
        ui::combo("Encoder", &c.rEncIdx, encPtrs.data(), render::kEncCount, "GPU encoders are much faster if you have one.");
        bitrateRows(true);
        if (c.rEncIdx == 0 || c.rEncIdx == 4) {
            static char const* const pre[] = {"ultrafast", "superfast", "veryfast", "faster", "fast", "medium", "slow"};
            ui::combo("CPU speed", &c.rPresetIdx, pre, 7, "Faster = quicker render, slightly bigger file.");
        }
        ui::inputText("Extra FFmpeg options", c.rExtra, sizeof(c.rExtra), "for experts");
    } else {
        auto px = CCDirector::sharedDirector()->getWinSizeInPixels();
        char sz[96];
        std::snprintf(sz, sizeof(sz), "Size: same as your game window (%d x %d)",
                      static_cast<int>(px.width) & ~1, static_cast<int>(px.height) & ~1);
        ui::note(sz);
        bitrateRows(false);
        static char const* const bf[] = {"30 FPS", "60 FPS", "120 FPS", "144 FPS", "240 FPS"};
        ui::combo("Frame rate##bfps", &c.rBFpsIdx, bf, 5,
                  "120+ FPS needs a newer PC. If the video fails, pick a lower one.");
        ui::toggle("Real-time (no slow-down)", &c.rBRealtime,
                   "ON: records while you play at normal speed (fastest).\n"
                   "OFF: slows the game down so no frame is missed (smoother).");
    }

    ui::section("Sound & timing");
    if (ffm) {
        ui::toggle("Add sound", &c.rMusic);
        if (ui::subBegin("##musicsub", c.rMusic)) {
            static char const* const modes[] = {"Song file", "Record the game"};
            ui::segmented("##audiomode", &c.rAudioMode, modes, 2);
            if (c.rAudioMode == 0) {
                ui::note("Adds the level's song file. NONG songs (from the Jukebox mod) work too. Fast.");
                ui::sliderFloat("Music start (seconds)", &c.rMusicOffset, -5.f, 60.f, "%.2f s",
                                "Skip into the song. Negative = song starts later.");
            } else {
                ui::note("After the video is made, the macro plays the level once more at normal speed while "
                         "Turbo records everything you'd hear: music, NONG songs, sound effects and clicks. "
                         "Then it puts that sound into the video.\n"
                         "Needs a macro playing (Replay window). Don't touch anything while it records, and keep "
                         "your game volume up.");
                ui::sliderFloat("Sound timing", &c.rRecDelay, -0.5f, 0.5f, "%.2f s",
                                "If the sound is a little early or late in the video, nudge it here.\n"
                                "Bigger = sound comes earlier.");
            }
            ui::subEnd();
        }
    } else {
        ui::note("The built-in renderer makes silent videos. Want music? Use FFmpeg.");
    }
    ui::sliderFloat("Keep recording after win", &c.rEndPad, 0.f, 10.f, "%.1f s");
    ui::toggle("Restart the level when I press Start", &c.rRestart, "Closes the pause menu too, if it's open.");
    ui::toggle("Close this menu when the video starts", &c.rCloseMenu);
    ui::inputText("Save videos to", c.renderDir, sizeof(c.renderDir), "mod folder / renders");

    ui::spacing(4);
    bool on = render::active();
    float bh = ui::rowH() * 1.4f;
    if (render::audioPassActive()) {
        char pb[128];
        std::snprintf(pb, sizeof(pb), "Recording the sound... %.0f s. The level is playing once more - don't touch anything!",
                      render::audioPassSeconds());
        ui::note(pb);
        if (ui::button("Stop recording sound (use the song file)##rpass", v2(-1.f, bh))) render::cancelAudioPass();
    } else if (!on) {
        char const* lbl = ffm ? "Start video (FFmpeg)##rstart" : "Start video (built-in)##rstart";
        if (ui::button(lbl, v2(-1.f, bh), true)) render::start(hacks::playLayer(), c.rRestart);
    } else {
        if (ui::button("Stop & save video##rstop", v2(-1.f, bh), true)) render::stop(true);
        char b[160];
        double vs = render::videoSeconds();
        std::snprintf(b, sizeof(b), "%d frames  -  %.1f s of video  -  running %.0f s", render::frames(), vs, render::elapsed());
        ui::note(b);
    }
    if (ui::button("Open videos folder##rvids", v2(-1.f, 0))) render::openFolder(render::outputDir());
    ui::note("Tip: record or load a macro in the Replay window and turn on \"Make a video while playing\" to get a perfect showcase.");
    ui::note("Labels and this menu are NOT in the video - only the game is.");
}


std::string playTime(double secs) {
    int t = static_cast<int>(secs);
    char b[32];
    if (t >= 3600) std::snprintf(b, sizeof(b), "%dh %02dm", t / 3600, (t / 60) % 60);
    else std::snprintf(b, sizeof(b), "%dm %02ds", t / 60, t % 60);
    return b;
}

// a bar chart: 0% on the left, 100% on the right, taller = more deaths there
void deathChart(practice::Level const& l) {
    auto const& t = theme::live();
    float s = ui::sc();
    float w = ImGui::GetContentRegionAvail().x - 8.f * s;
    float h = 96.f * s, axis = 16.f * s;
    ImVec2 p = ImGui::GetCursorScreenPos();
    auto* dl = ImGui::GetWindowDrawList();
    ImVec2 a(p.x + 4.f * s, p.y + 4.f * s), b(a.x + w, a.y + h);
    dl->AddRectFilled(a, b, theme::col(t.field), 6.f * s);
    auto xAt = [&](float pct) { return a.x + 4.f * s + (w - 8.f * s) * pct / 100.f; };
    int mx = 0;
    for (int d : l.deaths) mx = util::maxv(mx, d);
    practice::Part hp = practice::hardestPart(l);
    if (hp.from >= 0)
        dl->AddRectFilled(v2(xAt(static_cast<float>(hp.from)), a.y + 3.f * s), v2(xAt(static_cast<float>(hp.to + 1)), b.y - axis),
                          theme::col(t.accent, 0.22f), 3.f * s);
    float top = a.y + 8.f * s, bottom = b.y - axis;
    for (int i = 0; i < 100 && mx > 0; i++) {
        int d = l.deaths[i];
        if (d <= 0) continue;
        float f = static_cast<float>(d) / static_cast<float>(mx);
        float bh = util::maxv(2.f * s, (bottom - top) * f);
        ImU32 col = IM_COL32(255, static_cast<int>(217.f - 178.f * f), static_cast<int>(38.f * (1.f - f)), 255);
        dl->AddRectFilled(v2(xAt(static_cast<float>(i)) + 0.5f, bottom - bh), v2(xAt(static_cast<float>(i + 1)) - 0.5f, bottom), col);
    }
    dl->AddLine(v2(a.x + 4.f * s, bottom), v2(b.x - 4.f * s, bottom), theme::col(t.textDim), 1.f * s);
    float fs = 12.f * s;
    for (int k = 0; k <= 4; k++) {
        char lb[8];
        std::snprintf(lb, sizeof(lb), "%d%%", k * 25);
        ImVec2 ts = ui::textSize(lb, nullptr, fs);
        float x = util::clamp(xAt(static_cast<float>(k * 25)) - ts.x * 0.5f, a.x + 3.f * s, b.x - ts.x - 3.f * s);
        ui::text(dl, v2(x, bottom + 1.5f * s), theme::col(t.textDim), lb, nullptr, fs);
    }
    if (mx == 0) {
        char const* m = "No deaths counted yet";
        ImVec2 ts = ui::textSize(m, nullptr, fs * 1.15f);
        ui::text(dl, v2(a.x + (w - ts.x) * 0.5f, a.y + (h - axis - ts.y) * 0.5f), theme::col(t.textDim), m, nullptr, fs * 1.15f);
    }
    ui::sketchRect(dl, a, b, theme::col(t.outline), 1.6f * s, 6.f * s, 0xDEA7u);
    ImGui::Dummy(v2(w + 8.f * s, h + 8.f * s));
    if (ImGui::IsMouseHoveringRect(a, b) && mx > 0) {
        float mxp = (ImGui::GetIO().MousePos.x - (a.x + 4.f * s)) / (w - 8.f * s) * 100.f;
        int i = util::clamp(static_cast<int>(mxp), 0, 99);
        ImGui::SetTooltip("%d%%: %d death%s", i, l.deaths[i], l.deaths[i] == 1 ? "" : "s");
    }
}

void tabPractice() {
    auto& c = cfg();
    char b[320];

    ui::section("Daily streak");
    int st = practice::streak();
    if (st > 0)
        std::snprintf(b, sizeof(b), "%d day%s in a row (best: %d)", st, st == 1 ? "" : "s", practice::bestStreak());
    else
        std::snprintf(b, sizeof(b), "No streak right now (best: %d day%s)", practice::bestStreak(), practice::bestStreak() == 1 ? "" : "s");
    ui::status(st > 0 ? 2 : 1, b, "");
    if (practice::doneToday()) {
        ui::note("Today counts! Come back tomorrow to keep it going.");
    } else {
        int left = static_cast<int>(std::ceil((practice::kStreakSeconds - practice::todaySeconds()) / 60.0));
        left = util::clamp(left, 1, 5);
        std::snprintf(b, sizeof(b), "Play any level for %d more minute%s today to %s your streak.", left, left == 1 ? "" : "s",
                      st > 0 ? "keep" : "start");
        ui::note(b);
    }

    practice::Level const* l = practice::current();
    ui::section(l && !practice::inLevel() ? "Practice coach (the level you played last)" : "Practice coach");
    if (!l) {
        ui::note("Play a level and come back here. The coach starts counting as soon as you play.");
    } else {
        ImGui::TextUnformatted(l->name.empty() ? "(level without a name)" : l->name.c_str());
        std::snprintf(b, sizeof(b), "Attempts: %d     Time played: %s", l->attempts, playTime(l->seconds).c_str());
        ui::note(b);
        if (!l->platformer) {
            if (l->completed) std::snprintf(b, sizeof(b), "Best: 100%% (beaten!)     Deaths counted: %d", practice::totalDeaths(*l));
            else std::snprintf(b, sizeof(b), "Best run from the start: %.0f%%     Deaths counted: %d", l->best, practice::totalDeaths(*l));
            ui::note(b);
        } else if (l->completed) {
            ui::note("Beaten!");
        }
        if (practice::inLevel()) {
            std::snprintf(b, sizeof(b), "This time: %s", playTime(practice::sessionSeconds()).c_str());
            ui::note(b);
        }
        for (auto const& tip : practice::tips(*l)) {
            std::string line = "Coach: " + tip;
            ui::note(line.c_str());
        }
        ui::note("Only runs from the start in normal mode with no hacks count toward your best and the coach's advice.");
    }

    ui::section("Death map");
    ui::toggle("Death map on the progress bar", &c.deathMap,
               "Red marks on the level's progress bar show where you die the most (yellow = a few deaths, "
               "red = lots). A little bracket points at your hardest part.");
    if (l && !l->platformer) {
        deathChart(*l);
        static double armed = -100.0;
        bool sure = ImGui::GetTime() - armed < 3.0;
        if (ui::button(sure ? "Click again to clear it##dmclear" : "Clear this level's death map##dmclear", v2(-1.f, 0))) {
            if (sure) {
                practice::clearDeaths();
                armed = -100.0;
                overlay::toast("Death map cleared", overlay::Good);
            } else {
                armed = ImGui::GetTime();
            }
        }
    } else if (l) {
        ui::note("Platformer levels have no percent, so they don't get a death map.");
    }

    ui::section("Ghost race");
    ui::toggle("Ghost race", &c.ghostOn,
               "Turbo keeps your best run on each level. Next time, a see-through copy of your icon plays it "
               "next to you, so you can race yourself.");
    if (ui::subBegin("##ghostsub", c.ghostOn)) {
        ui::sliderFloat("Ghost see-through", &c.ghostAlpha, 0.1f, 1.f, "%.2f");
        ui::toggle("Ghost in my icon's colors", &c.ghostMyColors, "Off = a pale white ghost.");
        ui::toggle("Show the ghost in practice mode", &c.ghostPractice);
        ui::toggle("Ahead / behind timer", &c.ghostRace,
                   "Shows how many seconds you're ahead of or behind your ghost, near the top of the screen.");
        if (ghost::has()) {
            if (ghost::bestCompleted()) std::snprintf(b, sizeof(b), "Ghost: beat the level in %.2f s", ghost::bestSeconds());
            else std::snprintf(b, sizeof(b), "Ghost: got to %.0f%%", ghost::bestPercent());
            ui::status(2, b, "");
            if (ui::button("Delete this level's ghost##ghostdel", v2(-1.f, 0))) {
                ghost::clear();
                overlay::toast("Ghost deleted", overlay::Good);
            }
        } else {
            ui::note("No ghost for this level yet. Play a run from the start (normal mode, no hacks) and it becomes your ghost.");
        }
        ui::note("A run only replaces your ghost if it gets further (or beats the level faster).");
        ui::subEnd();
    }

    ui::section("All your levels");
    auto const& all = practice::allLevels();
    if (all.empty()) {
        ui::note("Nothing yet. Every level you play shows up here.");
    } else {
        int shown = 0;
        for (auto const& lv : all) {
            if (lv.completed) std::snprintf(b, sizeof(b), "%s: %d attempts, %s, beaten", lv.name.c_str(), lv.attempts, playTime(lv.seconds).c_str());
            else if (lv.platformer) std::snprintf(b, sizeof(b), "%s: %d attempts, %s", lv.name.c_str(), lv.attempts, playTime(lv.seconds).c_str());
            else std::snprintf(b, sizeof(b), "%s: %d attempts, %s, best %.0f%%", lv.name.c_str(), lv.attempts, playTime(lv.seconds).c_str(), lv.best);
            ui::note(b);
            if (++shown >= 10) break;
        }
    }
}


void savePrompt() {
    if (!predictor::asking()) {
        g_askNaming = false;
        return;
    }
    auto& c = cfg();
    auto const& t = theme::live();
    float s = ui::sc();
    float gap = ImGui::GetStyle().ItemSpacing.x;
    auto* vp = ImGui::GetMainViewport();
    ImVec2 size(470.f * s, 200.f * s);
    ImGui::SetNextWindowPos(v2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.32f), ImGuiCond_Always, v2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(size);
    ImGui::SetNextWindowFocus();  // on top of the menu
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, v2(18.f * s, 16.f * s));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    ImGui::Begin("##pathfinderask", nullptr, flags);
    auto* dl = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetWindowPos(), b(a.x + size.x, a.y + size.y);
    float R = 2.f * s;
    dl->AddRectFilled(v2(a.x + 5.f * s, a.y + 7.f * s), v2(b.x + 5.f * s, b.y + 7.f * s), theme::col(t.outline, 0.35f), R);
    dl->AddRectFilledMultiColor(a, b, theme::col(t.panel), theme::col(t.panel), theme::col(t.panel), theme::col(t.panel));
    ui::sketchRect(dl, a, b, theme::col(t.outline), 1.f * s * 1.1f, R, 0xA5CEu);

    float fs = ImGui::GetFontSize();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ui::text(dl, p, theme::col(t.text), "Pathfinder beat the level!", nullptr, fs * 1.35f);
    ImGui::Dummy(v2(1.f, fs * 1.45f));
    ImGui::TextUnformatted("Do you wanna save this to your library?");
    ui::spacing(6);

    float bw = (ImGui::GetContentRegionAvail().x - gap) / 2.f;
    float bh = ui::rowH() * 1.3f;
    if (!g_askNaming) {
        if (ui::button("Yes##pfyes", v2(bw, bh), true)) {
            g_askNaming = true;
            std::snprintf(g_askName, sizeof(g_askName), "%s", predictor::defaultName().c_str());
        }
        ImGui::SameLine();
        if (ui::button("No##pfno", v2(bw, bh))) {
            std::string err;
            predictor::answer(false, "", err);
            overlay::toast("Not saved, but the bot is using it now.", overlay::Info);
        }
        ImGui::PushStyleColor(ImGuiCol_Text, theme::vec(t.textDim));
        ImGui::TextUnformatted("Either way, the bot plays the run for you next.");
        ImGui::PopStyleColor();
    } else {
        ui::inputText("Name##pfname", g_askName, sizeof(g_askName), predictor::defaultName().c_str());
        bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false);
        if (ui::button("Save##pfsave", v2(bw, bh), true) || enter) {
            std::string name = g_askName[0] ? std::string(g_askName) : predictor::defaultName();
            std::string err;
            if (predictor::answer(true, name, err)) {
                g_macrosDirty = true;
                std::snprintf(c.macroName, sizeof(c.macroName), "%s", util::safeFileName(name).c_str());
                std::snprintf(c.predictName, sizeof(c.predictName), "%s", name.c_str());
                overlay::toast("Saved to your library! It's equipped and playing.", overlay::Good);
            } else {
                overlay::toast(err, overlay::Bad);
            }
        }
        ImGui::SameLine();
        if (ui::button("Back##pfback", v2(bw, bh))) g_askNaming = false;
    }
    ImGui::End();
    ImGui::PopStyleVar();
}


void photoBar() {
    if (!photo::active()) return;
    auto& c = cfg();
    auto const& t = theme::live();
    float s = ui::sc();
    auto* vp = ImGui::GetMainViewport();
    if (photo::barHidden()) {
        auto* dl = ImGui::GetForegroundDrawList();
        char const* hint = "Photo mode   (H = show the photo bar)";
        float fs = 15.f * s;
        ImVec2 ts = ui::textSize(hint, nullptr, fs);
        ImVec2 p(vp->Pos.x + (vp->Size.x - ts.x) * 0.5f, vp->Pos.y + vp->Size.y - ts.y - 12.f * s);
        dl->AddRectFilled(v2(p.x - 8.f * s, p.y - 4.f * s), v2(p.x + ts.x + 8.f * s, p.y + ts.y + 4.f * s), IM_COL32(0, 0, 0, 130), 6.f * s);
        ui::text(dl, p, IM_COL32(255, 255, 255, 230), hint, nullptr, fs);
        return;
    }
    ImVec2 size(util::minv(620.f * s, vp->Size.x * 0.95f), 300.f * s);
    ImGui::SetNextWindowPos(v2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y - 10.f * s), ImGuiCond_Always, v2(0.5f, 1.f));
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, v2(18.f * s, 12.f * s));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    ImGui::Begin("##photobar", nullptr, flags);
    auto* dl = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetWindowPos(), b(a.x + size.x, a.y + size.y);
    float R = 2.f * s;
    dl->AddRectFilled(v2(a.x + 5.f * s, a.y + 7.f * s), v2(b.x + 5.f * s, b.y + 7.f * s), theme::col(t.outline, 0.35f), R);
    dl->AddRectFilledMultiColor(a, b, theme::col(t.panel), theme::col(t.panel), theme::col(t.panel), theme::col(t.panel));
    ui::sketchRect(dl, a, b, theme::col(t.outline), 1.f * s, R, 0x9407u);

    float fs = ImGui::GetFontSize();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ui::text(dl, p, theme::col(t.text), photo::saving() ? "Photo mode  (saving...)" : "Photo mode", nullptr, fs * 1.25f);
    ImGui::Dummy(v2(1.f, fs * 1.3f));

    ui::sliderFloat("Zoom##photozoom", photo::zoomTarget(), 1.f, 4.f, "%.1fx");
    static char const* const sizes[] = {"Screen size", "2x bigger", "4x bigger"};
    ui::segmented("##photosize2", &c.photoScale, sizes, 3);


    float gap = ImGui::GetStyle().ItemSpacing.x;
    float bw = (ImGui::GetContentRegionAvail().x - gap * 2.f) / 3.f;
    if (ui::button("Save photo##photosave", v2(bw, 0), true)) photo::save();
    ImGui::SameLine();
    if (ui::button("Reset view##photoreset", v2(bw, 0))) photo::resetView();
    ImGui::SameLine();
    if (ui::button("Leave##photoleave", v2(bw, 0))) photo::leave();
    ui::note("Move: WASD / arrows or drag.  Zoom: wheel or Q / E.  Enter = save, H = hide this bar, Esc = leave.");
    ImGui::End();
    ImGui::PopStyleVar();
}

// ---------------------------------------------------------------------------
//  Every hack row, in the window it belongs to
// ---------------------------------------------------------------------------
struct Row {
    char const* id;        // for keybinds (nullptr = can't be bound)
    char const* name;
    int win;
    bool* v;               // on/off (nullptr = a row that only has options, or an action)
    char const* tip;
    std::function<void()> opts;     // what's in its options box
    std::function<void()> act;      // action rows: what a click does
    std::function<void()> changed;  // called after it's switched on/off
};

void unfold(int w) {
    cfg().winClosed[w] = false;
    ImGui::SetWindowFocus(nullptr);
}

void hitboxOptions() {
    auto& c = cfg();
    ui::toggle("Only my hitbox", &c.hbOnlyPlayer, "Hides all the other boxes. Just you.");
    ui::toggle("Highlight my own hitbox", &c.playerBox);
    ui::toggle("Custom colors", &c.hbCustom, "Pick your own colors and line thickness.");
    if (ui::subBegin("##customhb", c.hbCustom)) {
        ui::sliderFloat("Line thickness##hbw", &c.borderWidth, 0.1f, 3.f, "%.2f");
        ui::toggle("Rainbow lines##hbr", &c.hbRainbow);
        ui::toggle("Fill the boxes", &c.hbFill);
        if (c.hbFill) ui::sliderFloat("Fill strength", &c.hbFillAlpha, 0.f, 1.f, "%.2f");
        ui::colorEdit("Spikes & saws##hb1", &c.hbHazard);
        ui::colorEdit("Blocks##hb2", &c.hbSolid);
        ui::colorEdit("Orbs, pads, portals##hb3", &c.hbSpecial);
        ui::colorEdit("Everything else##hb4", &c.hbOther);
        ui::colorEdit("Player##hb5", &c.hbPlayer);
        ui::subEnd();
    }
}

void hitBorderOptions() {
    auto& c = cfg();
    ui::toggle("Path line", &c.hbPath, "A line that shows where the dot went.");
    if (c.hbPath) ui::sliderInt("Path length", &c.hbPathLen, 60, 4000, "How long the line is (240 = 1 second).");
    ui::toggle("Show where I clicked", &c.hbClicks);
    ui::toggle("Blocks too (blue)", &c.hbSolids);
    ui::toggle("Orbs, pads & portals too (green)", &c.hbSpecials);
    ui::sliderFloat("Line thickness##bw", &c.borderWidth, 0.1f, 3.f, "%.2f");
    ui::sliderFloat("Fill strength##bf", &c.hbBorderFill, 0.f, 1.f, "%.2f");
    ui::toggle("Rainbow borders", &c.hbRainbow);
    if (!c.hbRainbow) {
        ui::colorEdit("Spikes & saws##hbb1", &c.hbHazard);
        ui::colorEdit("Blocks##hbb2", &c.hbSolid);
        ui::colorEdit("Orbs, pads, portals##hbb3", &c.hbSpecial);
    }
    ui::colorEdit("Player dot & path##hbb5", &c.hbPlayer);
}

void hitboxMultOptions() {
    auto& c = cfg();
    ui::note("1 = normal size. 2 = twice as big. 0.5 = half. Drag, or double-click to type an exact number.");
    ui::section("Player");
    ui::sliderFloat("Width##pw", &c.hmPlayerW, 0.05f, 4.f, "%.2fx");
    ui::sliderFloat("Height##ph", &c.hmPlayerH, 0.05f, 4.f, "%.2fx");
    ui::section("Spikes & saws");
    ui::sliderFloat("Width##sw", &c.hmHazardW, 0.05f, 4.f, "%.2fx");
    ui::sliderFloat("Height##sh", &c.hmHazardH, 0.05f, 4.f, "%.2fx");
    ui::section("Blocks");
    ui::sliderFloat("Width##bw2", &c.hmSolidW, 0.05f, 4.f, "%.2fx");
    ui::sliderFloat("Height##bh2", &c.hmSolidH, 0.05f, 4.f, "%.2fx");
    if (ui::button("Back to 1x##hmreset", v2(-1.f, 0)))
        c.hmPlayerW = c.hmPlayerH = c.hmHazardW = c.hmHazardH = c.hmSolidW = c.hmSolidH = 1.f;
}

void texturePackOptions() {
    auto& c = cfg();
    float gap = ImGui::GetStyle().ItemSpacing.x;
    static std::vector<std::string> packs;
    static bool scanned = false;
    if (!scanned) {
        packs = tweaks::texturePacks();
        scanned = true;
    }
    std::vector<char const*> names = {"None (normal look)"};
    int cur = 0;
    for (size_t i = 0; i < packs.size(); i++) {
        names.push_back(packs[i].c_str());
        if (packs[i] == c.texturePack) cur = static_cast<int>(i) + 1;
    }
    int pick = cur;
    if (ui::combo("Pack", &pick, names.data(), static_cast<int>(names.size())) && pick != cur) {
        std::snprintf(c.texturePack, sizeof(c.texturePack), "%s", pick == 0 ? "" : packs[static_cast<size_t>(pick - 1)].c_str());
        saveConfig();
        overlay::toast("Restart the game to switch texture packs.", overlay::Info);
    }
    float bw = (ImGui::GetContentRegionAvail().x - 6.f * ui::sc() - gap) / 2.f;
    if (ui::button("Open folder##packdir", v2(bw, 0))) render::openFolder(tweaks::texturePackFolder());
    ImGui::SameLine();
    if (ui::button("Restart game##packrestart", v2(bw, 0))) tweaks::restartGame();
    if (ui::button("Look for new packs##packscan", v2(-1.f, 0))) scanned = false;
    ui::note("A pack is a folder of the game's pictures. Any pack made for Texture Loader works.");
}

void themeOptions() {
    auto& c = cfg();
    float s = ui::sc();
    int n = theme::customIndex();
    for (int i = 0; i <= n; i++) {
        ThemeColors const& tc = theme::colorsOf(i);
        ImGui::PushID(i + 7000);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x - 6.f * s;
        float h = ImGui::GetFontSize() + 8.f * s;
        if (ImGui::InvisibleButton("##th", v2(w, h))) c.themeIndex = i;
        bool hov = ImGui::IsItemHovered();
        auto* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, v2(p.x + w, p.y + h), theme::col(tc.panel, 1.f), 2.f * s);
        ui::gradientRect(dl, p, v2(p.x + 6.f * s, p.y + h), theme::col(tc.accent), theme::col(tc.accent2));
        dl->AddRectFilled(v2(p.x + w - 34.f * s, p.y + 4.f * s), v2(p.x + w - 20.f * s, p.y + h - 4.f * s), theme::col(tc.accent), 2.f * s);
        dl->AddRectFilled(v2(p.x + w - 18.f * s, p.y + 4.f * s), v2(p.x + w - 4.f * s, p.y + h - 4.f * s), theme::col(tc.accent2), 2.f * s);
        if (c.themeIndex == i || hov)
            dl->AddRect(p, v2(p.x + w, p.y + h), theme::col(c.themeIndex == i ? tc.accent : tc.textDim), 2.f * s, 0, 1.5f * s);
        ui::text(dl, v2(p.x + 12.f * s, p.y + 4.f * s), theme::col(tc.text, 1.f), theme::nameOf(i));
        ImGui::PopID();
    }
    if (c.themeIndex == n) {
        ui::section("Custom colors");
        ui::colorEdit("Header (left)", &c.custom.accent);
        ui::colorEdit("Header (right)", &c.custom.accent2);
        ui::colorEdit("Header text", &c.custom.accentText);
        ui::colorEdit("Windows", &c.custom.panel);
        ui::colorEdit("Boxes", &c.custom.field);
        ui::colorEdit("Text (on)", &c.custom.text);
        ui::colorEdit("Text (off)", &c.custom.textDim);
    } else if (ui::button("Make my own (copy this one)##mkcustom", v2(-1.f, 0))) {
        c.custom = theme::colorsOf(c.themeIndex);
        c.themeIndex = n;
    }
}

std::vector<Row> const& rows() {
    static std::vector<Row> list;
    if (!list.empty()) return list;
    auto& c = cfg();
    auto add = [&](char const* id, char const* name, int win, bool* v, char const* tip, std::function<void()> opts = {},
                   std::function<void()> changed = {}) { list.push_back(Row{id, name, win, v, tip, std::move(opts), {}, std::move(changed)}); };
    auto act = [&](char const* id, char const* name, int win, char const* tip, std::function<void()> fn) {
        list.push_back(Row{id, name, win, nullptr, tip, {}, std::move(fn), {}});
    };

    // ---- Global -------------------------------------------------------------
    add("fps_bypass", "FPS Bypass", WinGlobal, &c.fpsBypass, "Lets the game run at more FPS. Turn off V-Sync in GD's settings.",
        [&] {
            ui::sliderFloat("FPS", &c.fpsValue, 30.f, 1000.f, "%.0f");
            ui::inputFloat("Exact FPS", &c.fpsValue, 15.f, 2000.f, "%.0f");
        });
    add("lock_delta", "Lock Delta", WinGlobal, &c.lockDelta, "Every frame moves the game by the same time. Keeps bots and videos smooth.");
    add("no_transition", "No Transition", WinGlobal, &c.noTransition, "Menus switch instantly (no fade).",
        [&] { ui::sliderFloat("Fade time", &c.transitionTime, 0.f, 1.f, "%.2f s", "0 = instant."); });
    add("no_unfocus_pause", "Don't Pause Unfocused", WinGlobal, &c.noUnfocusPause, "The game keeps going when you click another window.");
    add("mute_unfocused", "Mute When Unfocused", WinGlobal, &c.muteUnfocused, "The game goes quiet when you click another window.");
    add("auto_song", "Auto Song Download", WinGlobal, &c.autoSong, "Opening a level downloads its song if you don't have it.");
    add("delete_songs", "Delete Songs After", WinGlobal, &c.deleteSongs, "Leaving a level deletes its downloaded song, to save space.");
    add("perf_boost", "Performance Boost", WinGlobal, &c.perfBoost, "The game gets your PC's attention first, for smoother frames.",
        {}, [] { tweaks::applyPerformance(); });
    add("light_mode", "Light Mode", WinGlobal, &c.lightMode, "For slower PCs: lighter clips and fewer effects.", {},
        [&] { clips::setLight(c.lightMode); });
    add("safe_mode", "Safe Mode", WinGlobal, &c.safeMode, "Your progress and stars will NOT be saved.");
    add("auto_safe", "Auto Safe Mode", WinGlobal, &c.autoSafe, "Turns safe mode on by itself whenever a cheat is on.");
    add("instant_replay", "Instant Replay", WinGlobal, &c.clipOn,
        "Records the game in the background. Press the clip key to save the last bit as a video.", [] { instantReplay(); });
    add(nullptr, "Texture Packs", WinGlobal, nullptr, "Use a texture pack.", [] { texturePackOptions(); });

    // ---- Level --------------------------------------------------------------
    add("show_hitboxes", "Show Hitboxes", WinLevel, &c.hitboxes, "Shows the invisible boxes the game uses to check if you hit something.",
        [] { hitboxOptions(); });
    add("hitboxes_death", "Hitboxes on Death", WinLevel, &c.hitboxOnDeath, "Shows the hitboxes when you die.");
    add("hitbox_trail", "Hitbox Trail", WinLevel, &c.hitboxTrail, "Leaves a trail of your hitbox behind you.",
        [&] { ui::sliderInt("Trail length", &c.trailLen, 5, 400); });
    add("startpos", "StartPos Switcher", WinLevel, &c.startposSwitcher, "Jump between the level's start positions with the arrow keys.",
        [&] {
            ui::keybind("Back key", &c.spPrevKey);
            ui::keybind("Next key", &c.spNextKey);
            ui::toggle("Show \"Start pos 2 / 5\"", &c.lblStartpos);
            if (hacks::playLayer() && startpos::count() > 0) {
                float gap = ImGui::GetStyle().ItemSpacing.x;
                float bw = (ImGui::GetContentRegionAvail().x - 6.f * ui::sc() - gap) / 2.f;
                if (ui::button("< Back##spb", v2(bw, 0))) startpos::step(-1);
                ImGui::SameLine();
                if (ui::button("Next >##spn", v2(bw, 0))) startpos::step(1);
            } else {
                ui::note("Open a level that has start positions.");
            }
        });
    add("accurate_percent", "Accurate Percentage", WinLevel, &c.accuratePercent, "Shows 54.37% instead of 54%.",
        [&] { ui::sliderInt("Decimals", &c.percentDecimals, 0, 6); });
    add("hide_attempts", "Hide Attempts", WinLevel, &c.hideAttempts, "Hides the attempt counter.");
    add("hide_percent", "Hide Percentage", WinLevel, &c.hidePercent, "Hides the percentage.");
    add("hide_progress", "Hide Progress Bar", WinLevel, &c.hideProgress, "Hides the progress bar.");
    add("hide_pause_btn", "Hide Pause Button", WinLevel, &c.hidePauseBtn, "Hides the pause button in the corner.");
    add("hide_pause_menu", "Hide Pause Menu", WinLevel, &c.hidePauseMenu, "The game pauses, but the pause menu is invisible. Press Esc to go back.");
    add("ignore_esc", "Ignore ESC", WinLevel, &c.ignoreEsc, "Esc doesn't pause the level.");
    add("confirm_exit", "Confirm Exit", WinLevel, &c.confirmExit, "Asks \"Leave level?\" before you leave.");
    add("practice_music", "Practice Music Hack", WinLevel, &c.practiceMusic, "The real song keeps playing in practice mode.");
    add("no_mirror", "No Mirror", WinLevel, &c.noMirror, "Mirror portals don't flip the screen. Counts as a cheat.");
    add("no_shake", "No Camera Shake", WinLevel, &c.noShake, "The screen never shakes.");
    add("no_glow", "No Glow", WinLevel, &c.noGlow, "Objects don't glow. Takes effect when you open a level.");
    add("no_lightning", "No Portal Lightning", WinLevel, &c.noLightning, "No lightning when you go through a portal.");
    add("no_particles", "No Particles", WinLevel, &c.noParticles, "Hides particles while you play.");
    add("no_new_best", "No New Best Popup", WinLevel, &c.noNewBest, "No \"New Best\" popup when you die.");
    add("no_death_sound", "No Death Sound", WinLevel, &c.noDeathSound, "No explosion sound when you die.");
    add("coin_finder", "Coin Finder", WinLevel, &c.coinFinder, "Draws a line from you to every coin.");
    add("death_markers", "Death Markers", WinLevel, &c.deathMarkers, "Draws an X everywhere you died.",
        [] {
            if (ui::button("Clear markers##clrm", v2(-1.f, 0))) visuals::clearDeathMarkers();
        });
    add("click_markers", "Click Markers", WinLevel, &c.clickMarkers, "Draws a dot everywhere you clicked.");
    add("pause_end", "Pause During Complete", WinLevel, &c.pauseDuringEnd, "You can pause while the level complete animation plays.");
    act("instant_complete", "Instant Complete", WinLevel, "Finishes the level right away. Nothing gets saved.",
        [] { newhacks::instantComplete(); });

    // ---- Player -------------------------------------------------------------
    add("noclip", "Noclip", WinPlayer, &c.noclip, "You can't die. Counts as a cheat, so safe mode turns on.",
        [&] {
            ui::toggle("Player 1", &c.noclipP1);
            ui::toggle("Player 2", &c.noclipP2);
            ui::toggle("Red flash when you would die", &c.deathFlash);
            ui::toggle("Noclip accuracy label", &c.lblNoclipAcc);
            ui::toggle("Noclip deaths label", &c.lblNoclipDeaths);
        });
    add("jump_hack", "Jump Hack", WinPlayer, &c.jumpHack, "Jump again while you're in the air.");
    add("autoclicker", "Autoclicker", WinPlayer, &c.autoclicker, "Clicks for you, over and over.",
        [&] {
            ui::sliderInt("Hold for (ticks)", &c.acHold, 1, 60);
            ui::sliderInt("Let go for (ticks)", &c.acRelease, 1, 60);
            ui::toggle("Also click for player 2", &c.acP2);
        });
    add("freeze_player", "Freeze Player", WinPlayer, &c.freezePlayer, "Your icon stops moving.");
    add("force_platformer", "Force Platformer", WinPlayer, &c.forcePlatformer, "Every level plays like a platformer level (A / D to move).");
    add("no_spikes", "No Spikes", WinPlayer, &c.noSpikes, "Spikes and saws can't kill you (blocks still can).");
    add("hitbox_mult", "Hitbox Multiplier", WinPlayer, &c.hitboxMult, "Make hitboxes bigger or smaller: player, spikes and blocks.",
        [] { hitboxMultOptions(); });
    add("respawn_delay", "Respawn Delay", WinPlayer, &c.customRespawn, "Pick how long it takes to come back after you die.",
        [&] { ui::sliderFloat("Delay", &c.respawnDelay, 0.f, 2.f, "%.2f s", "0 = instant respawn"); });
    add("no_death_effect", "No Death Effect", WinPlayer, &c.noDeathEffect, "No explosion when you die.");
    add("no_respawn_flash", "No Respawn Flash", WinPlayer, &c.noSpawnEffect, "No circle effect when you come back.");
    add("hide_player", "Hide Player", WinPlayer, &c.hidePlayer, "Your icon is invisible.");
    add("rainbow_icons", "Rainbow Icons", WinPlayer, &c.rainbow, "Your icon goes through every color.",
        [&] {
            ui::sliderFloat("Speed", &c.rainbowSpeed, 0.05f, 3.f, "%.2f");
            ui::toggle("Rainbow trail too", &c.rainbowTrail);
        });
    add("always_trail", "Always Show Trail", WinPlayer, &c.alwaysTrail, "Your trail is always on.");
    add("no_trail", "No Trail", WinPlayer, &c.noTrail, "No trail behind your icon.");
    add("no_wave_trail", "No Wave Trail", WinPlayer, &c.noWaveTrail, "No trail behind the wave.");
    add("solid_wave", "Solid Wave Trail", WinPlayer, &c.solidWave, "The wave trail isn't see-through.");
    add("no_ghost_trail", "No Ghost Trail", WinPlayer, &c.noGhostTrail, "No see-through copies behind your icon.");
    add("no_orb_ring", "No Orb Ring", WinPlayer, &c.noOrbRing, "No ring when you hit an orb.");

    // ---- Bypass -------------------------------------------------------------
    add("icon_hack", "Icon Hack", WinBypass, &c.unlockAll, "Pick any icon or color in the garage.");
    add("text_length", "Text Length", WinBypass, &c.textLength, "Type as much as you want in any text box.");
    add("char_filter", "Character Filter", WinBypass, &c.charFilter, "Type any letter or symbol in any text box.");

    // ---- Creator ------------------------------------------------------------
    add("free_scroll", "Free Scroll", WinCreator, &c.freeScroll, "Move anywhere in the editor, past the edges.");
    add("zoom_bypass", "Zoom Bypass", WinCreator, &c.zoomBypass, "Zoom in and out further in the editor.");
    add("hide_grid", "Hide Grid", WinCreator, &c.hideGrid, "No grid lines in the editor.");

    // ---- Speedhack window (drawn by hand around these) ------------------------
    add("speedhack", "Speedhack", WinSpeed, &c.speedhack, "Makes the whole game faster or slower.");
    add("speed_audio", "Speed Audio", WinSpeed, &c.speedAudio, "The music speeds up and slows down too.");
    add("speed_level", "Only In Levels", WinSpeed, &c.speedOnlyInLevel, "Speedhack only works inside levels.");
    add("slowmo", "Slow Motion (hold)", WinSpeed, &c.slowmo, "Hold a key and the game slows down. Let go = normal.",
        [&] {
            ui::keybind("Hold this key", &c.slowmoKey);
            ui::sliderFloat("Slow speed", &c.slowmoSpeed, 0.05f, 0.95f, "%.2fx");
        });
    add("frame_stepper", "Frame Stepper", WinSpeed, &c.frameStepper, "Freezes the level. Press the step key to move 1 tick (1/240 s).",
        [&] {
            ui::keybind("Step key", &c.stepKey);
            if (ui::button("Step +1 tick##stepbtn", v2(-1.f, 0))) hacks::requestStep();
        });

    // ---- Labels -------------------------------------------------------------
    add("lbl_cheat", "Cheat Indicator", WinLabels, &c.lblCheat, "Green = legit, yellow = cheats with safe mode, red = cheats.");
    add("lbl_fps", "FPS", WinLabels, &c.lblFps, nullptr);
    add("lbl_cps", "CPS", WinLabels, &c.lblCps, "Clicks per second.");
    add("lbl_noclip_acc", "Noclip Accuracy", WinLabels, &c.lblNoclipAcc, nullptr);
    add("lbl_noclip_deaths", "Noclip Deaths", WinLabels, &c.lblNoclipDeaths, nullptr);
    add("lbl_level", "Level Name", WinLabels, &c.lblLevel, nullptr);
    add("lbl_attempts", "Attempts", WinLabels, &c.lblAttempts, "Attempts this session.");
    add("lbl_deaths", "Deaths", WinLabels, &c.lblDeaths, "Deaths this session.");
    add("lbl_best", "Best Run", WinLabels, &c.lblBest, "Best run this session.");
    add("lbl_time", "Attempt Time", WinLabels, &c.lblTime, nullptr);
    add("lbl_session", "Session Time", WinLabels, &c.lblSession, nullptr);
    add("lbl_jumps", "Jumps", WinLabels, &c.lblJumps, nullptr);
    add("lbl_clock", "Clock", WinLabels, &c.lblClock, nullptr);
    add("lbl_speed", "Speedhack Speed", WinLabels, &c.lblSpeed, nullptr);
    add("lbl_bot", "Bot Status", WinLabels, &c.lblBot, nullptr);
    add("lbl_startpos", "StartPos Index", WinLabels, &c.lblStartpos, nullptr);
    add("lbl_player", "Player Position", WinLabels, &c.lblPlayer, "For testing: where you are and how fast you fall.");
    add(nullptr, "Label Style", WinLabels, nullptr, "Where the labels go and how they look.", [&] {
        static char const* const corners[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
        ui::combo("Corner", &c.lblCorner, corners, 4);
        ui::sliderFloat("Size", &c.lblScale, 0.5f, 2.5f, "%.2fx");
        ui::sliderFloat("Opacity", &c.lblAlpha, 0.1f, 1.f, "%.2f");
    });

    // ---- Shortcuts ----------------------------------------------------------
    act("sc_restart", "Restart Level", WinShortcuts, "Start the level from the beginning.", [] {
        if (auto pl = hacks::playLayer()) hacks::restartFromStart(pl);
        else overlay::toast("Open a level first.", overlay::Warn);
    });
    act("sc_practice", "Toggle Practice Mode", WinShortcuts, "Practice mode on or off.", [] {
        if (auto pl = hacks::playLayer()) pl->togglePracticeMode(!pl->m_isPracticeMode);
        else overlay::toast("Open a level first.", overlay::Warn);
    });
    act(nullptr, "Uncomplete Level", WinShortcuts, "Marks this level as not beaten (it asks first).", [] {
        auto pl = hacks::playLayer();
        if (!pl || !pl->m_level) {
            overlay::toast("Open a level first.", overlay::Warn);
            return;
        }
        Ref<GJGameLevel> lvl = pl->m_level;
        createQuickPopup("Uncomplete level?",
                         "This marks <cy>" + std::string(lvl->m_levelName) + "</c> as not beaten and resets your best. Are you sure?",
                         "Cancel", "Uncomplete", [lvl](auto, bool yes) {
                             if (!yes) return;
                             GameStatsManager::sharedState()->uncompleteLevel(lvl);
                             overlay::toast("Level uncompleted", overlay::Good);
                         });
    });
    act("sc_screenshot", "Take Screenshot", WinShortcuts, "Saves a picture of the game (without the menu).", [] {
        std::string path;
        if (render::screenshot(path)) overlay::toast("Screenshot saved", overlay::Good);
        else overlay::toast("Couldn't take a screenshot here.", overlay::Bad);
    });
    act("sc_photo", "Photo Mode", WinShortcuts, "Freeze the level, zoom in and save a big picture.", [] {
        if (!hacks::playLayer()) overlay::toast("Open a level first.", overlay::Warn);
        else photo::toggle();
    });
    act(nullptr, "Open Songs Folder", WinShortcuts, "Where GD keeps downloaded songs.", [] { openFolder(paths::gdSave()); });
    act(nullptr, "Open Turbo Folder", WinShortcuts, "Turbo's settings, macros, videos and screenshots.", [] { openFolder(paths::save()); });
    act(nullptr, "Open GD Folder", WinShortcuts, "Where GeometryDash.exe is.", [] { openFolder(paths::game()); });
    act(nullptr, "Free Up Memory", WinShortcuts, "Drops the pictures the game isn't using right now.", [] { tweaks::freeMemory(); });
    act(nullptr, "Restart Game", WinShortcuts, "Closes GD and opens it again.", [] { tweaks::restartGame(); });

    // ---- Turbo+ (things Mega Hack doesn't have) -------------------------------
    add("hit_borders", "Hit Borders", WinTurboPlus, &c.hitBorders,
        "Your icon becomes a dot and every spike and block grows by your size. You crash exactly when the dot touches a red border.",
        [] { hitBorderOptions(); }, [&] {
            if (c.hitBorders) c.hitboxes = false;
        });
    add("ghost_race", "Ghost Race", WinTurboPlus, &c.ghostOn, "Race a see-through copy of your best run.",
        [&] {
            ui::sliderFloat("Ghost see-through", &c.ghostAlpha, 0.1f, 1.f, "%.2f");
            ui::toggle("Ghost in my icon's colors", &c.ghostMyColors);
            ui::toggle("Show the ghost in practice", &c.ghostPractice);
            ui::toggle("Ahead / behind timer", &c.ghostRace);
            if (ghost::has() && ui::button("Delete this level's ghost##gdel", v2(-1.f, 0))) ghost::clear();
        });
    add("death_map", "Death Map", WinTurboPlus, &c.deathMap, "Red marks on the progress bar show where you die the most.");
    add("input_display", "Input Display", WinTurboPlus, &c.inputDisplay, "Boxes that light up when you click (great for videos).",
        [&] { ui::sliderFloat("Size", &c.inputScale, 0.5f, 2.5f, "%.2fx"); });
    add("fps_graph", "FPS Graph", WinTurboPlus, &c.fpsGraph, "A little line that shows if the game stutters.");
    act(nullptr, "Pathfinder", WinTurboPlus, "A bot that beats the level by itself.", [] { unfold(WinPathfinder); });
    act(nullptr, "Practice Coach", WinTurboPlus, "Your death map, ghost, streak and tips.", [] { unfold(WinPractice); });
    act(nullptr, "Video Maker", WinTurboPlus, "Make a video of a macro (FFmpeg or built-in).", [] { unfold(WinRecorder); });
    act(nullptr, "Click Between Frames", WinTurboPlus, "Clicks land between frames. A separate mod: get it or open its settings.", [] {
        if (tweaks::cbfInstalled()) tweaks::openCbfSettings();
        else tweaks::getCbf();
    });

    // ---- Interface ----------------------------------------------------------
    add(nullptr, "Theme", WinInterface, nullptr, "Pick the menu's colors.", [] { themeOptions(); });
    add("rainbow_accent", "Rainbow Accent", WinInterface, &c.rainbowAccent, "The headers slowly go through every color.",
        [&] { ui::sliderFloat("Speed", &c.accentSpeed, 0.01f, 1.f, "%.2f"); });
    add(nullptr, "Window Look", WinInterface, nullptr, "Size, see-through and animations.", [&] {
        ui::sliderFloat("Menu size", &c.uiScale, 0.6f, 2.f, "%.2fx");
        ui::sliderFloat("Window opacity", &c.windowAlpha, 0.3f, 1.f, "%.2f");
        ui::sliderFloat("Background dim", &c.dim, 0.f, 0.9f, "%.2f");
        ui::sliderFloat("Animation speed", &c.animSpeed, 0.f, 3.f, "%.1fx", "0 = no animations");
        int f = c.fontIndex;
        if (ui::combo("Font", &f, kFontNames, kFontCount) && f != c.fontIndex) {
            c.fontIndex = f;
            hacks::requestFontReload();
        }
    });
    add(nullptr, "Keys", WinInterface, nullptr, "Keys for the menu and the level.", [&] {
        ui::keybind("Open / close menu", &c.menuKey);
        ui::keybind("Restart level", &c.restartKey);
        ui::keybind("Practice mode", &c.practiceKey);
        ui::keybind("Screenshot", &c.screenshotKey);
        ui::keybind("Photo mode", &c.photoKey);
        ui::note("Any hack can get its own key too: right-click it and pick a Keybind.");
    });
    add("tooltips", "Tooltips", WinInterface, &c.tooltips, "Shows what a hack does when you hover it.");
    add("toasts", "Popup Messages", WinInterface, &c.toasts, "Little messages in the corner (like \"Noclip ON\").");
    add("snap_windows", "Snap Windows", WinInterface, &c.snapWindows, "Windows snap to a grid when you drop them.");
    act(nullptr, "Sort Windows", WinInterface, "Puts every window back in a neat layout.", [] { cfg().layoutDone = false; });
    act(nullptr, "Save Settings", WinInterface, "Settings also save by themselves.", [] {
        saveConfig();
        overlay::toast("Settings saved", overlay::Good);
    });
    act(nullptr, "Reset Everything", WinInterface, "Every setting goes back to normal (it asks first).", [] {
        createQuickPopup("Reset Turbo?", "Every setting goes back to normal. Your macros stay.", "Cancel", "Reset", [](auto, bool yes) {
            if (!yes) return;
            resetConfig();
            hacks::requestFontReload();
            overlay::toast("Everything is back to normal", overlay::Info);
        });
    });
    return list;
}

void drawRows(int win) {
    for (auto const& r : rows()) {
        if (r.win != win) continue;
        if (r.act) {
            if (ui::action(r.name, r.tip)) r.act();
            continue;
        }
        bool before = r.v ? *r.v : false;
        ui::hack(r.id, r.name, r.v, r.tip, r.opts);
        if (r.v && *r.v != before && r.changed) r.changed();
    }
}

// ---------------------------------------------------------------------------
//  Windows with something extra
// ---------------------------------------------------------------------------
void bodyTurbo() {
    auto& c = cfg();
    float s = ui::sc();
    auto* dl = ImGui::GetWindowDrawList();
    auto const& t = theme::live();
    ImGui::Dummy(v2(1.f, 6.f * s));
    ImVec2 p = ImGui::GetCursorScreenPos();
    float big = 40.f * s;
    // the logo does a little hop when the menu opens
    float since = static_cast<float>(ImGui::GetTime() - g_openedAt);
    float hop = since < 0.6f ? std::sin(util::clamp(since / 0.6f, 0.f, 1.f) * 3.14159f) * 5.f * s : 0.f;
    ui::logo(dl, v2(p.x + 8.f * s + big * 0.5f, p.y + big * 0.5f - hop), big);
    float fs = ImGui::GetFontSize();
    ui::text(dl, v2(p.x + big + 18.f * s, p.y + 2.f * s), theme::col(t.text), "Turbo", nullptr, fs * 1.4f);
    char ver[64];
    std::snprintf(ver, sizeof(ver), "%s  -  GD 2.2091", kVersion);
    ui::text(dl, v2(p.x + big + 18.f * s, p.y + 4.f * s + fs * 1.4f), theme::col(t.textDim), ver, nullptr, fs * 0.8f);
    ImGui::Dummy(v2(1.f, big + 6.f * s));
    ImGui::Indent(6.f * s);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 6.f * s);
    ImGui::InputTextWithHint("##search", "Search hacks...", g_search, sizeof(g_search));
    // cheat status line
    bool cheat = hacks::cheating(), safe = hacks::safeActive();
    ImU32 dot = !cheat ? IM_COL32(80, 220, 120, 255) : (safe ? IM_COL32(255, 200, 60, 255) : IM_COL32(255, 70, 70, 255));
    char const* st = !cheat ? "Legit" : (safe ? "Cheats on (safe mode)" : "Cheats ON");
    ImVec2 q = ImGui::GetCursorScreenPos();
    dl->AddCircleFilled(v2(q.x + 5.f * s, q.y + fs * 0.5f + 3.f * s), 4.f * s, dot);
    ui::text(dl, v2(q.x + 14.f * s, q.y + 3.f * s), theme::col(t.textDim), st, nullptr, fs * 0.85f);
    ImGui::Dummy(v2(1.f, fs + 6.f * s));
    ImGui::Unindent(6.f * s);
    (void)c;
}

void bodySpeed() {
    auto& c = cfg();
    float s = ui::sc();
    auto const& all = rows();
    auto row = [&](char const* id) {
        for (auto const& r : all)
            if (r.id && std::strcmp(r.id, id) == 0) ui::hack(r.id, r.name, r.v, r.tip, r.opts);
    };
    if (predictor::active()) {
        ImGui::Indent(6.f * s);
        ui::note("Paused while Pathfinder is thinking.");
        ImGui::Unindent(6.f * s);
    }
    row("speedhack");
    ImGui::Indent(6.f * s);
    ui::spacing(2);
    ui::sliderFloat("Speed", &c.speed, 0.1f, 4.f, "%.2fx");
    static float const presets[] = {0.25f, 0.5f, 1.f, 2.f};
    static char const* const names[] = {"0.25", "0.5", "1", "2"};
    float gap = ImGui::GetStyle().ItemSpacing.x;
    float bw = (ImGui::GetContentRegionAvail().x - 6.f * s - gap * 3.f) / 4.f;
    for (int i = 0; i < 4; i++) {
        if (i) ImGui::SameLine();
        ImGui::PushID(i + 300);
        if (ui::button(names[i], v2(bw, 0), std::fabs(c.speed - presets[i]) < 0.001f)) c.speed = presets[i];
        ImGui::PopID();
    }
    ui::spacing(3);
    ImGui::Unindent(6.f * s);
    row("speed_audio");
    row("speed_level");
    row("slowmo");
    row("frame_stepper");
}

void panel(void (*fn)()) {
    float s = ui::sc();
    ImGui::Indent(6.f * s);
    ImGui::Dummy(v2(1.f, 4.f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, v2(4.f * s, 4.f * s));
    fn();
    ImGui::PopStyleVar();
    ImGui::Dummy(v2(1.f, 6.f * s));
    ImGui::Unindent(6.f * s);
}

struct WinInfo {
    char const* title;
    float width;
};
WinInfo const kWin[WinCount] = {
    {"Turbo", 200.f},     {"Global", 200.f},     {"Level", 200.f},    {"Player", 200.f},  {"Bypass", 200.f},
    {"Creator", 200.f},   {"Speedhack", 200.f},  {"Labels", 200.f},   {"Shortcuts", 200.f}, {"Replay", 320.f},
    {"Pathfinder", 320.f}, {"Recorder", 320.f},  {"Turbo+", 200.f},   {"Practice", 320.f}, {"Interface", 200.f},
};
// the automatic layout goes in this order (top to bottom, then the next column)
int const kOrder[WinCount] = {WinTurbo, WinGlobal, WinLevel, WinPlayer, WinBypass, WinCreator, WinTurboPlus, WinSpeed,
                              WinLabels, WinShortcuts, WinInterface, WinReplay, WinPathfinder, WinRecorder, WinPractice};

void body(int w) {
    switch (w) {
        case WinTurbo: bodyTurbo(); break;
        case WinSpeed: bodySpeed(); break;
        case WinReplay: panel(tabBot); break;
        case WinPathfinder: panel(tabPredict); break;
        case WinRecorder: panel(tabRender); break;
        case WinPractice: panel(tabPractice); break;
        default: drawRows(w); break;
    }
}

float headerH() { return ImGui::GetFontSize() + 10.f * ui::sc(); }

// height of a window before it was ever drawn (rows x row height)
float estimateH(int w) {
    float s = ui::sc();
    if (w == WinTurbo) return headerH() + ImGui::GetFontSize() * 2.f + 90.f * s;
    if (w == WinReplay || w == WinPathfinder || w == WinRecorder || w == WinPractice)
        return ImGui::GetIO().DisplaySize.y * 0.78f;
    int n = 0;
    for (auto const& r : rows())
        if (r.win == w) n++;
    float extra = w == WinSpeed ? ImGui::GetFontSize() * 2.f + 30.f * s : 0.f;
    return headerH() + 5.f * s + static_cast<float>(n) * (ui::rowH() + 1.f * s) + extra;
}

void layout() {
    auto& c = cfg();
    float s = ui::sc();
    auto ds = ImGui::GetIO().DisplaySize;
    float m = 12.f * s, gap = 8.f * s;
    if (!c.layoutDone) {
        // first time: the big panels start folded up so everything fits
        static bool firstEver = true;
        if (firstEver && c.winX[WinTurbo] == 0.f && c.winY[WinTurbo] == 0.f)
            for (int w : {WinReplay, WinPathfinder, WinRecorder, WinPractice, WinInterface}) c.winClosed[w] = true;
        firstEver = false;
    }
    float x = m, y = m, colW = 0.f;
    for (int w : kOrder) {
        float ww = kWin[w].width * s;
        float h = c.winClosed[w] ? headerH() : (g_winH[w] > 0.f ? g_winH[w] : estimateH(w));
        h = util::minv(h, ds.y - 2.f * m);
        if (y > m && y + h > ds.y - m) {
            x += colW + gap;
            y = m;
            colW = 0.f;
        }
        c.winX[w] = x;
        c.winY[w] = y;
        y += h + gap;
        colW = util::maxv(colW, ww);
    }
    c.layoutDone = true;
}

void drawWindow(int w, int order) {
    auto& c = cfg();
    float s = ui::sc();
    auto const& t = theme::live();
    auto ds = ImGui::GetIO().DisplaySize;
    float width = kWin[w].width * s;
    float hh = headerH();

    // open animation: windows drop in one after another
    float since = static_cast<float>(ImGui::GetTime() - g_openedAt);
    float sp = util::maxv(c.animSpeed, 0.01f);
    float local = c.animSpeed <= 0.01f ? 1.f : util::clamp((since * sp - static_cast<float>(order) * 0.025f) / 0.32f, 0.f, 1.f);
    float e = util::easeOutBack(local);
    float alpha = util::clamp(local * 2.f, 0.f, 1.f) * g_openT;
    if (alpha <= 0.001f) return;
    float dy = (1.f - e) * -28.f * s - (1.f - g_openT) * 18.f * s;

    // keep it on screen
    c.winX[w] = util::clamp(c.winX[w], -width + 40.f * s, ds.x - 40.f * s);
    c.winY[w] = util::clamp(c.winY[w], 0.f, ds.y - hh);

    ImGui::SetNextWindowPos(v2(c.winX[w], c.winY[w] + dy));
    ImGui::SetNextWindowSize(v2(width, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, v2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, v2(0.f, 0.f));
    char name[40];
    std::snprintf(name, sizeof(name), "##turbowin%d", w);
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                          ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::Begin(name, nullptr, fl);
    auto* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();

    // header bar: drag to move, click to fold up / open
    ImVec2 h0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##hdr", v2(width, hh));
    bool hov = ImGui::IsItemHovered();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.f)) {
        ImVec2 d = ImGui::GetIO().MouseDelta;
        c.winX[w] += d.x;
        c.winY[w] += d.y;
        g_dragWin = w;
        g_dragMoved = true;
    }
    if (ImGui::IsItemDeactivated()) {
        if (g_dragMoved && g_dragWin == w) {
            if (c.snapWindows) {
                float g = 10.f * s;
                c.winX[w] = std::round(c.winX[w] / g) * g;
                c.winY[w] = std::round(c.winY[w] / g) * g;
            }
        } else if (hov) {
            c.winClosed[w] = !c.winClosed[w];
        }
        g_dragWin = -1;
        g_dragMoved = false;
    }
    ImU32 left = theme::col(t.accent), right = theme::col(t.accent2);
    ui::gradientRect(dl, h0, v2(h0.x + width, h0.y + hh), left, right);
    if (hov) dl->AddRectFilled(h0, v2(h0.x + width, h0.y + hh), IM_COL32(255, 255, 255, 25));
    float fs = ImGui::GetFontSize();
    ImVec2 ts = ui::textSize(kWin[w].title);
    ui::text(dl, v2(h0.x + (width - ts.x) * 0.5f, h0.y + (hh - fs) * 0.5f), theme::col(t.accentText), kWin[w].title);
    // fold arrow
    float fo = ui::anim(ImGui::GetID("##fold"), c.winClosed[w] ? 1.f : 0.f, 16.f);
    ImVec2 ac(h0.x + width - 11.f * s, h0.y + hh * 0.5f);
    float a = 4.5f * s, ang = -fo * 1.5708f;
    auto rot = [&](float x, float y) { return v2(ac.x + x * std::cos(ang) - y * std::sin(ang), ac.y + x * std::sin(ang) + y * std::cos(ang)); };
    dl->AddTriangleFilled(rot(-a, -a * 0.55f), rot(a, -a * 0.55f), rot(0.f, a * 0.65f), theme::col(t.accentText, 0.7f));

    if (!c.winClosed[w]) {
        bool panelWin = (w == WinReplay || w == WinPathfinder || w == WinRecorder || w == WinPractice);
        float maxBody = util::maxv(ds.y * (panelWin ? 0.78f : 0.9f) - hh, 80.f * s);
        ImGui::SetNextWindowSizeConstraints(v2(width, 0.f), v2(width, maxBody));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 5.f * s);
        if (ImGui::BeginChild("##body", v2(width, 0.f), ImGuiChildFlags_AutoResizeY)) {
            ImGui::Dummy(v2(1.f, 2.f * s));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, v2(4.f * s, 1.f * s));
            body(w);
            ImGui::PopStyleVar();
            ImGui::Dummy(v2(1.f, 3.f * s));
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }
    g_winH[w] = ImGui::GetWindowSize().y;
    // soft shadow under the window
    ImVec2 wsz = ImGui::GetWindowSize();
    auto* bg = ImGui::GetBackgroundDrawList();
    for (int i = 1; i <= 4; i++) {
        float o = static_cast<float>(i) * 2.f * s;
        bg->AddRectFilled(v2(wp.x - o * 0.3f, wp.y + o), v2(wp.x + wsz.x + o * 0.3f, wp.y + wsz.y + o),
                          IM_COL32(0, 0, 0, static_cast<int>(22.f * alpha)), o);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

void drawMenu() {
    auto& c = cfg();
    auto ds = ImGui::GetIO().DisplaySize;
    // dark backdrop
    auto* bg = ImGui::GetBackgroundDrawList();
    int dim = static_cast<int>(255.f * c.dim * g_openT);
    bg->AddRectFilled(v2(0, 0), ds, IM_COL32(0, 0, 0, dim));
    auto const& t = theme::live();
    ImU32 glow = theme::col(t.accent, 0.10f * g_openT), none = theme::col(t.accent, 0.f);
    bg->AddRectFilledMultiColor(v2(0, ds.y * 0.65f), ds, none, none, glow, glow);

    ui::setSearch(g_search);
    static int s_relayout = 0;  // after an automatic layout, do it once more with the real window sizes
    if (!c.layoutDone) {
        layout();
        s_relayout = 40;
    } else if (s_relayout > 0 && --s_relayout == 0 && g_dragWin < 0) {
        layout();
    }
    for (int i = 0; i < WinCount; i++) drawWindow(kOrder[i], i);

    // watermark
    auto* fg = ImGui::GetForegroundDrawList();
    char wm[64];
    std::snprintf(wm, sizeof(wm), "Turbo %s", kVersion);
    float fs = ImGui::GetFontSize() * 0.85f;
    ImVec2 ts = ui::textSize(wm, nullptr, fs);
    ui::text(fg, v2(ds.x - ts.x - 10.f, ds.y - ts.y - 8.f), theme::col(t.text, 0.35f * g_openT), wm, nullptr, fs);
}

}  // namespace

// ---------------------------------------------------------------------------

void setup() {
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    std::string path = fontPath(cfg().fontIndex);
    ImFont* font = nullptr;
    std::error_code ec;
    if (!path.empty() && std::filesystem::exists(path, ec)) font = io.Fonts->AddFontFromFileTTF(path.c_str(), 16.f);
    if (!font && cfg().fontIndex != 0) {  // that font isn't on this PC: try Segoe UI
        std::string fallback = fontPath(1);
        if (std::filesystem::exists(fallback, ec)) font = io.Fonts->AddFontFromFileTTF(fallback.c_str(), 16.f);
    }
    if (!font) font = io.Fonts->AddFontDefault();
    io.FontDefault = font;
    theme::snapToTarget();
}

void toggle() {
    g_open = !g_open;
    ui::g_capturingKey = nullptr;
    if (!g_open) {
        saveConfigIfChanged();
    } else {
        g_macrosDirty = true;
        if (g_openT <= 0.01f) g_openedAt = ImGui::GetTime();
    }
}

bool isOpen() { return g_open; }

bool handleBind(int key) {
    if (key <= 0) return false;
    auto const& binds = cfg().binds;
    if (binds.empty()) return false;
    for (auto const& r : rows()) {
        if (!r.id) continue;
        auto it = binds.find(r.id);
        if (it == binds.end() || it->second != key) continue;
        if (r.act) {
            r.act();
        } else if (r.v) {
            *r.v = !*r.v;
            if (r.changed) r.changed();
            overlay::toast(std::string(r.name) + (*r.v ? " ON" : " OFF"));
        }
        return true;
    }
    return false;
}

void draw() {
    auto& io = ImGui::GetIO();
    float dt = io.DeltaTime;
    ui::beginFrame(dt);
    theme::update(dt);
    theme::applyStyle();

    overlay::draw(dt);
    photoBar();
    savePrompt();

    float target = g_open ? 1.f : 0.f;
    float sp = cfg().animSpeed;
    if (sp <= 0.01f) g_openT = target;
    else if (g_openT < target) g_openT = util::minv(target, g_openT + dt * 7.f * sp);
    else if (g_openT > target) g_openT = util::maxv(target, g_openT - dt * 8.f * sp);

    bool inLevel = hacks::playLayer() != nullptr;
    io.MouseDrawCursor = (g_openT > 0.f || predictor::asking()) && inLevel;
    if (g_openT <= 0.f) return;

    drawMenu();

    g_saveTimer += dt;
    if (g_saveTimer > 4.f) {
        g_saveTimer = 0.f;
        saveConfigIfChanged();
    }
}

}  // namespace gui
