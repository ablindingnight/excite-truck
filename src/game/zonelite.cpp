// Zone lights: the lap banner over the start/finish line in lap races
// ("start.mod", "lap2.mod", "lap3.mod", "finish.mod"), placed across the line at ground height and switched
// to the current lap of the viewed car, with a short hold after each lap change.
// Talks to: sfline, ground, model, world.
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

// Allows the lap banner only for Excite among the four shipped events. Freestyle and Crush are excluded by name.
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

// For race events other than freestyle and crush: takes the start line, loads whichever of start.mod, lap2.mod,
// lap3.mod and finish.mod exist, sets the banner line, clears free laps, loads "zonelite.tex", resets the lap displays.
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

// Tracks the drawn view's car's lap, showing the old lap for 3 s after each lap change (a new car or a lower lap shows
// at once), and draws the banner model at gZoneLineMatrix: "finish.mod" once the shown lap reaches the race's laps (or
// with free laps on), else "start.mod", "lap2.mod" or "lap3.mod" for laps 0 to 2, and none for later laps. Nothing
// when gLapBannerOn is 0.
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
