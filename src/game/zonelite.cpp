// The banner across the start line in Excite Race and Versus. Challenge has none. Tutorial uses the Excite
// event type too, but the lesson list moves the banner far away and an end token puts FINISH at its own line.
// Each view follows its camera truck, including in replay. In Excite Race and Versus, lap 0 gets START, then
// LAP 2 and, in a three-lap race, LAP 3. FINISH marks the final lap before the truck crosses forward to finish.
// On an increase the old lap stays up for about three seconds of world time. A decrease or camera truck change
// takes effect at once. ResetLapStates clears both views, leaving the line and Tutorial's FINISH override intact.
// The banner sits at the higher endpoint's ground height. Mirror reverses its X axis. This file loads and frees
// a zonelite.tex handle without drawing with it. Tutorial uses its own handle for the pillars.
// Talks to: sfline, efxman, tutorial, ground, model, world, carinfo.
#include "game/race.h"
#include "game/common.h"
#include "game/v2.h"
#include "game/carinfo.h"
#include "game/mathutil.h"
#include "game/res.h"
#include "game/sfline.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/rvec.h"
#include "game/raceprog.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/eventtype.h"
#include "game/vec3_inl.h"
#include "game/zonelite.h"


struct LapModel {
    // Names a lap model, none loaded yet (-1); gLapModels holds start, lap2, lap3 and finish.
    LapModel(const char* n) : name(n), model(-1) {}
    // Unloads the lap model if its handle differs from -1 and resets the handle to -1.
    ~LapModel(void) {
        if (model != -1) {
            mrModelUnload(model);
            model = -1;
        }
    }
    // Model file: "start.mod", "lap2.mod", "lap3.mod" or "finish.mod" (all four ship in race.res).
    const char* name;  // offset 0x0
    // Model handle, -1 if not loaded; [0]'s box x width sets the banner's half-length (else 20).
    s32 model;         // offset 0x4
};

struct LapState {
    // The view's car last seen, -1 after ResetLapStates; a new car shows its lap at once.
    s32 car;   // offset 0x0
    // Lap whose banner is drawn: start, lap2, lap3 for 0 to 2, finish at the race's laps; trails lap during hold.
    s32 shown; // offset 0x4
    // The car's lap (CarInfo params.lap) as last seen; -1 after ResetLapStates.
    s32 lap;   // offset 0x8
    // Seconds the old lap stays shown: 3.0 at a lap change, less the world frame time each draw.
    f32 hold;  // offset 0xC
};


u8 gLapBannerOn;
u8 gZoneLiteFreeLaps;
V2 gZoneLinePos;  // line position
V2 gZoneLineNormal;  // line normal: InitLapBanner sets it, nothing reads it
V2 gZoneLineDir;  // line direction
s32 gZoneLightTexture = -2;  // "zonelite.tex": loaded and forgotten, never drawn

static ValVec3 gZoneLineStart;
static ValVec3 gZoneLineEnd;
static LapModel gLapModels[4] = {
    LapModel("start.mod"),
    LapModel("lap2.mod"),
    LapModel("lap3.mod"),
    LapModel("finish.mod"),
};
static ValMatrix gZoneLineMatrix;
static LapState gLapDisplays[2];

// Places a banner endpoint on the terrain, interpreting the two input coordinates as world X and Z.
RVec3 GetBannerGroundPoint(const V2& position) {
    return RVec3(position.x, GetGroundHeightNoHint(position.x, position.y), position.y);
}

// Only kEventExcite passes. Gate lacks the race flag, and Freestyle and Crush fail the explicit type tests.
bool ShouldShowLapBanner(void) {
    u32 f = GetWorldRaceOpts()->type;
    return (f & kEventRaceFlag) && f != kEventFreestyle && f != kEventCrush;
}



// Lays the banner line across pos (perpendicular to dir), reaching start.mod's x width (20 with no model) to each
// side, with both ends at ground height; gZoneLineMatrix sits midway at the higher end's height with x along the line
// (reversed under race option flag 2) and y up. InitLapBanner and SetLapBannerLine call it.
void SetZoneLine(const V2* pos, const V2* dir) {
    V2 n = *dir;
    Perpendicular(&n);
    f32 half;
    if (gLapModels[0].model != -1) {
        f32 box[6];
        GetModelBox(gLapModels[0].model, box);
        half = box[1] - box[0];
    } else {
        half = 20.0f;
    }
    V2 a;
    V2 b;
    a.x = pos->x + n.x * -half;
    a.y = pos->y + n.y * -half;
    b.x = pos->x + n.x * half;
    b.y = pos->y + n.y * half;
    gZoneLineStart = GetBannerGroundPoint(a);
    gZoneLineMatrix.pos = gZoneLineEnd = GetBannerGroundPoint(b);
    f32 yBase = gZoneLineStart.y;
    gZoneLineMatrix.pos.x = gZoneLineStart.x + gZoneLineMatrix.pos.x;
    gZoneLineMatrix.pos.y = yBase + gZoneLineMatrix.pos.y;
    gZoneLineMatrix.pos.z = gZoneLineStart.z + gZoneLineMatrix.pos.z;
    ScaleVector(&gZoneLineMatrix.pos, gZoneLineMatrix.pos, 0.5f);
    gZoneLineMatrix.pos.y = StyleMaximum(gZoneLineStart.y, gZoneLineEnd.y);
    SubtractVec3(&gZoneLineMatrix.rot.x, gZoneLineEnd, gZoneLineStart);
    gZoneLineMatrix.rot.x.y = 0.0f;
    gZoneLineMatrix.rot.y.x = 0.0f;
    gZoneLineMatrix.rot.y.y = 1.0f;
    gZoneLineMatrix.rot.y.z = 0.0f;
    PSVECCrossProduct(&gZoneLineMatrix.rot.x, &gZoneLineMatrix.rot.y, &gZoneLineMatrix.rot.z);
    PSVECNormalize(&gZoneLineMatrix.rot.x, &gZoneLineMatrix.rot.x);
    PSVECNormalize(&gZoneLineMatrix.rot.z, &gZoneLineMatrix.rot.z);
    PSVECCrossProduct(&gZoneLineMatrix.rot.z, &gZoneLineMatrix.rot.x, &gZoneLineMatrix.rot.y);
    if (GetWorldRaceOpts()->flags & 2) {
        ScaleVector(&gZoneLineMatrix.rot.x, gZoneLineMatrix.rot.x, -1.0f);
    }
}

// For kEventExcite, load the four models, set the start line, clear the finish override, load zonelite.tex and
// reset both displays. The separate perpendicular saved in gZoneLineNormal is never used after this.
void InitLapBanner(void) {
    if ((gLapBannerOn = ShouldShowLapBanner()) != 0) {
        GetStartLine(&gZoneLinePos, &gZoneLineDir);
        gZoneLineNormal = gZoneLineDir;
        Perpendicular(&gZoneLineNormal);
        for (u32 i = 0; i < 4; i++) {
            if (ResourceExists(gLapModels[i].name)) {
                gLapModels[i].model = mrModelLoad(gLapModels[i].name, 0, 0);
            }
        }
        SetZoneLine(&gZoneLinePos, &gZoneLineDir);
        gZoneLiteFreeLaps = 0;
        gZoneLightTexture = LoadTextureByName("zonelite.tex", 0);
        ResetLapStates();
    }
}

// When the lap banner is on, unloads each lap model that is loaded and forgets "zonelite.tex" (texture id back to -2).
void UnloadLapModels(void) {
    if (gLapBannerOn) {
        for (u32 i = 0; i < 4; i++) {
            if (gLapModels[i].model != -1) {
                mrModelUnload(gLapModels[i].model);
                gLapModels[i].model = -1;
            }
        }
        gxForgetTexture(gZoneLightTexture);
        gZoneLightTexture = -2;
    }
}

// Returns the lap displayed for this view, which can trail the current lap during the banner hold.
static inline s32 LapShown(int view) {
    return gLapDisplays[view].shown;
}

// Draws the banner for the current view, when the banner is on. After a lap increase the old lap's model stays up
// until a 3 s hold runs out. Tutorial's free-laps flag (even during a hold), or a shown lap equal to or past the
// race's lap total, picks finish.mod. Otherwise shown laps 0 to 2 pick start.mod, lap2.mod and lap3.mod.
// The chosen model is drawn if loaded.
void UpdateAndDrawLapBanner(void) {
    if (!gLapBannerOn) {
        return;
    }
    int which = -1;
    int view = GetCurrentViewIndex();
    int car = GetViewCar(-1);
    s32 lap = GetCarInfo(car)->params.lap;
    if (car != gLapDisplays[view].car || lap < gLapDisplays[view].lap) {
        gLapDisplays[view].hold = 0.0f;
        gLapDisplays[view].car = car;
        gLapDisplays[view].shown = lap;
        gLapDisplays[view].lap = lap;
    } else if (lap != gLapDisplays[view].lap) {
        gLapDisplays[view].shown = gLapDisplays[view].lap;
        gLapDisplays[view].lap = lap;
        gLapDisplays[view].hold = 3.0f;
    } else if (gLapDisplays[view].hold < 0.001f) {
        gLapDisplays[view].shown = gLapDisplays[view].lap;
    } else {
        gLapDisplays[view].hold -= GetWorldFrameTime();
    }
    s32 shown = LapShown(view);
    s32 laps = GetRaceProgress()->laps;
    if (gZoneLiteFreeLaps || shown >= laps) {
        which = 3;
    } else if ((u32)(shown + 1) < 4) {
        which = shown;
    }
    if (which >= 0 && gLapModels[which].model != -1) {
        DrawWholeModel(gLapModels[which].model, &gZoneLineMatrix);
    }
}

// Clears both lap displays. Each starts with no lap or car selected
// and no time left to hold the banner.
void ResetLapStates(void) {
    // A loop over both views, counting down.
    LapState* s = gLapDisplays;
    int n = 2;
    while (n--) {
        s->lap = -1;
        s->shown = -1;
        s->car = -1;
        s->hold = 0.0f;
        s++;
    }
}

// Sets the line the lap banner stands on (SetZoneLine); TutorialToken::Place and ChalList::Start call it.
void SetLapBannerLine(const V2* pos, const V2* dir) { SetZoneLine(pos, dir); }

// Makes the lap banner show the finish model at any lap; TutorialToken::Place sets it, InitLapBanner clears it.
void SetZoneLiteFreeLaps(u8 on) { gZoneLiteFreeLaps = on; }
