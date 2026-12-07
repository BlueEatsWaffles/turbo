#pragma once
#include "Config.hpp"

#include <imgui-cocos.hpp>

#include <vector>

namespace theme {

struct Preset {
    char const* name;
    ThemeColors c;
};

std::vector<Preset> const& presets();
int customIndex();                // index of the "Custom" theme (the last one)
char const* nameOf(int index);
ThemeColors const& colorsOf(int index);
ThemeColors const& live();        // the colors on screen right now (smooth fades + rainbow)

void snapToTarget();              // jump instantly (used at start)
void update(float dt);            // fade live colors towards the picked theme
void applyStyle();                // push colors/sizes into ImGui's style

Col mix(Col const& a, Col const& b, float t);
Col hsv(float h, float s, float v, float a = 1.f);
ImU32 col(Col const& c, float alpha = 1.f);   // includes current ImGui alpha
ImVec4 vec(Col const& c, float alpha = 1.f);

}  // namespace theme
