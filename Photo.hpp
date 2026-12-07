#pragma once
#include <string>

// ---------------------------------------------------------------------------
//  Photo mode: freezes the level, hides the game's buttons and bars, lets you
//  zoom in and move around the picture, and
//  saves a big picture (up to 4x your screen) to Turbo's "photos" folder.
//  The camera only moves inside what was already on screen, so it can't be
//  used to peek at what's coming.
// ---------------------------------------------------------------------------
namespace photo {

bool active();
void toggle();                    // the photo key / menu button
void leave();
bool key(int key, bool down, bool repeat);  // keys while in photo mode (true = we used it)
void tick(float dt);              // moves the camera
void save();                      // saves a photo now
void resetView();
void onLevelGone();               // the level closed: forget everything

// for the photo bar
float* zoomTarget();              // 1..4
int* style();                     // (unused in Turbo)
bool* keepStyle();                // keep the picked style after leaving
bool barHidden();
void setBarHidden(bool hidden);
bool saving();                    // a photo is being saved in the background
std::string folder();

}  // namespace photo
