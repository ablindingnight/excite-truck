// Car name tags and map gems (0x802A7BE8-0x802A81EC): draws each opponent's place/name above the car,
// nearest last, and a gem for registered rivals. Names are guesses apart from the asset names.
#include "game/common.h"
#include "game/gart.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "macros.h"

struct TagObj {
    u8 pad0[0x24];
    ValVec3 pos;  // offset 0x24
    u8 pad30[0x6E - 0x30];
    u16 flags;  // offset 0x6E
};

struct TagCar {
    u8 pad0[0x8];
    TagObj* obj;  // offset 0x8
    u8 padC[0x10 - 0xC];
    s32 place;  // offset 0x10
    u8 pad14[0x30 - 0x14];
    s32 hidden;  // offset 0x30
    u8 pad34[0xAC - 0x34];
    s32 regId;  // offset 0xAC
};

struct TagCam {
    u8 pad0[0x24];
    ValVec3 pos;  // offset 0x24
};

struct TagReg {
    u8 pad0[0xE8];
    s32 regId;  // offset 0xE8
};

struct TagSlot {
    TagSlot(void) {}
    u8 data[0x1C];
};

extern "C" {
s32 gTextGetFont(const char* name);  // load font
void ReleaseGTextFont(s32 font);
int IsInterludePlaying(void);
TagCar* GetCarInfo(int car);
int GetHumanPlayerCount(void);
void TransformWorldToScreen(const ValVec3* p, ValVec3* out);
int IsScreenPointVisible(ValVec3* p, f32 margin);
int GetCurrentViewIndex(void);
TagCam* GetCameraPose(int view);
int IsReplayPlaying(void);
int GetViewCar(int view);
const char* FormatIntegerWithSuffix(int place, char* buf);
void DrawOutlinedTextF(s32 font, u32 color, int flags, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 alpha, ...);
int AreRivalsEnabled(void);
TagReg* fn_8027ABF8(s32 id);
int fn_8027AC50(TagReg* r);
s32 fn_8027AC64(TagReg* r);
int fn_8027AC80(TagReg* r);
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
}

ModuleTag lbl_8055F8B0;
UnkStatic7F lbl_8055F8B8;
s32 gCarTagFont;    // font
gArtSet* gCarTagGemArt;  // gem art
TagSlot lbl_804BD5D8[8];

extern "C" {

void LoadUiFontAndMapGems(void) {
    gCarTagFont = gTextGetFont("uifnt_o.gtx");
    gCarTagGemArt = gArtGet("mapgems.art");
}

void fn_802A7C24(void) {
    ReleaseGTextFont(gCarTagFont);
    gCarTagFont = 0;
    gArtForget(gCarTagGemArt);
    gCarTagGemArt = 0;
}

void fn_802A7C64(void) {}

void DrawCarPlaceTags(void);

void fn_802A7C68(void) {
    if (!IsInterludePlaying() && GetWorldRaceOpts()->type != 0x180304) {
        DrawCarPlaceTags();
    }
}

// Helper name unproven.
static inline f32 ClampRampWeight(f32 a) {
    f32 capped = MIN(1.0f, a);
    return MAX(capped, 0.0f);
}

static inline f32 Ramp(f32 v, f32 x0, f32 x1, f32 y0, f32 y1) {
    const f32 a = ClampRampWeight((v - x0) / (x1 - x0));
    return y0 + a * (y1 - y0);
}

void DrawCarGemIcon(int car, int gem, f32 t) {
    TagObj* o = GetCarInfo(car)->obj;
    ValVec3 p = o->pos;
    ValVec3 scr;
    u32 color;
    f32 size;
    p.y += 2.5f;
    TransformWorldToScreen(&p, &scr);
    color = (int)(255.0f * Ramp(t, 1.0f, 0.0f, 1.0f, 0.0f)) << 24 | 0xFFFFFF;
    size = Ramp(t, 1.0f, 0.0f, 24.0f, 14.0f);
    if (IsScreenPointVisible(&scr, 0.0f)) {
        fn_80235CBC(gCarTagGemArt, gem, scr.x - 0.5f * size, scr.y - 0.5f * size, 0.0f, size, size, color);
    }
}

int CompareCameraDistances(const void* pa, const void* pb) {
    TagCam* cam = GetCameraPose(GetCurrentViewIndex());
    ValVec3 p = GetCarInfo(*(const int*)pa)->obj->pos;
    f32 da;
    p.y += 2.0f;
    da = PSVECSquareDistance((const Vec*)&p, (const Vec*)&cam->pos);
    p = GetCarInfo(*(const int*)pb)->obj->pos;
    p.y += 2.0f;
    if (da > PSVECSquareDistance((const Vec*)&p, (const Vec*)&cam->pos)) {
        return -1;
    }
    return 1;
}

// NonMatching: register numbering only. The run-time (far - near) and 3 * far come from plain
// (non-const) float locals, which MWCC does not fold.
static inline u32 WhiteAlpha(f32 a) { return (int)(255.0f * a) << 24 | 0xFFFFFF; }  /* Helper name unproven */

void DrawCarPlaceTags(void) {
    int order[8];
    int* q;
    int i;
    if (IsReplayPlaying()) {
        return;
    }
    for (i = 0, q = order; i < GetHumanPlayerCount(); q++, i++) {
        *q = i;
    }
    qsort(order, GetHumanPlayerCount(), sizeof(int), CompareCameraDistances);
    f32 lift = 2.0f;
    f32 nearDist = 100.0f;
    f32 farDist = 7056.0f;
    int car;
    int j;
    for (j = 0, q = order; j < GetHumanPlayerCount(); q++, j++) {
        car = *q;
        TagCar* c;
        TagObj* o;
        f32 d;
        if (car == GetViewCar(-1)) {
            continue;
        }
        c = GetCarInfo(car);
        o = c->obj;
        if (o->flags & 0x40) {
            continue;
        }
        if (c->hidden) {
            continue;
        }
        {
            ValVec3 p = o->pos;
            ValVec3 scr;
            p.y += lift;
            TransformWorldToScreen(&p, &scr);
            d = PSVECSquareDistance((const Vec*)&p, (const Vec*)(&GetCameraPose(GetCurrentViewIndex())->pos));
            if (IsScreenPointVisible(&scr, 0.0f)) {
                char buf[8];
                u32 color = WhiteAlpha(Ramp(d, nearDist, farDist, 1.0f, 0.0f));
                DrawOutlinedTextF(gCarTagFont, color, 0x44, "%s", scr.x, scr.y, 0.0f, 0.42000002f, 1.0f,
                            FormatIntegerWithSuffix(c->place, buf));
            }
        }
        if (AreRivalsEnabled()) {
            f32 b = Ramp(d, farDist, 3.0f * farDist, 1.0f, 0.0f);
            s32 id;
            s32 me;
            id = c->regId;
            me = GetCarInfo(GetViewCar(-1))->regId;
            if (fn_8027AC50(fn_8027ABF8(me))) {
                if (id == fn_8027AC64(fn_8027ABF8(me))) {
                    DrawCarGemIcon(car, 3, b);
                }
            } else if (fn_8027AC80(fn_8027ABF8(me))) {
                if (id == fn_8027ABF8(me)->regId) {
                    DrawCarGemIcon(car, 2, b);
                }
            }
        }
    }
}

}  // extern "C"
