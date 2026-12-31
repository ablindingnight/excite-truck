// Car name tags and map gems: draws each opponent's place/name above the car,
// nearest last, and a gem for registered rivals.
// Assets: uifnt_o.gtx, mapgems.art.
// Talks to: gtext, gart, mrender, carreg, dashhelper.
#include "game/cammgr.h"
#include "game/common.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/gtext.h"
#include "game/csreplay.h"
#include "game/interlude.h"
#include "game/carreg.h"
#include "game/carrival.h"
#include "game/world.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/raceopts.h"
#include "game/mathutil.h"
#include <revolution/MTX/vec.h>
#include <stdlib.h>
#include "macros.h"
#include "game/eventtype.h"
#include "game/dashhelper.h"
#include "game/mrender.h"
#include "game/cartags.h"

struct TagSlot {
    // Adds no initialization to the unused static array of car tag slots.
    TagSlot(void) {}
    // Never used; it only gives the unused slot array its size.
    u8 data[0x1C];
};

GTextFont* gCarTagFont;    // font
gArtSet* gCarTagGemArt;  // gem art
TagSlot lbl_804BD5D8[kRaceCarSlots];  // never used

// Looks up uifnt_o.gtx and mapgems.art and saves the font and art set for car tags.
void LoadUiFontAndMapGems(void) {
    gCarTagFont = gTextGetFont("uifnt_o.gtx");
    gCarTagGemArt = gArtGet("mapgems.art");
}

// Releases gCarTagFont, forgets gCarTagGemArt and clears both globals to zero.
void FreeCarTags(void) {
    ReleaseGTextFont(gCarTagFont);
    gCarTagFont = 0;
    gArtForget(gCarTagGemArt);
    gCarTagGemArt = 0;
}

// Leaves the car tag font and gem artwork in place on an effects reset.
void ResetCarTags(void) {}

void DrawCarPlaceTags(void);

// Draws the place tags, except while an interlude plays or in a crush event.
void DrawCarTags(void) {
    if (!IsInterludePlaying() && GetWorldRaceOpts()->type != kEventCrush) {
        DrawCarPlaceTags();
    }
}

// Draws gem picture gem centred on the screen position of the car's position 2.5 higher, only when that point is on
// screen; t (clamped to 0 to 1) gives a size of 14 (t = 0) to 24 (t = 1) and an opacity of 0 to 1.
void DrawCarGemIcon(int car, int gem, f32 t) {
    CarDrawState* car_obj = GetCarInfo(car)->draw;
    ValVec3 position = car_obj->pose.pos;
    ValVec3 scr;
    u32 color;
    f32 size;
    position.y += 2.5f;
    TransformWorldToScreen(&position, &scr);
    color = AlphaRGB(LerpRange(1.0f, 0.0f, 1.0f, 0.0f, t), 0xFFFFFF);  // white RGB
    size = LerpRange(1.0f, 0.0f, 24.0f, 14.0f, t);
    if (IsScreenPointVisible(&scr, 0.0f)) {
        DrawGArtPictureAt(gCarTagGemArt, gem, scr.x - 0.5f * size, scr.y - 0.5f * size, 0.0f, size, size, color);
    }
}

// Orders car indices by squared distance from the camera to a point 2 above each car, farthest first.
int CompareCameraDistances(const void* pa, const void* pb) {
    ValMatrix* cam = GetCameraPose(GetCurrentViewIndex());
    ValVec3 p = GetCarInfo(*(const int*)pa)->draw->pose.pos;
    f32 da;
    p.y += 2.0f;
    da = PSVECSquareDistance(&p, &cam->pos);
    p = GetCarInfo(*(const int*)pb)->draw->pose.pos;
    p.y += 2.0f;
    if (da > PSVECSquareDistance(&p, &cam->pos)) {
        return -1;
    }
    return 1;
}

// The game computes (far - near) and 3 * far at run time, so they come from plain float locals.

// For cars 0 to the human player count - 1, farthest first (none in a replay; not the viewed car, cars flagged 0x40
// or cars with a non-zero mode): draws its place as an ordinal ("3rd") above it when on screen, opaque at squared
// distance 100 and clear at 7056. With rivals enabled it also draws a gem, only when the viewer's entry matches the
// car's driver (picture 3 for the active user slot, 2 for a listed id), opaque at squared distance 7056 and clear at
// 3 times that.
void DrawCarPlaceTags(void) {
    int order[kRaceCarSlots];
    int i;
    if (IsReplayPlaying()) {
        return;
    }
    for (i = 0; i < GetRealCarSlotCount(); i++) {
        order[i] = i;
    }
    qsort(order, GetRealCarSlotCount(), sizeof(int), CompareCameraDistances);
    f32 lift = 2.0f;
    f32 nearDist = 100.0f;
    f32 farDist = 7056.0f;
    int car;
    int j;
    for (j = 0; j < GetRealCarSlotCount(); j++) {
        car = order[j];
        CarInfo* car_info;
        CarDrawState* car_obj;
        f32 distance_sq;
        if (car == GetViewCar(-1)) {
            continue;
        }
        car_info = GetCarInfo(car);
        car_obj = car_info->draw;
        if (car_obj->flags & 0x40) {
            continue;
        }
        if (car_info->params.mode) {
            continue;
        }
        ValVec3 p = car_obj->pose.pos;
        ValVec3 scr;
        p.y += lift;
        TransformWorldToScreen(&p, &scr);
        distance_sq = PSVECSquareDistance(&p, (&GetCameraPose(GetCurrentViewIndex())->pos));
        if (IsScreenPointVisible(&scr, 0.0f)) {
            char buf[8];
            u32 color = AlphaRGB(LerpRange(nearDist, farDist, 1.0f, 0.0f, distance_sq), 0xFFFFFF);
            // The place label uses a scale of 0.42. The compiled constant alone does not identify its factors.
            PrintfGText2D(gCarTagFont, color, 0x44, scr.x, scr.y, 0.0f, 0.6f * 0.7f, 1.0f, "%s",
                        FormatIntegerWithSuffix(car_info->params.place, buf));
        }
        if (AreRivalsEnabled()) {
            f32 b = LerpRange(farDist, 3.0f * farDist, 1.0f, 0.0f, distance_sq);
            s32 id;
            s32 me;
            id = car_info->setup.driver;
            me = GetCarInfo(GetViewCar(-1))->setup.driver;
            if (IsRegUserActive(FindCarRegEntry(me))) {
                if (id == GetRegUserSlot(FindCarRegEntry(me))) {
                    DrawCarGemIcon(car, 3, b);
                }
            } else if (IsRegUserListed(FindCarRegEntry(me))) {
                if (id == FindCarRegEntry(me)->regId) {
                    DrawCarGemIcon(car, 2, b);
                }
            }
        }
    }
}
