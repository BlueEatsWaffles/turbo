#pragma once

namespace gui {

void setup();              // ImGui ready: load fonts
void draw();               // every frame
void toggle();             // open / close the menu
bool isOpen();
bool handleBind(int key);  // a key was pressed: toggles any hack bound to it (true = used)

}  // namespace gui
