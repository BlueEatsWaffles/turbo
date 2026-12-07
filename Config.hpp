#pragma once
#include <map>
#include <string>

// ---------------------------------------------------------------------------
//  Every setting of Turbo lives here. Saved to <mod save dir>/config.txt
// ---------------------------------------------------------------------------

struct Col {
    float r = 1.f, g = 1.f, b = 1.f, a = 1.f;
};

inline Col rgb(int r, int g, int b, float a = 1.f) {
    return Col{r / 255.f, g / 255.f, b / 255.f, a};
}

// Colors of the menu. Windows are dark boxes with a bright header bar.
struct ThemeColors {
    Col panel;       // window background
    Col field;       // rows / boxes / inputs
    Col outline;     // thin borders, shadows
    Col text;        // text of things that are ON
    Col textDim;     // text of things that are OFF, hints
    Col accent;      // header bar, ON bars, slider fill
    Col accent2;     // second header color (the header fades from accent to accent2)
    Col accentText;  // text drawn on top of the accent
};

// The default look: dark grey windows, orange header with a hot pink fade.
inline ThemeColors turboColors() {
    ThemeColors t;
    t.panel = rgb(32, 32, 36, 0.97f);
    t.field = rgb(22, 22, 25);
    t.outline = rgb(0, 0, 0);
    t.text = rgb(255, 255, 255);
    t.textDim = rgb(128, 128, 136);
    t.accent = rgb(255, 122, 26);
    t.accent2 = rgb(255, 61, 110);
    t.accentText = rgb(20, 14, 10);
    return t;
}

// The windows of the menu (each one is a box you can drag around).
enum Win {
    WinTurbo = 0,  // logo + search
    WinGlobal,
    WinLevel,
    WinPlayer,
    WinBypass,
    WinCreator,
    WinSpeed,
    WinLabels,
    WinShortcuts,
    WinReplay,
    WinPathfinder,
    WinRecorder,
    WinTurboPlus,
    WinPractice,
    WinInterface,
    WinCount
};

struct MenuConfig {
    // ---- menu & look -----------------------------------------------------
    int menuKey = 0x09;  // Tab
    float uiScale = 1.0f;
    float animSpeed = 1.0f;
    int themeIndex = 0;
    int fontIndex = 1;
    bool rainbowAccent = false;   // the header color slowly goes through the rainbow
    float accentSpeed = 0.15f;    // how fast
    float dim = 0.45f;            // how dark the game gets behind the menu
    float windowAlpha = 0.97f;
    bool tooltips = true;         // show what a hack does when you hover it
    bool toasts = true;
    bool snapWindows = true;      // windows snap to a grid when you drop them
    ThemeColors custom = turboColors();
    // where every window is (0,0 = not placed yet -> automatic layout)
    float winX[WinCount] = {};
    float winY[WinCount] = {};
    bool winClosed[WinCount] = {};  // folded up (only the header shows)
    bool layoutDone = false;
    // keybinds for any hack: hack id -> key
    std::map<std::string, int> binds;

    // ---- bot --------------------------------------------------------------
    int botMode = 1;  // 0 = macro (clicks only), 1 = replay (clicks + frame fixes)
    int fixInterval = 1;
    bool blockInputOnPlay = true;
    bool autoStopAtEnd = true;
    char macroName[64] = "my-macro";
    int importOffset = 0;        // move imported clicks earlier/later (ticks)
    char importDir[512] = "";    // extra folder to look for other bots' macros
    char importSearch[64] = "";
    bool frameStepper = false;
    int stepKey = 'C';
    int stepToggleKey = -1;

    // ---- pathfinder (the bot that beats levels by itself) ------------------
    int predictTiming = 1;       // 0 early, 1 normal, 2 late
    int predictMargin = 24;      // safety margin after a click (ticks)
    int predictBudget = 14;      // thinking time per frame (ms)
    bool predictVerify = true;   // double-check from the start
    bool predictShow = true;     // show the bot's progress in the level
    int predictFormat = 0;       // 0 = .gdr (other bots), 1 = .tbm (this menu)
    char predictDir[512] = "";   // "save to folder"
    char predictName[128] = "";

    // ---- player -----------------------------------------------------------
    bool noclip = false;
    bool noclipP1 = true;
    bool noclipP2 = true;
    bool deathFlash = true;
    int noclipKey = -1;
    bool safeMode = false;
    bool autoSafe = true;
    bool customRespawn = false;
    float respawnDelay = 0.f;
    bool jumpHack = false;
    bool autoclicker = false;
    int acHold = 2;
    int acRelease = 2;
    bool acP2 = false;
    bool noDeathEffect = false;
    bool noSpawnEffect = false;
    bool hidePlayer = false;
    bool noUnfocusPause = false;
    bool noNewBest = false;
    bool freezePlayer = false;    // the player stops moving
    bool forcePlatformer = false; // every level is a platformer level
    bool noSpikes = false;        // spikes and saws can't kill you
    bool noOrbRing = false;       // no ring when you hit an orb
    bool alwaysTrail = false;     // the trail is always on
    // hitbox multiplier: make hitboxes bigger or smaller (1 = normal)
    bool hitboxMult = false;
    float hmPlayerW = 1.f, hmPlayerH = 1.f;
    float hmHazardW = 1.f, hmHazardH = 1.f;
    float hmSolidW = 1.f, hmSolidH = 1.f;

    // ---- level ------------------------------------------------------------
    bool hitboxes = false;
    bool hitboxOnDeath = false;
    bool hitboxTrail = false;
    int trailLen = 60;
    bool hitBorders = false;     // player = dot, obstacles grow by the player's size
    int hitBordersKey = -1;
    bool hbPath = true;          // hit borders: line where the dot went
    int hbPathLen = 720;         // how long that line is (ticks)
    bool hbClicks = true;        // hit borders: rings where you clicked
    bool hbSolids = true;        // hit borders: blocks too (blue)
    bool hbSpecials = true;      // hit borders: orbs, pads, portals too (green)
    float hbBorderFill = 0.35f;  // hit borders: how see-through the filled shapes are
    bool hbCustom = false;       // custom colors for the normal hitboxes
    bool hbRainbow = false;
    bool hbOnlyPlayer = false;
    float borderWidth = 0.6f;
    bool hbFill = false;
    float hbFillAlpha = 0.25f;
    Col hbHazard = rgb(255, 70, 70);
    Col hbSolid = rgb(80, 150, 255);
    Col hbSpecial = rgb(90, 255, 120);
    Col hbOther = rgb(255, 255, 255);
    Col hbPlayer = rgb(255, 215, 60);
    bool playerBox = true;
    bool rainbow = false;
    float rainbowSpeed = 0.5f;
    bool rainbowTrail = true;
    bool noWaveTrail = false;
    bool solidWave = false;
    bool noTrail = false;
    bool hideAttempts = false;
    bool hidePercent = false;
    bool hideProgress = false;
    bool accuratePercent = false;
    int percentDecimals = 2;
    bool deathMarkers = false;
    bool clickMarkers = false;
    bool startposSwitcher = true;  // switch start positions with the arrow keys
    int spPrevKey = 0x25;          // Left arrow
    int spNextKey = 0x27;          // Right arrow
    bool noMirror = false;
    bool noShake = false;
    bool noGlow = false;
    bool noLightning = false;      // no lightning when you go through a portal
    bool noDeathSound = false;
    bool hidePauseBtn = false;
    bool hidePauseMenu = false;
    bool ignoreEsc = false;
    bool confirmExit = false;
    bool practiceMusic = false;    // the song keeps playing normally in practice mode
    bool coinFinder = false;       // lines from you to the coins
    bool pauseDuringEnd = false;   // you can pause while the level complete animation plays

    // ---- bypass / creator ---------------------------------------------------
    bool unlockAll = false;
    bool textLength = false;       // type as much as you want in text boxes
    bool charFilter = false;       // type any letter or symbol in text boxes
    bool freeScroll = false;       // move anywhere in the editor
    bool zoomBypass = false;       // zoom in and out further in the editor
    bool hideGrid = false;         // no grid in the editor

    // ---- speed ------------------------------------------------------------
    bool speedhack = false;
    float speed = 1.f;
    bool speedAudio = true;
    bool speedOnlyInLevel = false;
    int speedKey = -1;
    bool fpsBypass = false;
    float fpsValue = 240.f;
    bool lockDelta = false;
    bool slowmo = false;        // hold a key for slow motion
    int slowmoKey = 0x10;       // Shift
    float slowmoSpeed = 0.3f;

    // ---- labels -----------------------------------------------------------
    bool lblFps = true;
    bool lblCps = false;
    bool lblNoclipAcc = true;
    bool lblNoclipDeaths = false;
    bool lblAttempts = false;
    bool lblBest = false;
    bool lblClock = false;
    bool lblTime = false;
    bool lblJumps = false;
    bool lblPlayer = false;
    bool lblBot = true;
    bool lblCheat = true;
    bool lblSpeed = true;
    bool lblLevel = false;
    bool lblDeaths = false;
    bool lblSession = false;
    bool lblStartpos = true;     // "Start pos 2 / 5" while switching
    bool fpsGraph = false;
    bool inputDisplay = false;
    float inputScale = 1.0f;
    int lblCorner = 0;
    float lblScale = 1.f;
    float lblAlpha = 0.9f;

    // ---- global -----------------------------------------------------------
    bool noTransition = false;
    float transitionTime = 0.f;  // fade time when No Transition is on (0 = instant)
    int restartKey = 'R';
    int practiceKey = -1;
    int screenshotKey = 0x78;   // F9
    bool muteUnfocused = false;
    // instant replay: records in the background, the clip key saves the last bit as a video
    bool clipOn = false;
    int clipKeep = 2;           // 0 = 30 s, 1 = 1 min, 2 = 2 min, 3 = 5 min
    int clipKey = 0x7A;         // F11
    int clipRes = 1;            // 0 = 480p, 1 = 720p, 2 = 1080p
    int clipFps = 0;            // 0 = 30 FPS, 1 = 60 FPS
    bool clipGame = true;       // the game's sound
    bool clipMic = false;       // your microphone
    float clipGameVol = 1.f;
    float clipMicVol = 1.f;
    bool lightMode = false;     // lighter on slower PCs
    bool lightChecked = false;
    bool autoSong = false;      // opening a level downloads its song
    bool deleteSongs = false;   // leaving a level deletes its downloaded song (saves space)
    bool noGhostTrail = false;
    bool noParticles = false;   // in levels
    float orbScale = 1.f;       // orb size (not 1 = counts as a hack)
    bool perfBoost = false;     // the game gets priority + smoother timer
    char texturePack[128] = ""; // folder name in "texture packs" ("" = none)
    // practice: death map, ghost race (the coach is always counting)
    bool deathMap = true;
    bool ghostOn = false;
    float ghostAlpha = 0.45f;
    bool ghostMyColors = true;
    bool ghostPractice = true;
    bool ghostRace = true;
    // photo mode
    int photoKey = 0x79;        // F10
    int photoScale = 1;         // 0 = screen size, 1 = 2x, 2 = 4x

    // ---- render (video maker) --------------------------------------------
    int rEngine = 0;          // 0 = FFmpeg (best, needs install), 1 = built-in (fast, worse)
    int rBQuality = 1;
    int rBFpsIdx = 1;
    bool rBRealtime = true;
    char ffmpegPath[512] = "";
    char renderDir[512] = "";
    int rResIdx = 1;
    int rW = 1920;
    int rH = 1080;
    int rFpsIdx = 1;
    int rFpsCustom = 90;
    int rEncIdx = 0;
    int rQuality = 18;
    int rRateMode = 0;
    float rBitrate = 12.f;
    int rPresetIdx = 3;
    char rExtra[256] = "";
    bool rMusic = true;
    float rMusicOffset = 0.f;
    int rAudioMode = 0;
    float rRecDelay = 0.f;
    float rEndPad = 3.f;
    bool rRestart = true;
    bool rAutoWithBot = false;
    bool rCloseMenu = true;
};

MenuConfig& cfg();
void loadConfig();
void saveConfig();
void saveConfigIfChanged();
void resetConfig();
