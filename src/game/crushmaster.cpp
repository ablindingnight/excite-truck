// Crush challenge master (0x80171D38-0x80176460): the "crushmaster" game mode. The player hunts AI trucks
// in an arena before the clock runs out; kills are graded by distance and speed ("cr_kill_ok"/"cr_awesome"),
// a radar points at the remaining trucks and crushed trucks respawn away from the forbidden zones
// ("crush_nogo.val"). Tuning comes from the config's "crush_table". It shares the results overlay with the
// ring challenge. Names are guesses apart from the strings.
//
// CrushResults, CrushMaster and CrushSubTaskMgr live in an anonymous namespace and their methods from
// ~CrushMaster on are inline, so CodeWarrior emits them at the end of the unit after the two vtables, with
// their literals pooled behind them (the original .data layout; see betarace.cpp). vfF8 calls Reset/Load
// instead of inlining them, so it is compiled without inlining.
#include "game/common.h"
#include "game/deity.h"
#include "game/sound.h"
#include "game/valuebinding.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/ilayout.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/locstring.h"
#include "game/raceprog.h"
#include "game/joy.h"
#include "game/respawn.h"
#include <revolution/MTX/vec.h>
#include "game/rigid.h"
#include "game/carbody.h"
#include <stdarg.h>

// Art animation player (artanim.cpp).
struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"

class GameSound;
extern f32 gPhysicsTime;  // time

extern "C" {
void* memset(void* dst, int c, u32 n);
u32 strlen(const char* s);
double sqrt(double x);
double cos(double x);
double sin(double x);
double fmod(double x, double y);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void SafeSprintf(char* buf, int size, const char* fmt, ...);
void FormatIntegerBuffer(char* buf, int size, int value);         // number with separators
void FormatTime(char* buf, int size, int digits, f32 v);  // fixed-point number
int FindGradeForScore(int score);                                // grade for a score
void fn_802ADDD8(void* p, int a);
s32 LoadOverlayLayout(const char* name);
s32 GetDifficultyLevel(void);
s32 GetDifficultyTuningString(const char* key);
int GetHumanPlayerCount(void);  // number of cars
f32 GetRandomFloatInRange(int n, f32 lo, f32 hi);  // random float
}

// JoyStatus: game/joy.h.
extern "C" {
int ReadJoyStatus(JoyStatus* out, int chan);
s32* fn_801297F4(void);  // button mapping
}

struct BoundSet;

extern "C" {
BoundSet* LoadBoundSet(const char* name);
void DeleteBoundSet(BoundSet* s);
int IsPointInBoundSet(BoundSet* s, f32 x, f32 y);
int IsOverWater(const ValVec3* p);
s32 LoadTextureByName(const char* name, int a);  // load texture
void gxForgetTexture(s32 tex);
}

static inline ValueBinding Bind(s32 t, const char* n, void* p) {
    ValueBinding b;
    b.type = t;
    b.name = n;
    b.ptr = p;
    return b;
}

extern const ValueBinding lbl_802FAA40;


const char* GetGradeDisplayName(int grade);
void* operator new(size_t size, const char* tag);

#include "game/configroot.h"
#include "game/strcopy.h"
#include "game/makeilpos.h"
#include "game/mathutil.h"

ConfigRoot* GetRaceEventInfo(void);


extern "C" GameSound* CreateSound2D(const char* name, int a);

static inline void Play(GameSound* s) {
    if (s) {
        s->Play();
    }
}

static inline void PlayIdle(GameSound* s) {
    if (s && !s->playing) {
        s->Play();
    }
}

static inline void Stop(GameSound* s) {
    if (s) {
        s->Stop();
    }
}


#define CLAMP01(x) ((x) = MIN(1.0f, (x)), (x) = MAX((x), 0.0f))

static inline f32 InvLerpClamped(f32 a, f32 b, f32 x) {
    f32 t = (x - a) / (b - a);
    CLAMP01(t);
    return t;
}

static inline f32 Remap(f32 x, f32 x0, f32 x1, f32 y0, f32 y1) { return Lerp(y0, y1, InvLerpClamped(x0, x1, x)); }



// Respawn, CarPlace: game/respawn.h.
#include "game/zoneresults.h"

extern "C" RaceCarRec* GetRaceCarRec(int id);

// Camera: common.h's PlainValMatrix.
extern "C" {
PlainValMatrix* GetCameraMatrix(void);
void DetachWheelFromCar(RaceCarRec* car, int wheel);
}

// Interval timer on the race clock (0x8001DAE0..), shared with zone and stdoverlay.
#include "game/timer.h"
#include "game/clamp01.h"
#include "game/nearzero.h"
#include "game/round.h"
#include "game/tadds.h"
#include "game/tscale.h"

// Arrow/marker vertex.
struct MarkVtx {
    ValVec3 pos;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u;        // offset 0x10
    f32 v;        // offset 0x14
};

extern "C" {
void BeginTexturedDrawWorld(s32 tex);
void fn_802C8DB8(MarkVtx* v, int nv, const u16* idx, int ni);
void EndTexturedDraw(void);
}

extern f32 __float_epsilon[];  // FLT_EPSILON

static inline void SetLen(ValVec3* v, f32 len) {
    f32 m = PSVECMag((const Vec*)v);
    if (!((f32)__fabs(m) <= __float_epsilon[0])) {
        f32 k = len / m;
        v->x *= k;
        v->y *= k;
        v->z *= k;
    }
}

static inline void Add(ValVec3* out, const ValVec3* a, const ValVec3* b) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}


// "crush_table" settings.
struct CrushTuning {
    f32 speedA;         // offset 0x0
    f32 speedB;         // offset 0x4
    f32 speedATime;     // offset 0x8
    f32 speedBTime;     // offset 0xC
    u8 alwaysRadar;     // offset 0x10
    u8 infTurbo;        // offset 0x11
    u8 pad12[2];
    s32 pointsPerKill;  // offset 0x14
    u8 timeInSeconds;   // offset 0x18
    u8 pad19[3];
    f32 killOk;         // offset 0x1C
    f32 awesome;        // offset 0x20
    f32 killDist;       // offset 0x24
    f32 killSpeed;      // offset 0x28
};

namespace {
class CrushResults {
public:
    CrushResults(void) {
        layout = 0;
        sBonus = 0;
        sNoBonus = 0;
        s1C = 0;
        s24 = 0;
        s28 = 0;
        s2C = 0;
        memset(killScore, '0', 3);
        killScore[3] = 0;
        memset(timeLeft, '0', 3);
        timeLeft[3] = 0;
        memset(bonusTitle, '0', 3);
        bonusTitle[3] = 0;
        memset(finalScore, '0', 3);
        finalScore[3] = 0;
        memset(grade, '0', 3);
        grade[3] = 0;
        memset(noBonusScore, '0', 3);
        noBonusScore[3] = 0;
        memset(timeBonus, '0', 3);
        timeBonus[3] = 0;
        memset(bB2, '0', 3);
        bB2[3] = 0;
        memset(bC6, '0', 3);
        bC6[3] = 0;
        memset(complete, '0', 3);
        complete[3] = 0;
    }
    ~CrushResults(void) { Unload(); }
    void Unload(void) {
        if (layout) {
            delete layout;
            layout = 0;
        }
        if (sBonus) {
            delete sBonus;
            sBonus = 0;
        }
        if (sNoBonus) {
            delete sNoBonus;
            sNoBonus = 0;
        }
        if (s1C) {
            delete s1C;
            s1C = 0;
        }
        if (s24) {
            delete s24;
            s24 = 0;
        }
        if (s28) {
            delete s28;
            s28 = 0;
        }
        if (s2C) {
            delete s2C;
            s2C = 0;
        }
    }
    void Update(int score, int kills, int bonus);
    void Reset(void);
    void Load(void);
    // Accessor name unproven. The key handler reads the state through it once and directly afterwards,
    // which is why retail loads the field twice (this used to be forced with a volatile field).
    int Active(void) const { return state != 0; }
    void Init(void);
    s32 state;  // offset 0x0
    f32 start;         // offset 0x4
    u8 b8;             // offset 0x8
    u8 b9;             // offset 0x9
    u8 padA[2];
    ArtAnimManager* layout; // offset 0xC: the results' art animation player
    u8 noBonus;        // offset 0x10
    u8 pad11[3];
    GameSound* sBonus;    // offset 0x14
    GameSound* sNoBonus;  // offset 0x18
    GameSound* s1C;       // offset 0x1C
    u8 b20;            // offset 0x20
    u8 pad21[3];
    GameSound* s24;       // offset 0x24
    GameSound* s28;       // offset 0x28
    GameSound* s2C;       // offset 0x2C
    char killScore[0x14];   // offset 0x30
    char timeLeft[0x14];    // offset 0x44
    char bonusTitle[0x14];  // offset 0x58
    char finalScore[0x14];  // offset 0x6C
    char grade[0xA];        // offset 0x80
    char noBonusScore[0x14];  // offset 0x8A
    char timeBonus[0x14];   // offset 0x9E
    char bB2[0x14];         // offset 0xB2
    char bC6[0x14];         // offset 0xC6
    char complete[0x14];    // offset 0xDA
    u8 padEE[2];
    s32 fF0;   // offset 0xF0
    s32 fF4;   // offset 0xF4
    s32 fF8;   // offset 0xF8
    s32 fFC;   // offset 0xFC
    s32 f100;  // offset 0x100
    s32 f104;  // offset 0x104
};
}

union ElemColor {
    u32 all;  // 0xAARRGGBB (alpha in the top byte)
};

struct TextElem {
    TextElem(void) {}
    const char* name;     // offset 0x0
    V2 pos;               // offset 0x4
    s32 elemJust;         // offset 0xC
    f32 scale;            // offset 0x10
    u32 just;             // offset 0x14
    ElemColor color;      // offset 0x18
    const char* defText;  // offset 0x1C
};

struct Box {
    Box(void) {}
    const char* name;  // offset 0x0
    V2 pos;            // offset 0x4
    s32 c;             // offset 0xC
    f32 w;             // offset 0x10
    f32 h;             // offset 0x14
    ElemColor color;   // offset 0x18
};

// Owns the mode's HUD layout.
struct LayoutRef {
    void Free(void);
    ILayout* p;  // offset 0x0
};

extern "C" int IsPlayerCar(int id);


// The race's per-mode hooks (0x2C vtable, all pure).
class ISubTaskMgr {
public:
    virtual ~ISubTaskMgr(void) = 0;
    virtual int vf0C(V2* pos, f32* speed, int car, int d, u32* flags) = 0;
    virtual int vf10(V2* pos, f32* speed, int car, int d, u32* flags) = 0;
    virtual int vf14(void) = 0;
    virtual void vf18(int a, int b) = 0;
    virtual int vf1C(void) = 0;
    virtual void vf20(void) = 0;
    virtual void vf24(void) = 0;
    virtual int vf28(void) = 0;
};

inline ISubTaskMgr::~ISubTaskMgr(void) {}

class CSubTaskMgr : public ISubTaskMgr {
public:
    virtual ~CSubTaskMgr(void) {}
    virtual int vf0C(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual int vf10(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual int vf14(void);
    virtual void vf18(int a, int b);
    virtual int vf1C(void);
    virtual void vf20(void);
    virtual void vf24(void);
    virtual int vf28(void);
};

namespace {
class CrushMaster;
}

// Where an AI truck is headed.
struct CrushTarget {
    u8 b0;        // offset 0x0
    u8 pad1[0xF];
    s32 f10;      // offset 0x10
    f32 x;        // offset 0x14
    f32 y;        // offset 0x18
    f32 speed;    // offset 0x1C
    f32 until;    // offset 0x20
};


// Per-car crush state.
struct CrushCar {
    s32 Score(void);
    void ClearHist(void) { memset(f10, 0, 8); }
    u8 active;    // offset 0x0
    u8 human;     // offset 0x1
    u8 pad2[2];
    s32 bonus;    // offset 0x4
    s32 f8;       // offset 0x8
    s32 fC;       // offset 0xC
    bool f10[8];  // offset 0x10
    f32 f18;      // offset 0x18
};

struct SpawnList : ArrayRef<V2> {
    SpawnList(void) : ArrayRef<V2>(storage, 16) {}
    V2 storage[16];  // offset 0xC
};

namespace {
class CrushMaster : public GameMode {
public:
    CrushMaster(void);
    virtual ~CrushMaster(void);
    virtual void vfF8(void);
    virtual void vfFC(void);
    virtual int Started1C(int car);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual int vf20(int car) const;
    virtual int vf24(void) const;
    virtual int vf54(int p);
    virtual void vfA8(int car, int b);
    virtual void vfB8(ZoneResults* r);
    virtual void vf44(void);
    virtual int vfA0(Respawn* out, int idx, int c);
    virtual void vf4C(int p) const;
    virtual void vf50(int p);
    virtual int vf3C(int view);
    virtual f32 vf38(void);
    virtual int vf64(void);
    virtual int vf5C(int p) const;
    virtual int vf68(void) const;
    virtual int vf8C(int p, int key);
    virtual void* vfE8(void);
    void DrawKills(int car) const;
    void LoadTuning(ValueNode* t);
    int AliveAI(void) const {
        int n = 0;
        int i;
        for (i = 0; i < nCars; i++) {
            if (!cars[i].human && cars[i].active) {
                n++;
            }
        }
        return n;
    }
    void Finish(f32 now);
    f32 TimeLeft(f32 now) const { return endTime - now; }
    SpawnList spawns;          // offset 0x4
    CrushCar cars[8];          // offset 0x90
    s32 nCars;                 // offset 0x170
    Timer t174;                // offset 0x174
    Timer t17C;                // offset 0x17C
    Timer t184;                // offset 0x184
    Timer t18C;                // offset 0x18C
    u8 b194;                   // offset 0x194
    u8 pad195[3];
    s32 radarTex;              // offset 0x198
    f32 endTime;               // offset 0x19C
    f32 finishTime;            // offset 0x1A0
    f32 timeout;               // offset 0x1A4
    LayoutRef layout;          // offset 0x1A8
    CrushResults results;    // offset 0x1AC
    GameSound* sPreRace;          // offset 0x2B4
    u8 b2B8;                   // offset 0x2B8
};

class CrushSubTaskMgr : public CSubTaskMgr {
public:
    CrushSubTaskMgr(CrushMaster* m) {
        nCars = GetHumanPlayerCount();
        master = m;
    }
    // implicit dtor
    virtual int vf0C(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual int vf10(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual void vf24(void);
    virtual void vf20(void);
    virtual int vf14(void);
    virtual int vf1C(void);
    virtual void vf18(int a, int b);
    CrushTarget targets[8];  // offset 0x4
    s32 nCars;               // offset 0x124
    CrushMaster* master;     // offset 0x128
};
}

ModuleTag lbl_8055E390;
extern const u32 lbl_8055E398 = MakeILPos(0xFFFF, 0);
extern const u32 lbl_8055E39C = MakeILPos(0xFFFF, 0);
static UnkStatic123s lbl_80430378;
extern const u32 lbl_8055E3A0 = MakeILPos(0x7F00, 0);
static CrushTuning gCrushTuningValues;
BoundSet* gCrushNoGoBounds;
s32 gCrushWhiteTexture;

extern "C" {

static inline void Rotate(V2* v, f32 a) {
    f32 cs;
    f32 sn;
    f32 tx = v->x;
    cs = cos(a);
    sn = sin(a);
    v->x = v->x * cs - v->y * sn;
    v->y = tx * sn + v->y * cs;
}

int IsTurboButtonPressed(int chan) {
    JoyStatus s;
    int r = 0;
    if (ReadJoyStatus(&s, chan) && s.buttons[fn_801297F4()[12]]) {
        r = 1;
    }
    return r;
}

void DetachAllWheels(int id) {
    RaceCarRec* car = GetRaceCarRec(id);
    int i;
    for (i = 0; i < 4; i++) {
        DetachWheelFromCar(car, i);
    }
}

int IsInCrushForbiddenZone(const V2* p) {
    int r = 0;
    if (gCrushNoGoBounds && IsPointInBoundSet(gCrushNoGoBounds, p->x, p->y)) {
        r = 1;
    }
    return r;
}

int IsCrushPositionClear(const V2& p) {
    ValVec3 v;
    f32 x;
    f32 z;
    z = p.y;
    x = p.x;
    v.x = x;
    v.y = 10.0f;
    v.z = z;
    if (IsOverWater(&v)) {
        return 0;
    }
    if (gCrushNoGoBounds && IsPointInBoundSet(gCrushNoGoBounds, p.x, p.y)) {
        return 0;
    }
    return 1;
}

// Whether the car is a player's ('PCAR') rather than the AI's.
int IsPlayerCar(int id) { return (u32)GetRaceCarRec(id)->type == 'PCAR'; }

static inline V2 LerpV(const V2* a, const V2* b, f32 t) {
    V2 r;
    f32 dy = b->y - a->y;
    f32 dx = b->x - a->x;
    r.y = a->y + t * dy;
    r.x = a->x + t * dx;
    return r;
}

static inline f32 DistV(const V2* a, const V2* b) {
    V2 d;
    d.y = a->y - b->y;
    d.x = a->x - b->x;
    return sqrt(d.x * d.x + d.y * d.y);
}

int IsCrushPathClear(const V2* a, const V2* b) {
    f32 len = DistV(a, b);
    f32 step = 3.0f / len;
    f32 t;
    for (t = step; t < 1.0f - step; t += step) {
        if (!IsCrushPositionClear(LerpV(a, b, t))) {
            return 0;
        }
    }
    return 1;
}

V2 FindClearCrushSpot(const V2* c, int tries, f32 r0, f32 dr) {
    V2 p;
    f32 r = r0;
    while (tries-- > 0) {
        V2 o;
        o.x = r;
        o.y = 0.0f;
        Rotate(&o, GetRandomFloatInRange(3, 0.0f, 6.2831855f));
        p.x = c->x + o.x;
        p.y = c->y + o.y;
        if (IsCrushPositionClear(p)) {
            break;
        }
        r += dr;
    }
    return p;
}

u32 DarkenColor(u32 c) { return ((c >> 1) & 0x7F7F7F) | (c & 0xFF000000); }

void DrawArrowMarker(const ValVec3* at, u32 color, f32 size) {
    ValVec3 up;
    ValVec3 fwd;
    ValVec3 side;
    MarkVtx v[5];
    f32 w = 0.66f * size;
    u32 dark;
    int i;
    up.x = 0.0f;
    up.y = -1.0f;
    up.z = 0.0f;
    side.x = 1.0f;
    side.y = 0.0f;
    side.z = 0.0f;
    fwd.x = 0.0f;
    fwd.y = 0.0f;
    fwd.z = 1.0f;
    SetLen(&up, -size);
    SetLen(&side, w / 2.0f);
    SetLen(&fwd, w / 2.0f);
    v[0].pos.x = 0.0f;
    v[0].pos.y = 0.0f;
    v[0].pos.z = 0.0f;
    TAddS(&v[1].pos, &up, &side, -1.0f);
    TAddS(&v[2].pos, &up, &side, 1.0f);
    TAddS(&v[3].pos, &up, &fwd, -1.0f);
    TAddS(&v[4].pos, &up, &fwd, 1.0f);
    dark = DarkenColor(color);
    for (i = 0; i < 5; i++) {
        v[i].color = color;
        v[i].u = 0.1f * i;
        v[i].v = 0.1f * i;
        Add(&v[i].pos, &v[i].pos, at);
    }
    v[0].color = dark;
    {
        u16 idx[6] = {0, 1, 2, 0, 4, 3};
        BeginTexturedDrawWorld(gCrushWhiteTexture);
        fn_802C8DB8(v, 5, idx, 6);
        EndTexturedDraw();
        i = 5;
        MarkVtx* p = v;
        while (i--) {
            p->color &= 0x3FFFFFFF;
            p++;
        }
        BeginTexturedDrawWorld(-1);
        fn_802C8DB8(v, 5, idx, 6);
        EndTexturedDraw();
    }
}


static inline f32 Parab(f32 t, f32 w) {
    f32 x = t - w;
    return 1.0f - x * x / (w * w);
}

static inline ValVec3* CamPos(void) { return &GetCameraMatrix()->origin; }

void DrawCarArrowMarker(int id) {
    RaceCarRec* car = GetRaceCarRec(id);
    f32 size = Remap(PSVECDistance((const Vec*)((ValVec3*)&car->mtx.pos), (const Vec*)(CamPos())), 200.0f, 700.0f, 14.0f, 28.0f);
    ValVec3 p;
    p.x = car->mtx.pos.x;
    p.y = car->mtx.pos.y;
    p.z = car->mtx.pos.z;
    {
        f32 lo = 4.0f;
        f32 h = 40.0f;
        f32 now = gPhysicsTime;
        p.y += lo + h * Parab(fmod(3.742f * (2.0f * id) + now, 2.0), 1.0f);
    }
    DrawArrowMarker(&p, 0xFFFFFF00, size);
}

f32 CalculateSpeedInterpolation(f32 t) {
    return Remap(t, gCrushTuningValues.speedATime, gCrushTuningValues.speedBTime, gCrushTuningValues.speedA, gCrushTuningValues.speedB);
}

int CalculateKillRating(int killer, int victim) {
    RaceCarRec* a = GetRaceCarRec(killer);
    RaceCarRec* b = GetRaceCarRec(victim);
    f32 d = PSVECDistance((const Vec*)((ValVec3*)&a->vel), (const Vec*)((ValVec3*)&b->vel));
    f32 sp = a->speed;
    f32 f = gCrushTuningValues.killDist * d + gCrushTuningValues.killSpeed * sp;
    int r = 0;
    if (f >= gCrushTuningValues.awesome) {
        r = 2;
    } else if (f >= gCrushTuningValues.killOk) {
        r = 1;
    }
    return r;
}

}  // extern "C"

void* CrushMaster::vfE8(void) {
    return new ("subtaskmgr") CrushSubTaskMgr(this);
}

void CrushResults::Update(int score, int kills, int bonus) {
    if (layout) {
        int shown;
        int n;
        FormatIntegerBuffer(killScore, 0x14, kills);
        shown = bonus;
        n = 0;
        if (bonus && start > 0.0f) {
            f32 now = gPhysicsTime;
            f32 t = InvLerpClamped(0.0f, 1.0f, now - start);
            n = Lerp(0.0f, 0.5f + bonus, t);
            shown = bonus - n;
        }
        SafeSprintf(timeLeft, 0x14, "%d", n);
        if (noBonus) {
            SafeStrCopy(timeBonus, "", 0x14);
            SafeStrCopy(bonusTitle, "", 0x14);
        } else {
            static LocString s("ResultsOverlay:TIME_BONUS_CAPS");
            FormatTime(timeBonus, 0x14, 2, shown);
            SafeStrCopy(bonusTitle, s.Get(), 0x14);
        }
        FormatIntegerBuffer(finalScore, 0x14, score);
        FormatIntegerBuffer(noBonusScore, 0x14, score - bonus);
        {
            int g = FindGradeForScore(score);
            if (g != -1) {
                SafeStrCopy(grade, GetGradeDisplayName(g), 0xA);
            } else {
                SafeStrCopy(grade, "-", 0xA);
            }
        }
        if (fF8) {
            b8 = 0;
        }
        switch (state) {
        case 0:
            layout->Start(fF4);
            if (strlen(complete)) {
                PlayIdle(s2C);
            } else {
                PlayIdle(s28);
            }
            if (bonus > 0) {
                Play(sBonus);
            } else {
                Play(sNoBonus);
            }
            state = 1;
            break;
        case 1:
            if (fFC && start < 0.0f) {
                start = gPhysicsTime;
            }
            if (fFC == 2 && !b20) {
                b20 = 1;
                Play(s1C);
            }
            if (f100) {
                layout->PauseAnim(fF4);
                state = 2;
            }
            break;
        case 2:
            if (b9) {
                layout->Resume(fF4);
                Play(s24);
                state = 3;
            }
            break;
        case 3:
            if (f104) {
                layout->PauseAnim(fF4);
                state = 4;
            }
            break;
        case 4:
            break;
        }
        layout->Update();
    }
}

// Loads the crush assets: forbidden zones, zone and radar textures, the pre-race sound.
static inline void CrushSetup(CrushMaster* m) {
    const char* nogo = "crush_nogo.val";
    gCrushNoGoBounds = LoadBoundSet(nogo);
    gCrushWhiteTexture = LoadTextureByName("white_zr.tex", 0);
    m->radarTex = LoadTextureByName("ovradar.tex", 0);
    if (gCrushNoGoBounds) {
        DebugPrint("crush: Loaded forbidden zones from %s", nogo);
    }
    m->sPreRace = CreateSound2D("chal_prerace.sfx", 1);
    m->b2B8 = 0;
}

inline CrushMaster::CrushMaster(void) : t174(0.0f), t17C(2.0f), t184(1.5f), t18C(1.5f) { CrushSetup(this); }

extern "C" CrushMaster* CreateCrushMaster(void*) { return new ("crushmaster") CrushMaster; }

inline CrushMaster::~CrushMaster(void) {
    if (sPreRace) {
        delete sPreRace;
    }
    if (gCrushNoGoBounds) {
        DeleteBoundSet(gCrushNoGoBounds);
        gCrushNoGoBounds = 0;
    }
    gxForgetTexture(gCrushWhiteTexture);
    gxForgetTexture(radarTex);
}

// Helper name unproven: a table of the config file by (hashed) name.
static inline ValueNode* FindTable(const char* name) {
    const char* key = (const char*)GetDifficultyTuningString(name);
    return GetRaceEventInfo()->vals->FindChild(key);
}

// Helper name unproven: reads the crush_table tuning values.
inline void CrushMaster::LoadTuning(ValueNode* t) {
    timeout = t->GetFloat("timeout", 180.0f);
    gCrushTuningValues.speedA = 0.44444445f * t->GetFloat("ai_speed_a", 160.0f);
    gCrushTuningValues.speedB = 0.44444445f * t->GetFloat("ai_speed_b", 100.0f);
    gCrushTuningValues.speedATime = t->GetFloat("ai_speed_a_time", 60.0f);
    gCrushTuningValues.speedBTime = t->GetFloat("ai_speed_b_time", 120.0f);
    gCrushTuningValues.alwaysRadar = t->GetBool("always_show_radar", 0);
    gCrushTuningValues.infTurbo = t->GetBool("infinite_turbo", 0);
    gCrushTuningValues.pointsPerKill = t->GetInt("points_per_kill", 10);
    gCrushTuningValues.timeInSeconds = t->GetBool("show_time_in_seconds", 0);
    gCrushTuningValues.killOk = t->GetFloat("cr_kill_ok", 10.0f);
    gCrushTuningValues.awesome = t->GetFloat("cr_awesome", 30.0f);
    gCrushTuningValues.killDist = t->GetFloat("killfactor_dist", 1.0f);
    gCrushTuningValues.killSpeed = t->GetFloat("killfactor_speed", 0.2f);
}

// Helper name unproven: results set-up. Load and Reset stay out of line here (an inlined body does not
// expand inlines defined after it), which is what the target shows; no pragma is needed.
inline void CrushResults::Init(void) {
    layout = new ("ArtAnimManager") ArtAnimManager(1);
    Load();
    Reset();
}

inline void CrushMaster::vfF8(void) {
    int i;
    layout.p = (ILayout*)LoadOverlayLayout("crushlyt.val");
    nCars = GetHumanPlayerCount();
    for (i = 0; i < nCars; i++) {
        cars[i].human = IsPlayerCar(i);
        cars[i].active = 1;
        cars[i].f18 = -1.0f;
        cars[i].fC = 0;
        cars[i].f8 = 0;
        cars[i].bonus = 0;
        cars[i].ClearHist();
    }
    LoadTuning(FindTable("crush_table"));
    spawns.count = 0;
    {
        ValueNode* sp = GetRaceEventInfo()->vals->FindChild("spawns");
        if (sp) {
            int k;
            for (k = 0;; k++) {
                char name[0x20];
                SafeSprintf(name, 0x20, "point%d", k);
                if (!sp->Has(name) || spawns.count + 1 > spawns.cap) {
                    break;
                }
                {
                    ValPoint pt = sp->GetPoint(name);
                    V2* d = &spawns.data[spawns.count++];
                    d->x = pt.x;
                    d->y = pt.y;
                }
            }
        }
    }
    results.Init();
    DebugPrint("crush: timeout %.0f (%.0f->%.0f at (%.0f->%.0f)", timeout, gCrushTuningValues.speedA / 0.44444445f,
                gCrushTuningValues.speedB / 0.44444445f, gCrushTuningValues.speedATime, gCrushTuningValues.speedBTime);
}

inline void CrushResults::Reset(void) {
    state = 0;
    start = -1.0f;
    b8 = 1;
    b9 = 0;
    noBonus = 0;
    fF8 = 0;
    fFC = 0;
    f100 = 0;
    f104 = 0;
    if (layout) {
        layout->StopAll();
    }
    Stop(sBonus);
    Stop(sNoBonus);
    Stop(s1C);
    b20 = 0;
    Stop(s24);
    Stop(s28);
    Stop(s2C);
}

inline void CrushResults::Load(void) {
    ValueBinding b[16] = {
        Bind(3, "time_left", &fF8),
        Bind(3, "time_bonus", &fFC),
        Bind(3, "grade", &f100),
        Bind(3, "final_score", &f104),
        Bind(1, "kill_score", killScore),
        Bind(1, "time_bonus", timeLeft),
        Bind(1, "time_bonus_title_caps", bonusTitle),
        Bind(1, "final_score", finalScore),
        Bind(1, "grade", grade),
        Bind(1, "final_score_no_time_bonus", noBonusScore),
        Bind(1, "time_left", timeBonus),
        Bind(1, "challenge_complete_1", bB2),
        Bind(1, "challenge_complete_2", bC6),
        Bind(1, "out_of_time_message", complete),
        Bind(2, "difficulty_level", &fF0),
        lbl_802FAA40,
    };
    SafeStrCopy(noBonusScore, "100", 0x14);
    SafeStrCopy(timeLeft, "50", 0x14);
    SafeStrCopy(finalScore, "150", 0x14);
    FormatTime(timeBonus, 0x14, 2, 75.0f);
    fF0 = GetDifficultyLevel() + 1;
    fF4 = layout->Add("a_crush_finish.val", (int)(b));
    sBonus = CreateSound2D("pr_crushchal1.sfx", 1);
    sNoBonus = CreateSound2D("pr_crushchal1_nobonus.sfx", 1);
    s1C = CreateSound2D("pr_crushchal2.sfx", 1);
    s24 = CreateSound2D("pr_transition.sfx", 1);
    s28 = CreateSound2D("levelup.sfx", 1);
    s2C = CreateSound2D("timeout.sfx", 1);
}

template <class T> void FreeRef(T& r) {
    if (r.p) {
        delete r.p;
        r.p = 0;
    }
}

inline void CrushMaster::vfFC(void) {
    results.Unload();
    FreeRef(layout);
}


inline int CrushMaster::Started1C(int car) { return AliveAI() != 0; }

int IsLoadingActive(void);

extern "C" {
void UpdateDashHelper(void);
void FormatAndLayoutTextElement(const TextElem* a, const TextElem* b, const char* fmt, f32 t, ...);
f32 GetTextElemWidth(TextElem* e, const char* text);
s32 GetGradeScoreThreshold(s32 a);
s32 GetPassingGrade(void);
}  // extern "C"
void UpdateContinueOverlay(void);
extern "C" {
void DrawRadar(ILayout* l, s32 tex, int car, f32 size);  // radar
void DrawLayoutArtPart(ILayout* l, Box* b, const char* art, int part);
void DrawTextElementf(TextElem* e, const char* fmt, ...);
void DrawTextElemDefault(TextElem* e);
void InterpolateTextElement(TextElem* out, const TextElem* a, const TextElem* b, f32 t);
void PrintLayoutText(ILayout* l, const char* name, const char* fmt, ...);
void DrawLayoutArtByName(ILayout* l, const char* box, const char* set, int part);
void fn_80130978(char* buf, int size, f32 v);
f32 GetWorldTime(void);
}  // extern "C"
void UpdateScoreOverlays(int id, int score);
extern "C" {
int vsprintf(char* buf, const char* fmt, va_list args);
}

extern "C" {
int GetViewCar(int view);
void RestoreCarDamage(RaceCarRec* car);
void ResetGroundHint(s16* h);
f32 fn_801DCF48(int a, f32 x, f32 z);  // ground height
void PlaceCarOnGround(CarPlace* r, V2* pos, V2* dir);
f32 CalculateFrameTime(void);  // race time
int IsTutorialTaskActive(void);
int fn_80179650(void);
}  // extern "C"
int fn_80009C84(void);
extern "C" {
void PushRaceScoreAndGrade(int id, s32 total, s32 grade);
void RecordAwardRaceTime(int id, int done, f32 t);
int GetPlayerCarIndex(int view);
const char* GetLocalizedString(const char* key);  // localize
}

inline s32 CrushCar::Score(void) { return bonus + gCrushTuningValues.pointsPerKill * (fC + f8); }

inline void CrushMaster::Finish(f32 now) {
    int i;
    for (i = 0; i < nCars; i++) {
        CrushCar* c = &cars[i];
        if (c->active) {
            c->active = 0;
            c->f18 = now;
        }
        if (c->human) {
            s32 g = FindGradeForScore(c->Score());
            PushRaceScoreAndGrade(i, c->Score(), g);
            RecordAwardRaceTime(i, 1, c->bonus);
        }
    }
    finishTime = now;
}

inline void CrushMaster::vf0C(void) {
    f32 now = gPhysicsTime;
    int i;
    if (!b2B8 && CalculateFrameTime() < 6.75f) {
        b2B8 = 1;
        if (sPreRace && !IsTutorialTaskActive() && fn_80179650() == 1 && !fn_80009C84()) {
            sPreRace->Play();
        }
    }
    if (CalculateFrameTime() >= 0.0f) {
        endTime = now + timeout;
    }
    for (i = 0; i < nCars; i++) {
        if (cars[i].human && gCrushTuningValues.infTurbo) {
            GetRaceCarRec(i)->f25A0 = 0.0f;
        }
        if (!cars[i].human && !cars[i].active) {
            GetRaceCarRec(i)->f25A0 = 0.9f;
        }
    }
    if (!vf24()) {
        if (AliveAI() == 0 && !t174.Running()) {
            if (b194) {
                Finish(now);
            } else {
                t174.Start();
            }
            b194 = 1;
            SafeStrCopy(results.bB2, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_1"), 0x14);
            SafeStrCopy(results.bC6, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_2"), 0x14);
            SafeStrCopy(results.complete, "", 0x14);
        }
        {
            f32 left = endTime - now;
            left = 0.0f > left ? 0.0f : left;
            f32 mag = __fabs(left);
            if (mag <= __float_epsilon[0] && AliveAI() > 0) {
                SafeStrCopy(results.complete, GetLocalizedString("ResultsOverlay:TIMED_OUT"), 0x14);
                SafeStrCopy(results.bB2, "", 0x14);
                SafeStrCopy(results.bC6, "", 0x14);
                Finish(now);
            }
        }
    } else if (!t17C.Running()) {
        CrushCar* c = &cars[GetPlayerCarIndex(0)];
        int kills = c->f8 + c->fC;
        results.Update(c->Score(), gCrushTuningValues.pointsPerKill * kills, c->bonus);
    }
}

inline void CrushMaster::vf10(void) {
    int i;
    b194 = 0;
    endTime = timeout;
    finishTime = -1.0f;
    for (i = 0; i < nCars; i++) {
        cars[i].active = 1;
        cars[i].f18 = -1.0f;
        cars[i].fC = 0;
        cars[i].f8 = 0;
        cars[i].bonus = 0;
        cars[i].ClearHist();
    }
    t17C.Clear();
    t184.Clear();
    t18C.Clear();
    t174.Clear();
    results.Reset();
    Stop(sPreRace);
    b2B8 = 0;
}

static inline f32 Max0(f32 x) { return 0.0f > x ? 0.0f : x; }

inline int CrushMaster::vf20(int car) const {
    const CrushCar* c = &cars[car];
    int r = c->active;
    if (r) {
        r = !NearZero(Max0(TimeLeft(gPhysicsTime)));
    }
    return r;
}

inline int CrushMaster::vf24(void) const { return finishTime > 0.0f; }

inline int CrushMaster::vf54(int p) { return 8; }

// Helper name unproven: a free spot near p, dropped onto the ground. The spot is copied out of the call's
// temporary (the target keeps the returned pair above both locals and block-copies it).
static inline void SpotDst(ValVec3* dst, const ValVec3* p) {
    V2 c;
    c.x = p->x;
    c.y = p->z;
    V2 np = (const V2&)FindClearCrushSpot(&c, 99, 15.0f, 5.0f);
    dst->x = np.x;
    dst->y = 0.0f;
    dst->z = np.y;
    dst->y = fn_801DCF48(0, np.x, np.y);
}

static inline void NormV2(V2* d) {
    f32 len = sqrt(d->x * d->x + d->y * d->y);
    len = 0.01f > len ? 0.01f : len;
    d->x *= 1.0f / len;
    d->y *= 1.0f / len;
}



inline void CrushMaster::vfA8(int car, int b) {
    f32 t;
    int jump;
    RaceCarRec* rec;
    ValVec3* pos;
    if (cars[car].active) {
        CarPlace r;
        ValVec3 dst;
        ValVec3 v;
        V2 at;
        V2 to;
        V2 d;
        V2 fwd;
        rec = GetRaceCarRec(car);
        RestoreCarDamage(rec);
        r.hint = -1;
        ResetGroundHint(&r.hint);
        r.unk3C = 0;
        pos = (ValVec3*)&rec->mtx.pos;
        r.place = *(ValMatrix*)&rec->mtx;
        r.vel.x = 0.0f;
        r.vel.y = 0.0f;
        r.vel.z = 0.0f;
        at.x = rec->mtx.pos.x;
        at.y = rec->mtx.pos.z;
        if (IsOverWater(pos) || !IsCrushPositionClear(at)) {
            {
                SpotDst(&dst, pos);
            }
            jump = 0;
            if (IsOverWater(pos) && !IsInCrushForbiddenZone(&at)) {
                jump = 1;
            }
            if (jump) {
                t = 4.0f;
                v.x = dst.x - pos->x;
                v.y = dst.y - pos->y;
                v.z = dst.z - pos->z;
                TScale(&v, &v, 1.0f / t);
                v.y += 9.81f * t;
                r.place.origin.x = rec->mtx.pos.x;
                r.place.origin.y = rec->mtx.pos.y;
                r.place.origin.z = rec->mtx.pos.z;
                r.place.basis[1].x = 0.0f;
                r.place.basis[1].y = 1.0f;
                r.place.basis[1].z = 0.0f;
                r.place.basis[2].x = v.x;
                r.place.basis[2].y = 0.0f;
                r.place.basis[2].z = v.z;
                PSVECNormalize((const Vec*)&r.place.basis[2], (Vec*)&r.place.basis[2]);
                r.place.basis[0].Set(r.place.basis[2].z, 0.0f, -r.place.basis[2].x);
                r.vel = v;
            } else {
                to.x = dst.x;
                to.y = dst.z;
                d.x = dst.x - at.x;
                d.y = dst.z - at.y;
                NormV2(&d);
                PlaceCarOnGround(&r, &to, &d);
                r.place.origin.y += 3.0f;
                TScale(&r.vel, &r.place.basis[2], 8.888889f);
            }
        } else if (rec->mtx.rot.y.y < 0.2f) {
            fwd.x = rec->mtx.rot.z.x;
            fwd.y = rec->mtx.rot.z.z;
            NormV2(&fwd);
            PlaceCarOnGround(&r, &at, &fwd);
        }
        rec->SetState((const BodyState*)&r);  // slot 0x54
    }
}

inline void CrushMaster::vfB8(ZoneResults* r) {
    ZoneResults::Entry* e;
    int i;
    r->nCars = nCars;
    r->nHumans = 1;
    r->done = vf24();
    r->bC = 0;
    for (i = 0, e = r->entries; i < r->nCars; e++, i++) {
        e->b10 = IsPlayerCar(i) == 0;
        e->place = i;
        e->score = cars[i].Score();
    }
}

inline void CrushMaster::vf44(void) {
    if (CalculateFrameTime() < 0.0f && !IsLoadingActive()) {
        int n = GetHumanPlayerCount();
        int i;
        for (i = 0; i < n; i++) {
            if (i != GetViewCar(-1) && vf20(i)) {
                DrawCarArrowMarker(i);
            }
        }
    }
}

inline int CrushMaster::vfA0(Respawn* out, int idx, int c) {
    if (idx < spawns.count) {
        V2* p = &spawns.data[idx];
        V2 d;
        f32 k = -1.0f;
        d.x = p->x * k;
        d.y = p->y * k;
        NormV2(&d);
        PlaceCarOnGround(out, p, &d);
        out->mode = 2;
        out->unk48 = 0;
        out->unk4C = 0;
        return 1;
    }
    return 0;
}

static inline f32 Ease(f32 t) {
    if (t < -1.0f) {
        return -1.0f;
    } else if (t > 1.0f) {
        return 1.0f;
    } else if (t > 0.0f) {
        return t * (-2.0f * t * t) + 3.0f * t * t;
    } else {
        return t * (-2.0f * t * t) - 3.0f * t * t;
    }
}

extern "C" {
static inline void UpdateTextElementFormat(ILayout* l, const char* from, const char* to, f32 t, const char* fmt, ...);
}

// Helper name unproven: the kill icon column (its locals colour as an inlined body).
inline void CrushMaster::DrawKills(int car) const {
    const CrushCar* cc;
    int n;
    Box* icon;
    Box* hit;
    TextElem* col;
    int i;
    cc = &cars[car];
    n = nCars - 1;
    icon = (Box*)layout.p->FindBox("ring_set_icon");
    hit = (Box*)layout.p->FindBox("ring_set_hit");
    if (!hit) {
        hit = icon;
    }
    col = layout.p->Find("score_column");
    for (i = 0; i < n; i++) {
        int pts;
        Box b = *icon;
        b.pos.y += i * hit->h;
        bool killed = i < cc->f8;
        if (!killed) {
            b.color.all = 0x66FFFFFF;
        }
        DrawLayoutArtPart(layout.p, &b, "star_art", 0);
        if (cc->f10[i]) {
            V2 save = b.pos;
            b.pos.x += 5.0f;
            b.pos.y += 4.0f;
            DrawLayoutArtPart(layout.p, &b, "star_art", 0);
            b.pos = save;
        }
        pts = killed ? gCrushTuningValues.pointsPerKill * (cc->f10[i] + 1) : 0;
        if (pts) {
            TextElem t = *col;
            f32 xv = b.pos.x;
            f32 yv = b.pos.y;
            t.pos.x = xv + b.w / 2.0f;
            t.pos.y = yv + b.h / 2.0f;
            DrawTextElementf(&t, "%d", pts);
        }
    }
}

inline void CrushMaster::vf4C(int view) const {
    int car = GetViewCar(view);
    int radar = 1;
    if (!gCrushTuningValues.alwaysRadar && !IsTurboButtonPressed(view)) {
        radar = 0;
    }
    if (layout.p) {
        char buf[0x20];
        if (radar && vf20(car)) {
            f32 range = 140.0f;
            DrawRadar(layout.p, radarTex, car, range);
        }
        DrawKills(car);
        {
            if (gCrushTuningValues.timeInSeconds) {
                f32 left = endTime - GetWorldTime();
                left = 0.0f > left ? 0.0f : left;
                SafeSprintf(buf, 0x20, "%.0f", left);
            } else {
                f32 left = endTime - GetWorldTime();
                left = 0.0f > left ? 0.0f : left;
                fn_80130978(buf, 0x20, left);
            }
            if (AliveAI() > 0) {
                PrintLayoutText(layout.p, "timer", "%s", buf);
                DrawLayoutArtByName(layout.p, "stop_watch_art", "stop_watch_artset", 0);
            }
        }
        if (t184.Running()) {
            UpdateTextElementFormat(layout.p, "lame_kill_msg_0", "lame_kill_msg", Ease(t184.Progress()), 0);
        }
        if (t17C.Running()) {
            UpdateTextElementFormat(layout.p, "kill_msg_0", "kill_msg", Ease(t17C.Progress()), 0);
        }
        if (t18C.Running()) {
            UpdateTextElementFormat(layout.p, "awesome_kill_msg_0", "awesome_kill_msg", Ease(t18C.Progress()), 0);
        }
        if (t174.Running()) {
            UpdateTextElementFormat(layout.p, "player_wins_msg_0", "player_wins_msg", Ease(t174.Progress()), 0);
        }
    }
    UpdateScoreOverlays(GetViewCar(view), gCrushTuningValues.pointsPerKill * (cars[car].fC + cars[car].f8));
}

static inline void UpdateTextElementFormat(ILayout* l, const char* from, const char* to, f32 t, const char* fmt, ...) {
    TextElem* a = l->Find(from);
    TextElem* b = l->Find(to);
    TextElem e;
    if (a) {
        InterpolateTextElement(&e, a, b, t);
    } else {
        e = *b;
    }
    if (fmt) {
        va_list args;
        char buf[0x80];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x80) {
            GamePanic(" oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElementf(&e, "%s", buf);
    } else {
        DrawTextElemDefault(&e);
    }
}

inline void CrushMaster::vf50(int p) { vf4C(p); }

inline f32 CrushMaster::vf38(void) { return 7.75f; }

inline int CrushMaster::vf64(void) { return 1; }

inline int CrushMaster::vf5C(int p) const {
    GetViewCar(p);
    if (t17C.Running()) {
        vf4C(p);
    } else {
        if (results.b8) {
            vf4C(p);
        }
        if (results.layout) {
            results.layout->Draw(0);
        }
    }
    if (vf68()) {
        UpdateContinueOverlay();
    }
    return results.state != 4;
}

inline int CrushMaster::vf68(void) const { return results.state == 2; }

inline int CrushMaster::vf8C(int p, int key) {
    int r = 0;
    if (vf68() && key == 'X') {
        if (results.state == 2) {
            results.b9 = 1;
        }
        r = 1;
    } else if (results.Active()) {
        f32 now = gPhysicsTime;
        if (results.state == 1 && !results.noBonus && results.start > 0.0f && now - results.start < 1.0f) {
            results.noBonus = 1;
            if (results.layout) {
                results.layout->Rewind();
            }
            Stop(results.sBonus);
            Stop(results.sNoBonus);
            Stop(results.s28);
            Stop(results.s2C);
            results.start = gPhysicsTime - 1.0f;
            results.b8 = 0;
        }
        r = 1;
    }
    return r;
}


static inline void Blend(const TextElem* a, const TextElem* b, const char* text, f32 t) { FormatAndLayoutTextElement(a, b, text, t); }

static inline f32 Width(TextElem* e, const char* text) { return GetTextElemWidth(e, text); }

inline int CrushMaster::vf3C(int view) {
    f32 t = GetRaceProgress()->time;
    f32 end0 = 6.75f;
    f32 in0 = end0 - 0.8f;
    f32 full0 = in0 - 0.3f;
    f32 end1 = full0 - 0.15f;
    f32 in1 = end1 - 0.8f;
    f32 full1 = in1 - 0.3f;
    TextElem* h0 = layout.p->Find("intro_head_0");
    TextElem* h1 = layout.p->Find("intro_head_1");
    if (t < full1) {
        UpdateDashHelper();
    }
    if (!IsTutorialTaskActive()) {
        if (t < end0) {
            f32 k = Lerp(0.0f, 1.0f, Clamp01((t - in0) / (full0 - in0)));
            TextElem* body = layout.p->Find("star_body_0");
            TextElem* denom = layout.p->Find("star_body_1");
            UpdateScoreOverlays(GetViewCar(view), 0);
            if (h0 && h1 && body && denom) {
                char buf[0x14];
                Blend(h0, h1, GetLocalizedString("PreRaceOverlay:STARS_NEEDED"), Ease(k));
                FormatIntegerBuffer(buf, sizeof(buf), GetGradeScoreThreshold(GetPassingGrade()));
                {
                    TextElem e = *body;
                    e.pos.x -= 0.5f * Width(&e, buf);
                    Blend(&e, denom, buf, Ease(k));
                }
            }
        }
        if (t < end1) {
            f32 k;
            TextElem* body;
            TextElem* timer;
            DrawLayoutArtByName(layout.p, "stop_watch_art", "stop_watch_artset", 0);
            k = Lerp(0.0f, 1.0f, Clamp01((t - in1) / (full1 - in1)));
            body = layout.p->Find("time_body_0");
            timer = layout.p->Find("timer");
            if (h0 && h1 && body && timer) {
                char buf[0x14];
                Blend(h0, h1, GetLocalizedString("PreRaceOverlay:TIME_LIMIT"), Ease(k));
                {
                    f32 left = endTime - GetWorldTime();
                    left = 0.0f > left ? 0.0f : left;
                    fn_80130978(buf, sizeof(buf), left);
                }
                {
                    TextElem e = *body;
                    e.pos.x += 0.5f * Width(&e, buf);
                    Blend(&e, timer, buf, Ease(k));
                }
            }
        }
    }
    return 1;
}

struct RVec3;
extern "C" {
DeityBlob* GetDeityCarByIndex(int car);
u8 fn_801B3050(int car);
void BreakOffDetachedParts(RaceCarRec* car);
}




static inline void PickTarget(CrushTarget* t, int car, f32 base, f32 a1, f32 a0) {
    f32 dur = 10.0f;
    f32 speed = base;
    f32 dist = 220.0f;
    V2 tgt;
    int tries = 19;
    do {
        RaceCarRec* rec = GetRaceCarRec(car);
        V2 pos;
        V2 dir;
        pos.x = rec->mtx.pos.x;
        pos.y = rec->mtx.pos.z;
        dir.x = rec->mtx.rot.z.x;
        dir.y = rec->mtx.rot.z.z;
        {
            f32 len = sqrt(dir.x * dir.x + dir.y * dir.y);
            if (!(FAbs(len) <= __float_epsilon[0])) {
                f32 k = dist / len;
                dir.x *= k;
                dir.y *= k;
            }
        }
        Rotate(&dir, GetRandomFloatInRange(3, DegToRad(a0), DegToRad(a1)));
        tgt.x = rec->mtx.pos.x;
        tgt.y = rec->mtx.pos.z;
        tgt.x += dir.x;
        tgt.y += dir.y;
        if (IsCrushPathClear(&pos, &tgt)) {
            break;
        }
        a0 -= 10.0f;
        a1 += 10.0f;
        dur = 0.7f * dur;
        dur = MAX(dur, 2.0f);
        speed = 0.7f * speed;
        speed = MAX(speed, 17.777779f);
        dist = 0.9f * dist;
        dist = MAX(dist, 40.0f);
    } while (tries-- > 0);
    t->x = tgt.x;
    t->y = tgt.y;
    t->speed = speed;
    t->until = dur + gPhysicsTime;
}

inline int CrushSubTaskMgr::vf0C(V2* pos, f32* speed, int car, int d, u32* flags) {
    CrushTarget* t = &targets[car];
    *flags = 0x21F;
    pos->x = t->x;
    pos->y = t->y;
    *speed = t->speed;
    return 1;
}

template <class O, class A, class D> static inline void CrushAhead(O* o, const A* a, const D* d, f32 k) { o->x = a->x + d->x * k; o->y = a->y + d->y * k; o->z = a->z + d->z * k; }  /* Helper name unproven */
inline int CrushSubTaskMgr::vf10(V2* pos, f32* speed, int car, int d, u32* flags) {
    RaceCarRec* rec = GetRaceCarRec(car);
    ValVec3 p;
    CrushAhead(&p, &rec->mtx.pos, &rec->mtx.rot.z, 50.0f);
    pos->x = p.x;
    pos->y = p.z;
    *flags = 0x21F;
    *speed = 9.777778f;
    return 1;
}

// Helper name unproven: picks the left or right angle range for this car.
static inline void PickSide(CrushTarget* t, int i) {
    f32 a0;
    f32 a1;
    if (fn_801B3050(i) & 1) {
        a0 = -20.0f;
        a1 = 0.0f;
    } else {
        a0 = 0.0f;
        a1 = 20.0f;
    }
    PickTarget(t, i, CalculateSpeedInterpolation(gPhysicsTime), a1, a0);
}

inline void CrushSubTaskMgr::vf24(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        PickSide(&targets[i], i);
        targets[i].b0 = 0;
        targets[i].f10 = -1;
    }
}

// Helper name unproven: arrival radius squared.
static inline f32 RadSq(void) {
    f32 r = 75.0f;
    return r * r;
}

// Helper name unproven: arguments read right to left, stores go x, y.
static inline void SetD(V2* o, f32 x, f32 y) {
    o->x = x;
    o->y = y;
}

static inline void Retarget(CrushTarget* t, int i) {
    V2 here;
    RaceCarRec* rec = GetRaceCarRec(i);
    here.x = rec->mtx.pos.x;
    here.y = rec->mtx.pos.z;
    if (IsCrushPositionClear(here)) {
        f32 now = gPhysicsTime;
        PickTarget(t, i, CalculateSpeedInterpolation(now), 20.0f, -20.0f);
    } else {
        V2 p = FindClearCrushSpot(&here, 10, 5.0f, 5.0f);
        t->x = p.x;
        t->y = p.y;
        t->speed = 17.777779f;
        t->until = 5.0f + gPhysicsTime;
    }
}

inline void CrushSubTaskMgr::vf20(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        CrushTarget* t = &targets[i];
        if (master->vf20(i)) {
            RaceCarRec* rec = GetRaceCarRec(i);
            V2 pos;
            V2 d;
            pos.x = rec->mtx.pos.x;
            pos.y = rec->mtx.pos.z;
            SetD(&d, pos.x - t->x, pos.y - t->y);
            if (d.x * d.x + d.y * d.y < RadSq() || gPhysicsTime > t->until) {
                Retarget(t, i);
            }
        }
    }
}

inline int CrushSubTaskMgr::vf14(void) { return 0; }

inline int CrushSubTaskMgr::vf1C(void) { return 0; }

// Helper name unproven: an awesome kill throws the victim ahead of the killer.
static inline void Punt(int a, int victim) {
    ValVec3 tgt;
    ValVec3 imp;
    RaceCarRec* ka;
    RaceCarRec* v;
    f32 len;
    ka = GetRaceCarRec(a);
    f32 xv = ka->mtx.rot.z.x;
    f32 ahead = 50.0f;
    tgt.x = ka->mtx.pos.x + xv * ahead;
    tgt.y = ka->mtx.pos.y + ka->mtx.rot.z.y * ahead;
    tgt.z = ka->mtx.pos.z + ka->mtx.rot.z.z * ahead;
    v = GetRaceCarRec(victim);
    imp.x = tgt.x - v->mtx.pos.x;
    imp.y = tgt.y - v->mtx.pos.y;
    imp.z = tgt.z - v->mtx.pos.z;
    len = PSVECMag((const Vec*)&imp);
    len = 0.01f > len ? 0.01f : len;
    {
        f32 inv = 1.0f / len;
        imp.x *= inv;
        imp.y *= inv;
        imp.z *= inv;
    }
    {
        f32 curFD4 = v->mass;
        f32 kk = 40.0f * curFD4 / 0.0166833512f;
        imp.x *= kk;
        imp.y *= kk;
        imp.z *= kk;
    }
    f32 fD4v = v->mass;
    imp.y = 17.777779f * fD4v / 0.0166833512f;
    ValVec3 at = *(ValVec3*)&v->mtx.pos;
    at.y += 0.5f;
    ((RigidBody*)v)->AddForceAt((const RVec3*)&imp, (const RVec3*)&at);
    BreakOffDetachedParts(v);
}

inline void CrushSubTaskMgr::vf18(int a, int b) {
    if (master->vf20(a) && master->vf20(b)) {
        CrushMaster* m;
        int victim = -1;
        if (IsPlayerCar(a)) {
            victim = b;
        } else if (IsPlayerCar(b)) {
            victim = a;
        }
        if (victim != -1) {
            int grade;
            if (a == victim) {
                a = b;
            }
            grade = CalculateKillRating(a, victim);
            m = master;
            m->t17C.Clear();
            m->t18C.Clear();
            if (grade >= 1) {
                f32 now;
                m->t184.Clear();
                GetDeityCarByIndex(victim)->Hold(a);
                DetachAllWheels(victim);
                now = gPhysicsTime;
                m->cars[victim].active = 0;
                m->cars[victim].f18 = now;
                m->t17C.Start();
                m->cars[a].f10[m->cars[a].f8++] = grade == 2;
                if (grade == 2) {
                    m->cars[a].fC++;
                }
                if (m->AliveAI() == 0) {
                    f32 left = m->endTime - now;
                    left = 0.0f > left ? 0.0f : left;
                    f32 v = 0.5f + left;
                    m->cars[a].bonus = Round(v);
                }
                if (grade == 2) {
                    m->t18C.Start();
                    Punt(a, victim);
                }
            } else if (!m->t184.Running()) {
                m->t184.Start();
            }
        }
    }
}

