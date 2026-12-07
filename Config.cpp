#include "Config.hpp"
#include "Paths.hpp"
#include "Util.hpp"

#include <Geode/Geode.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unordered_map>

using namespace geode::prelude;

MenuConfig& cfg() {
    static MenuConfig c;
    return c;
}

namespace {

template <class V>
void visitTheme(std::string const& p, ThemeColors& t, V& v) {
    v(p + "panel", t.panel);
    v(p + "field", t.field);
    v(p + "outline", t.outline);
    v(p + "text", t.text);
    v(p + "textDim", t.textDim);
    v(p + "accent", t.accent);
    v(p + "accent2", t.accent2);
    v(p + "accentText", t.accentText);
}

template <class V>
void visitAll(MenuConfig& c, V& v) {
#define F(x) v(std::string(#x), c.x)
    // menu
    F(menuKey); F(uiScale); F(animSpeed); F(themeIndex); F(fontIndex); F(rainbowAccent); F(accentSpeed); F(dim);
    F(windowAlpha); F(tooltips); F(toasts); F(snapWindows); F(layoutDone);
    for (int i = 0; i < WinCount; i++) {
        v("win" + std::to_string(i) + ".x", c.winX[i]);
        v("win" + std::to_string(i) + ".y", c.winY[i]);
        v("win" + std::to_string(i) + ".closed", c.winClosed[i]);
    }
    // bot
    F(botMode); F(fixInterval); F(blockInputOnPlay); F(autoStopAtEnd); F(macroName); F(importOffset); F(importDir); F(frameStepper);
    F(stepKey); F(stepToggleKey);
    F(predictTiming); F(predictMargin); F(predictBudget); F(predictVerify); F(predictShow); F(predictFormat); F(predictDir);
    // player
    F(noclip); F(noclipP1); F(noclipP2); F(deathFlash); F(noclipKey); F(safeMode); F(autoSafe);
    F(customRespawn); F(respawnDelay); F(jumpHack); F(autoclicker); F(acHold); F(acRelease); F(acP2);
    F(noDeathEffect); F(noSpawnEffect); F(hidePlayer); F(noUnfocusPause); F(noNewBest);
    F(freezePlayer); F(forcePlatformer); F(noSpikes); F(noOrbRing); F(alwaysTrail);
    F(hitboxMult); F(hmPlayerW); F(hmPlayerH); F(hmHazardW); F(hmHazardH); F(hmSolidW); F(hmSolidH);
    // level
    F(hitboxes); F(hitboxOnDeath); F(hitboxTrail); F(trailLen); F(hitBorders); F(hitBordersKey); F(hbPath); F(hbPathLen);
    F(hbClicks); F(hbSolids); F(hbSpecials); F(hbBorderFill); F(hbCustom); F(hbRainbow); F(hbOnlyPlayer); F(borderWidth); F(hbFill);
    F(hbFillAlpha); F(hbHazard); F(hbSolid); F(hbSpecial); F(hbOther); F(hbPlayer); F(playerBox);
    F(rainbow); F(rainbowSpeed); F(rainbowTrail); F(noWaveTrail); F(solidWave); F(noTrail);
    F(hideAttempts); F(hidePercent); F(hideProgress); F(accuratePercent); F(percentDecimals);
    F(deathMarkers); F(clickMarkers); F(startposSwitcher); F(spPrevKey); F(spNextKey);
    F(noMirror); F(noShake); F(noGlow); F(noLightning); F(noDeathSound); F(hidePauseBtn); F(hidePauseMenu); F(ignoreEsc);
    F(confirmExit); F(practiceMusic); F(coinFinder); F(pauseDuringEnd);
    // bypass / creator
    F(unlockAll); F(textLength); F(charFilter); F(freeScroll); F(zoomBypass); F(hideGrid);
    // speed
    F(speedhack); F(speed); F(speedAudio); F(speedOnlyInLevel); F(speedKey); F(fpsBypass); F(fpsValue);
    F(lockDelta); F(slowmo); F(slowmoKey); F(slowmoSpeed);
    // labels
    F(lblFps); F(lblCps); F(lblNoclipAcc); F(lblNoclipDeaths); F(lblAttempts); F(lblBest); F(lblClock);
    F(lblTime); F(lblJumps); F(lblPlayer); F(lblBot); F(lblCheat); F(lblSpeed); F(lblCorner); F(lblLevel); F(lblDeaths);
    F(lblSession); F(lblStartpos); F(fpsGraph); F(inputDisplay); F(inputScale); F(lblScale); F(lblAlpha);
    // global
    F(noTransition); F(transitionTime); F(restartKey); F(practiceKey); F(screenshotKey); F(muteUnfocused);
    F(clipOn); F(clipKeep); F(clipKey); F(clipRes); F(clipFps); F(clipGame); F(clipMic); F(clipGameVol); F(clipMicVol);
    F(lightMode); F(lightChecked); F(autoSong); F(deleteSongs); F(noGhostTrail); F(noParticles); F(orbScale); F(perfBoost);
    F(texturePack); F(deathMap); F(ghostOn); F(ghostAlpha); F(ghostMyColors); F(ghostPractice); F(ghostRace);
    F(photoKey); F(photoScale);
    // render
    F(rEngine); F(rBQuality); F(rBFpsIdx); F(rBRealtime);
    F(ffmpegPath); F(renderDir); F(rResIdx); F(rW); F(rH); F(rFpsIdx); F(rFpsCustom); F(rEncIdx); F(rQuality); F(rRateMode); F(rBitrate);
    F(rPresetIdx); F(rExtra); F(rMusic); F(rMusicOffset); F(rAudioMode); F(rRecDelay); F(rEndPad); F(rRestart); F(rAutoWithBot); F(rCloseMenu);
#undef F
    visitTheme("custom.", c.custom, v);
}

struct Writer {
    std::string out;
    void line(std::string const& k, std::string const& val) {
        out += k;
        out += '=';
        out += val;
        out += '\n';
    }
    void operator()(std::string const& k, int& v) { line(k, std::to_string(v)); }
    void operator()(std::string const& k, float& v) {
        char b[64];
        std::snprintf(b, sizeof(b), "%.6g", v);
        line(k, b);
    }
    void operator()(std::string const& k, bool& v) { line(k, v ? "1" : "0"); }
    void operator()(std::string const& k, Col& v) {
        char b[128];
        std::snprintf(b, sizeof(b), "%.5g,%.5g,%.5g,%.5g", v.r, v.g, v.b, v.a);
        line(k, b);
    }
    template <size_t N>
    void operator()(std::string const& k, char (&v)[N]) {
        line(k, std::string(v));
    }
};

struct Reader {
    std::unordered_map<std::string, std::string> kv;
    std::string const* get(std::string const& k) const {
        auto it = kv.find(k);
        return it == kv.end() ? nullptr : &it->second;
    }
    void operator()(std::string const& k, int& v) {
        if (auto s = get(k)) v = std::atoi(s->c_str());
    }
    void operator()(std::string const& k, float& v) {
        if (auto s = get(k)) v = std::strtof(s->c_str(), nullptr);
    }
    void operator()(std::string const& k, bool& v) {
        if (auto s = get(k)) v = (*s == "1");
    }
    void operator()(std::string const& k, Col& v) {
        auto s = get(k);
        if (!s) return;
        float f[4] = {v.r, v.g, v.b, v.a};
        char const* p = s->c_str();
        for (int i = 0; i < 4; i++) {
            char* e = nullptr;
            float x = std::strtof(p, &e);
            if (e == p) break;
            f[i] = x;
            p = e;
            if (*p == ',') p++;
        }
        v = Col{f[0], f[1], f[2], f[3]};
    }
    template <size_t N>
    void operator()(std::string const& k, char (&v)[N]) {
        auto s = get(k);
        if (!s) return;
        size_t n = s->size() < N - 1 ? s->size() : N - 1;
        for (size_t i = 0; i < n; i++) v[i] = (*s)[i];
        v[n] = 0;
    }
};

std::filesystem::path configPath() { return paths::save() / "config.txt"; }

std::string serialize() {
    Writer w;
    visitAll(cfg(), w);
    // keybinds for any hack: bind.<id>=<key>
    for (auto const& [id, key] : cfg().binds)
        if (key >= 0) w.line("bind." + id, std::to_string(key));
    return w.out;
}

std::string& lastSaved() {
    static std::string s;
    return s;
}

void sanitize(MenuConfig& c) {
    using util::clamp;
    c.uiScale = clamp(c.uiScale, 0.6f, 2.0f);
    c.animSpeed = clamp(c.animSpeed, 0.f, 3.f);
    c.accentSpeed = clamp(c.accentSpeed, 0.01f, 2.f);
    c.dim = clamp(c.dim, 0.f, 0.9f);
    c.windowAlpha = clamp(c.windowAlpha, 0.3f, 1.f);
    c.themeIndex = clamp(c.themeIndex, 0, 64);
    c.fontIndex = clamp(c.fontIndex, 0, 5);
    c.clipKeep = clamp(c.clipKeep, 0, 3);
    c.ghostAlpha = clamp(c.ghostAlpha, 0.1f, 1.f);
    c.photoScale = clamp(c.photoScale, 0, 2);
    c.clipRes = clamp(c.clipRes, 0, 2);
    c.clipFps = clamp(c.clipFps, 0, 1);
    c.clipGameVol = clamp(c.clipGameVol, 0.f, 2.f);
    c.clipMicVol = clamp(c.clipMicVol, 0.f, 3.f);
    c.orbScale = clamp(c.orbScale, 0.25f, 3.f);
    c.botMode = clamp(c.botMode, 0, 1);
    c.fixInterval = clamp(c.fixInterval, 1, 240);
    c.speed = clamp(c.speed, 0.01f, 100.f);
    c.fpsValue = clamp(c.fpsValue, 15.f, 2000.f);
    c.trailLen = clamp(c.trailLen, 2, 600);
    c.percentDecimals = clamp(c.percentDecimals, 0, 6);
    c.lblCorner = clamp(c.lblCorner, 0, 3);
    c.lblScale = clamp(c.lblScale, 0.5f, 2.5f);
    c.lblAlpha = clamp(c.lblAlpha, 0.1f, 1.f);
    c.acHold = clamp(c.acHold, 1, 240);
    c.acRelease = clamp(c.acRelease, 1, 240);
    c.rW = clamp(c.rW, 128, 8192);
    c.rH = clamp(c.rH, 128, 8192);
    c.rFpsCustom = clamp(c.rFpsCustom, 10, 1000);
    c.rQuality = clamp(c.rQuality, 0, 51);
    c.rRateMode = clamp(c.rRateMode, 0, 1);
    c.rAudioMode = clamp(c.rAudioMode, 0, 1);
    c.rRecDelay = clamp(c.rRecDelay, -1.f, 1.f);
    c.hbPathLen = clamp(c.hbPathLen, 30, 4000);
    c.hbBorderFill = clamp(c.hbBorderFill, 0.f, 1.f);
    c.rBitrate = clamp(c.rBitrate, 0.5f, 1000.f);
    c.respawnDelay = clamp(c.respawnDelay, 0.f, 5.f);
    c.transitionTime = clamp(c.transitionTime, 0.f, 2.f);
    c.rEngine = clamp(c.rEngine, 0, 1);
    c.importOffset = clamp(c.importOffset, -20, 20);
    c.predictTiming = clamp(c.predictTiming, 0, 2);
    c.predictMargin = clamp(c.predictMargin, 4, 120);
    c.predictBudget = clamp(c.predictBudget, 4, 60);
    c.predictFormat = clamp(c.predictFormat, 0, 1);
    c.slowmoSpeed = clamp(c.slowmoSpeed, 0.05f, 1.f);
    c.inputScale = clamp(c.inputScale, 0.5f, 2.5f);
    for (float* f : {&c.hmPlayerW, &c.hmPlayerH, &c.hmHazardW, &c.hmHazardH, &c.hmSolidW, &c.hmSolidH})
        *f = clamp(*f, 0.05f, 10.f);
    if (c.menuKey < 8 || c.menuKey > 254) c.menuKey = 0x09;  // a broken menu key would lock you out: back to Tab
    c.rBQuality = clamp(c.rBQuality, 0, 2);
    c.rBFpsIdx = clamp(c.rBFpsIdx, 0, 4);
    c.rResIdx = clamp(c.rResIdx, 0, 6);
    c.rFpsIdx = clamp(c.rFpsIdx, 0, 7);
    c.rEncIdx = clamp(c.rEncIdx, 0, 5);
    c.rPresetIdx = clamp(c.rPresetIdx, 0, 6);
}

}  // namespace

void loadConfig() {
    std::ifstream in(configPath());
    if (!in) {
        lastSaved() = serialize();
        return;
    }
    Reader r;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        r.kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    visitAll(cfg(), r);
    cfg().binds.clear();
    for (auto const& [k, val] : r.kv) {
        if (k.rfind("bind.", 0) == 0 && k.size() > 5) {
            int key = std::atoi(val.c_str());
            if (key > 0 && key < 256) cfg().binds[k.substr(5)] = key;
        }
    }
    sanitize(cfg());
    lastSaved() = serialize();
}

void saveConfig() {
    auto data = serialize();
    std::error_code ec;
    std::filesystem::create_directories(configPath().parent_path(), ec);
    std::ofstream out(configPath(), std::ios::binary | std::ios::trunc);
    if (!out) {
        log::warn("Turbo: could not write config file");
        return;
    }
    out << data;
    lastSaved() = data;
}

void saveConfigIfChanged() {
    if (serialize() != lastSaved()) saveConfig();
}

void resetConfig() {
    cfg() = MenuConfig{};
    saveConfig();
}
