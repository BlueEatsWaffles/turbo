#pragma once
class PlayLayer;
class PlayerObject;
class GameObject;

// ---------------------------------------------------------------------------
//  The smaller Mega Hack-style hacks (Level, Player, Bypass and Creator
//  windows). Most of them are hooks in NewHacks.cpp; these are the bits the
//  main level hooks call.
// ---------------------------------------------------------------------------
namespace newhacks {

void onReset(PlayLayer* pl);        // force platformer etc.
void postUpdate(PlayLayer* pl);     // every frame in a level (pause button, trail)
bool blocksDeath(GameObject* by);   // No Spikes: this hazard can't kill you
void instantComplete();             // the "Instant Complete" button

}  // namespace newhacks
