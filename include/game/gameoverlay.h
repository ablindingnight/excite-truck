#ifndef GAME_GAMEOVERLAY_H
#define GAME_GAMEOVERLAY_H
// Base interface for full-screen and per-player HUD overlays (used by overlay; racingoverlay.h derives
// RacingOverlay from it).
#include "game/common.h"

// Camera: common.h's ValMatrix.
class GameOverlay {
public:
    // Performs no shared cleanup when a derived overlay is deleted. Leave and Detach are separate calls.
    virtual ~GameOverlay(void) {}
    // Does no setup for a reused results overlay. The retained overlay pointer stays null in this build.
    virtual void Attach(void) {}                                          // 0xC
    // Releases nothing on the unused path that would keep the results overlay across races.
    virtual void Detach(void) {}                                          // 0x10
    // Performs no entry work when a player switches to this overlay.
    virtual void Enter(void) {}                                           // 0x14
    // Does no cleanup when the player switches away from the current overlay.
    virtual void Leave(void) {}                                           // 0x18
    // Preserves the overlay's state during a race reset unless the overlay overrides this method.
    virtual void Reset(void) {}                                           // 0x1C
    // Keeps the current camera for both the viewport draw and the later per-player pass.
    virtual void ChooseCamera(void) {}                                    // 0x20
    virtual void Draw(void) = 0;                                          // 0x24
    // Selects the player's view rectangle and permits Draw for each player outside race state 3.
    virtual int IsFullScreen(void) { return 0; }                          // 0x28
    // Adds nothing in the full-screen pass for each player. Race state 3 skips the call.
    virtual void DrawPlayer(int player) {}                                // 0x2C
    // Leaves the event unhandled for every player, type and key.
    virtual int HandleKey(int player, u32 type, int key) { return 0; }   // 0x30
    // Supplies the literal "<unknown>" for an unnamed overlay. No game code queries this slot.
    virtual const char* GetName(void) { return "<unknown>"; }            // 0x34
};

#endif
