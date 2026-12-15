// Skid marks (0x8028CED8-0x8028DF58): per-terrain skid mark types read from the terrain
// tables, a strip of quad points per wheel and type, appended while a wheel slides and
// compacted as the marks fade. Names are guesses apart from the value keys and tags.
// Talks to: efxman, mrender, tristrip, eve.
#include <math.h>
#include "game/common.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/tscale.h"

struct SkidWheel {
    Vec pos;     // offset 0x0
    Vec v0C;     // offset 0xC
    Vec v18;     // offset 0x18
    f32 f24;     // offset 0x24
    f32 slip;    // offset 0x28
    u32 flags;   // offset 0x2C
    u8 ground;   // offset 0x30
    f32 f34;     // offset 0x34
    s32 terrain; // offset 0x38
};

struct SkidCar {
    u8 pad0[0x34];
    Vec vel;    // offset 0x34
    Vec dir;    // offset 0x40
    u8 pad4C[0x64 - 0x4C];
    u32 surface;  // offset 0x64
    u8 pad68[0x70 - 0x68];
    SkidWheel wheels[4];  // offset 0x70
};

struct SkidEntry {
    SkidCar* car;  // offset 0x0
    s32 index;     // offset 0x4
    f32 dist;      // offset 0x8
    u8 active;     // offset 0xC
};

struct SkidPt {
    SkidPt(void);
    Vec pos;    // offset 0x0
    Vec d1;     // offset 0xC
    Vec d2;     // offset 0x18
    u16 alpha;  // offset 0x24
    u8 on;      // offset 0x26
};

struct SkidStrip {
    SkidPt* pts;  // offset 0x0
    s32 n;        // offset 0x4
    s32 len;      // offset 0x8
};

struct SkidType {
    s32 tex;            // offset 0x0
    f32 bias;           // offset 0x4
    f32 slope;          // offset 0x8
    f32 thresh;         // offset 0xC
    s32 size;           // offset 0x10
    SkidStrip* strips;  // offset 0x14
    s32 total;          // offset 0x18
};

struct SkidSlot {
    s32 type;  // offset 0x0
    f32 time;  // offset 0x4
};

class SkidNode {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
    virtual const char* GetString(const char* key, const char* def);
    virtual s32 GetIntValue(const char* key);
    virtual s32 GetInt(const char* key, s32 def);
    virtual f32 GetFloat(const char* key);
    virtual f32 GetFloat(const char* key, f32 def);
    virtual s32 GetBoolValue(const char* key);
    virtual int GetBool(const char* key, int def);
    virtual ValVec3 GetVec3(const char* key);
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);
    virtual void Unk3C(void);
    virtual void Unk40(void);
    virtual void Unk44(void);
    virtual void Unk48(void);
    virtual void Unk4C(void);
    virtual void Unk50(void);
    virtual void Unk54(void);
    virtual void Unk58(void);
    virtual SkidNode* Find(const char* name);
};

extern "C" {
int InitSkidSpline(int n, int k, f32 w);
void AddSkidRibbonSegment(const Vec* p, const Vec* a, const Vec* b, int on, f32 alpha);
void EndTriStripMode(void);
void RegisterEfxCallback(void (*cb)(const SkidEntry* e, int n));
SkidNode* FindTrackEffectNode(const char* name);
}

void* operator new[](size_t size, const char* name);

extern f32 __float_epsilon[];  // FLT_EPSILON

extern const f32 kSkidLodBias = log2(2.2222223f);
u8 gSkidMarksReady;
SkidPt* gSkidPointPool;     // point pool
SkidStrip* gSkidStripPool;  // strip pool
SkidSlot* gSkidWheelSlots;   // per-wheel slots
s32 gSkidWheelCount;         // wheel count
s32 gSkidTypeCount;         // type count
SkidType gSkidTypes[4];
s32 gTerrainSkidTypes[8];      // skid type of each terrain
u32 gCarLastSurfaces[8];      // last surface of each car

extern "C" {

int LoadTerrainSkidData(void);
void ForgetSkidTextures(void);
void InitializeSkidBuffers(void);
void FreeSkidBuffers(void);
void ResetSkidSlots(void);
void CompactSkidStrips(void);
void DrawSkidType(int i);
void UpdateSkidMarks(const SkidEntry* car_entry, int n);

void InitSkidMarks(void) {
    if (LoadTerrainSkidData()) {
        InitializeSkidBuffers();
        RegisterEfxCallback(UpdateSkidMarks);
        gSkidMarksReady = 1;
    }
}

void ShutdownSkidMarks(void) {
    if (gSkidMarksReady) {
        FreeSkidBuffers();
        ForgetSkidTextures();
        gSkidMarksReady = 0;
    }
}

void ResetSkidMarks(void) {
    if (gSkidMarksReady) {
        ResetSkidSlots();
    }
}

void CompactActiveSkidStrips(void) {
    if (gSkidMarksReady) {
        if (!((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0])) {
            CompactSkidStrips();
        }
    }
}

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

void ParseSkidParameters(SkidType* t, SkidNode* n) {
    t->tex = LoadTextureByName(n->GetValue("texture"), 0);
    t->bias = n->GetFloat("alpha_bias");
    t->slope = n->GetFloat("alpha_slope");
    t->thresh = n->GetFloat("skid_thresh");
    t->size = n->GetIntValue("buffer_size");
    if (t->size < 8 || t->size > 36) {
        GamePanic("skid: invalid buffer size %d", t->size);
    }
}

int LoadTerrainSkidData(void) {
    gSkidTypeCount = 0;
    for (int i = 0; i < 8; i++) {
        char buf[32];
        SafeSprintf(buf, 32, "terrain_%d", i);
        SkidNode* n = FindTrackEffectNode(buf);
        if (n) {
            n = n->Find("skid");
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

void ForgetSkidTextures(void) {
    for (int i = 0; i < gSkidTypeCount; i++) {
        gxForgetTexture(gSkidTypes[i].tex);
    }
}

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

}  // extern "C"

SkidPt::SkidPt(void) {}

extern "C" {

void FreeSkidBuffers(void) {
    delete[] gSkidWheelSlots;
    gSkidWheelSlots = 0;
    delete[] gSkidStripPool;
    gSkidStripPool = 0;
    delete[] gSkidPointPool;
    gSkidPointPool = 0;
}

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


static inline void FillPoint(SkidPt* point, const SkidCar* car, const SkidWheel* wheel, const SkidType* skid_type) {
    Vec side;
    point->pos.x = wheel->v0C.x;
    point->pos.y = wheel->v0C.y;
    point->pos.z = wheel->v0C.z;
    TScale(&point->d1, &car->vel, 0.1f);
    PSVECCrossProduct(&car->dir, &wheel->v18, &side);
    if (!(wheel->flags & 8)) {
        TScale(&point->d2, &side, 0.225f);
    } else {
        TScale(&point->d2, &side, 0.025f);
    }
    f32 th = skid_type->thresh;
    f32 slip = wheel->slip;
    int a = (int)(65535.0f * (skid_type->bias + skid_type->slope * (slip - MAX(0.0f, th))));
    a = MAX(a, 0);
    point->alpha = MIN(a, 0xFFFF);
}

// Inline boundary supported by MWCC register allocation: pasted plainly, s is numbered first (38 rows off);
// retail needs it created where &t->strips[idx] is computed (colwhy window scan). Original helper structure and name unconfirmed.
static inline void Append_hm(SkidType* t, int idx, SkidCar* car, SkidWheel* w) {
    SkidStrip* s;
    SkidPt* p;
    s = &t->strips[idx];
    p = &s->pts[s->n];
    FillPoint(p, car, w, t);
    p->on = 1;
    s->n++;
    t->total++;
}

// Inline boundary supported by MWCC stack allocation: pasted plainly, only the two FillPoint side vectors swap
// stack slots (14 words, sp+20/sp+32); retail's order needs this call one inline level deep (Codex D stack replay).
// Original helper structure and name unconfirmed.
static inline void Update_hm(SkidType* t, int idx, SkidCar* car, SkidWheel* w) {
    SkidStrip* s;
    SkidPt* p;
    s = &t->strips[idx];
    p = &s->pts[s->n - 1];
    FillPoint(p, car, w, t);
}

/* Helper name unproven */
static inline void Start_hm(SkidType* t, int idx, SkidCar* car, SkidWheel* w) {
    SkidStrip* s = &t->strips[idx];
    SkidPt* p = &s->pts[s->n];
    SkidPt* q = &s->pts[s->n + 1];
    FillPoint(p, car, w, t);
    p->on = 0;
    q->pos = p->pos;
    q->d2 = p->d2;
    q->d1 = p->d1;
    q->alpha = p->alpha;
    q->on = 1;
    s->n += 2;
    t->total += 2;
}

void UpdateWheelSkid(const SkidEntry* car_entry, int wi, f32 now) {
    SkidWheel* w;
    int type;
    SkidSlot* slot;
    SkidType* t;
    SkidCar* car = car_entry->car;
    w = &car->wheels[wi];
    int idx = wi + car_entry->index * 4;
    slot = &gSkidWheelSlots[idx];
    if (w->terrain < 8 && (type = gTerrainSkidTypes[w->terrain]) >= 0) {
        t = &gSkidTypes[type];
        int skid = 0;
        if (w->ground && w->slip > t->thresh) {
            skid = 1;
        }
        if (skid) {
            if (slot->type == type) {
                if (now > 0.2f + slot->time) {
                    Append_hm(t, idx, car, w);
                    slot->time = now;
                } else {
                    Update_hm(t, idx, car, w);
                }
            } else {
                Start_hm(t, idx, car, w);
            }
            slot->type = type;
        } else {
            slot->type = -1;
        }
    } else {
        slot->type = -1;
    }
}

void UpdateSkidMarks(const SkidEntry* car_entry, int n) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    f32 maxd = 40000.0f;
    f32 now = GetWorldTime();
    for (int i = 0; i < n; i++, car_entry++) {
        if (car_entry->dist < maxd && car_entry->car->surface == gCarLastSurfaces[car_entry->index] && car_entry->active) {
            for (int w = 0; w < 4; w++) {
                UpdateWheelSkid(car_entry, w, now);
            }
        } else {
            gSkidWheelSlots[car_entry->index * 4 + 0].type = -1;
            gSkidWheelSlots[car_entry->index * 4 + 1].type = -1;
            gSkidWheelSlots[car_entry->index * 4 + 2].type = -1;
            gSkidWheelSlots[car_entry->index * 4 + 3].type = -1;
        }
        gCarLastSurfaces[car_entry->index] = car_entry->car->surface;
    }
}

}  // extern "C"
