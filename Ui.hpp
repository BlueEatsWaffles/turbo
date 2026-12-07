#pragma once
#include "Config.hpp"

#include <imgui-cocos.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

// ---------------------------------------------------------------------------
//  Turbo's widgets: flat dark rows, bright accent, quick smooth animations.
// ---------------------------------------------------------------------------
namespace ui {

extern int* g_capturingKey;  // set while a keybind box is waiting for a key

float sc();     // UI scale
float rowH();   // height of one hack row
float dt();
void beginFrame(float dt);

// Smoothly moves a stored value toward `target` and returns it.
float anim(ImGuiID id, float target, float speed = 12.f);
void animSet(ImGuiID id, float value);
// Springy version (a tiny overshoot, then settles).
float spring(ImGuiID id, float target, float stiffness = 190.f, float damping = 14.f);
void springSet(ImGuiID id, float value);

// --- search ------------------------------------------------------------------
void setSearch(char const* text);   // "" = no search
bool searching();
bool matches(char const* label);     // the label has the search word in it

// --- drawing helpers -------------------------------------------------------
char const* labelEnd(char const* s);
void text(ImDrawList* dl, ImVec2 p, ImU32 col, char const* s, char const* e = nullptr, float size = 0.f);
ImVec2 textSize(char const* s, char const* e = nullptr, float size = 0.f);
void sketchRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thick, float rounding, uint32_t seed = 0);  // plain outline
void checkMark(ImDrawList* dl, ImVec2 center, float size, ImU32 col, float thick, float progress = 1.f);
void crossMark(ImDrawList* dl, ImVec2 center, float size, ImU32 col, float thick);
void hatch(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float spacing, float thick, uint32_t seed = 0);
void gradientRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 left, ImU32 right);
void logo(ImDrawList* dl, ImVec2 center, float size, float alpha = 1.f);   // the Turbo logo, drawn with shapes

// --- hack rows (the main thing in every window) ------------------------------
// One row: click = on/off. Right-click (or the little corner arrow) opens `options`.
// `id` is used for keybinds (Bind in the options) - pass nullptr for no keybind.
bool hack(char const* id, char const* label, bool* v, char const* tip = nullptr,
          std::function<void()> const& options = {});
// A row that does something once when clicked (no on/off).
bool action(char const* label, char const* tip = nullptr);
// The "Keybind" line shown at the bottom of a hack's options.
void bindRow(char const* id);
std::string bindText(char const* id);  // "[F5]" or ""

// --- widgets -----------------------------------------------------------------
void section(char const* title);
void spacing(float h = 4.f);
bool toggle(char const* label, bool* v, char const* tip = nullptr);  // small checkbox line
bool sliderFloat(char const* label, float* v, float mn, float mx, char const* fmt = "%.2f", char const* tip = nullptr);
bool sliderInt(char const* label, int* v, int mn, int mx, char const* tip = nullptr);
bool inputFloat(char const* label, float* v, float mn, float mx, char const* fmt = "%.3f");  // type an exact number
bool button(char const* label, ImVec2 size = ImVec2(0, 0), bool highlight = false);
bool keybind(char const* label, int* key);
bool combo(char const* label, int* idx, char const* const* items, int count, char const* tip = nullptr);
bool segmented(char const* id, int* v, char const* const* items, int count);
bool colorEdit(char const* label, Col* c);
bool inputText(char const* label, char* buf, size_t size, char const* hint = nullptr, bool password = false);
void note(char const* text);
// level: 2 = good (green tick), 1 = optional/missing (yellow), 0 = required/missing (red cross)
void status(int level, char const* label, char const* detail);

// Sub-options under a toggle (indented). Always call subEnd() if subBegin() returned true.
bool subBegin(char const* id, bool open);
void subEnd();

// Kept for the ported panels: rows don't slide in here, so this is always 1.
float rowEnter(float* slideX = nullptr);

}  // namespace ui
