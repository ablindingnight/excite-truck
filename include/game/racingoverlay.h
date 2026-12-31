#ifndef GAME_RACINGOVERLAY_H
#define GAME_RACINGOVERLAY_H
// The in-race HUD overlay (racing.cpp; overlay.cpp creates one per player).
#include "game/common.h"
#include "game/gameoverlay.h"

struct gArtSet;
class TrackMap;
class ILayout;

// Per-player race overlay kept in gOverlaySet. Tracks speed and engine RPM
// and holds the map, layout and art for the racing display.
class RacingOverlay : public GameOverlay {
public:
    RacingOverlay(int player);
    virtual ~RacingOverlay(void);
    virtual void Enter(void);
    virtual void Reset(void);
    virtual void ChooseCamera(void);
    virtual void Draw(void);
    // Unused key handler. Every event selects the arena overlay, and no arena master sets flag 4 to pass keys here.
    virtual int HandleKey(int player, u32 type, int key) { return 0; }
    // Supplies the fixed name "RacingOverlay" for a query no game code makes.
    virtual const char* GetName(void) { return "RacingOverlay"; }

    void DrawTimerBox(f32 offScreen, const char* title, int showLaps, const char* label1, f32 time1,
                      const char* label2, f32 time2);
    void UpdateSpeed(void);
    void DrawLapInfo(void);
    void DrawTimedLap(void);
    int IsTimedLap(void);
    int ShowLapInfo(void);
    void UpdateLapInfo(void);
    int DrawWarnings(void);
    void DrawMarker(f32 t, int index, f32 x, f32 y, f32 w, f32 h);
    void DrawProgress(void);
    void DrawStandings(void);
    void DrawScore(void);
    void DrawNeedle(f32 x, f32 y, f32 len, f32 width, f32 angle);
    void DrawHeat(void);
    int DrawTryAgain(void);


    s32 player;  // offset 0x4: which player's view this overlay draws
    u8 useStartCamera;  // offset 0x8: picks which time window ChooseCamera uses; only ever 0 (the constructor)
    f32 engine_rpm;    // offset 0xC: copy of the truck's engine rpm, set by UpdateSpeed
    f32 speed;   // offset 0x10: truck ground speed eased toward the real value by UpdateSpeed
    // Always 6 after reset. Speed smoothing uses the truck speed directly and never reads this word.
    s32 unk14;   // offset 0x14
    s32 view;    // offset 0x18: view index drawn last frame; Draw calls Enter when it changes
    // The overlay resets this float to -1000. View changes compare the saved view index and leave this value unused.
    f32 unk1C;   // offset 0x1C
    // Reset clears this byte. The lap panel tests the separate state word and never reads this byte.
    u8 unk20;    // offset 0x20
    s32 state;   // offset 0x24: lap panel state (kLapPanel*, see UpdateLapInfo); kLapPanelTimedLap is never reached
    // Reset sets both floats to 1, but only offScreen tracks the lap panel slide. This value goes unread.
    f32 unk28;   // offset 0x28
    f32 offScreen;    // offset 0x2C: lap panel slide, 1 = off screen, 0 = fully in
    u8 pad30[0x34 - 0x30];
    gArtSet* raceInfoArt;  // offset 0x34: "race_info.art"
    gArtSet* arrowsArt;    // offset 0x38: "arrows.art", the progress-bar markers
    gArtSet* uiArt;        // offset 0x3C: "uielems.art"; picture 3 is the score box
    gArtSet* zoneArt;      // offset 0x40: "zonetex3.art", the temperature gauge art
    s32 zoneTex;      // offset 0x44: texture handle of "zonetex3.tex" for the gauge arc and needle
    TrackMap* map;    // offset 0x48: track map for this player; Draw falls back to DrawProgress without one
    bool units;       // offset 0x4C: synchronized boolean option
    ILayout* layout;   // offset 0x50: "raceovr.val" (one player) or "raceovr_2.val" (split screen)
};

#endif
