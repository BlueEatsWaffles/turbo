#include "Overlay.hpp"
#include "Bot.hpp"
#include "Predict.hpp"
#include "Config.hpp"
#include "Ghost.hpp"
#include "Photo.hpp"
#include "Hacks.hpp"
#include "Render.hpp"
#include "Stats.hpp"
#include "Theme.hpp"
#include "StartPos.hpp"
#include "Ui.hpp"
#include "Util.hpp"

#include <Geode/Geode.hpp>

#include <cmath>
#include <cstdio>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace overlay {

namespace {

struct Toast {
    std::string msg;
    int kind = 0;
    float t = 0.f;
    float life = 3.4f;
};

std::mutex g_mx;
std::deque<Toast> g_pending;
std::deque<Toast> g_toasts;

Col kindColor(int kind) {
    switch (kind) {
        case Good: return rgb(80, 220, 120);
        case Warn: return rgb(255, 200, 60);
        case Bad: return rgb(255, 80, 80);
        default: return theme::live().accent;
    }
}

void outlinedText(ImDrawList* dl, ImVec2 p, float size, ImU32 col, ImU32 outline, char const* s) {
    float o = util::maxv(1.f, size / 14.f);
    ui::text(dl, ImVec2(p.x - o, p.y), outline, s, nullptr, size);
    ui::text(dl, ImVec2(p.x + o, p.y), outline, s, nullptr, size);
    ui::text(dl, ImVec2(p.x, p.y - o), outline, s, nullptr, size);
    ui::text(dl, ImVec2(p.x, p.y + o), outline, s, nullptr, size);
    ui::text(dl, p, col, s, nullptr, size);
}

void drawFlash(ImDrawList* dl, ImVec2 o, ImVec2 sz) {
    float f = stats::flash();
    if (f <= 0.f || !cfg().deathFlash || !cfg().noclip) return;
    float band = 70.f;
    ImU32 red = IM_COL32(255, 40, 40, static_cast<int>(170.f * f));
    ImU32 clear = IM_COL32(255, 40, 40, 0);
    dl->AddRectFilledMultiColor(o, ImVec2(o.x + sz.x, o.y + band), red, red, clear, clear);
    dl->AddRectFilledMultiColor(ImVec2(o.x, o.y + sz.y - band), ImVec2(o.x + sz.x, o.y + sz.y), clear, clear, red, red);
    dl->AddRectFilledMultiColor(o, ImVec2(o.x + band, o.y + sz.y), red, clear, clear, red);
    dl->AddRectFilledMultiColor(ImVec2(o.x + sz.x - band, o.y), ImVec2(o.x + sz.x, o.y + sz.y), clear, red, red, clear);
}

void drawLabels(ImDrawList* dl, PlayLayer* pl, ImVec2 o, ImVec2 sz) {
    auto const& c = cfg();
    std::vector<std::string> lines;
    char b[160];

    if (c.lblFps) {
        std::snprintf(b, sizeof(b), "FPS: %d", static_cast<int>(ImGui::GetIO().Framerate + 0.5f));
        lines.emplace_back(b);
    }
    if (c.lblCps) {
        std::snprintf(b, sizeof(b), "CPS: %d  (%d clicks)", stats::cps(), stats::clicks());
        lines.emplace_back(b);
    }
    if (c.lblNoclipAcc && c.noclip) {
        std::snprintf(b, sizeof(b), "Noclip: %.2f%%", stats::noclipAccuracy());
        lines.emplace_back(b);
    }
    if (c.lblNoclipDeaths && c.noclip) {
        std::snprintf(b, sizeof(b), "Noclip deaths: %d", stats::noclipDeaths());
        lines.emplace_back(b);
    }
    if (c.lblLevel && pl->m_level) {
        std::snprintf(b, sizeof(b), "%s", pl->m_level->m_levelName.c_str());
        lines.emplace_back(b);
    }
    if (c.lblDeaths) {
        std::snprintf(b, sizeof(b), "Deaths: %d", stats::sessionDeaths());
        lines.emplace_back(b);
    }
    if (c.lblSession) {
        double t = stats::sessionTime();
        int m = static_cast<int>(t / 60.0);
        std::snprintf(b, sizeof(b), "Session: %d:%02d", m, static_cast<int>(t - m * 60.0));
        lines.emplace_back(b);
    }
    if (c.lblAttempts) {
        std::snprintf(b, sizeof(b), "Attempt %d", stats::attempts());
        lines.emplace_back(b);
    }
    if (c.lblBest) {
        std::snprintf(b, sizeof(b), "Best run: %.1f%%", stats::best());
        lines.emplace_back(b);
    }
    if (c.lblTime) {
        double t = pl->m_attemptTime;
        int m = static_cast<int>(t / 60.0);
        double sec = t - m * 60.0;
        std::snprintf(b, sizeof(b), "Time: %d:%05.2f", m, sec);
        lines.emplace_back(b);
    }
    if (c.lblJumps) {
        std::snprintf(b, sizeof(b), "Jumps: %d", pl->m_jumps);
        lines.emplace_back(b);
    }
    if (c.lblClock) {
        std::time_t tt = std::time(nullptr);
        std::tm tmv = util::localTime(tt);
        std::strftime(b, sizeof(b), "%I:%M:%S %p", &tmv);
        lines.emplace_back(b);
    }
    if (c.lblSpeed && c.speedhack && std::fabs(c.speed - 1.f) > 0.001f) {
        std::snprintf(b, sizeof(b), "Speed: %.2fx", c.speed);
        lines.emplace_back(b);
    }
    if (c.frameStepper) {
        std::snprintf(b, sizeof(b), "FROZEN - press %s to step", util::keyName(c.stepKey).c_str());
        lines.emplace_back(b);
    }
    if (c.lblBot && bot::state() != bot::State::Idle) {
        uint32_t f = bot::frame(pl);
        if (bot::state() == bot::State::Record)
            std::snprintf(b, sizeof(b), "REC  frame %u  (%zu clicks)", f, bot::macro().inputs.size());
        else
            std::snprintf(b, sizeof(b), "PLAY  frame %u / %u", f, bot::lastFrame());
        lines.emplace_back(b);
    }
    if (c.lblPlayer && pl->m_player1) {
        auto p = pl->m_player1;
        std::snprintf(b, sizeof(b), "X %.1f  Y %.1f  vY %.2f  F %u", p->getPositionX(), p->getPositionY(),
                      p->m_yVelocity, pl->m_gameState.m_currentProgress);
        lines.emplace_back(b);
    }

    float size = 17.f * c.lblScale;
    float gap = 3.f * c.lblScale;
    float margin = 10.f;
    bool right = (c.lblCorner == 1 || c.lblCorner == 3);
    bool bottom = (c.lblCorner >= 2);
    ImU32 white = IM_COL32(255, 255, 255, static_cast<int>(255.f * c.lblAlpha));
    ImU32 black = IM_COL32(0, 0, 0, static_cast<int>(200.f * c.lblAlpha));

    // cheat indicator dot goes first
    int count = static_cast<int>(lines.size()) + (c.lblCheat ? 1 : 0);
    float total = count * (size + gap);
    float y = bottom ? (o.y + sz.y - margin - total) : (o.y + margin);

    if (c.lblCheat) {
        bool cheat = hacks::cheating();
        bool safe = hacks::safeActive();
        char const* label = !cheat ? "Legit" : (safe ? "Cheats on (safe mode)" : "Cheats ON");
        ImU32 dot = !cheat ? IM_COL32(80, 220, 120, 255) : (safe ? IM_COL32(255, 200, 60, 255) : IM_COL32(255, 70, 70, 255));
        ImVec2 ts = ui::textSize(label, nullptr, size);
        float r = size * 0.3f;
        float w = r * 2.f + 6.f + ts.x;
        float x = right ? (o.x + sz.x - margin - w) : (o.x + margin);
        ImVec2 cc(x + r, y + size * 0.5f);
        dl->AddCircleFilled(cc, r + 1.5f, black);
        dl->AddCircleFilled(cc, r, dot);
        outlinedText(dl, ImVec2(x + r * 2.f + 6.f, y), size, white, black, label);
        y += size + gap;
    }
    for (auto const& l : lines) {
        ImVec2 ts = ui::textSize(l.c_str(), nullptr, size);
        float x = right ? (o.x + sz.x - margin - ts.x) : (o.x + margin);
        outlinedText(dl, ImVec2(x, y), size, white, black, l.c_str());
        y += size + gap;
    }

    // FPS graph: a little line of how long each frame took
    if (c.fpsGraph) {
        float gw = 170.f * c.lblScale, gh = 42.f * c.lblScale;
        float gx = right ? (o.x + sz.x - margin - gw) : (o.x + margin);
        float gy = bottom ? (o.y + sz.y - margin - total - gh - gap) : y + gap;
        dl->AddRectFilled(ImVec2(gx, gy), ImVec2(gx + gw, gy + gh), IM_COL32(0, 0, 0, static_cast<int>(120 * c.lblAlpha)), 6.f);
        int fcount = 0, fstart = 0;
        float const* ft = stats::frameTimes(fcount, fstart);
        if (fcount > 1) {
            ImVec2 pts[120];
            for (int i = 0; i < fcount; i++) {
                float ms = ft[(fstart + i) % 120];
                float f = util::clamp(ms / 34.f, 0.f, 1.f);
                pts[i] = ImVec2(gx + gw * static_cast<float>(i) / 119.f, gy + gh - 3.f - f * (gh - 6.f));
            }
            dl->AddPolyline(pts, fcount, IM_COL32(120, 255, 160, static_cast<int>(255 * c.lblAlpha)), 0, 1.6f);
        }
        float line60 = gy + gh - 3.f - (16.7f / 34.f) * (gh - 6.f);
        dl->AddLine(ImVec2(gx, line60), ImVec2(gx + gw, line60), IM_COL32(255, 255, 255, static_cast<int>(60 * c.lblAlpha)), 1.f);
        dl->AddRect(ImVec2(gx, gy), ImVec2(gx + gw, gy + gh), black, 6.f, 0, 1.5f);
    }
}

// Ghost race: how far ahead of (or behind) your best run you are, near the top of the screen.
void drawRace(ImDrawList* dl, ImVec2 o, ImVec2 sz) {
    if (photo::active()) return;
    std::string t = ghost::raceText();
    if (t.empty()) return;
    auto const& c = cfg();
    float size = 18.f * c.lblScale;
    ImVec2 ts = ui::textSize(t.c_str(), nullptr, size);
    bool ahead = t.find("ahead") != std::string::npos || t.find("Past") != std::string::npos;
    bool behind = t.find("behind") != std::string::npos;
    ImU32 col = ahead ? IM_COL32(110, 240, 140, 255) : (behind ? IM_COL32(255, 130, 110, 255) : IM_COL32(255, 255, 255, 255));
    ImU32 black = IM_COL32(0, 0, 0, 200);
    outlinedText(dl, ImVec2(o.x + (sz.x - ts.x) * 0.5f, o.y + sz.y * 0.085f), size, col, black, t.c_str());
}

// Two boxes that light up while you hold the button (great for showcases).
void drawInputs(ImDrawList* dl, ImVec2 o, ImVec2 sz) {
    auto const& c = cfg();
    if (!c.inputDisplay) return;
    auto const& t = theme::live();
    float k = c.inputScale;
    float bw = 62.f * k, bh = 46.f * k, gap = 10.f * k, margin = 14.f;
    bool showP2 = stats::usedP2();
    int n = showP2 ? 2 : 1;
    float total = bw * n + gap * static_cast<float>(n - 1);
    float x0 = c.lblCorner == 2 ? (o.x + (sz.x - total) * 0.5f) : (o.x + margin);
    float y0 = o.y + sz.y - margin - bh - 6.f;
    for (int i = 0; i < n; i++) {
        bool h = stats::held(i);
        float p = ui::anim(0x1A9B00u + static_cast<ImGuiID>(i), h ? 1.f : 0.f, 30.f);
        float x = x0 + static_cast<float>(i) * (bw + gap);
        ImVec2 a(x, y0 + 2.f * k * p), b(x + bw, y0 + bh);
        dl->AddRectFilled(ImVec2(a.x + 2.f, a.y + 3.f), ImVec2(b.x + 2.f, b.y + 3.f), IM_COL32(0, 0, 0, 110), 3.f * k);
        dl->AddRectFilled(a, b, theme::col(t.panel), 3.f * k);
        if (p > 0.01f) ui::gradientRect(dl, a, b, theme::col(t.accent, p), theme::col(t.accent2, p));
        dl->AddRect(a, b, theme::col(t.accent, 0.6f), 3.f * k, 0, 1.5f);
        char const* label = i == 0 ? "P1" : "P2";
        ImVec2 ts = ui::textSize(label, nullptr, 18.f * k);
        ui::text(dl, ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f),
                 theme::col(theme::mix(t.text, t.accentText, p)), label, nullptr, 18.f * k);
    }
}

// StartPos switcher: "< Start pos 2 / 5 >" at the bottom of the screen.
void drawStartPos(ImDrawList* dl, ImVec2 o, ImVec2 sz) {
    auto const& c = cfg();
    if (!c.startposSwitcher || !c.lblStartpos) return;
    int n = startpos::count();
    if (n <= 0) return;
    int i = startpos::index();
    char b[64];
    if (i == 0) std::snprintf(b, sizeof(b), "Level start  (0 / %d)", n);
    else std::snprintf(b, sizeof(b), "Start pos %d / %d", i, n);
    float recent = startpos::shownFor();
    float a = recent < 2.f ? 1.f : util::clamp(1.f - (recent - 2.f) / 0.6f, 0.35f, 1.f);
    float size = 18.f * c.lblScale;
    ImVec2 ts = ui::textSize(b, nullptr, size);
    float cx = o.x + sz.x * 0.5f, y = o.y + sz.y - size - 16.f;
    ImU32 white = IM_COL32(255, 255, 255, static_cast<int>(255 * a * c.lblAlpha));
    ImU32 black = IM_COL32(0, 0, 0, static_cast<int>(200 * a * c.lblAlpha));
    outlinedText(dl, ImVec2(cx - ts.x * 0.5f, y), size, white, black, b);
    auto const& t = theme::live();
    float ar = size * 0.38f, ay = y + size * 0.5f;
    float lx = cx - ts.x * 0.5f - 16.f, rx = cx + ts.x * 0.5f + 16.f;
    ImU32 ac = theme::col(t.accent, a);
    dl->AddTriangleFilled(ImVec2(lx - ar, ay), ImVec2(lx + ar * 0.6f, ay - ar), ImVec2(lx + ar * 0.6f, ay + ar), ac);
    dl->AddTriangleFilled(ImVec2(rx + ar, ay), ImVec2(rx - ar * 0.6f, ay - ar), ImVec2(rx - ar * 0.6f, ay + ar), ac);
}

// Coin Finder: a line from you to every coin that's still in the level.
void drawCoins(ImDrawList* dl, PlayLayer* pl, ImVec2 o, ImVec2 sz) {
    if (!cfg().coinFinder || !pl->m_coinArray || !pl->m_player1) return;
    auto win = CCDirector::sharedDirector()->getWinSize();
    if (win.width <= 0.f || win.height <= 0.f) return;
    float kx = sz.x / win.width, ky = sz.y / win.height;
    auto toScreen = [&](CCNode* n) {
        CCPoint w = n->getParent() ? n->getParent()->convertToWorldSpace(n->getPosition()) : n->getPosition();
        return ImVec2(o.x + w.x * kx, o.y + (win.height - w.y) * ky);
    };
    ImVec2 me = toScreen(pl->m_player1);
    auto arr = pl->m_coinArray;
    for (unsigned i = 0; i < arr->count(); i++) {
        auto coin = static_cast<GameObject*>(arr->objectAtIndex(i));
        if (!coin || !coin->getParent() || coin->m_isDisabled || coin->m_isDisabled2) continue;
        ImVec2 p = toScreen(coin);
        bool gold = coin->m_objectType == GameObjectType::SecretCoin;
        ImU32 col = gold ? IM_COL32(255, 215, 60, 220) : IM_COL32(200, 225, 255, 220);
        dl->AddLine(me, p, IM_COL32(0, 0, 0, 120), 4.f);
        dl->AddLine(me, p, col, 2.f);
        dl->AddCircle(p, 14.f, col, 0, 2.f);
    }
}

// The "Pathfinder is thinking" card at the top of the screen.
void drawPredict(ImDrawList* dl, ImVec2 o, ImVec2 sz) {
    if (!predictor::active()) return;
    auto const& t = theme::live();
    auto st = predictor::stats();
    float w = util::minv(520.f, sz.x - 40.f), h = 92.f;
    ImVec2 a(o.x + (sz.x - w) * 0.5f, o.y + 18.f), b(a.x + w, a.y + h);
    dl->AddRectFilled(ImVec2(a.x + 3, a.y + 5), ImVec2(b.x + 3, b.y + 5), IM_COL32(0, 0, 0, 110), 3.f);
    dl->AddRectFilled(a, b, theme::col(t.panel, 1.f), 3.f);
    ui::gradientRect(dl, a, ImVec2(b.x, a.y + 4.f), theme::col(t.accent), theme::col(t.accent2));
    float time = static_cast<float>(ImGui::GetTime());
    bool checking = predictor::phase() == predict::Phase::Verifying;
    std::string title = checking ? "Pathfinder: double-checking" : "Pathfinder is thinking";
    int dots = static_cast<int>(time * 3.f) % 4;
    title.append(static_cast<size_t>(dots), '.');
    ui::text(dl, ImVec2(a.x + 16, a.y + 12), theme::col(t.text), title.c_str(), nullptr, 19.f);
    float pct = predictor::percentDone() / 100.f;
    float shown = util::clamp(ui::anim(0x9AED1C8u, pct, 8.f), 0.f, 1.f);
    ImVec2 p0(a.x + 16, a.y + 40), p1(b.x - 16, a.y + 58);
    dl->AddRectFilled(p0, p1, theme::col(t.field), 2.f);
    if (shown > 0.005f) {
        ImVec2 f1(p0.x + (p1.x - p0.x) * shown, p1.y);
        ui::gradientRect(dl, p0, f1, theme::col(t.accent), theme::col(t.accent2));
        ui::hatch(dl, p0, f1, IM_COL32(255, 255, 255, 40), 12.f, 3.f);
    }
    char buf[200];
    std::snprintf(buf, sizeof(buf), "%.1f%%   -   %lld clicks planned   -   %lld backtracks   -   %.0fs",
                  static_cast<double>(predictor::percentDone()), st.decisions, st.backtracks, predictor::elapsed());
    ui::text(dl, ImVec2(a.x + 16, a.y + 66), theme::col(t.textDim), buf, nullptr, 14.f);
}

void badge(ImDrawList* dl, ImVec2 o, ImVec2 sz, char const* txt, ImU32 dot) {
    auto const& t = theme::live();
    float size = 16.f;
    ImVec2 ts = ui::textSize(txt, nullptr, size);
    float w = ts.x + 40.f, h = size + 14.f;
    ImVec2 a(o.x + (sz.x - w) * 0.5f, o.y + 12.f), z(a.x + w, a.y + h);
    dl->AddRectFilled(ImVec2(a.x + 2, a.y + 3), ImVec2(z.x + 2, z.y + 3), IM_COL32(0, 0, 0, 110), 3.f);
    dl->AddRectFilled(a, z, theme::col(t.panel, 1.f), 3.f);
    dl->AddRectFilled(a, ImVec2(a.x + 3.f, z.y), theme::col(t.accent));
    float blink = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 6.f);
    ImVec4 dc = ImGui::ColorConvertU32ToFloat4(dot);
    dc.w = (120.f + 135.f * blink) / 255.f;
    dl->AddCircleFilled(ImVec2(a.x + 17.f, (a.y + z.y) * 0.5f), 5.5f, ImGui::ColorConvertFloat4ToU32(dc));
    ui::text(dl, ImVec2(a.x + 29.f, a.y + 7.f), theme::col(t.text), txt, nullptr, size);
}

void drawRenderBadge(ImDrawList* dl, ImVec2 o, ImVec2 sz) {
    if (!render::active() && !render::audioPassActive()) return;
    char b[128];
    if (render::audioPassActive()) {
        double ps = render::audioPassSeconds();
        int pm = static_cast<int>(ps / 60.0);
        std::snprintf(b, sizeof(b), "REC SOUND  %d:%04.1f   don't touch anything", pm, ps - pm * 60.0);
        badge(dl, o, sz, b, IM_COL32(80, 200, 255, 255));
        return;
    }
    double vs = render::videoSeconds();
    int m = static_cast<int>(vs / 60.0);
    std::snprintf(b, sizeof(b), "REC  %d:%05.2f   %d frames", m, vs - m * 60.0, render::frames());
    badge(dl, o, sz, b, IM_COL32(255, 60, 60, 255));
}

void drawToasts(ImDrawList* dl, float dt, ImVec2 o, ImVec2 sz) {
    auto const& t = theme::live();
    float size = 15.f;
    float y = o.y + sz.y - 18.f;
    for (int i = static_cast<int>(g_toasts.size()) - 1; i >= 0; --i) {
        Toast& ts = g_toasts[static_cast<size_t>(i)];
        ts.t += dt;
        float in = util::easeOutCubic(ts.t / 0.3f);
        float out = ts.t > ts.life ? util::clamp((ts.t - ts.life) / 0.3f, 0.f, 1.f) : 0.f;
        float a = (1.f - out) * util::clamp(ts.t / 0.12f, 0.f, 1.f);
        if (a <= 0.f) continue;
        ImVec2 txt = ui::textSize(ts.msg.c_str(), nullptr, size);
        float w = util::minv(txt.x + 34.f, sz.x * 0.6f);
        float h = size + 20.f;
        float x = o.x + sz.x - 18.f - w + (1.f - in) * (w + 40.f) + out * 30.f;
        y -= (h + 8.f) * (1.f - out * 0.6f);
        ImVec2 p0(x, y), p1(x + w, y + h);
        Col kc = kindColor(ts.kind);
        dl->AddRectFilled(ImVec2(p0.x + 2, p0.y + 4), ImVec2(p1.x + 2, p1.y + 4), IM_COL32(0, 0, 0, static_cast<int>(110 * a)), 3.f);
        dl->AddRectFilled(p0, p1, theme::col(t.panel, a), 3.f);
        dl->AddRectFilled(p0, ImVec2(p0.x + 4.f, p1.y), theme::col(kc, a));
        // how long it stays: a thin line along the bottom
        float life = util::clamp(1.f - ts.t / ts.life, 0.f, 1.f);
        dl->AddRectFilled(ImVec2(p0.x + 4.f, p1.y - 2.f), ImVec2(p0.x + 4.f + (w - 4.f) * life, p1.y), theme::col(kc, 0.6f * a));
        dl->PushClipRect(p0, ImVec2(p1.x - 6.f, p1.y), true);
        ui::text(dl, ImVec2(p0.x + 16.f, p0.y + 10.f), theme::col(t.text, a), ts.msg.c_str(), nullptr, size);
        dl->PopClipRect();
    }
    while (!g_toasts.empty() && g_toasts.front().t > g_toasts.front().life + 0.4f) g_toasts.pop_front();
}

}  // namespace

void toast(std::string msg, int kind) {
    std::lock_guard<std::mutex> lock(g_mx);
    Toast t;
    t.msg = std::move(msg);
    t.kind = kind;
    g_pending.push_back(std::move(t));
}

void draw(float dt) {
    {
        std::lock_guard<std::mutex> lock(g_mx);
        while (!g_pending.empty()) {
            if (cfg().toasts || g_pending.front().kind == Bad) g_toasts.push_back(std::move(g_pending.front()));
            g_pending.pop_front();
        }
    }
    while (g_toasts.size() > 5) g_toasts.pop_front();

    auto* dl = ImGui::GetForegroundDrawList();
    auto* vp = ImGui::GetMainViewport();
    ImVec2 o = vp->Pos, sz = vp->Size;

    if (auto pl = hacks::playLayer()) {
        drawFlash(dl, o, sz);
        drawLabels(dl, pl, o, sz);
        drawRace(dl, o, sz);
        drawInputs(dl, o, sz);
        drawPredict(dl, o, sz);
        drawStartPos(dl, o, sz);
        drawCoins(dl, pl, o, sz);
    }
    drawRenderBadge(dl, o, sz);
    drawToasts(dl, dt, o, sz);
}

}  // namespace overlay
