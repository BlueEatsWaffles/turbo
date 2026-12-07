#pragma once
class PlayLayer;

// ---------------------------------------------------------------------------
//  StartPos switcher: jump between the level's start positions with the
//  arrow keys (or the buttons at the bottom of the screen).
//  0 = the real start of the level.
// ---------------------------------------------------------------------------
namespace startpos {

int count();             // start positions in this level (not counting the real start)
int index();             // 0 = real start, 1..count() = a start position
void step(int dir);      // -1 = back, +1 = forward (wraps around)
void go(int idx);
float shownFor();        // seconds since the last switch (for the label)

}  // namespace startpos
