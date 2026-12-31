// Skid marks: per-terrain skid mark types read from the terrain
// tables, a strip of quad points per wheel and type, appended while a wheel slides and
// compacted as the marks fade.
// Talks to: efxman, mrender, tristrip, eve.
#include "game/raceopts.h"
#include "game/mem.h"
#include <math.h>
#include "game/common.h"
#include "game/floatops.h"
#include "game/efxcar.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/trkefx.h"
#include "game/maxf.h"
#include "game/vec3_inl.h"
#include "game/tristrip.h"
#include "game/skid.h"

struct SkidPt {
    SkidPt(void);
    ValVec3 pos;    // offset 0x0
    // A tenth of the car's velocity when the point was made.
    ValVec3 d1;     // offset 0xC
    // The ribbon's half-width vector: 0.225 long, or 0.025 when wheel flag 8 is set.
    ValVec3 d2;     // offset 0x18
    // 0 to 0xFFFF; 0xFF00 draws opaque. CompactSkidStrip lowers it by 0x80.
    u16 alpha;  // offset 0x24
    // 0 leaves a break in the ribbon here.
    u8 on;      // offset 0x26
};

struct SkidStrip {
    SkidPt* pts;  // offset 0x0
    s32 n;        // offset 0x4
    // The type's buffer_size; compaction keeps at most len - 2 points.
    s32 len;      // offset 0x8
};

struct SkidType {
    void Append(int idx, EfxCar* car, EfxWheel* w);
    void Update(int idx, EfxCar* car, EfxWheel* w);
    void Start(int idx, EfxCar* car, EfxWheel* w);

    // The "texture" the type names.
    s32 tex;            // offset 0x0
    // Point alpha is alpha_bias + alpha_slope * (compression - max(skid_thresh, 0)), clamped to 0..1.
    f32 bias;           // offset 0x4
    f32 slope;          // offset 0x8
    // "skid_thresh": the wheel marks when its compression is above this.
    f32 thresh;         // offset 0xC
    // "buffer_size", 8 to 36: points per strip.
    s32 size;           // offset 0x10
    // One strip per wheel (gSkidWheelCount).
    SkidStrip* strips;  // offset 0x14
    // Points in all its strips.
    s32 total;          // offset 0x18
};

struct SkidSlot {
    // The skid type the wheel is marking, -1 when none.
    s32 type;  // offset 0x0
    // When Append last added a point (s; Start does not set it); for 0.2 s after that the newest point just moves.
    f32 time;  // offset 0x4
};



extern const f32 kSkidLodBias = log2(20.0f / 9.0f);
u8 gSkidMarksReady;
SkidPt* gSkidPointPool;     // point pool
SkidStrip* gSkidStripPool;  // strip pool
SkidSlot* gSkidWheelSlots;   // per-wheel slots
s32 gSkidWheelCount;         // wheel count
s32 gSkidTypeCount;         // type count
SkidType gSkidTypes[4];
s32 gTerrainSkidTypes[8];      // skid type of each terrain
u32 gCarLastSurfaces[kRaceCarSlots];      // last surface of each car

int LoadTerrainSkidData(void);
void ForgetSkidTextures(void);
void InitializeSkidBuffers(void);
void FreeSkidBuffers(void);
void ResetSkidSlots(void);
void CompactSkidStrips(void);
void DrawSkidType(int i);
void UpdateSkidMarks(const EfxEntry* car_entry, int n);

// Loads the per-terrain skid types; if there are any, makes the buffers and hooks UpdateSkidMarks.
void InitSkidMarks(void) {
    if (LoadTerrainSkidData()) {
        InitializeSkidBuffers();
        RegisterEfxCallback(UpdateSkidMarks);
        gSkidMarksReady = 1;
    }
}

// Only when skid marks are ready, frees the buffers, forgets the textures and clears the ready flag.
void ShutdownSkidMarks(void) {
    if (gSkidMarksReady) {
        FreeSkidBuffers();
        ForgetSkidTextures();
        gSkidMarksReady = 0;
    }
}

// Resets skid strip counts and per-wheel slots only when skid marks are ready.
void ResetSkidMarks(void) {
    if (gSkidMarksReady) {
        ResetSkidSlots();
    }
}

// Compacts the skid strips once the skid marks are ready, unless the world frame time is 0.
void CompactActiveSkidStrips(void) {
    if (gSkidMarksReady) {
        if (!(FAbs(GetWorldFrameTime()) <= FLT_EPSILON)) {
            CompactSkidStrips();
        }
    }
}

// Draws each skid type that has more than one point, with a texture LOD bias and the camera depth scale 1.1.
void DrawSkidMarks(void) {
    if (gSkidMarksReady) {
        f32 old = SwapTexLodBias(kSkidLodBias);
        PushCameraDepthScale(1.1f);
        SkidType* t = gSkidTypes;
        for (int i = 0; i < gSkidTypeCount; t++, i++) {
            if (t->total > 1) {
                BeginTexturedDrawWorld(t->tex);
                if (InitSkidSpline(t->total, 4, 0.075f * GetViewAspectScale(-1))) {
                    DrawSkidType(i);
                    EndTriStripMode();
                }
                EndTexturedDraw();
            }
        }
        RestoreCameraProjection();
        SwapTexLodBias(old);
    }
}

// Reads texture, alpha_bias, alpha_slope, skid_thresh and buffer_size (8 to 36, else a fatal error).
void ParseSkidParameters(SkidType* t, ValueNode* n) {
    t->tex = LoadTextureByName(n->GetValue("texture"), 0);
    t->bias = n->GetFloat("alpha_bias");
    t->slope = n->GetFloat("alpha_slope");
    t->thresh = n->GetFloat("skid_thresh");
    t->size = n->GetIntValue("buffer_size");
    if (t->size < 8 || t->size > 36) {
        GamePanic("skid: invalid buffer size %d", t->size);
    }
}

// For each of the 8 terrains reads the "skid" child of its "terrain_N" track effect node as a skid type;
// gTerrainSkidTypes gets the type number, or -1 when there is none. Returns whether any type exists.
int LoadTerrainSkidData(void) {
    gSkidTypeCount = 0;
    for (int i = 0; i < 8; i++) {
        char buf[32];
        SafeSprintf(buf, 32, "terrain_%d", i);
        ValueNode* n = FindTrackEffectNode(buf);
        if (n) {
            n = n->FindChild("skid");
        }
        if (n) {
            ParseSkidParameters(&gSkidTypes[gSkidTypeCount], n);
            gTerrainSkidTypes[i] = gSkidTypeCount++;
        } else {
            gTerrainSkidTypes[i] = -1;
        }
    }
    return gSkidTypeCount > 0;
}

// Calls gxForgetTexture once per loaded skid type.
void ForgetSkidTextures(void) {
    for (int i = 0; i < gSkidTypeCount; i++) {
        gxForgetTexture(gSkidTypes[i].tex);
    }
}

// Makes one strip for each skid type and wheel (4 wheels a car), each with room for the type's buffer_size points.
void InitializeSkidBuffers(void) {
    int total = 0;
    int i;
    for (i = 0; i < gSkidTypeCount; i++) {
        total += gSkidTypes[i].size;
    }
    gSkidWheelCount = GetEfxCarCount() * 4;
    int nPts = total * gSkidWheelCount;
    int nStrips = gSkidTypeCount * gSkidWheelCount;
    gSkidPointPool = new ("skid pt pool") SkidPt[nPts];
    gSkidStripPool = new ("skid buffer pool") SkidStrip[nStrips];
    gSkidWheelSlots = new ("skid wheel tab") SkidSlot[gSkidWheelCount];
    SkidPt* p = gSkidPointPool;
    SkidStrip* s = gSkidStripPool;
    for (int j = 0; j < gSkidTypeCount; j++) {
        gSkidTypes[j].strips = s;
        for (int k = 0; k < gSkidWheelCount; k++) {
            s->pts = p;
            s->len = gSkidTypes[j].size;
            s++;
            p += gSkidTypes[j].size;
        }
    }
}

// Leaves a pooled skid point for the strip writer to fill when it adds a mark.
SkidPt::SkidPt(void) {}

// ShutdownSkidMarks frees the wheel slots and the strip and point pools here.
void FreeSkidBuffers(void) {
    delete[] gSkidWheelSlots;
    gSkidWheelSlots = 0;
    delete[] gSkidStripPool;
    gSkidStripPool = 0;
    delete[] gSkidPointPool;
    gSkidPointPool = 0;
}

// Sets the point count of every wheel strip of every skid type to 0 and gives every wheel slot type -1 and time 0.0f.
void ResetSkidSlots(void) {
    int i;
    for (i = 0; i < gSkidTypeCount; i++) {
        for (int k = 0; k < gSkidWheelCount; k++) {
            gSkidTypes[i].strips[k].n = 0;
        }
    }
    for (int j = 0; j < gSkidWheelCount; j++) {
        SkidSlot* sl = &gSkidWheelSlots[j];
        sl->type = -1;
        sl->time = 0.0f;
    }
}

// Considers the newest len - 2 points (all when there are fewer); the first one considered is never kept on. Moves
// the points that are on (or followed by one that is) to the front, lowering each one's alpha by 0x80 (not below 0).
void CompactSkidStrip(SkidStrip* strip) {
    SkidPt* end = strip->pts + strip->n;
    SkidPt* p;
    SkidPt* start = strip->pts + MAX(strip->n - strip->len + 2, 0);
    for (p = start; p < end; p++) {
        p->on = p > start && p->on &&
                (p->alpha >= 0x100 || p[-1].alpha >= 0x100 || p + 1 >= end || (p[1].on && p[1].alpha >= 0x100));
    }
    SkidPt* out = strip->pts;
    for (p = start; p < end; p++) {
        if (p->on || (p + 1 < end && p[1].on)) {
            out->pos = p->pos;
            out->d1 = p->d1;
            out->d2 = p->d2;
            out->alpha = MAX(p->alpha - 0x80, 0);
            out->on = p->on;
            out++;
        }
    }
    strip->n = out - strip->pts;
}

// For each skid type, compacts each wheel strip with CompactSkidStrip and sets the type's total to the sum of the
// strips' point counts.
void CompactSkidStrips(void) {
    for (int i = 0; i < gSkidTypeCount; i++) {
        gSkidTypes[i].total = 0;
        for (int k = 0; k < gSkidWheelCount; k++) {
            SkidStrip* s = &gSkidTypes[i].strips[k];
            CompactSkidStrip(s);
            gSkidTypes[i].total += s->n;
        }
    }
}

// Adds every point of every strip of the type to the ribbon, with alpha scaled by 1 / 65280.
void DrawSkidType(int i) {
    SkidType* t = &gSkidTypes[i];
    for (int k = 0; k < gSkidWheelCount; k++) {
        SkidStrip* s = &t->strips[k];
        for (int j = 0; j < s->n; j++) {
            SkidPt* p = &s->pts[j];
            AddSkidRibbonSegment(&p->pos, &p->d1, &p->d2, p->on != 0, (1.0f / 65280.0f) * p->alpha);
        }
    }
}


// Fills point at the wheel's world position: d1 is the car velocity times 0.1f and d2 the cross of the car dir and the
// wheel normal times 0.225f (0.025f when wheel flag 8 is set); alpha comes from compression, clamped to 0..0xFFFF.
static inline void FillPoint(SkidPt* point, const EfxCar* car, const EfxWheel* wheel, const SkidType* skid_type) {
    ValVec3 side;
    point->pos.x = wheel->world.x;
    point->pos.y = wheel->world.y;
    point->pos.z = wheel->world.z;
    ScaleVector(&point->d1, car->vel, 0.1f);
    PSVECCrossProduct(&car->dir, &wheel->normal, &side);
    if (!(wheel->flags & 8)) {
        ScaleVector(&point->d2, side, 0.225f);
    } else {
        ScaleVector(&point->d2, side, 0.025f);
    }
    f32 th = skid_type->thresh;
    f32 slip = wheel->compression;
    int a = (int)(65535.0f * (skid_type->bias + skid_type->slope * (slip - MaxF(0.0f, th))));
    a = MAX(a, 0);
    point->alpha = MIN(a, 0xFFFF);
}

// Appends a new skid-mark quad segment for a wheel onto the active strip.
inline void SkidType::Append(int idx, EfxCar* car, EfxWheel* w) {
    SkidStrip* s;
    SkidPt* p;
    s = &strips[idx];
    p = &s->pts[s->n];
    FillPoint(p, car, w, this);
    p->on = 1;
    s->n++;
    total++;
}

// Moves the newest point of strip idx with the wheel.
inline void SkidType::Update(int idx, EfxCar* car, EfxWheel* w) {
    SkidStrip* s;
    SkidPt* p;
    s = &strips[idx];
    p = &s->pts[s->n - 1];
    FillPoint(p, car, w, this);
}

// Begins a mark in strip idx: an off point (on 0) filled from the car and wheel, then a copy of it with on 1, so n and
// total each grow by 2.
inline void SkidType::Start(int idx, EfxCar* car, EfxWheel* w) {
    SkidStrip* s = &strips[idx];
    SkidPt* p = &s->pts[s->n];
    SkidPt* q = &s->pts[s->n + 1];
    FillPoint(p, car, w, this);
    p->on = 0;
    q->pos = p->pos;
    q->d2 = p->d2;
    q->d1 = p->d1;
    q->alpha = p->alpha;
    q->on = 1;
    s->n += 2;
    total += 2;
}

// While wheel wi of the car is in contact on a terrain with a skid type and its compression is over that type's
// skid_thresh, lays skid marks: a new skid starts with Start (an off and an on point), then a point is appended once
// 0.2 s pass since the slot's last append, the newest one following the wheel in between. Else the slot type is -1.
void UpdateWheelSkid(const EfxEntry* car_entry, int wi, f32 now) {
    EfxWheel* w;
    int type;
    SkidSlot* slot;
    SkidType* t;
    EfxCar* car = car_entry->car;
    w = &car->wheels[wi];
    int idx = wi + car_entry->index * 4;
    slot = &gSkidWheelSlots[idx];
    if (w->surface < 8 && (type = gTerrainSkidTypes[w->surface]) >= 0) {
        t = &gSkidTypes[type];
        int skid = 0;
        if (w->contact && w->compression > t->thresh) {
            skid = 1;
        }
        if (skid) {
            if (slot->type == type) {
                if (now > 0.2f + slot->time) {
                    t->Append(idx, car, w);
                    slot->time = now;
                } else {
                    t->Update(idx, car, w);
                }
            } else {
                t->Start(idx, car, w);
            }
            slot->type = type;
        } else {
            slot->type = -1;
        }
    } else {
        slot->type = -1;
    }
}

// Unless the world frame time is 0: for each active car whose distance is under 40000 and whose placement serial is
// unchanged, updates the skid of its four wheels; otherwise clears its four wheel slots (type -1). Remembers the
// placement serial.
void UpdateSkidMarks(const EfxEntry* car_entry, int n) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    f32 maxd = 40000.0f;
    f32 now = GetWorldTime();
    for (int i = 0; i < n; i++, car_entry++) {
        if (car_entry->dist < maxd && car_entry->car->placement_serial == gCarLastSurfaces[car_entry->index] &&
            car_entry->active) {
            for (int w = 0; w < 4; w++) {
                UpdateWheelSkid(car_entry, w, now);
            }
        } else {
            gSkidWheelSlots[car_entry->index * 4 + 0].type = -1;
            gSkidWheelSlots[car_entry->index * 4 + 1].type = -1;
            gSkidWheelSlots[car_entry->index * 4 + 2].type = -1;
            gSkidWheelSlots[car_entry->index * 4 + 3].type = -1;
        }
        gCarLastSurfaces[car_entry->index] = car_entry->car->placement_serial;
    }
}
