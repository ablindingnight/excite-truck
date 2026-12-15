// Stunt race ("betarace", 0x80149588-0x801561E8): BetaMaster is the GameMode behind the normal
// excite races - per-car scores and stunts, coins and star pickups, the time limit, the place bonus
// read from place_bonus.val, the HUD layouts (betalyt*.val), the pre-race overlay and the results
// screen with its finish animation. Names are guesses apart from the allocation tags, keys and
// messages.
// Per-car state: BetaCar. Created by amaster.
// Talks to: amaster, stunts, pickup, ring, ovlayout, locale, awards, model.
//
// BetaMaster, FinishAnimation and Pickup live in an anonymous namespace and their methods from the
// destructor on are inline: CodeWarrior emits them at the end of the unit, after BetaMaster's vtable
// and its listener bases' vtables, with their literals pooled behind those vtables (the original
// .data layout). Inline callees defined after their caller are called, not inlined, in the original
// (LoadOverlays -> Setup, Load -> Pickup ctor, DrawEffects -> Draw); those callers are compiled without inlining.
#include "game/matrixutil.h"
#include <stdio.h>
#include <string.h>
#include "game/strcopy.h"
#include "game/vecmul.h"
#include "game/lerpv2.h"
#include "game/units.h"
#include <math.h>
#include <stdarg.h>
#include "game/common.h"
#include "game/trigf.h"
#include "game/options.h"
#include "game/replay.h"
#include "game/modeinl.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/difficulty.h"
#include "game/racerslot.h"
#include "game/driver.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/ident.h"
#include "game/kernel.h"
#include "game/res.h"
#include "game/popup.h"
#include "game/stdoverlay.h"
#include "game/ovlayout.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/dbgdraw.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/deity.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/raceprog.h"
#include "game/highscore.h"
#include "game/gamedb.h"
#include "game/gart.h"
#include <revolution/MTX/vec.h>
#include "game/nearzero.h"
#define COLLSHAPE_BASE_DECL  // NOTE (legitimate source): betarace owns the root shape table (see game/collshape.h)
#include "game/shapes.h"
#include "game/math_types.h"
#include "game/vpos.h"
#include "game/carbody.h"
#include "game/plainvec.h"

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))


// The results-screen art animation player.
struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"
#include "game/stopsound.h"


extern s32 gPhysicsFrame;  // frame counter
extern f32 gPhysicsTime;  // race clock

static inline s32 NoModel(void) { return -1; }

struct TextElem;
extern "C" const f32 kBetaNegativeOne;

extern "C" void PrintTextElem(TextElem* item, const char* fmt, ...);


template <typename T>
static inline void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}


#include "game/fixedstr.h"
#include "game/clamp01.h"
#include "game/round.h"
#include "game/hudtextelem.h"
#include "game/cartypes.h"
#include "game/stunttype.h"
#include "game/idealline.h"


// Layout elements (see ovlayout.cpp).
struct ArtElem : BoxElem {
    f32 u0;  // offset 0x18
    f32 v0;  // offset 0x1C
    f32 u1;  // offset 0x20
    f32 v1;  // offset 0x24
};

struct GartElem : BoxElem {
    u32 color;  // offset 0x18
};

extern "C" {
void DrawTextElemDefault(TextElem* item);
void DrawArtElem(const ArtElem* art, u32 color, s32 tex);
void DrawTextElementf(TextElem* item, const char* fmt, ...);
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...);
void DrawLayoutArtByName(ILayout* layout, const char* box, const char* set, int part);
void DrawLayoutArtPart(ILayout* layout, GartElem* b, const char* set, int part);
void DrawBlendedTextElement(const TextElem* orig, const TextElem* item, const char* fmt, f32 t, ...);
ILayout* LoadOverlayLayout(const char* name);
}

struct ResultEntry {
    u8 pad0[0x10];
    s32 score;  // offset 0x10
};

struct RaceResults {
    u8 pad0[0x8];
    ResultEntry e[8];  // offset 0x8
};

extern s32 gCarBodyCount;  // cars in the race

// Race event listeners BetaMaster registers itself with.

// A stunt reported by the stunt system.
class StuntEvt {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual int Type(void);  // 0x20
    virtual s32 Id(void);    // 0x24
};

class IStuntListener {
public:
    virtual void b0(void) = 0;
    virtual void b1(void) = 0;
    virtual void b2(StuntEvt* e, int car) = 0;
};

class IPickupListener {
public:
    virtual void c0(class Body* b) = 0;
    virtual void c1(void) = 0;
    virtual void c2(class Body* b, int car) = 0;
    virtual void c3(void) = 0;
};

class IRaceListener {
public:
    virtual void a0(void) = 0;
    virtual void a1(void) = 0;
    virtual void a2(void) = 0;
    virtual void a3(void) = 0;
    virtual void a4(void) = 0;
};

template <typename T, int N>
struct FixedList {
    ~FixedList(void) {}
    FixedList(void) : a(storage, N) {}
    void Push(T v) {
        T* p = &a.data[a.count++];
        *p = v;
    }
    T* Add(const T& v);
    T operator[](int i) const { return a.data[i]; }
    ArrayRef<T> a;  // offset 0x0
    T storage[N];   // offset 0xC
};

struct CoinCar {
    u8 active;     // offset 0x0
    s32 count;     // offset 0x4
    f32 flash[4];  // offset 0x8
    u32 next;      // offset 0x18
};


extern "C" void FreePickupObjMan(void);

struct Coins {
    Coins(void);
    ~Coins(void) {
        if (enabled) {
            if (obj) {
                delete obj;
            }
            FreePickupObjMan();
            enabled = 0;
        }
    }
    s32 Count(int id) { return enabled ? cars[id].count : 0; }

    u8 enabled;       // offset 0x0
    CoinCar cars[8];  // offset 0x4
    ILayout* obj;     // offset 0xE4
    s32 value;        // offset 0xE8
};


extern "C" {

// .sdata in address order (tuning values before the first function's strings).
f32 gBetaTimeLimitScale = 1.5f;
f32 scoreFactor = 1.0f;  // score factor
f32 gAiMeterFillScale = 0.3f;
f32 gAcarStartMeter = 0.3f;  // starting meter of the ACAR
s32 gBetaTurboMode = 3;

void FormatTimeDisplay(TextElem* text_elem, f32 secs) {
    char buf[0x20];
    FormatTime(buf, sizeof(buf), 3, secs);
    PrintTextElem(text_elem, "%s", buf);
}

f32 GetSinePulse(int period) { return SinePulse(gPhysicsFrame, period); }

f32 GetPickupColorPulse(void) { return GetSinePulse(64); }

}  // extern "C"

namespace {
class BetaMaster;
}

struct PlaceInfo {
    u32 flags;  // offset 0x0
    s32 place;  // offset 0x4
    u8 pad8[0x10 - 0x8];
    s32 lap;    // offset 0x10
};

struct PlaceDist {
    u8 pad0[0x48];
    f32 f48;  // offset 0x48
};

class PlaceSource {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual PlaceInfo* Get(void);
    virtual void vf14(void);
    virtual PlaceDist* Dist(void);
};

// The racer's F2690 accessor (carbody.h's RaceCarRec; retail keeps its weak copy here).
inline f32 RaceCarRec::F2690(void) { return damage; }

class BetaCar;

extern "C" RaceCarRec* GetRaceCarRec(int id);


void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

// Points for each finishing place, read from place_bonus.val (multiplayer: base + rate per second).
struct PlaceBonus;
static inline void LoadPlaceBonus(PlaceBonus* place_bonus);

struct PlaceBonus {
    PlaceBonus(void) {
        table = 0;
        n = 0;
        index = -1;
        multiBase = 1;
        multiRate = 1;
        LoadPlaceBonus(this);
    }
    ~PlaceBonus(void) {
        if (table) {
            delete[] table;
            table = 0;
            n = 0;
        }
    }
    s32 Get(void) const {
        if (index >= 0 && index < n) {
            return table[index];
        }
        return 0;
    }

    s32* table;     // offset 0x0
    s32 n;          // offset 0x4
    s32 index;      // offset 0x8
    s32 multiBase;  // offset 0xC
    s32 multiRate;  // offset 0x10
};

static inline void LoadPlaceBonus(PlaceBonus* place_bonus) {
    ValueTable* table = LoadValueTable("place_bonus.val");
    if (table) {
        int ok = 0;
        ValueNode* node = table->FindChild("place_bonus");
        if (node) {
            int i;
            char buf[100];
            ok = 1;
            place_bonus->n = 1;
            for (;;) {
                SafeSprintf(buf, sizeof(buf), "bonus_%d", place_bonus->n);
                if (!node->Has(buf)) {
                    break;
                }
                place_bonus->n++;
            }
            place_bonus->table = new ("bonus_values") s32[place_bonus->n + 1];
            for (i = 0; i < place_bonus->n - 1; i++) {
                SafeSprintf(buf, sizeof(buf), "bonus_%d", i + 1);
                place_bonus->table[i] = node->GetIntValue(buf);
            }
            {
                s32 last = place_bonus->n - 1;
                place_bonus->table[last] = 0;
            }
            place_bonus->multiBase = node->GetInt("multi_base", place_bonus->multiBase);
            place_bonus->multiRate = node->GetInt("multi_rate", place_bonus->multiRate);
        }
        if (ok) {
            DebugPrint("betarace: loading place bonus from place_bonus.val");
        }
        FreeValueTable(table);
    }
    if (!place_bonus->table) {
        DebugPrint("betarace: place bonus not loaded");
        place_bonus->table = new ("bonus_values") s32[1];
        place_bonus->table[0] = 0;
        place_bonus->n = 1;
    }
}

// Final placing and score of one car, as shown on the results screen.
struct CarResult {
    void Finish(const BetaCar* beta_car);
    void Compute(const BetaCar* beta_car);
    f32 SinceFinish(const BetaCar* beta_car);
    void SetFinish(f32 t) {
        if (finishTime < 0.0f) {
            finishTime = t;
        }
    }

    s32 score;         // offset 0x0
    s32 place;         // offset 0x4
    PlaceBonus table;  // offset 0x8
    s32 timeLeft;      // offset 0x1C
    s32 bonus;         // offset 0x20
    s32 total;         // offset 0x24
    f32 clock;         // offset 0x28
    f32 finishTime;    // offset 0x2C
    s32 grade;         // offset 0x30
    u8 dnf;            // offset 0x34
};

// One line of the stunt summary on the results screen.
#include "game/stuntdisp.h"

class StuntLine;
class StuntList;

#include "game/rmtx.h"
#include "game/body.h"

// A point or invincibility token placed by the pickup system; spins once it is live.
// A row of the 3x4 body matrix (three rotation rows, then the position).
typedef ValVec3 MtxRow;

class Token {
public:
    Token(Body* b) {
        const f32* p;
        body = b;
        p = b->Pos();
        pos[0] = p[0];
        pos[1] = p[1];
        pos[2] = p[2];
    }
    Body* body;      // offset 0x0
    u8 active;       // offset 0x4
    f32 pos[3];      // offset 0x8
    f32 start;       // offset 0x14
    void Hide(void) {
        RMtx frame;
        frame.rot.Identity();
        frame.pos.Set(0.0f, 0.0f, 0.0f);
        frame.pos.y = -9999.0f;
        body->SetState(&frame, RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
        body->SetActive(0);
        start = gPhysicsTime + 10.0f;
    }
    void Show(void) {
        RMtx frame;
        frame.rot.Identity();
        frame.pos.Set(0.0f, 0.0f, 0.0f);
        frame.pos.x = pos[0];
        frame.pos.y = pos[1];
        frame.pos.z = pos[2];
        body->SetState(&frame, RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
    }
    virtual int Ready(void) { return 0; }  // vptr at 0x18
};

class PointToken : public Token {
public:
    PointToken(Body* b) : Token(b) {}
};

class InvToken : public Token {
public:
    InvToken(Body* b) : Token(b) {}
    virtual int Ready(void) { return 1; }
};

namespace {
// The results-screen animation of one player: place, bonus count-up, grade and stunt list.
class FinishAnimation {
public:
    FinishAnimation(void) : anim(0), bonusSnd(0), noBonusSnd(0), transitionSnd(0) {}
    ~FinishAnimation(void) { Release(); }
    void Reset(void) {
        if (anim) {
            state = 0;
            bonusStart = kBetaNegativeOne;
            for (int i = 0; i < sizeof(signal) / sizeof(signal[0]); i++) {
                signal[i] = 0;
            }
            go = 0;
            anim->StopAll();
            StopSound(bonusSnd);
            StopSound(noBonusSnd);
            StopSound(transitionSnd);
        }
    }
    void Release(void) {
        if (anim) {
            delete anim;
            anim = 0;
        }
        SafeDelete(bonusSnd);
        SafeDelete(noBonusSnd);
        SafeDelete(transitionSnd);
    }
    int Update(const CarResult* result, const StuntList* stunts, s32 coins);
    void Setup(void);
    void Create(void);

    s32 state;              // offset 0x0
    f32 bonusStart;         // offset 0x4
    ArtAnimManager* anim;       // offset 0x8
    u8 go;                  // offset 0xC
    GameSound* bonusSnd;        // offset 0x10
    GameSound* noBonusSnd;      // offset 0x14
    GameSound* transitionSnd;   // offset 0x18
    s32 animArg;            // offset 0x1C
    s32 signal[3];          // offset 0x20
    FixedStr<0x14> place;   // offset 0x2C
    FixedStr<5> suffix;     // offset 0x40
    FixedStr<0x14> bonus;   // offset 0x45
    FixedStr<0x14> base;    // offset 0x59
    FixedStr<0x14> total;   // offset 0x6D
    FixedStr<10> grade;     // offset 0x81
    FixedStr<10> grade2;    // offset 0x8B
    FixedStr<0x14> stuntLabel[9];  // offset 0x95
    FixedStr<0x14> stuntValue[9];  // offset 0x149
    FixedStr<0x28> title;   // offset 0x1FD
    FixedStr<0x14> count;   // offset 0x225
    s32 difficulty_level;               // offset 0x23C
};
}

#define LOG_STATE(a, msg)                                                                                      DebugPrint("FinishAnimation: %s (tick %d, signal %d/%d/%d)", msg, gPhysicsFrame, (a)->signal[0],                         (a)->signal[1], (a)->signal[2])


// ---------------------------------------------------------------------------------------------------
// Stunt events queued on a car's HUD, an intrusive list of them and an iterator.


static inline int SlowMotion(void) { return GetPhysicsSpeedMode() == 2; }
static inline f32 FrameDt(void) { return (SlowMotion() ? GetSlowMotionScale() : 1.0f) * 0.016683351f; }

#include "game/floor.h"
extern f32 __float_epsilon[];  // FLT_EPSILON (MSL)

class StuntEvent : public StuntDisplay {
public:
    StuntEvent(void) {
        prev = 0;
        next = 0;
        running = 0;
        age = 1000.0f;
        elapsed = 0.0f;
        start = 0.0f;
        hud = 0;
        type = -1;
        ready = 0;
        text0[0] = 0;
        text1[0] = 0;
        text2[0] = 0;
    }
    virtual ~StuntEvent(void) {}
    virtual void Text0(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(text0, fmt, ap);
        va_end(ap);
    }
    virtual void Text1(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(text1, fmt, ap);
        va_end(ap);
    }
    virtual void Text2(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(text2, fmt, ap);
        va_end(ap);
    }
    virtual void SetValue(f32 v) { value = v; }
    virtual void SetPoints(s32 p) {
        points = p;
        scored = 1;
    }
    virtual void SetType(s32 t) { type = t; }
    virtual void Stop(void) { running = 0; }
    virtual void SetReady(u8 r) { ready = r; }
    void Tick(void) {
        if (running) {
            elapsed += FrameDt();
        }
    }
    int IsRunning(void) { return running; }
    int IsReady(void) { return ready; }
    f32 Value(void) { return value; }
    s32 Type(void) { return type; }
    void Start(void) { start = gPhysicsTime; }
    void Age(void) { age += FrameDt(); }
    f32 GetAge(void) { return age; }
    s32 Points(void) { return points; }
    f32 GetStart(void) { return start; }
    char* GetText1(void) { return text1; }
    char* GetText0(void) { return text0; }

    u8 running;         // offset 0x4
    u8 ready;           // offset 0x5
    f32 age;            // offset 0x8
    f32 elapsed;            // offset 0xC
    f32 start;          // offset 0x10
    char text0[0x50];   // offset 0x14
    char text1[0x50];   // offset 0x64
    char text2[0x50];   // offset 0xB4
    f32 value;          // offset 0x104
    s32 points;         // offset 0x108
    s32 type;           // offset 0x10C
    s32 car;            // offset 0x110
    s32 scored;         // offset 0x114
    class CarHud* hud;  // offset 0x118
    StuntEvent* next;   // offset 0x11C
    StuntEvent* prev;   // offset 0x120
};


struct StuntQueue {
    void PushFront(StuntEvent* event) {
        event->prev = 0;
        event->next = head;
        if (head) {
            head->prev = event;
        }
        head = event;
        if (!tail) {
            tail = event;
        }
    }
    void Unlink(StuntEvent* event) {
        if (event->prev) {
            event->prev->next = event->next;
        } else {
            head = event->next;
        }
        if (event->next) {
            event->next->prev = event->prev;
        } else {
            tail = event->prev;
        }
        event->prev = 0;
        event->next = 0;
    }
    void PushBack(StuntEvent* event) {
        event->next = 0;
        event->prev = tail;
        if (tail) {
            tail->next = event;
        }
        tail = event;
        if (!head) {
            head = event;
        }
    }
    StuntEvent* head;  // offset 0x0
    StuntEvent* tail;  // offset 0x4
};

struct StuntIter {
    StuntIter(StuntQueue* queue, int reverse) {
        list = queue;
        if (!reverse) {
            Set(queue->head);
        } else {
            Set(queue->tail);
        }
    }
    StuntEvent* Valid(void) { return cur; }
    int Next(void) {
        Set(next);
        return cur != 0;
    }
    void Set(StuntEvent* event) {
        cur = event;
        if (cur) {
            next = cur->next;
            prev = cur->prev;
        } else {
            prev = 0;
            next = 0;
        }
    }
    StuntEvent* Get(void) { return cur; }
    StuntEvent* operator->(void) { return cur; }
    void Remove(void) { list->Unlink(cur); }

    StuntQueue* list;  // offset 0x0
    StuntEvent* cur;   // offset 0x4
    StuntEvent* next;  // offset 0x8
    StuntEvent* prev;  // offset 0xC
};

class CarHud : public StuntFactory {
public:
    CarHud(int car, int acar);
    virtual ~CarHud(void);
    virtual StuntEvent* Alloc(void);
    f32 Advance(void);
    StuntEvent pool[16];   // offset 0x4
    StuntQueue free;       // offset 0x1244
    StuntQueue pending;    // offset 0x124C
    StuntEvent* current;   // offset 0x1254
    GameSound* bonusSnd;       // offset 0x1258
    GameSound* bigSnd;         // offset 0x125C
    u8 played;             // offset 0x1260
    u8 pad1261[0x1268 - 0x1261];
    s32 racer;             // offset 0x1268
};

class StuntLine : public StuntDisplay {
public:
    StuntLine(void) {}
    virtual ~StuntLine(void) {}
    virtual void Text0(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(label, fmt, ap);
        va_end(ap);
    }
    virtual void Text1(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(mid, fmt, ap);
        va_end(ap);
    }
    virtual void Text2(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(value, fmt, ap);
        va_end(ap);
    }
    virtual void SetValue(f32 v) {}
    virtual void SetPoints(s32 v) { points = v; }
    virtual void SetType(s32 t) {}
    virtual void Stop(void) {}
    virtual void SetReady(u8 r) {}
    char label[0x50];  // offset 0x4
    char mid[0x50];    // offset 0x54
    char value[0x50];  // offset 0xA4
    s32 points;           // offset 0xF4
};

class StuntList : public StuntFactory {
public:
    virtual ~StuntList(void) {}
    virtual StuntLine* Alloc(void);
    const StuntLine* Line(int i) const { return &lines.a.data[i]; }
    FixedList<StuntLine, 16> lines;  // offset 0x4
};


class Meter {
public:
    virtual ~Meter(void) {}                                            // 0x08
    virtual void vf0C(void);                                           // 0x0C
    virtual void Reset(void) {}                                        // 0x10
    virtual f32 Rate(RaceCarRec* rc);                                  // 0x14
    virtual void vf18(void);                                           // 0x18
    virtual void SetActive(u8 on) {}                                   // 0x1C
    virtual void Hit(f32 mag, int other) {}                            // 0x20
    virtual void Bump(const RaceCarRec* rc, int kind, void* other) {}  // 0x24
    virtual void Stop(const RaceCarRec* rc) {}                         // 0x28
    virtual void Award(f32 v, RaceCarRec* rc, int kind) {}             // 0x2C
    virtual void Start(const RaceCarRec* rc) {}                        // 0x30
    virtual void Land(const RaceCarRec* rc) {}                         // 0x34
    virtual s32 Total(void) const { return 0; }                        // 0x38
    virtual void Crash(RaceCarRec* rc);                                // 0x3C
    virtual int Pending(f32* out) const { return 0; }                  // 0x40
    virtual int Count(void) const { return 0; }                        // 0x44
    virtual void Fill(StuntList* l);                                   // 0x48
};

// Still in the race: not finished (state 3) and not knocked out.
static inline bool StillRacing(DState* state) {
    return state->mode != 3 && !state->impaired;
}


struct CoinFrame {
    s32 a;      // offset 0x0
    s32 count;  // offset 0x4
    s32 c[4];
};


struct TexRef {
    ~TexRef(void) { gxForgetTexture(h); }
    s32 h;
};

extern s32 gPickupsAlive;  // pickups alive
f32 gSpinTriggerWobbleSpeed = 1.0f;  // spin trigger wobble speed
s32 gMorphQstModel = -1;
s32 gMorphBarModel = -1;
s32 gPickupBubbleModel = -1;
s32 gPickupQuestionModel = -1;
s32 gPickupZDrawTexture = -1;
extern s32 gSpinTriggerModel;

// Trigger colours: five shades per palette.
typedef u32 Color;  // r, g, b, a bytes

struct Palette {
    Color c[5];
};

inline void UseColor(const Color& c);

// A star or coin lying on the track; the models are shared by all of them.
namespace {
// Pickup::kind, read from the entry's "type" by name (bank, jump, misc, spin, multi); misc is the default.
enum PickupKind {
    kPickupBank = 0,
    kPickupJump = 1,
    kPickupMisc = 2,
    kPickupSpin = 3,
    kPickupMulti = 4  // needs a second_actseq
};

struct Pickup {
    Pickup(ValueNode* n);
    ~Pickup(void) {
        if (--gPickupsAlive == 0) {
            gxForgetTexture(gPickupZDrawTexture);
            gPickupZDrawTexture = -1;
            mrModelUnload(gPickupBubbleModel);
            mrModelUnload(gPickupQuestionModel);
            mrModelUnload(gMorphQstModel);
            mrModelUnload(gMorphBarModel);
            mrModelUnload(gSpinTriggerModel);
            gMorphBarModel = -1;
            gMorphQstModel = -1;
            gSpinTriggerModel = -1;
        }
    }
    void Draw(Color col);
    void DrawModel(Color col, bool spin);  // Name unproven
    Palette* GetPalette(void);
    void Update(void);

    f32 pos[3];            // offset 0x0
    void* objs[2];         // offset 0xC
    s32 which;             // offset 0x14
    f32 switchLeft;        // offset 0x18
    f32 switchTime;        // offset 0x1C
    TexRef tex;            // offset 0x20
    f32 mid[3];            // offset 0x24
    s16 track[2];          // offset 0x30
    f32 respawn;           // offset 0x34
    s32 kind;              // offset 0x38
    u32 colors[15];        // offset 0x3C
    u8 pad78[0x8C - 0x78];
    u32 glow[10];          // offset 0x8C
    BoxShape* vol;  // offset 0xB4
    s32 solid_object;               // offset 0xB8
    f32 angle;             // offset 0xBC
    s32 object_handle;               // offset 0xC0
    u8 hit[8];             // offset 0xC4
    u8 big;                // offset 0xCC
    const char* name;      // offset 0xD0
};
}

struct Puddle {
    Puddle(const f32* position, f32 rad, u8 fromFile) {
        pos.x = position[0];
        pos.y = position[1];
        pos.z = position[2];
        r = rad;
        from_file = fromFile;
    }
    V3 pos;  // offset 0x0
    f32 r;   // offset 0xC
    u8 from_file;  // offset 0x10
};

struct PickupList {
    Pickup** items;  // offset 0x0
    s32 count;       // offset 0x4
};

struct PuddleList {
    Puddle** items;  // offset 0x0
    s32 count;       // offset 0x4
};

struct PickupEvent {
    f32 pos[3];   // offset 0x0
    f32 vel[3];   // offset 0xC
    s16 heading;  // offset 0x18
    s32 sfx;      // offset 0x1C
};

class Token;
class Body;

extern "C" {
CoinFrame CollectPickups(int player);
int HasGreenFlagStarted(void);
DeityCar* GetDeityCarByIndex(int id);
DeityCar* GetDeityCar(int id);
f32 ActSeqGetResetTime(void* obj);
void StartActionSequenceWithRumble(void* obj, int forward, int b, V3* pos);
void AwardBetaCar(int id, int kind, f32 v);
void SetPlayerBoostFlag(int id, int n);
void StartCarDriveBoost(RaceCarRec* car, f32 duration);
}

extern f32 gAiMeterFillScale;
extern s32 gBetaTurboMode;

// What the race keeps about one car (0xC0, eight of them in BetaMaster).
class BetaCar {
public:
    void BankStunts(const RaceCarRec* race_car);
public:
    void Update(PickupList* stars, PuddleList* puddles);
    void DrawHud(ILayout* layout, int view) const;
    int IsMeterFull(void) const;
    void DrawResults(ILayout* layout, int view);
    void DrawOutOfTime(void);
    int Results(FinishAnimation* animation);
    void SetResultsView(FinishAnimation* animation);
    void DrawWinner(ILayout* layout) const;
    void Reset(void);
    void Wipe(void) {
        f32 add = 0.0f;
        CarHud* car_hud;
        fullFlash = 0.0f;
        meter = 0.5f * meter;
        star = 0;
        car_hud = hud;
        {
            StuntIter it(&car_hud->pending, 0);
            for (; it.Valid(); it.Next()) {
                if (it->running) {
                    it.Remove();
                    car_hud->free.PushBack(it.Get());
                }
            }
        }
        score += add;
        meterObj->Reset();
        if (boosts > 1) {
            flash[0] = 1.5f;
        }
        boosts = boosts - 1 > 1 ? boosts - 1 : 1;
        flash[4] = 0.0f;
        flash[3] = 0.0f;
        flash[2] = 0.0f;
        flash[1] = 0.0f;
    }
    void DrawBonusStar(ILayout* layout, int n);
    void Retire(void);
    void Finish(const RaceCarRec* race_car);

    s32 id;              // offset 0x0
    s32 mode;            // offset 0x4
    CarHud* hud;         // offset 0x8
    StuntList* stunts;   // offset 0xC
    Meter* meterObj;     // offset 0x10
    f32 score;           // offset 0x14
    f32 shown;           // offset 0x18
    f32 meter;           // offset 0x1C
    f32 meterSmooth;     // offset 0x20
    s32 shownInt;        // offset 0x24
    u8 moving;           // offset 0x28
    f32 fade;            // offset 0x2C
    f32 fullTime;        // offset 0x30
    s32 boosts;          // offset 0x34
    s32 maxBoosts;       // offset 0x38
    f32 fullFlash;       // offset 0x3C
    f32 flash[5];        // offset 0x40
    f32 countUp;         // offset 0x54
    f32 f58;             // offset 0x58
    f32 f5C;             // offset 0x5C
    f32 f60;             // offset 0x60
    f32 overtime;        // offset 0x64
    BetaMaster* master;  // offset 0x68
    CarResult result;    // offset 0x6C
    void* star;          // offset 0xA4
    u8 bA8;              // offset 0xA8
    u8 bA9;              // offset 0xA9
    u8 bAA;              // offset 0xAA
    u8 bAB;              // offset 0xAB
    GameSound* starSnd;      // offset 0xAC
    GameSound* fullSnd;      // offset 0xB0
    s32 tex[3];          // offset 0xB4
};


#include "game/settings.h"
#include "game/mathutil.h"
#include "game/tscale.h"

extern "C" {
GameSound* CreateSound2D(const char* name, int flags);
}  // extern "C"
Settings* GetRaceEventInfo(void);
extern "C" {
void InitPickups(void);
}

static inline void InitCoins(Coins* coins) {
    ValueNode* node;
    coins->enabled = 0;
    node = GetRaceEventInfo()->vals;
    if (node->Has("coin_file")) {
        InitPickups();
        coins->obj = 0;
        coins->value = node->GetInt("coin_value", 3);
        coins->enabled = 1;
    }
}

inline Coins::Coins(void) { InitCoins(this); }

struct RaceTimer;
static inline void InitTimer(RaceTimer* race_timer);

// The race clock: time limit from the event, the finish timeout and the warning sounds.
struct RaceTimer {
    RaceTimer(void) { InitTimer(this); }
    ~RaceTimer(void) {
        if (tick) {
            delete tick;
        }
        if (timeout) {
            delete timeout;
        }
    }

    f32 now;            // offset 0x0
    f32 finishTimeout;  // offset 0x4
    f32 limit;          // offset 0x8
    f32 limit0;         // offset 0xC
    u8 running;             // offset 0x10
    GameSound* tick;        // offset 0x14
    GameSound* timeout;     // offset 0x18
    u8 timeout_played;             // offset 0x1C

    int Finishing(void) const { return limit - now < finishTimeout; }
    f32 FinishTimeout(void) const { return finishTimeout; }
    f32 Limit(void) const { return limit; }
    /* Helper name unproven */
    f32 Left(void) const {
        f32 l = limit - now;
        return 0.0f > l ? 0.0f : l;
    }
    int Expired(void) const { return now > limit; }
    int Extend(void) {
        if (!Finishing()) {
            limit = now + finishTimeout;
            return 1;
        }
        return 0;
    }
};

static inline void InitTimer(RaceTimer* race_timer) {
    race_timer->limit = GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("time_limit", 300.0f);
    race_timer->limit0 = race_timer->limit;
    race_timer->finishTimeout = GetDifficultyFloat("finish_timeout");
    race_timer->tick = CreateSound2D("clocktick.sfx", 1);
    race_timer->timeout = CreateSound2D("timeout.sfx", 1);
    race_timer->now = 0.0f;
    race_timer->running = 0;
        StopSound(race_timer->tick);
        StopSound(race_timer->timeout);
    race_timer->timeout_played = 0;
    race_timer->limit = race_timer->limit0;
}

namespace {
// The stunt race mode.
class BetaMaster : public GameMode, public IRaceListener, public IStuntListener, public IPickupListener {
public:
    BetaMaster(void);
    virtual ~BetaMaster(void);
    virtual void LoadOverlays(void);
    virtual void UnloadOverlays(void);
    void LoadLevel(void);
    virtual void Load(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual int GetOverlayFlags(int p);
    virtual void OnCarHitVolume(RaceCarRec* race_car, int type, void* other);
    virtual void OnCarCrash(RaceCarRec* race_car);
    virtual void OnCarContact(RaceCarRec* race_car, RaceCarRec* other_race_car, void* p, const f32* hit);
    virtual void OnCarFinish(RaceCarRec* race_car, int i);
    virtual int HandleKey(int p, int key);
    virtual void DrawGround(void);
    void DrawBig(Pickup* pickup, int on);
    virtual void DrawEffects(void);
    virtual void DrawOverlay(int p) const;
    virtual void DrawReplayOverlay(int p);
    virtual int ShowsBoostGauge(void);
    virtual int CanContinue(void) const;
    virtual int HasClosure(void);
    virtual int DrawClosure(int p) const;
    virtual void DrawPlayerClosure(int view);
    virtual int DrawTimesPage(void) const;
    virtual int DrawIntro(int p);
    virtual f32 GetIntroTime(void);
    virtual void FillResults(ZoneResults* results);
    virtual int IsDone(void) const;
    virtual void* CreateDeityTaskMgr(void);
    virtual int UsesStuckTimer(void);
    virtual void RespawnCarNearPlace(int car_index, int place);
    virtual void DrawModels(void);
    virtual void a0(void);
    virtual void a4(void);
    virtual void a1(void);
    virtual void a2(void);
    virtual void a3(void);
    virtual void b0(void);
    virtual void b1(void);
    virtual void b2(StuntEvt* event, int car);
    void b2Body(StuntEvt* event, int car);
    void InitCar(int i);  // name unproven: one car's HUD/stunt/texture setup (inline, its locals number after a1's)
    virtual void c0(Body* body);
    virtual void c1(void);
    virtual void c2(Body* body, int car);
    virtual void c3(void);
    BetaCar* CarFor(RaceCarRec* race_car) { return &cars[race_car->index]; }
    int AllDone(int n) const {
        int i;
        for (i = 0; i < n; i++) {
            if (anims[i].state != 4) {
                return 0;
            }
        }
        return 1;
    }
    virtual int IsCarActive(int car) const {
        DState* state = GetDeityCar(car)->State();
        int r = 0;
        if (StillRacing(state) && !(timer.now > timer.limit)) {
            r = 1;
        }
        return r;
    }

    f32 skipAt;                      // offset 0x10
    FixedList<Pickup*, 0x80> stars;  // offset 0x14
    FixedList<Puddle*, 0x40> puddles;  // offset 0x220
    FixedList<Token*, 0x20> bumps;   // offset 0x32C
    FixedList<Token*, 0x20> bumps2;  // offset 0x3B8
    GameSound* coinSnd;                  // offset 0x444
    GameSound* starSnd;                  // offset 0x448
    GameSound* preraceSnd;               // offset 0x44C
    u8 prerace_started;                         // offset 0x450
    FinishAnimation anims[2];        // offset 0x454
    RaceTimer timer;                 // offset 0x8D4
    Coins coins;                     // offset 0x8F4
    u8 b9E0;                         // offset 0x9E0
    BetaCar cars[8];                 // offset 0x9E4
    s32 nCars;                       // offset 0xFE4
};
}

// ---------------------------------------------------------------------------------------------------
// The stunt column, the stunt pop-up and the score stars of a car's HUD (shared by the race HUD and the
// results screen). Compiled with an inline depth of one: helpers called from here are out of line.

class LocString;

struct StuntKind {
    s32 type;          // offset 0x0
    const char* name;  // offset 0x4
    s32 x8;            // offset 0x8
    int Is(s32 t) const { return type == t; }
};


struct StuntCIter {
    StuntCIter(StuntQueue* queue, int reverse) {
        list = queue;
        if (!reverse) {
            cur = queue->head;
            if (cur) {
                next = cur->next;
                prev = cur->prev;
            } else {
                prev = 0;
                next = 0;
            }
        } else {
            cur = queue->tail;
            if (cur) {
                next = cur->next;
                prev = cur->prev;
            } else {
                prev = 0;
                next = 0;
            }
        }
    }
    StuntEvent* operator->(void) { return cur; }
    int Next(void) {
        cur = next;
        if (cur) {
            next = cur->next;
            prev = cur->prev;
        } else {
            prev = 0;
            next = 0;
        }
        return cur != 0;
    }
    StuntEvent* Valid(void) { return cur; }

    StuntQueue* list;  // offset 0x0
    StuntEvent* cur;   // offset 0x4
    StuntEvent* next;  // offset 0x8
    StuntEvent* prev;  // offset 0xC
};

inline f32 Remap(f32 lo, f32 hi, f32 a, f32 b, f32 x) { return Lerp(a, b, Clamp01((x - lo) / (hi - lo))); }
inline f32 Clamp(f32 x, f32 lo, f32 hi) {
    f32 r = hi < x ? hi : x;
    r = r > lo ? r : lo;
    return r;
}
inline int NearEq(f32 a, f32 b) { return (f32)__fabs(a - b) <= __float_epsilon[0]; }
// The star meter counts as full in mode 1, never in mode 0, otherwise when it reads 1.
inline int BetaCar::IsMeterFull(void) const { return mode == 0 ? 0 : mode == 1 ? 1 : NearEq(meter, 1.0f); }
inline u8 ColR(u32 color) { return color >> 24; }
inline u8 ColA(u32 color) { return color; }
inline u8 ColB(u32 color) { return color >> 8; }
inline u8 ColG(u32 color) { return color >> 16; }
inline void SetV2(V2& d, const V2& s) {
    d.x = s.x;
    d.y = s.y;
}

extern "C" {
void SetOutlineColor(u32 color);
void SetDefaultOutlineColor(void);
int RoundToNearestInt(f32 x);
void ScaleArtElemAroundCenter(ArtElem* art_elem, f32 s);
}  // extern "C"


// .sbss in address order: these come before the stunt-text local statics' guard bytes.
ILayout* gBetaLayout;
ILayout* gBetaLayout2Player;
ILayout* gBetaMultiLayout;
ILayout* gBetaResultsLayout;
ILayout* gBetaResultsLayout2Player;
f32 hispeedThresh;  // high-speed threshold
s32 gBetaDigitFont;
s32 gSpinTriggerModel = NoModel();  // the spin-trigger model, loaded on first use
s32 gPickupsAlive;  // pickups alive


namespace {
inline void DrawStunts(const BetaCar* beta_car, ILayout* layout, int view) {
    int i;
    s32 tx = beta_car->tex[2];
    int pal;
    StuntEvent* cur;
    CarHud* car_hud = beta_car->hud;
    layout->FindBox("stunt_column_info");
    {
        static LocString sAir("Stunt:AIR");
        static LocString sOffroad("Stunt:OFFROAD");
        static LocString sDrift("Stunt:DRIFT");
        static LocString sTree("Stunt:TREE_RUN");
        static LocString sTurboTree("Stunt:TURBO_TREE_RUN");
        static LocString sRing("Stunt:RING");
        static LocString s360("Stunt:360");
    }
    // The stunt table is a static of this inline function: the target addresses it by its own symbol.
    static const StuntKind kinds[6] = {
        {kStuntAir, "air", 0}, {kStuntOffroad, "off", 0}, {kStuntDrift, "drift", 0},
        {kStuntTreeRun, "tree", 0}, {kStuntRing, "ring", 0}, {kStunt360, "360", 0},
    };
    pal = IsCameraRacerSlotActive(view);
    {
        u8 done[6];
        for (int j = 0; j < sizeof(done); j++) {
            done[j] = 0;
        }
        StuntCIter it(&car_hud->pending, 0);
        for (; it.Valid(); it.Next()) {
            if (it->Value() > 0.5f) {
                for (i = 0; i < ARRAY_COUNT(kinds); i++) {
                    char buf[0x20];
                    ArtElem* a;
                    SafeSprintf(buf, sizeof(buf), "%s_star", kinds[i].name);
                    a = layout->FindArt(buf);
                    if (a) {
                        ArtElem e = *a;
                        e.pos.x = e.pos.x - e.w / 2.0f - 4.0f * e.w / 2.0f;
                        if (kinds[i].Is(it->Type()) && !done[i]) {
                            char name[0x20];
                            TextElem* t;
                            f32 j;
                            SafeSprintf(name, sizeof(name), "stunt_%s", kinds[i].name);
                            t = layout->Find(name);
                            if (t) {
                                TextElem te = *t;
                                te.color = pal ? 0x70FFFF00 : 0xFFFFFF00;
                                DrawTextElemDefault(&te);
                            }
                            for (j = 0.0f; j <= it->Value(); j += 1.0f) {
                                f32 f = Clamp(it->Value() - j, 0.0f, 1.0f);
                                ArtElem s = e;
                                ScaleArtElemAroundCenter(&s, Remap(0.0f, 1.0f, 3.0f, 1.0f, f));
                                s.elemJust = 2;
                                LerpPackedColor(0x00FFFFFF, 0x7FFFFFFF, f);
                                if (NearEq(f, 1.0f)) {
                                    u32 col = layout->Find("star_color_1")->color;
                                    if (pal) {
                                        col &= 0xFFFFFF;
                                        col |= 0x70000000;
                                    }
                                    DrawArtElem(&s, col, tx);
                                    e.pos.x += e.w;
                                }
                            }
                            done[i] = 1;
                        }
                    }
                }
            }
        }
    }
    cur = car_hud->current;
    if (cur) {
        f32 now = GetWorldTime();
        f32 age = (now - cur->GetStart()) * (GetPhysicsSpeedMode() == 2 ? GetSlowMotionScale() : 1.0f);
        f32 fadeIn = Remap(0.5f, 1.1f, 0.0f, 1.0f, age);
        f32 fadeOut = Remap(1.1f, 1.25f, 0.0f, 1.0f, age);
        s32 n = RoundToNearestInt(cur->Value());
        if (cur->Points() > 0) {
            f32 a = Clamp(fadeIn, 0.0f, 1.0f);
            f32 sc = Remap(0.0f, 1.0f, 1.0f, 1.5f, a);
            const char* names[3] = {"hi_score_target", "big_hi_score_target", n >= 5 ? cur->GetText0() : cur->GetText1()};
            ArtElem* stars;
            if (n >= 5) {
                f32 p = Remap(0.0f, 1.1f, 0.0f, 1.0f, age);
                u32 c0 = PackRgba(0xFF, 0xC1, 0, 0);
                SetOutlineColor(PackRgba(0xFF, 0xFF, 0xFF, 0xFF));
                if (p < 0.3f) {
                    TextElem* t;
                    p = Remap(0.0f, 0.3f, 0.0f, 1.0f, p);
                    t = layout->Find("hi_score_target");
                    if (t) {
                        TextElem te = *t;
                        f32 al;
                        te.scale = Remap(0.0f, 1.0f, 3.0f * te.scale, te.scale, p);
                        al = LerpFloat(0.0f, 1.0f, p);
                        te.color = PackRgba(255.0f * al, ColG(c0), ColB(c0), ColA(c0));
                        DrawTextElementf(&te, "%s", cur->GetText0());
                    }
                } else {
                    TextElem* t1;
                    TextElem* t2;
                    p = Remap(0.8f, 1.0f, 0.0f, 1.0f, p);
                    t1 = layout->Find(names[0]);
                    t2 = layout->Find(names[1]);
                    if (t1 && t2) {
                        TextElem e1 = *t1;
                        TextElem e2 = *t2;
                        e1.color = PackRgba(ColR(e1.color), ColG(c0), ColB(c0), ColA(c0));
                        e2.color = PackRgba(ColR(e2.color), ColG(c0), ColB(c0), ColA(c0));
                        DrawBlendedTextElement(&e1, &e2, "%s", p, names[2]);
                    }
                }
                SetDefaultOutlineColor();
            } else {
                TextElem* t1 = layout->Find(names[0]);
                TextElem* t2 = layout->Find(names[1]);
                if (t1 && t2) {
                    DrawBlendedTextElement(t1, t2, "%s", a, names[2]);
                }
            }
            stars = layout->FindArt("hi_score_stars");
            if (stars) {
                ArtElem st;
                if (NearZero(fadeOut)) {
                    f32 p = Remap(0.0f, 0.2f, 0.0f, 1.0f, age);
                    ArtElem* sa = 0;
                    int i;
                    for (i = 0; i < ARRAY_COUNT(kinds); i++) {
                        if (kinds[i].Is(cur->Type())) {
                            char buf[0x20];
                            sprintf(buf, "%s_star", kinds[i].name);
                            sa = layout->FindArt(buf);
                            break;
                        }
                    }
                    st = *stars;
                    if (sa) {
                        ArtElem s2 = *sa;
                        s2.pos.x = s2.pos.x - s2.w / 2.0f - 4.0f * s2.w / 2.0f;
                        st.w = sc * LerpFloat(s2.w, st.w, p);
                        st.h = sc * LerpFloat(s2.h, st.h, p);
                        st.pos.x = st.pos.x - 0.5f * st.w * n;
                        st.pos.y = st.pos.y - 0.5f * st.h;
                        SetV2(st.pos, LerpV2(s2.pos, st.pos, p));
                    } else {
                        st.w = st.w * sc;
                        st.h = st.h * sc;
                        st.pos.x = st.pos.x - 0.5f * st.w * n;
                        st.pos.y = st.pos.y - 0.5f * st.h;
                    }
                } else {
                    ArtElem* sa = layout->FindArt("score_star_art");
                    if (sa) {
                        f32 sc2 = Remap(0.0f, 1.0f, 1.5f, 1.0f, fadeOut);
                        ArtElem s3 = *stars;
                        st = *sa;
                        st.w = sc2 * LerpFloat(s3.w, st.w, fadeOut);
                        st.h = sc2 * LerpFloat(s3.h, st.h, fadeOut);
                        s3.pos.x = s3.pos.x - st.w * n / 2.0f;
                        s3.pos.y = s3.pos.y - 0.5f * st.h;
                        SetV2(st.pos, LerpV2(s3.pos, st.pos, fadeOut));
                    }
                }
                {
                    ArtElem base = st;
                    u32 col = layout->Find("star_color_1")->color;
                    int i;
                    for (i = 0; i < n; i++) {
                        DrawArtElem(&base, col, tx);
                        if (n >= 5) {
                            f32 r = Remap(0.0f, 0.7f, 0.0f, 1.0f, fadeIn);
                            ArtElem b2 = base;
                            f32 red;
                            u32 c2;
                            ScaleArtElemAroundCenter(&b2, 1.0f + 6.0f * r);
                            red = (1.0f - r) * ColR(col);
                            c2 = PackRgba(red, ColG(col), ColB(col), ColA(col));
                            b2.pos.x = b2.pos.x + 0.5f * ((i - 2) * (b2.w - base.w));
                            DrawArtElem(&b2, c2, tx);
                        }
                        base.pos.x += base.w * (1.0f - fadeOut);
                    }
                }
            }
        }
    }
    DrawLayoutArtByName(layout, "stunts_art", "excite_artset", 6);
}
}  // namespace

// The retail data keeps this label after the name table.
namespace {
static char kCleanRaceName[] = "Clean Race";
}  // namespace

int FinishAnimation::Update(const CarResult* result, const StuntList* stunts, s32 coins) {
    const StuntLine* stunt_line;
    int i;
    s32 place_bonus;
    s32 shown;
    if (!anim) {
        return 0;
    }
    {
        s32 finish_place = result->place;
        SafeSprintf(place.s, sizeof(place.s), "%d", finish_place);
        suffix.Set(GetOrdinalSuffix(finish_place));
    }
    if (GetPhysPlayerCount() == 1) {
        char buf[0x32];
        SafeSprintf(buf, sizeof(buf), "ResultsOverlay:FINISH_BONUS_%d", result->place);
        title.Set(GetLocalizedString(buf));
    } else {
        title.Set(GetLocalizedString("ResultsOverlay:WINNING_BONUS"));
    }
    place_bonus = result->bonus;
    shown = 0;
    if (place_bonus && bonusStart > 0.0f) {
        f32 clockNow = gPhysicsTime;
        f32 t = Ramp(clockNow - bonusStart, 0.0f, 1.0f);
        shown = Lerp(0.0f, 0.5f + place_bonus, t);
    }
    FormatIntegerBuffer(bonus.s, sizeof(bonus.s), shown);
    {
        s32 tot = result->total;
        s32 basePts = tot - place_bonus;
        FormatIntegerBuffer(base.s, sizeof(base.s), basePts);
        FormatOutOfBoundsScore(total.s, sizeof(total.s), tot);
        SafeSprintf(count.s, sizeof(count.s), result->timeLeft ? "%d" : "-", result->timeLeft);
        int grade_index = FindGradeForScore(basePts);
        if (grade_index != -1) {
            grade.Set(GetGradeDisplayName(grade_index));
        } else {
            grade.Set("");
        }
    }
    if (result->grade != -1) {
        grade2.Set(GetGradeDisplayName(result->grade));
    } else {
        grade2.Set("");
    }
    for (i = 0; i < stunts->lines.a.count; i++) {
        stunt_line = stunts->Line(i);
        stuntLabel[i].Set(stunt_line->label);
        stuntValue[i].Set(stunt_line->value);
    }
    for (; i < ARRAY_COUNT(stuntLabel); i++) {
        SafeStrCopy(stuntLabel[i].s, "", sizeof(stuntLabel[i].s));
        SafeStrCopy(stuntValue[i].s, "", sizeof(stuntValue[i].s));
    }
    anim->Update();
    switch (state) {
    case 0:
        LOG_STATE(this, "initial state - starting animation");
        anim->Start(animArg);
        if (place_bonus > 0) {
            if (bonusSnd) {
                bonusSnd->Play();
            }
        } else if (noBonusSnd) {
            noBonusSnd->Play();
        }
        state = 1;
        break;
    case 1:
        if (signal[0] && bonusStart < 0.0f) {
            LOG_STATE(this, "first anim - starting place bonus");
            bonusStart = gPhysicsTime;
        }
        if (signal[1]) {
            LOG_STATE(this, "first anim - moving to wait state");
            anim->PauseAnim(animArg);
            state = 2;
        }
        break;
    case 2:
        if (go) {
            LOG_STATE(this, "waiting - starting second animation");
            anim->Resume(animArg);
            if (transitionSnd) {
                transitionSnd->Play();
            }
            state = 3;
        }
        break;
    case 3:
        if (signal[2]) {
            LOG_STATE(this, "second anim - ending animation");
            anim->StopAll();
            state = 4;
        }
        break;
    case 4:
        break;
    }
    return state != 4;
}

void CarResult::Finish(const BetaCar* beta_car) {
    s32 finish_place;
    clock = beta_car->master->timer.now;
    finish_place = ((PlaceSource*)GetRaceCarRec(beta_car->id)->src)->Get()->place;
    place = finish_place;
    table.index = finish_place - 1;
    Compute(beta_car);
}

void CarResult::Compute(const BetaCar* beta_car) {
    f32 left;
    score = dnf ? 0 : Round(beta_car->score);
    if (GetPhysPlayerCount() > 1) {
        f32 t = SinceFinish(beta_car);
        s32 place_bonus = table.index == 0 ? table.multiBase + (s32)(table.multiRate * t) : 0;
        if (place_bonus != bonus && beta_car->hud && beta_car->hud->bonusSnd) {
            beta_car->hud->bonusSnd->Play();
        }
        bonus = place_bonus;
    } else {
        bonus = table.Get();
    }
    left = beta_car->master->timer.Left();
    total = score + bonus;
    timeLeft = left;
    grade = FindGradeForScore(total);
}

f32 CarResult::SinceFinish(const BetaCar* beta_car) {
    f32 t = finishTime;
    if (t < 0.0f) {
        return 0.0f;
    }
    f32 now = beta_car->master->timer.now;
    t = now - t;
    if (0.0f > t) {
        return 0.0f;
    }
    return t;
}

// Moves the stunt pop-ups on and returns the points of one that just ended. Its size is just over the inline budget, so
// its calls stay calls. Name unproven.
inline f32 CarHud::Advance(void) {
    StuntIter it(&pending, 0);
    while (it.Valid()) {
        it->Tick();
        if (!it->IsRunning()) {
            if (it->IsReady()) {
                it->SetValue(Floor(it->Value()));
                if (!current) {
                    if (NearZero(GetRaceCarRec(racer)->F2690()) || it->Type() == kStuntCrash) {
                        played = 0;
                        current = it.Get();
                        if (RoundToNearestInt(current->Value()) == 5 && bigSnd) {
                            bigSnd->Play();
                        }
                        it.Remove();
                        current->Start();
                    }
                }
            } else {
                it.Remove();
                free.PushBack(it.Get());
            }
        }
        it.Next();
    }
    f32 add = 0.0f;
    if (current) {
        current->Age();
        if (!played && current->GetAge() > 0.2f) {
            played = 1;
            if (bonusSnd) {
                bonusSnd->Play();
            }
        }
        if (current->GetAge() > 1.25f) {
            add = current->Points();
            free.PushBack(current);
            current = 0;
        }
    }
    return add;
}

/* Helper name unproven: where the car is. */
static inline const RVec3& CarPos(const RaceCarRec* race_car) { return race_car->mtx.pos; }

void BetaCar::Update(PickupList* stars, PuddleList* puddles) {
    // PROVISIONAL actual enabled/result and captured-record workspace; original type/name/ownership unproven.
    struct UpdateWorkspace { s32 gain; CoinCar* record; };
    UpdateWorkspace work;
    f32 add;
    int boosting;
    int over;
    RaceCarRec* race_car;
    V3 lastPos;
    f32 cur = shown > 0.0f ? shown : 0.0f;
    Coins* coins = &master->coins;
    int me = id;
    work.gain = coins->enabled;
    if (work.gain && (work.record = &coins->cars[me], work.record->active)) {
        const CoinFrame& r = CollectPickups(me);
        CoinFrame f = r;
        int i;
        for (i = 0; i < 4; i++) {
            if (work.record->flash[i] > 0.0f) {
                work.record->flash[i] -= 0.016683351f;
            }
        }
        const s32 count = f.count;
        work.gain = count * coins->value;
        work.record->count += work.gain;
        for (i = 0; i < count; i++) {
            work.record->flash[work.record->next] = 0.6f;
            work.record->next = (work.record->next + 1) % 4;
        }
    } else {
        work.gain = 0;
    }
    add = hud->Advance();
    score += add + work.gain;
    // PROVISIONAL actual-value name and ownership; original spelling unproven.
    f32 previousShown = shown;
    {
        int m = !((f32)__fabs(score - previousShown) <= __float_epsilon[0]);
        moving = m;
    }
    {
        f32 t;
        t = flash[0] - 0.016683351f;
        flash[0] = t > 0.0f ? t : 0.0f;
        t = flash[1] - 0.016683351f;
        flash[1] = t > 0.0f ? t : 0.0f;
        t = flash[2] - 0.016683351f;
        flash[2] = t > 0.0f ? t : 0.0f;
        // PROVISIONAL earlier value range of the actual timer local.
        f32 flashTime = flash[3] - 0.016683351f;
        flash[3] = flashTime > 0.0f ? flashTime : 0.0f;
        flashTime = flash[4];
        t = flashTime - 0.016683351f;
        flash[4] = t > 0.0f ? t : 0.0f;
    }
    if (moving) {
        f32 t = (4.0f / 59.94f) + fade;
        fade = 1.0f < t ? 1.0f : t;
    } else {
        f32 t = fade - (4.0f / 59.94f);
        fade = 0.0f > t ? 0.0f : t;
    }
    {
        f32 d = score - shown;
        if (d > 1000.0f * 0.016683351f) {
            d = 1000.0f * 0.016683351f + 0.5f * (d - 1000.0f * 0.016683351f);
        }
        shown += d;
        if ((s32)(shown < 0.0f ? shown - 0.5f : shown + 0.5f) > shownInt) {
            countUp += 0.016683351f;
        }
    }
    {
        GameSound* snd = fullSnd;
        if (snd) {
            snd->stop = 1;
            snd->restart = 0;
        }
    }
    race_car = GetRaceCarRec(id);
    if (HasGreenFlagStarted() && !master->IsCarActive(id)) {
        shown = score;
        result.Compute(this);
        return;
    }
    over = master->timer.now > master->timer.limit;
    if (over && overtime < 0.0f) {
        overtime = gPhysicsTime;
    }
    int wasFull = IsMeterFull();
    boosting = 0;
    if (GetDeityCarByIndex(id)->State()->flags & 4) {
        meterObj->Start(race_car);
        meterObj->Reset();
        boosting = 1;
    }
    meterObj->SetActive(!bAA && !boosting);
    if (!boosting && !bAA) {
        f32 k = (u32)race_car->type == 'ACAR' ? gAiMeterFillScale : 1.0f;
        f32 rate = meterObj->Rate(race_car);
        rate *= k;
        f32 m = meter + 0.0004f * rate;
        meter = 1.0f < m ? 1.0f : m;
    }
    meterSmooth += 0.1f * (meter - meterSmooth);
    // PROVISIONAL clamp expression ownership; original spelling unproven.
    fullFlash = 0.0f > (fullFlash - 0.016683351f) ? 0.0f : (fullFlash - 0.016683351f);
    if (IsMeterFull()) {
        int j;
        int busy;
        int i;
        if (!wasFull) {
            if (race_car->car_type == kCarPlayer) {
                TryShowPopup(2, 1);
            }
            fullFlash = 2.0f;
        }
        fullTime += 0.016683351f;
        busy = stars->count != 0;
        if (fullTime > 3.0f && !busy) {
            boosts++;
            meter = 0.0f;
            meterSmooth = 0.0f;
            maxBoosts = boosts > maxBoosts ? boosts : maxBoosts;
        }
        for (j = 0; j < puddles->count; j++) {
            Puddle* puddle = puddles->items[j];
            const RVec3& pos = CarPos(race_car);
            if (Sq(pos.x - puddle->pos.x) + Sq(pos.z - puddle->pos.z) < Sq(puddle->r) ? race_car->airborne > 0 : 0) {
                f32 v = race_car->engineHeat - 0.1f;
                race_car->engineHeat = 0.0f > v ? 0.0f : v;
            }
        }
        for (i = 0; i < stars->count; i++) {
            Pickup* pickup = stars->items[i];
            int got;
            if (pickup->kind == kPickupSpin) {
                // PROVISIONAL saved hit-index ownership; original spelling unproven.
                int mineIndex;
                if ((f32)__fabs(pickup->respawn) <= __float_epsilon[0] && (mineIndex = race_car->index, pickup->hit[mineIndex])) {
                    if (pickup->big) {
                        PickupEvent ev;
                        ev.pos[0] = pickup->pos[0];
                        ev.pos[1] = pickup->pos[1];
                        ev.pos[2] = pickup->pos[2];
                        ev.vel[0] = race_car->vel.x;
                        ev.vel[1] = race_car->vel.y;
                        ev.vel[2] = race_car->vel.z;
                        ev.heading = race_car->hint[0];
                        ev.sfx = 0x97;
                        AppendPhysEvent(10, &ev, sizeof(ev));
                    }
                    pickup->respawn = ActSeqGetResetTime(pickup->objs[pickup->which]);
                    got = 1;
                    pickup->hit[mineIndex] = 0;
                } else {
                    got = 0;
                }
            } else if ((f32)__fabs(pickup->respawn) <= __float_epsilon[0] && PSVECSquareDistance(&CarPos(race_car), (const Vec*)pickup->pos) < 25.0f) {
                pickup->respawn = ActSeqGetResetTime(pickup->objs[pickup->which]);
                got = 1;
            } else {
                got = 0;
            }
            if (got) {
                if (pickup->big) {
                    GameSound* snd = starSnd;
                    if (snd) {
                        snd->start = 1;
                        snd->loop = 0;
                        snd->stop = 0;
                    }
                }
                lastPos.x = pickup->pos[0];
                lastPos.y = pickup->pos[1];
                lastPos.z = pickup->pos[2];
                star = pickup->objs[pickup->which];
                meter = 0.0f;
                TutorialEvent(4, id, 0);
            }
        }
    } else {
        fullTime = 0.0f;
    }
    if (star) {
        if (race_car->car_type == kCarPlayer) {
            TryShowPopup(3, 1);
        }
        StartActionSequenceWithRumble(star, 1, 1, &lastPos);
        AwardBetaCar(id, 3, *(f32*)&star);
        star = 0;
        boosts++;
        maxBoosts = boosts > maxBoosts ? boosts : maxBoosts;
    }
    if (GetDeityCarByIndex(id)->State()->mode == 0 && race_car->car_type == kCarPlayer && race_car->speed > Mph(100.0f)) {
        TryShowPopup(4, 1);
    }
    f58 = 0.0f;
    SetPlayerBoostFlag(id, meterObj->Count());
    {
        f32 v = 0.0f;
        if (meterObj->Pending(&v)) {
            StartCarDriveBoost(race_car, v);
        }
    }
    {
        int turbo = race_car->turboTimeLeft > __float_epsilon[0];
        if (gBetaTurboMode < 0 || gBetaTurboMode >= 4) {
            gBetaTurboMode = 0;
        }
        bA8 = 0;
        bA9 = 1;
        if (turbo) {
            if (gBetaTurboMode == 3 && !bAB) {
                bA8 = 1;
                bA9 = 0;
            } else if ((u32)(gBetaTurboMode - 1) <= 1) {
                bA8 = 1;
                bA9 = 0;
            } else if (gBetaTurboMode == 0) {
                bA9 = 0;
            }
        } else {
            bAA = 0;
            bAB = 0;
        }
    }
}

void DrawOutOfTimeOverlay(void);


extern "C" {
int GetTotalLaps(void);
int DrawBoostGauge(int view);
}  // extern "C"
void DrawLapTitleOverlay(int);
extern "C" {
void InterpolateTextElement(TextElem* out, const TextElem* from, const TextElem* to, f32 t);
}
extern ILayout* gBetaLayout;
extern ILayout* gBetaLayout2Player;

// Which time-limit picture goes with the difficulty.
static inline int TimeArtIndex(void) {
    int art;
    int difficulty = GetDifficultyLevel();
    switch (difficulty) {
    case 0:
        art = 1;
        break;
    case 1:
        art = 3;
        break;
    case 2:
        art = 5;
        break;
    default:
        DebugPrint("betarace: Couldn't find time art idx for difficulty %d, returning 1", difficulty);
        art = 1;
        break;
    }
    return art;
}

inline void DrawText(ILayout* layout, const char* name) { DrawTextElemDefault(layout->Find(name)); }

namespace {

// Draws the "bonanza" coin counter and the three stars that fly into it.
inline void DrawBonanza(Coins* coins, CoinCar* car) {
    char buf[0x14];
    GartElem* start_star;
    GartElem* mid_star;
    GartElem* end_star;
    int k;
    DrawText(coins->obj, "bonanza_title");
    FormatIntegerBuffer(buf, sizeof(buf), car->count);
    DrawLayoutTextF(coins->obj, "bonanza_score", buf);
    start_star = coins->obj->FindBox("star_0");
    mid_star = coins->obj->FindBox("star_1");
    end_star = coins->obj->FindBox("star_2");
    for (k = 0; k < ARRAY_COUNT(car->flash); k++) {
        if (car->flash[k] > -__float_epsilon[0]) {
            f32 u = 1.0f - car->flash[k] / 0.6f;
            f32 stage_times[4] = {0.0f, 0.166f, 0.416f, 1.0f};
            int seg;
            f32 t;
            f32 w;
            int j;
            for (seg = 0; seg < 3; seg++) {
                if (stage_times[seg] - __float_epsilon[0] < u && stage_times[seg + 1] > u) {
                    break;
                }
            }
            t = Remap(stage_times[seg], stage_times[seg + 1], 0.0f, 1.0f, u);
            GartElem star_elem;
            w = start_star->w;
            switch (seg) {
            case 0:
                star_elem = *start_star;
                break;
            case 1:
                star_elem = *start_star;
                star_elem.pos.x = LerpFloat(start_star->pos.x, mid_star->pos.x, 2.0f * SmoothStepSigned(0.5f + 0.5f * t) - 1.0f);
                star_elem.pos.y = LerpFloat(start_star->pos.y, mid_star->pos.y, t);
                break;
            case 2:
                star_elem = *end_star;
                star_elem.pos.x = LerpFloat(mid_star->pos.x, end_star->pos.x, 2.0f * SmoothStepSigned(0.5f * t));
                star_elem.pos.y = LerpFloat(mid_star->pos.y, end_star->pos.y, t);
                w = LerpFloat(w, 0.0f, t);
                break;
            default:
                star_elem = *end_star;
                w = 0.0f;
                break;
            }
            star_elem.pos.x += w * coins->value;
            for (j = 0; j < coins->value; j++) {
                star_elem.pos.x -= w;
                DrawLayoutArtPart(coins->obj, &star_elem, "star_art", 0);
            }
        }
    }
}

}  // namespace

#pragma inline_depth(1)

void BetaCar::DrawHud(ILayout* layout, int view) const {
    RaceCarRec* race_car = GetRaceCarRec(id);
    PlaceInfo* info = ((PlaceSource*)race_car->src)->Get();
    PlaceDist* dist = ((PlaceSource*)race_car->src)->Dist();
    int out = (info->flags >> 2) & 1;
    s32 pts = Round(shown);
    int grade = FindGradeForScore(pts);
    int pal;
    if (!IsTutorialTaskActive() && gCarBodyCount > 1 && pts > shownInt && grade <= GetPassingGrade() && grade >= 0) {
        TextElem* t = layout->Find("high_score_title");
        if (t) {
            f32 phase = 6.2831855f * countUp / 0.5f;
            TextElem e = *t;
            e.color = LerpPackedColor(0xFFFFFF00, 0xFF00FF00, 0.5f + 0.5f * (f32)sin(phase));
            DrawTextElemDefault(&e);
        }
    }
    if (!IsTutorialTaskActive()) {
        DrawScoreOverlays(id, pts);
    }
    {
        f32 lapLen = GetCenterLineLength();
        f32 base = dist->f48;
        f32 d = (info->lap - 1) * lapLen;
        d += base;
        f32 y = d > 0.0f ? d : 0.0f;
        f32 x = GetTotalLaps();
    }
    if (!out || IsCameraRacerSlotActive(view)) {
        DrawStunts(this, layout, view);
    }
    pal = IsCameraRacerSlotActive(view);
    if (pal) {
        DrawBoostGauge(view);
    }
    if (!pal || GetPhysPlayerCount() > 1) {
        if (master->timer.running && master->timer.Finishing()) {
            TextElem* t;
            DrawTextElemDefault(layout->Find("finish_timer_title"));
            t = layout->Find("finish_timer");
            if (t) {
                TextElem e = *t;
                f32 left = 0.0f > master->timer.limit - master->timer.now ? 0.0f : master->timer.limit - master->timer.now;
                f32 k = Lerp(0.0f, 1.0f, Clamp01(((f32)fmod(left, 1.0) - 1.0f) / (0.8f - 1.0f)));  // flash over the last 0.2 of each second
                char buf[8];
                e.scale *= 1.0f + 0.4f * k;
                e.color = LerpPackedColor(0xFFFFFFFF, 0xFFFF0000, k);
                FormatTime(buf, sizeof(buf), 2, left);
                PrintTextElem(&e, "%s", buf);
            }
        }
    }
    if (pal) {
        return;
    }
    {
        Coins* coins = &master->coins;
        int me = id;
        CoinCar* car;
        if (coins->enabled && coins->obj && (car = &coins->cars[me])->active) {
            DrawBonanza(coins, car);
        }
    }
    if (!out) {
        TextElem* t = layout->Find("nice_landing");
        if (t) {
            TextElem e = *t;
            e.color &= 0xFFFFFF;
            static LocString sThrown("Stunt:YOU_HAVE_BEEN_THROWN");
            static LocString sTurbo("Stunt:TURBO_JUMP");
            static LocString sNice("Stunt:NICE_LANDING");
            static LocString sSpin("Stunt:AIR_SPINNING");
            f32 a;
            const char* s;
            s = 0;
            a = 0.0f;
            if (!(FAbs(flash[3]) <= __float_epsilon[0])) {
                a = flash[3];
                s = sThrown.Get();
            } else if (!(FAbs(flash[2]) <= __float_epsilon[0])) {
                a = flash[2];
                s = sTurbo.Get();
            } else if (!(FAbs(flash[1]) <= __float_epsilon[0])) {
                a = flash[1];
                s = sNice.Get();
            } else if (!(FAbs(flash[4]) <= __float_epsilon[0])) {
                a = flash[4];
                s = sSpin.Get();
            }
            if (s) {
                e.color |= (int)(255.0f * Clamp01(a / 0.5f)) << 24;
                DrawTextElementf(&e, s);
            }
        }
    }
    if (IsTutorialTaskActive()) {
        return;
    }
    {
        f32 lo = 0.6f + master->timer.FinishTimeout();
        f32 k = Lerp(0.0f, 1.0f, Clamp01((master->timer.Left() - lo) / (master->timer.FinishTimeout() - lo)));
        f32 limit = master->timer.limit;
        f32 elapsed = limit - (0.0f > master->timer.limit - master->timer.now ? 0.0f : master->timer.limit - master->timer.now);
        int art;
        TextElem* text_elem;
        TextElem* finish_timer;
        TextElem* time_limit;
        art = TimeArtIndex();
        DrawLayoutArtByName(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, "time_limit_art", "excite_artset", art);
        time_limit = layout->Find("time_limit");
        if (time_limit) {
            FormatTimeDisplay(time_limit, limit);
        }
        DrawLayoutArtByName(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, "stop_watch_art", "stop_watch_artset", 0);
        text_elem = layout->Find("time_counter");
        finish_timer = layout->Find("finish_timer");
        if (text_elem && finish_timer && !master->timer.Finishing()) {
            TextElem e;
            InterpolateTextElement(&e, text_elem, finish_timer, k);
            FormatTimeDisplay(&e, elapsed);
        }
    }
    DrawLapTitleOverlay(id);
}

void BetaCar::DrawResults(ILayout* layout, int view) {
    s32 pts = Round(shown);
    DrawStunts(this, layout, view);
    if (master->IsCarActive(id)) {
        DrawScoreOverlays(id, pts);
    } else {
        DrawScoreOverlays(id, result.total);
    }
}
#pragma inline_depth(smart)


void BetaCar::DrawOutOfTime(void) {
    if (result.dnf) {
        DrawOutOfTimeOverlay();
    }
}

int BetaCar::Results(FinishAnimation* animation) {
    stunts->lines.a.count = 0;
    meterObj->Fill(stunts);
    Coins* coins = &master->coins;
    return animation->Update(&result, stunts, coins->Count(id));
}

const f32 kBetaNegativeOne = -1;
const f32 kBetaNegativeTwo = -2;

void BetaCar::SetResultsView(FinishAnimation* animation) {
    GetWorldTime();
    if (!result.dnf) {
        if (GetNumPlayers() == 2) {
            ArtAnimManager* anim_manager = animation->anim;
            f32 anim_xform[4];
            anim_xform[0] = 1.5f;
            anim_xform[1] = 8.5f;
            anim_xform[2] = 39.0f;
            anim_xform[3] = 0.0f;
            if (anim_manager) {
                anim_manager->Draw((ArtXform*)anim_xform);
            }
        } else if (animation->anim) {
            animation->anim->Draw(0);
        }
        if (overtime >= 0.0f) {
            return;
        }
    }
}

void BetaCar::DrawWinner(ILayout* layout) const {
    int i;
    int best;
    s32 total;
    const BetaCar* beta_car;
    const BetaCar* best_car;
    best = -1;
    for (i = 0, beta_car = master->cars; i < master->nCars; beta_car++, i++) {
        if (best < 0) {
            best = i;
        } else {
            best_car = &master->cars[best];
            total = beta_car->result.total;
            if (best_car->result.total < total) {
                best = i;
            } else if (best_car->result.total == total && best_car->result.place > beta_car->result.place) {
                best = i;
            }
        }
    }
    if (id == best) {
        DrawTextElemDefault(layout->Find("winner"));
    } else {
        DrawTextElemDefault(layout->Find("loser"));
    }
}


void BetaCar::DrawBonusStar(ILayout* layout, int n) {
    f32 left = master->timer.Left();
    if (!(left < 1.0f)) {
        char buf[100];
        GartElem* from_star;
        GartElem* to_star;
        f32 t;
        SafeSprintf(buf, sizeof(buf), "bonus_star_start_%d", n);
        from_star = layout->FindBox(buf);
        SafeSprintf(buf, sizeof(buf), "bonus_star_end_%d", n);
        to_star = layout->FindBox(buf);
        t = result.SinceFinish(this);
        if (from_star && to_star) {
            GartElem star_elem;
            f32 phase = fmod(t, 1.0);
            if (phase < 0.5f) {
                star_elem = *from_star;
                star_elem.color = LerpPackedColor(star_elem.color & 0xFFFFFF, star_elem.color, Lerp(0.0f, 1.0f, Ramp(phase, 0.0f, 0.25f)));
            } else {
                f32 f = 2.0f * phase - 1.0f;
                f32 q = f * f;
                f32 s = 1.0f - Sq(1.0f - f);
                star_elem = *from_star;
                star_elem.pos.x = from_star->pos.x + s * (to_star->pos.x - from_star->pos.x);
                star_elem.pos.y = from_star->pos.y + q * (to_star->pos.y - from_star->pos.y);
                star_elem.w = from_star->w + q * (to_star->w - from_star->w);
                star_elem.h = from_star->h + q * (to_star->h - from_star->h);
                star_elem.color = LerpPackedColor(from_star->color, to_star->color, f);
            }
            DrawLayoutArtPart(layout, &star_elem, "star_art", 0);
        }
    }
}

void BetaCar::Retire(void) {
    f32 left;
    result.dnf = 1;
    result.Finish(this);
    left = master->timer.Left();
    RecordAwardRaceTime(id, 0, master->timer.limit - left);
}

/* Helper name unproven: stops the meter and adds the points of finished stunts to the score. */
inline void BetaCar::BankStunts(const RaceCarRec* race_car) {
    f32 add;
    CarHud* car_hud;
    meterObj->Stop(race_car);
    car_hud = hud;
    add = 0.0f;
    if (car_hud->current) {
        add += car_hud->current->points;
        car_hud->free.PushBack(car_hud->current);
        car_hud->current = 0;
    }
    {
        StuntIter it(&car_hud->pending, 0);
        for (; it.Valid(); it.Next()) {
            if (!it->running) {
                if (it->ready) {
                    add += it->points;
                }
                it.Remove();
                car_hud->free.PushBack(it.Get());
            }
        }
    }
    score += add;
}

void BetaCar::Finish(const RaceCarRec* race_car) {
    BankStunts(race_car);
    overtime = gPhysicsTime;
    result.Finish(this);
    if (!result.dnf) {
        s32 total = result.total;
        s32 grade = result.grade;
        f32 left;
        DebugPrint("betarace: car %d finished at %d points", id, total);
        PushRaceScoreAndGrade(id, total, grade);
        left = master->timer.limit - master->timer.now;
        left = 0.0f > left ? 0.0f : left;
        RecordAwardRaceTime(id, 1, master->timer.limit - left);
    }
}

extern "C" {
void AddPhysicsListener(IRaceListener* l);
void AddCarListener(IStuntListener* l);
void AddRaceListener(IPickupListener* l);
s32 gTextGetFont(const char* name);  // load font
void fn_80167834(void);
void InitRings(void);
}

BetaMaster* gBetaMaster;
extern ILayout* gBetaLayout;
extern ILayout* gBetaLayout2Player;
extern ILayout* gBetaMultiLayout;
extern ILayout* gBetaResultsLayout;
extern ILayout* gBetaResultsLayout2Player;
extern s32 gBetaDigitFont;

static inline void InitBeta(BetaMaster* master) {
    gBetaMaster = master;
    gBetaLayout = LoadOverlayLayout("betalyt.val");
    gBetaLayout2Player = LoadOverlayLayout("betalyt_2.val");
    gBetaMultiLayout = LoadOverlayLayout(IsWidescreen() ? "beta_multi_fs_ws.val" : "beta_multi_fs.val");
    gBetaResultsLayout = LoadOverlayLayout("betares.val");
    gBetaResultsLayout2Player = LoadOverlayLayout("betares_2.val");
    master->b9E0 = 0;
    master->nCars = 0;
    AddPhysicsListener(master);
    AddCarListener(master);
    AddRaceListener(master);
    master->coinSnd = CreateSound2D("pickup_coin.sfx", 1);
    master->starSnd = CreateSound2D("pickup_star.sfx", 1);
    master->preraceSnd = CreateSound2D("prerace.sfx", 1);
    master->prerace_started = 0;
    gBetaDigitFont = gTextGetFont("digiface.gtx");
    fn_80167834();
    InitRings();
}

inline BetaMaster::BetaMaster(void) { InitBeta(this); }


extern "C" GameMode* CreateBetaMaster(void*) { return new ("betamaster") BetaMaster; }


extern "C" {

void AwardBetaCar(int id, int kind, f32 v) {
    BetaMaster* master = gBetaMaster;
    if (master) {
        BetaCar* beta_car = &master->cars[id];
        if (beta_car) {
            f32 amount = v;
            switch (kind) {
            case 8:
                beta_car->flash[3] = 1.5f;
                break;
            case 1:
                beta_car->flash[1] = 1.5f;
                if (GetRaceCarRec(id)->car_type == kCarPlayer) {
                    TryShowPopup(1, 1);
                }
                break;
            case 6:
                beta_car->flash[2] = 1.5f;
                break;
            case 0:
            case 2:
            case 3:
            case 4:
            case 5:
            case 7:
            case 9:
                break;
            }
            beta_car->meterObj->Award(amount, GetRaceCarRec(id), kind);
        }
    }
}

s32 GetBetaMeterTotal(int id) {
    BetaMaster* master = gBetaMaster;
    if (master) {
        return master->cars[id].meterObj->Total();
    }
    return 0;
}

void AddBetaRacePuddle(const f32* pos, f32 radius) {
    BetaMaster* master = gBetaMaster;
    if (master) {
        master->puddles.Push(new ("puddle") Puddle(pos, radius, 0));
    }
}

void DrawBetaPopupStub(int, int, int) {}

}  // extern "C"

extern f32 gBetaTimeLimitScale;

extern "C" {

// The retail data keeps this track name before the lap-limit strings.
namespace {
static char kHomeTrack[] = "scotland";
}  // namespace

f32 CalculateTimeLimit(int event, int difficulty) {
    char buf[0x104];
    EventInfo* event_info;
    TrackInfo* t;
    const char* key;
    WaitForResourceSet("ghostcar.res");
    event_info = GetEvent(event);
    t = GetTrack(event_info->track);
    key = GetDifficultyString("time_limit_override_key", difficulty, event);
    if (!event_info->node->Has(key)) {
        f32 lim = event_info->node->GetFloat("time_limit", 300.0f);
        const char* res = event_info->node->GetString("resource", "xxx");
        ValueTable* table;
        WaitForResourceSet("ghostcar.res");
        SafeSprintf(buf, sizeof(buf), "%sa_%s.val", res, t->name);
        if (!ResourceExists(buf)) {
            SafeSprintf(buf, sizeof(buf), "%s_%s.val", res, t->name);
        }
        table = TryLoadValueTable(buf);
        if (table) {
            f32 lap = table->FindChild("info")->GetFloat("lap_time");
            FreeValueTable(table);
            lim = 15.0f * (f32)ceil(gBetaTimeLimitScale * (lap * event_info->laps) / 15.0f);
        } else {
            DebugPrint("betarace: can't open %s", buf);
        }
        return lim;
    }
    return event_info->node->GetFloat(key);
}

}  // extern "C"

extern "C" {
void ReleaseGTextFont(s32 font);
void RemoveRaceListener(IPickupListener* l);
void RemoveCarListener(IStuntListener* l);
void RemovePhysicsListener(IRaceListener* l);
void fn_80167838(void);
void ShutdownRings(void);
}

inline BetaMaster::~BetaMaster(void) {
    ReleaseGTextFont(gBetaDigitFont);
    gBetaDigitFont = 0;
    delete gBetaLayout;
    gBetaLayout = 0;
    delete gBetaLayout2Player;
    gBetaLayout2Player = 0;
    delete gBetaMultiLayout;
    gBetaMultiLayout = 0;
    delete gBetaResultsLayout;
    gBetaResultsLayout = 0;
    delete gBetaResultsLayout2Player;
    gBetaResultsLayout2Player = 0;
    for (int i = 0; i < nCars; i++) {
        delete cars[i].meterObj;
        if (cars[i].starSnd) {
            delete cars[i].starSnd;
        }
        if (cars[i].fullSnd) {
            delete cars[i].fullSnd;
        }
        gxForgetTexture(cars[i].tex[2]);
        gxForgetTexture(cars[i].tex[1]);
        gxForgetTexture(cars[i].tex[0]);
        delete cars[i].stunts;
        delete cars[i].hud;
        cars[i].hud = 0;
    }
    for (int i = 0; i < stars.a.count; i++) {
        delete stars.a.data[i];
    }
    for (int i = 0; i < puddles.a.count; i++) {
        delete puddles.a.data[i];
    }
    for (int i = 0; i < bumps.a.count; i++) {
        delete bumps.a.data[i];
    }
    for (int i = 0; i < bumps2.a.count; i++) {
        delete bumps2.a.data[i];
    }
    if (preraceSnd) {
        delete preraceSnd;
    }
    if (coinSnd) {
        delete coinSnd;
    }
    if (starSnd) {
        delete starSnd;
    }
    RemoveRaceListener(this);
    RemoveCarListener(this);
    RemovePhysicsListener(this);
    gBetaMaster = 0;
    fn_80167838();
    ShutdownRings();
}

// One named value the results animation can show: 1 = text, 2 = int, 3 = signal, 4 = model.
struct AnimBinding {
    s32 type;         // offset 0x0
    const char* name;  // offset 0x4
    const void* ptr;   // offset 0x8
};

extern const AnimBinding gBindingEnd;  // end of a binding table

static inline const char* OptNot(int off, const char* str) { return off ? "" : str; }
static inline const char* Opt(int on, const char* str) { return on ? str : ""; }

static inline AnimBinding Bind(s32 t, const char* n, const void* p) {
    AnimBinding binding;
    binding.type = t;
    binding.name = n;
    binding.ptr = p;
    return binding;
}


// Helper name unproven: creates one finish animation. Setup stays a call because this inlined body, with Setup
// expanded, is over the inline size limit.
inline void FinishAnimation::Create(void) {
    anim = new ("artanim_man") ArtAnimManager(2);
    Setup();
}

inline void BetaMaster::LoadOverlays(void) {
    int i;
    for (i = 0; i < ARRAY_COUNT(anims); i++) {
        anims[i].Create();
    }
    coins.obj = LoadOverlayLayout("bonanza.val");
}

inline void FinishAnimation::Setup(void) {
    bool multi = GetPhysPlayerCount() > 1;
    int ws = IsWidescreen();
    int i;
    AnimBinding table[40] = {
        Bind(3, "place_bonus", &signal[0]),
        Bind(3, "grade", &signal[1]),
        Bind(3, "total_score", &signal[2]),
        Bind(1, "place", Opt(!multi && !ws, place.s)),
        Bind(1, "place_suffix", Opt(!multi && !ws, suffix.s)),
        Bind(1, "place_ws", Opt(!multi && ws, place.s)),
        Bind(1, "place_suffix_ws", Opt(!multi && ws, suffix.s)),
        Bind(1, "place_mp", Opt(multi && !ws, place.s)),
        Bind(1, "place_suffix_mp", Opt(multi && !ws, suffix.s)),
        Bind(1, "place_ws_mp", Opt(multi && ws, place.s)),
        Bind(1, "place_suffix_ws_mp", Opt(multi && ws, suffix.s)),
        Bind(1, "place_bonus", bonus.s),
        Bind(1, "total_score_no_bonus", base.s),
        Bind(1, "total_score", total.s),
        Bind(1, "grade_no_bonus", grade.s),
        Bind(1, "grade", OptNot(multi, grade2.s)),
        Bind(1, "grade_title", multi ? "" : GetLocalizedString("ResultsOverlay:GRADE")),
        Bind(1, "stunt_label_1", stuntLabel[0].s),
        Bind(1, "stunt_value_1", stuntValue[0].s),
        Bind(1, "stunt_label_2", stuntLabel[1].s),
        Bind(1, "stunt_value_2", stuntValue[1].s),
        Bind(1, "stunt_label_3", stuntLabel[2].s),
        Bind(1, "stunt_value_3", stuntValue[2].s),
        Bind(1, "stunt_label_4", stuntLabel[3].s),
        Bind(1, "stunt_value_4", stuntValue[3].s),
        Bind(1, "stunt_label_5", stuntLabel[4].s),
        Bind(1, "stunt_value_5", stuntValue[4].s),
        Bind(1, "stunt_label_6", stuntLabel[5].s),
        Bind(1, "stunt_value_6", stuntValue[5].s),
        Bind(1, "stunt_label_7", stuntLabel[6].s),
        Bind(1, "stunt_value_7", stuntValue[6].s),
        Bind(1, "stunt_label_8", stuntLabel[7].s),
        Bind(1, "stunt_value_8", stuntValue[7].s),
        Bind(1, "stunt_label_9", stuntLabel[8].s),
        Bind(1, "stunt_value_9", stuntValue[8].s),
        Bind(1, "time_bonus_value", count.s),
        Bind(1, "finish_bonus_label", title.s),
        Bind(4, "background_box", multi ? "pr_box1_mp.mod" : "pr_box1.mod"),
        Bind(2, "difficulty_level", &difficulty_level),
        gBindingEnd,
    };
    place.Set("1");
    suffix.Set("st");
    bonus.Set("50");
    base.Set("150");
    total.Set("200");
    grade.Set(GetGradeDisplayName(3));
    grade2.Set(GetGradeDisplayName(2));
    title.Set("3rd Bonus");
    for (i = 0; i < 9; i++) {
        SafeStrCopy(stuntLabel[i].s, "BIG AIR!!!11", sizeof(stuntLabel[i].s));
        SafeStrCopy(stuntValue[i].s, "33", sizeof(stuntValue[i].s));
    }
    difficulty_level = GetDifficultyLevel() + 1;
    animArg = anim->Add("a_beta_finish.val", (int)table);
    bonusSnd = CreateSound2D("pr_score.sfx", 1);
    noBonusSnd = CreateSound2D("pr_score_nobonus.sfx", 1);
    transitionSnd = CreateSound2D("pr_transition.sfx", 1);
}

template <typename T, int N>
T* FixedList<T, N>::Add(const T& v) {
    T* p = &a.data[a.count++];
    *p = v;
    return p;
}
template <> Pickup** FixedList<Pickup*, 0x80>::Add(Pickup* const& v);

// A tuning table entry lookup (arenabnd.cpp).
struct TableRef {
    TableRef(const char* what, const char* name);
    ~TableRef(void);
    ValueNode* node;  // offset 0x0
    u8 pad4[4];       // the stack frame below gives the object 8 bytes (arenabnd.cpp uses only node)
};

class Trigger;

extern f32 hispeedThresh;  // high-speed threshold
extern f32 scoreFactor;  // score factor


inline void BetaMaster::UnloadOverlays(void) {
    int i;
    SafeDelete(coins.obj);
    for (i = 1; i >= 0; i--) {
        anims[i].Release();
    }
}

// Helper name unproven: reads the tuning values, the star triggers and the puddles. It is one inlined body (its
// locals take ascending stack slots), and being over the compiler's inline size limit it keeps Pickup's
// constructor a call - no dont_inline pragma needed.
inline void BetaMaster::LoadLevel(void) {
    int loaded;
    hispeedThresh = Mph(130.0f);
    {
        TableRef ref("betarace", "info");
        ValueNode* const n = ref.node;
        if (n) {
            hispeedThresh = Mph(n->GetFloat("hispeed_thresh", 130.0f));
            scoreFactor = n->GetFloat("score_factor", 1.0f);
            DebugPrint("betarace: score_factor = %1.2f", scoreFactor);
        }
    }
    ValueTable* triggerFile = TryLoadValueTable(GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("trigger_file", "triggers.val"));
    if (triggerFile) {
        ValueNode* n;
        for (int triggerIndex = 0; (n = triggerFile->GetChild(triggerIndex)) != 0; triggerIndex++) {
            int d = GetDifficultyLevel();
            int node_difficulty = n->Has("difficulty_level") ? GetDifficultyLevelIndex(n->GetValue("difficulty_level")) : d;
            if (node_difficulty == d) {
                stars.Add(new ("trigger") Pickup(n));
            }
        }
        FreeValueTable(triggerFile);
        loaded = 1;
    } else {
        loaded = 0;
    }
    if (!loaded) {
        ValueNode* ev = GetEvent(GetPhysicsRaceOpts()->event)->node;
        ValueNode* n;
        for (int fallbackIndex = 0; (n = ev->GetChildAt(fallbackIndex)) != 0; fallbackIndex++) {
            if (n->Has("bound0")) {
                Pickup* pickup = new ("trigger") Pickup(n);
                stars.Add(pickup);
            }
        }
    }
    ValueTable* puddleFile = TryLoadValueTable("puddles.val");
    if (puddleFile) {
        ValueNode* n;
        for (int puddleIndex = 0; (n = puddleFile->GetChild(puddleIndex)) != 0; puddleIndex++) {
            V2 pts[32];
            char buf[0x20];
            f32 pos[3];
            V2 d;
            V2 c;
            int k;
            int j;
            f32 maxd;
            f32 r;
            f32 h;
            c.x = 0.0f;
            c.y = 0.0f;
            for (k = 0;; k++) {
                sprintf(buf, "bound%d", k);
                if (!n->Has(buf)) {
                    break;
                }
                ValPoint pt = n->GetPoint(buf);
                pts[k].x = pt.x;
                pts[k].y = pt.y;
                c.x += pts[k].x;
                c.y += pts[k].y;
            }
            c.x *= 1.0f / k;
            c.y *= 1.0f / k;
            maxd = 0.0f;
            for (j = 0; j < k; j++) {
                f32 dd;
                f32 dy = pts[j].y - c.y;
                f32 dx = pts[j].x - c.x;
                d.y = dy;
                d.x = dx;
                dd = d.x * d.x + d.y * d.y;
                maxd = maxd > dd ? maxd : dd;
            }
            r = sqrt(maxd);
            f32 z = c.y;
            h = GetGroundHeightNoHint(c.x, z);
            pos[0] = c.x;
            pos[1] = h;
            pos[2] = z;
            // Puddle's constructor and Push are written out: inside this big inlined body they would stay calls,
            // and the target has them expanded here.
            Puddle* puddle = (Puddle*)operator new(sizeof(Puddle), "puddle");
            if (puddle) {
                puddle->pos.x = pos[0];
                puddle->pos.y = pos[1];
                puddle->pos.z = pos[2];
                puddle->r = r;
                puddle->from_file = 1;
            }
            Puddle** slot = &puddles.a.data[puddles.a.count++];
            *slot = puddle;
        }
        FreeValueTable(puddleFile);
    }
}

inline void BetaMaster::Load(void) { LoadLevel(); }
template <> inline Pickup** FixedList<Pickup*, 0x80>::Add(Pickup* const& v) {
    Pickup** p = &a.data[a.count++];
    *p = v;
    return p;
}


struct Model {
    s32 nMats;  // offset 0x0
    u8* mats;   // offset 0x4
};

struct TexOverride {
    char mat[0x10];  // offset 0x0
    s32 flag;        // offset 0x10
    char tex[0x10];  // offset 0x14
    u8 pad24[0x2C - 0x24];
};

extern "C" {
void* LoadActionSequence(const char* name);
Model* LoadModelInfo(const char* name);
const char* GetImageRefName(void* mat);
void AddModelRemaps(TexOverride* o, int count);
void ReleaseModelInfo(Model* model);
int SnapToGround(Pickup* p);
int SnapToGroundWithHint(s16* h, f32* pos);
ILPos LocateOnRacingLine(LineFollower* f, V2* p);  // idealline: where on the line p is
s32 AllocObjectHandles(int a);
s32 AddSolObj(BoxShape* shape, const RMtx* m, s32 h);
}

static inline void SatModel(const char* name, const char* tex) {
    // PROVISIONAL actual material/copy workspace; original ownership unproven.
    struct CopyWork { char* dst; const char* src; int left; };
    struct MaterialWork { Model* model; int index; CopyWork copy; };
    MaterialWork work;
    TexOverride o;
    work.index = 0;
    work.model = LoadModelInfo(name);
    memset(&o, work.index, sizeof(o));
    work.copy.src = tex;
    work.copy.left = 0x10;
    work.copy.dst = o.tex;
    while ((*work.copy.dst++ = *work.copy.src++) != 0) {
        if (--work.copy.left <= 0) {
            work.copy.dst[-1] = 0;
            break;
        }
    }
    o.flag = 1;
    for (work.index = 0; work.index < work.model->nMats; work.index++) {
        work.copy.src = GetImageRefName(work.model->mats + work.index * 0x10);
        work.copy.left = 0x10;
        work.copy.dst = o.mat;
        while ((*work.copy.dst++ = *work.copy.src++) != 0) {
            if (--work.copy.left <= 0) {
                work.copy.dst[-1] = 0;
                break;
            }
        }
        AddModelRemaps(&o, 1);
    }
    ReleaseModelInfo(work.model);
}


inline Pickup::Pickup(ValueNode* node) {
    f32 c[2];
    f32 dir[2];
    f32 fwd[2];
    char buf[0x20];
    int k;
    IdealFollower* trk;
    tex.h = LoadTextureByName("trigglow.tex", 0);
    name = node->GetName();
    objs[0] = LoadActionSequence(node->GetName());
    const char* types = "bank\0jump\0misc\0spin\0multi";
    const char* const& key = "type";
    kind = node->Has(key) ? node->GetEnum(key, types) : 2;
    big = node->GetBool("visible", 1);
    kind = kPickupSpin;
    if (kind == kPickupMulti) {
        if (node->Has("second_actseq")) {
            objs[1] = LoadActionSequence(node->GetValue("second_actseq"));
        } else {
            DebugPrint("!! Warning: Morph trigger %s is marked as a 'multi' trigger, but has no \"second_actseq\" value!",
                        node->GetName());
            objs[1] = objs[0];
        }
        switchTime = node->GetFloat("switch_time", 2.0f);
    }
    if (gPickupsAlive++ == 0) {
        // PROVISIONAL real model-name declaration order; original order unproven.
        const char* qst;
        const char* ring;
        const char* bar;
        bar = "morphbar.mod";
        ring = "morphring1.mod";
        qst = "morphqst.mod";
        SatModel(bar, "sat.tex");
        SatModel(ring, "sat.tex");
        SatModel(qst, "sat.tex");
        gSpinTriggerModel = mrModelLoad(ring, 1, 0);
        gMorphBarModel = mrModelLoad(bar, 0, 0);
        gMorphQstModel = mrModelLoad(qst, 0, 0);
        gPickupBubbleModel = mrModelLoad("morph_bubble.mod", 0, 0);
        gPickupQuestionModel = mrModelLoad("morph_qmark.mod", 0, 0);
        gPickupZDrawTexture = LoadTextureByName("zdraw.tex", 0);
    }
    c[0] = 0.0f;
    c[1] = 0.0f;
    for (k = 0;;) {
        sprintf(buf, "bound%d", k);
        if (!node->Has(buf)) {
            break;
        }
        k++;
        {
            ValPoint p = node->GetPoint(buf);
            c[0] += p.x;
            c[1] += p.y;
        }
    }
    c[0] *= 1.0f / k;
    pos[0] = c[0];
    c[1] *= 1.0f / k;
    pos[2] = c[1];
    pos[1] = 0.0f;
    SnapToGround(this);
    GetGroundHeightAt(pos[0], pos[2], &pos[1], 1);
    mid[0] = c[0];
    mid[1] = 0.0f;
    mid[2] = c[1];
    ResetGroundHint(track);
    SnapToGroundWithHint(track, mid);
    angle = 0.0f;
    colors[0] = 0xFF00FF00;
    colors[1] = 0xFF64FF64;
    colors[2] = 0x6000FF00;
    colors[3] = 0x6064FF64;
    colors[4] = 0xFF00D200;
    colors[5] = 0xFFFF0000;
    colors[6] = 0xFFFF6464;
    colors[7] = 0x60FF0000;
    colors[8] = 0x60FF6464;
    colors[9] = 0xFFD20000;
    colors[10] = 0xFF0000FF;
    colors[11] = 0xFF6464FF;
    colors[12] = 0x600000FF;
    colors[13] = 0x606464FF;
    colors[14] = 0xFF0000D2;
    glow[0] = 0xFF4000C4;
    glow[1] = 0xFF4064C4;
    glow[2] = 0x604000C4;
    glow[3] = 0xFF4064C4;
    glow[4] = 0xFF4000C4;
    glow[5] = 0xFF4000C4;
    glow[6] = 0xFF4064C4;
    glow[7] = 0x604000C4;
    glow[8] = 0xFF4064C4;
    glow[9] = 0xFF4000C4;
    solid_object = 0;
    object_handle = 0;
    for (int i = 0; i < 8; i++) {
        hit[i] = 0;
    }
    trk = GetUtilCenterline();
    if (kind == kPickupSpin) {
        f32 box[6];
        RMtx m;
        f32 cr[3];
        f32 hx;
        f32 hz;
        f32 hy;
        GetModelBox(gPickupBubbleModel, box);
        m.Identity();
        m.pos.x = pos[0];
        m.pos.y = pos[1];
        m.pos.z = pos[2];
        V2C xz(pos[0], pos[2]);
        const ILPos& ts = LocateOnRacingLine(trk, &xz);
        {
            IdealPoint* s0 = ts.seg;
            f32 len;
            dir[0] = s0->dir.x + ts.t * (s0->next->dir.x - s0->dir.x);
            dir[1] = Lerp(s0->dir.y, s0->next->dir.y, ts.t);
            len = sqrt(dir[0] * dir[0] + dir[1] * dir[1]);
            dir[0] *= 1.0f / len;
            dir[1] *= 1.0f / len;
            fwd[0] = m.rot.z.x;
            fwd[1] = m.rot.z.z;
        }
        f32 b[3];
        f32 a[3];
        a[0] = dir[0];
        a[1] = 0.0f;
        a[2] = dir[1];
        b[0] = fwd[0];
        b[1] = 0.0f;
        b[2] = fwd[1];
        PSVECCrossProduct((const Vec*)b, (const Vec*)a, (Vec*)cr);
        bool ccw = cr[1] > 0.0f;
        if (ccw) {
            f32 leftZ;
            f32 leftX;
            f32 rightX;
            f32 rightZ;
            rightZ = fwd[1];
            leftZ = dir[1];
            rightX = fwd[0];
            leftX = dir[0];
            angle = acos(leftX * rightX + leftZ * rightZ);
        } else {
            f32 leftZ;
            f32 leftX;
            f32 rightX;
            f32 rightZ;
            rightZ = fwd[1];
            leftZ = dir[1];
            rightX = fwd[0];
            leftX = dir[0];
            angle = -(f32)acos(leftX * rightX + leftZ * rightZ);
        }
        hx = 1.0f + 1.5f * (box[1] - box[0]) / 2.0f;
        hz = 1.0f + 1.5f * (box[5] - box[4]) / 2.0f;
        hy = 1.0f + (box[3] - box[2]);
        // PROVISIONAL existing owner/frame overload with actual null/zero base fields; original overload unproven.
        vol = new ("spinvol") BoxShape(0, 0, 0.0f, 0.0f, hx, hy, hx);
        vol->SetSurface(1000);
        object_handle = AllocObjectHandles(1);
        solid_object = AddSolObj(vol, &m, object_handle);
        BoxShape* shape = vol;
        shape->half.x = hx;
        shape->half.y = hy;
        shape->half.z = hz;
    }
}

extern "C" {
void fn_8016783C(void);
void DisablePickupGroups(int a);
void ResetPickups(void);
void ResetRingSystem(void);
}

inline void BetaMaster::Reset(void) {
    fn_8016783C();
    if (coins.enabled) {
        memset(coins.cars, 0, sizeof(coins.cars));
        DisablePickupGroups(1);
        ResetPickups();
    }
    ResetRingSystem();
    StopSound(preraceSnd);
    prerace_started = 0;
}

// SpinBody: common.h's PlainValMatrix.


extern "C" {
#ifdef __MWERKS__
int ActSeqTriggerResets(void* seq);  // defined u8 in actseq.cpp (its tail call needs the clrlwi); narrowing this caller drops BetaMaster::Update
#else
u8 ActSeqTriggerResets(void* seq);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
int ActSeqOutsideActiveLaps(void* seq);
int ActSeqCanStart(void* seq);
f32 GetTimeToGreenFlag(void);
}  // extern "C"
extern "C" {
void UpdatePickups(void);
int IsCarFinished(int id);
void EnablePickupGroups(int a);
void fn_80167840(RaceCarRec* rc);
s32 CountPlayerRingEffects(int id);
void CheckTurtleEnabled(f32 left);
}

extern s32 gCarBodyCount;  // cars in the race
extern f32 gSpinTriggerWobbleSpeed;  // spin trigger wobble speed


static inline void LaunchBump(Token* token) {
    RMtx frame;
    token->active = 1;
    frame.rot.Identity();
    frame.pos.Set(0.0f, 0.0f, 0.0f);
    frame.pos.x = token->pos[0];
    frame.pos.y = token->pos[1];
    frame.pos.z = token->pos[2];
    token->body->SetState((&frame), RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
}

/* Helper name unproven */
// One bump token per call; the two loops over the bump lists are in BetaMaster::Update with their own counters
// (aids audit 2, 2026-11-17: replaces a list helper whose counter was the caller's local passed by reference).
static inline void UpdateBump(Token* token) {
    if (token->active) {
        RMtx frame;
        f32 angle;
        f32 c;
        f32 s;
        frame.Identity();
        frame.pos.x = token->pos[0];
        frame.pos.y = token->pos[1];
        frame.pos.z = token->pos[2];
        angle = BumpAngle(3.1415927f, gPhysicsTime);
        c = cosf(angle);
        s = sin(angle);
        frame.rot.x.x = c;
        frame.rot.x.y = 0.0f;
        frame.rot.x.z = -s;
        frame.rot.y.x = 0.0f;
        frame.rot.y.y = 1.0f;
        frame.rot.y.z = 0.0f;
        frame.rot.z.x = s;
        frame.rot.z.y = 0.0f;
        frame.rot.z.z = c;
        if (GetWorldRaceOpts()->flags & 2) {
            frame.rot.x.x = -frame.rot.x.x;
            frame.rot.x.y = -frame.rot.x.y;
            frame.rot.x.z = -frame.rot.x.z;
        }
        token->body->SetState(&frame, RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
    } else if (token->Ready() && gPhysicsTime > token->start) {
        LaunchBump(token);
    }
}

// The star loop body is an inline method called through stars.a.data[i] and the spin block a helper called with
// the (PlainValMatrix*)hB8 expression: their parameters are inline objects, which puts the loop counter and its offset
// in r30/r31 and the two body pointers in r23/r26 as in retail (2026-11-16 TC helper pushsim).

inline void Pickup::Update(void) {  /* Helper name unproven */
    if (solid_object) {
        
          PlainValMatrix* body = (PlainValMatrix*)this->solid_object;
          f32 ang;
          f32 w;
          f32 time = gPhysicsTime;
          w = (f32)sin(6.2831855f * (f32)fmod(gSpinTriggerWobbleSpeed * time, 1.0));
          w *= DegToRad(30.0f);
          ang = w + this->angle;
          body->origin.x = this->pos[0];
          body->origin.y = this->pos[1];
          body->origin.z = this->pos[2];
          PlainValMatrix* object_frame = (PlainValMatrix*)this->solid_object;
          object_frame->basis.SetRotY(ang);
    }
    if (ActSeqTriggerResets(objs[which]) || ActSeqOutsideActiveLaps(objs[which])) {
        f32 object_frame = respawn - 0.016683351f;
        if (0.0f > object_frame) {
            object_frame = 0.0f;
        }
        respawn = object_frame;
    }
    if (!ActSeqCanStart(objs[which])) {
        f32 object_frame = respawn;
        respawn = object_frame > 0.016683351f ? object_frame : 0.016683351f;
    }
    if (kind == kPickupMulti) {
        switchLeft -= 0.016683351f;
        if (switchLeft < 0.0f) {
            which = 1 - which;
            switchLeft = switchTime;
        }
    }
}

inline void BetaMaster::Update(void) {
    int found;
    f32 lead;
    for (int i = 0; i < stars.a.count; i++) {
        stars.a.data[i]->Update();
    }
    found = 0;
    lead = GetTimeToGreenFlag();
    if (!prerace_started && lead < 8.0f) {
        prerace_started = 1;
        if (preraceSnd && !IsTutorialTaskActive() && GetPhysPlayerCount() == 1 && !IsReplayScreenActive()) {
            preraceSnd->Play();
        }
    }
    if (!timer.running && lead <= 0.0f && !IsTutorialTaskActive()) {
        timer.running = 1;
        StopSound(timer.tick);
    }
    if (coins.enabled) {
        UpdatePickups();
    }
    for (int i = 0; i < gCarBodyCount; i++) {
        BetaCar* beta_car = &cars[i];
        beta_car->Update((PickupList*)&stars.a, (PuddleList*)&puddles.a);
        if (!IsCarFinished(i)) {
            int over = timer.now > timer.limit;
            if (over) {
                if (!beta_car->result.dnf) {
                    beta_car->Retire();
                }
            } else if (GetRaceCarRec(i)->car_type == kCarPlayer) {
                s32 n;
                found = 1;
                if (FindGradeForScore((s32)beta_car->score) == 0 && coins.enabled) {
                    EnablePickupGroups(1);
                    coins.cars[i].active = 1;
                }
                if (GetNumPlayers() == 1) {
                    fn_80167840(GetRaceCarRec(i));
                }
                n = CountPlayerRingEffects(i);
                if (n > 0) {
                    AwardBetaCar(i, 5, n);
                }
            }
        } else if (GetRaceCarRec(i)->car_type == kCarPlayer) {
            int j;
            for (j = 0; j < GetPhysPlayerCount(); j++) {
                if (i == GetPlayerCarIndex(j)) {
                    if (!beta_car->result.dnf) {
                        beta_car->Results(&anims[j]);
                    }
                    if (anims[j].state == 2 && GetPhysPlayerCount() > 1) {
                        if (timer.Extend()) {
                            beta_car->result.SetFinish(timer.now);
                        } else {
                            f32 left = timer.limit - timer.now;
                            left = 0.0f > left ? 0.0f : left;
                            beta_car->result.SetFinish(timer.Limit() - (Floor(left) - 0.1f));
                        }
                    }
                }
            }
        }
    }
    for (int k = 0; k < bumps.a.count; k++) {
        UpdateBump(bumps.a.data[k]);
    }
    for (int k = 0; k < bumps2.a.count; k++) {
        UpdateBump(bumps2.a.data[k]);
    }
    if (skipAt > 0.0f && gPhysicsTime > skipAt) {
        timer.running = 1;
        timer.now = timer.limit - 30.0f;
        skipAt = kBetaNegativeOne;
    }
    if (!found) {
        timer.running = 0;
        StopSound(timer.tick);
    }
    if (timer.running) {
        timer.now += 0.016683351f;
        if (timer.Expired()) {
            StopSound(timer.tick);
            if (timer.timeout && !timer.timeout_played) {
                timer.timeout->Play();
                timer.timeout_played = 1;
            }
        } else if (timer.tick && timer.Finishing() && !timer.tick->playing) {
            GameSound* tick = timer.tick;
            tick->stop = 0;
            tick->loop = 1;
            tick->start = 1;
        }
    }
    if (found) {
        f32 left = timer.limit - timer.now;
        CheckTurtleEnabled(0.0f > left ? 0.0f : left);
    }
}

extern "C" {
void fn_80167844(void);
void UpdateRingSet(void);
}

inline int BetaMaster::GetOverlayFlags(int p) {
    int f;
    if (IsTutorialTaskActive()) {
        return 0x5608;
    }
    f = GetPhysPlayerCount() > 1 ? 0x160B : 0x564B;
    f &= ~0x40;
    return f;
}

inline void BetaMaster::OnCarHitVolume(RaceCarRec* race_car, int type, void* other) {
    if (type == 1003) {
        BetaCar* beta_car = CarFor(race_car);
        if (beta_car) {
            beta_car->meterObj->Bump(race_car, type, other);
        }
    }
}

inline void BetaMaster::OnCarCrash(RaceCarRec* race_car) {
    BetaCar* beta_car = CarFor(race_car);
    if (beta_car) {
        beta_car->Wipe();
    }
}

inline void BetaMaster::OnCarContact(RaceCarRec* race_car, RaceCarRec* other_race_car, void* p, const f32* hit) {
    f32 mag = PSVECMag((const Vec*)hit);
    int fa = 1;
    int fb = 1;
    if (race_car->car_type == kCarPlayer && other_race_car->car_type == kCarPlayer) {
        f32 other_speed = other_race_car->speed;
        f32 car_speed = race_car->speed;
        fa = car_speed > other_speed;
        fb = !fa;
    }
    if (fa) {
        BetaCar* c = CarFor(race_car);
        if (c) {
            c->meterObj->Hit(mag, other_race_car->index);
        }
    }
    if (fb) {
        BetaCar* c = CarFor(other_race_car);
        if (c) {
            c->meterObj->Hit(mag, race_car->index);
        }
    }
}

inline void BetaMaster::OnCarFinish(RaceCarRec* race_car, int idx) {
    BetaCar* beta_car = CarFor(race_car);
    if (beta_car) {
        beta_car->Finish(race_car);
    }
    int i = race_car->index;
    if (coins.enabled) {
        coins.cars[i].active = 0;
    }
}

inline int BetaMaster::HandleKey(int p, int key) {
    if (key == 'X' && CanContinue()) {
        int n = GetViewCount();
        int i;
        for (i = 0; i < n; i++) {
            if (cars[GetViewTargetCar(i)].result.dnf || n > 1) {
                anims[i].state = 4;
            } else if (anims[i].state == 2) {
                anims[i].go = 1;
            }
        }
    }
    return 0;
}


inline void BetaMaster::DrawGround(void) {
    int car = GetViewCar(GetCurrentViewIndex());
    BetaCar* beta_car = &cars[car];
    if (beta_car) {
        // Unused in retail too: only the tests leading to it are left (what it fed is unproven; as in DrawEffects).
        int on = beta_car->IsMeterFull();
    }
    u32 col = kRed;
    for (int i = 0; i < puddles.a.count; i++) {
        Puddle* puddle = puddles.a.data[i];
        if (puddle->from_file) {
            V3 endpoints[2] = {puddle->pos, puddle->pos};
            endpoints[0].y -= 0.75f;
            endpoints[1].y += 0.75f;
            DrawLineSegment(&endpoints[0], &endpoints[1], col, puddle->r);
        }
    }
}


// ---------------------------------------------------------------------------------------------------
// Drawing the morph triggers: a spinning question mark in a bubble, a turning bar, or the full morph
// gadget. The small colour/palette helpers are defined after their users, so the users call their weak
// copies.

struct Xform {
    void SetRotX(f32 a) { r.SetRotX(a); }
    void SetRotY(f32 a) { r.SetRotY(a); }
    Mat3 r;  // offset 0x0
    V3 t;    // offset 0x24
};

extern "C" {
void DrawModelWithTexture(s32 model, const Xform* frame, s32 tex);
void DrawWholeModel(s32 model, const Xform* frame);
f32 GetPickupColorPulse(void);
}

inline Color LerpColor(Color a, Color b, f32 t);
inline void DrawMorph(const VPos& pos, int a, int b);
inline void DrawSpin(const VPos& pos, const Xform* m);


// Draws a big pickup while the player's meter is full. With Draw's body it is over the inline budget, so its calls stay
// calls. Name unproven.
inline void BetaMaster::DrawBig(Pickup* pickup, int on) {
    if (NearZero(pickup->respawn) && on && pickup->big) {
        pickup->Draw(LerpColor(pickup->GetPalette()->c[1], pickup->GetPalette()->c[0], GetPickupColorPulse()));
    }
}

inline void BetaMaster::DrawEffects(void) {
    int car = GetViewCar(GetCurrentViewIndex());
    if (IsCarActive(car)) {
        BetaCar* beta_car = &cars[car];
        if (beta_car) {
            int on = beta_car->IsMeterFull();
            for (int i = 0; i < stars.a.count; i++) {
                DrawBig(stars[i], on);
            }
        }
    }
    fn_80167844();
    UpdateRingSet();
}

// Name unproven: the bubble models (spinning question mark or morph gadget) share one drawing helper. With DrawMorph's
// body its inline estimate is over the budget, so Draw expands it but keeps every call in it (UseColor, DrawSpin,
// DrawMorph), and their weak copies follow Draw in reverse first-use order like the original.
inline void Pickup::DrawModel(Color col, bool spin) {
    if (spin) {
        Color tmp = col;
        UseColor(tmp);
        DrawSpin(VPos(pos[0], pos[1], pos[2]), (const Xform*)solid_object);
    } else {
        DrawMorph(VPos(pos[0], 1.25f + pos[1], pos[2]), 0, 0);
    }
}

inline void Pickup::Draw(Color col) {
    if (kind == kPickupSpin) {
        DrawModel(col, true);
    } else if (kind == kPickupMulti) {
        int old_light;
        Color old_ambient;
        V3 p;
        old_ambient = SetRenderAmbientColor(col);
        old_light = SetRenderLightColor(0);
        V3 at;
        Xform m;
        p.Set(pos[0], 1.25f + pos[1], pos[2]);
        at = p;
        const f32& angle = 6.2831855f * (f32)fmod(0.5f * GetWorldTime(), 1.0);
        Mat3* rotation = (Mat3*)&m;
        m.t.y = at.y;
        m.t.x = at.x;
        m.t.z = at.z;
        rotation->SetRotY(angle);
        DrawWholeModel(gMorphQstModel, &m);
        SetRenderLightColor(old_light);
        SetRenderAmbientColor(old_ambient);
    } else {
        int old_light;
        Color old_ambient = SetRenderAmbientColor(col);
        old_light = SetRenderLightColor(0);
        DrawModel(col, false);
        SetRenderLightColor(old_light);
        SetRenderAmbientColor(old_ambient);
    }
}

inline f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);

// The morph gadget: two rings turning against each other, each step 0.75 times smaller.
inline void DrawMorph(const VPos& pos, int tex, int realClock) {
    V3 p;
    Mat3 sc;
    Xform b;
    Xform a;
    Mat3 q;
    f32 t;
    f32 a1;
    f32 a2;
    f32 s;
    s32* ring;
    Xform* pa;
    Mat3* pq;
    p.Set(pos.x, pos.y, pos.z);
    t = realClock ? 0.001f * GetMilliseconds() : GetWorldTime();
    a1 = 6.2831855f * (f32)fmod(1.5f * t, 1.0);
    a2 = 6.2831855f * (f32)fmod(0.5f * t, 1.0);
    ring = &gSpinTriggerModel;
    s = 0.75f;
    sc.SetScale(s);
    b.t = p;
    a.t = p;
    b.SetRotY(a1);
    pa = &a;
    pa->SetRotY(a2);
    if (tex) {
        DrawModelWithTexture(*ring, pa, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, pa);
    }
    MultiplyMat3(&b.r, &b.r, &sc);
    if (tex) {
        DrawModelWithTexture(*ring, &b, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &b);
    }
    b.SetRotX(a1);
    pa = &a;
    pa->SetRotX(a2);
    s *= 0.75f;
    sc.SetScale(s);
    MultiplyMat3(&pa->r, &pa->r, &sc);
    s *= 0.75f;
    sc.SetScale(s);
    MultiplyMat3(&b.r, &b.r, &sc);
    if (tex) {
        DrawModelWithTexture(*ring, &a, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &a);
    }
    if (tex) {
        DrawModelWithTexture(*ring, &b, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &b);
    }
    pq = &q;
    pq->SetRotY(1.5707964f);
    MultiplyMat3(&b.r, &b.r, pq);
    MultiplyMat3(&a.r, &a.r, &q);
    s *= 0.75f;
    sc.SetScale(s);
    MultiplyMat3(&a.r, &a.r, &sc);
    s *= 0.75f;
    sc.SetScale(s);
    MultiplyMat3(&b.r, &b.r, &sc);
    if (tex) {
        DrawModelWithTexture(*ring, &a, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &a);
    }
    if (tex) {
        DrawModelWithTexture(*ring, &b, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &b);
    }
}

static inline void ScaleRot(Mat3* m, f32 s) {
    m->x.x *= s;
    m->x.y *= s;
    m->x.z *= s;
    m->y.x *= s;
    m->y.y *= s;
    m->y.z *= s;
    m->z.x *= s;
    m->z.y *= s;
    m->z.z *= s;
}

inline void DrawSpin(const VPos& pos, const Xform* src) {
    Xform a;
    Xform b;
    f32 box[6];
    GetCameraMatrix();
    a = *src;
    b = a;
    GetModelBox(gPickupQuestionModel, box);
    // PROVISIONAL actual Z half-extent owner and inline X extent; original spelling/ownership unproven.
    const f32 halfz = (box[5] - box[4]) / 2.0f;
    const f32 deltay = box[3] - box[2];
    ValV3 c(box[0] + (box[1] - box[0]) / 2.0f, box[2] + deltay / 2.0f, box[4] + halfz);
    V3 n;
    TScale(&n, &c, kBetaNegativeOne);
    MulVecM(&n, &n, &b.r);
    f32 lift = 0.0f;
    b.t.x += n.x;
    b.t.y += n.y;
    b.t.z += n.z;
    b.t.x += c.x;
    b.t.y += c.y;
    b.t.z += c.z;
    b.t.y += lift;
    a.t.y += lift;
    // PROVISIONAL actual shared rotation-scale value owner; original name/ownership unproven.
    f32 rotationScale = 1.0f;
    ScaleRot(&b.r, rotationScale);
    ScaleRot(&a.r, rotationScale);
    if (GetWorldRaceOpts()->flags & 2) {
        a.r.x.x = -a.r.x.x;
        a.r.x.y = -a.r.x.y;
        a.r.x.z = -a.r.x.z;
        b.r.x.x = -b.r.x.x;
        b.r.x.y = -b.r.x.y;
        b.r.x.z = -b.r.x.z;
    }
    DrawWholeModel(gPickupQuestionModel, &b);
    DrawWholeModel(gPickupBubbleModel, &a);
}

inline void UseColor(const Color& c) {}

inline Color LerpColor(Color a, Color b, f32 t) {
    Color c;
    ((u8*)&c)[0] = Lerp(((u8*)&a)[0], ((u8*)&b)[0], t);
    ((u8*)&c)[1] = Lerp(((u8*)&a)[1], ((u8*)&b)[1], t);
    ((u8*)&c)[2] = Lerp(((u8*)&a)[2], ((u8*)&b)[2], t);
    ((u8*)&c)[3] = Lerp(((u8*)&a)[3], ((u8*)&b)[3], t);
    return c;
}

#include "game/dot.h"

inline Palette* Pickup::GetPalette(void) { return &((Palette*)colors)[kind + which]; }

extern "C" {
void DrawAwardPopup(int a);
}  // extern "C"

inline void BetaMaster::DrawOverlay(int view) const {
    if (b9E0) {
        DrawTimesPage();
        return;
    }
    (GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout)->Edit();
    {
        const BetaCar* beta_car = &cars[GetViewCar(view)];
        if (beta_car) {
            beta_car->DrawHud(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, view);
            DrawAwardPopup(0);
        }
    }
}

inline void BetaMaster::DrawReplayOverlay(int view) {
    BetaCar* beta_car = &cars[GetViewCar(view)];
    if (beta_car) {
        beta_car->DrawResults(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, view);
    }
}

inline int BetaMaster::ShowsBoostGauge(void) { return 0; }

inline int BetaMaster::CanContinue(void) const {
    int i;
    GetPhysPlayerCount();
    for (i = 0; i < GetViewCount(); i++) {
        if (!cars[GetViewTargetCar(i)].result.dnf && anims[i].state != 2) {
            return 0;
        }
    }
    return 1;
}

inline int BetaMaster::HasClosure(void) { return 1; }

inline int BetaMaster::DrawClosure(int view) const {
    // The slot is const in retail (the ring and zone masters only match as const methods), but this override
    // updates the cars and the finish animations, so it works through a non-const view of itself.
    BetaMaster* self = (BetaMaster*)this;
    int n = GetPhysPlayerCount();
    BetaCar* mine = &self->cars[GetViewTargetCar(view)];
    if (!mine->result.dnf) {
        BetaCar* c = &self->cars[GetViewCar(view)];
        if (c && view >= 0 && view < ARRAY_COUNT(anims)) {
            c->SetResultsView(&self->anims[view]);
        }
    } else {
        mine->DrawOutOfTime();
    }
    if (CanContinue() && n > 1) {
        int any = 0;
        BetaCar* c = self->cars;
        for (int i = 0; i < nCars; i++) {
            if (!c[i].result.dnf) {
                any = 1;
            }
        }
        if (any) {
            mine->DrawWinner(gBetaResultsLayout2Player);
        }
    }
    if (CanContinue() && view == 0) {
        DrawContinueOverlay();
    }
    return !AllDone(n);
}

inline void BetaMaster::DrawPlayerClosure(int view) {
    int n = GetViewCount();
    if (n > 1) {
        int any = 0;
        int i;
        for (i = 0; i < n; i++) {
            any = (any | IsCarActive(GetViewCar(i))) != 0;
        }
        if (any) {
            cars[GetViewTargetCar(view)].DrawBonusStar(gBetaMultiLayout, view);
        }
    }
}

inline int BetaMaster::DrawTimesPage(void) const { return 1; }

extern "C" {
void UpdateDashHelper(void);
s32 GetCurrentGradeThreshold(void);  // stars needed
}  // extern "C"
TextElem* GetLapBody(int);
TextElem* GetLapBody1(int);
void DrawPlayerLapCounter(int, int, int);
extern "C" {
f32 GetTextElemWidth(const TextElem* item, const char* text);  // text width
}


static inline ILayout* Overlay(void) { return GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout; }

static inline void Blend(const TextElem* text_elem, const TextElem* other_text_elem, const char* text, f32 t, ILayout* l) {
    DrawBlendedTextElement(text_elem, other_text_elem, text, t);
}
static inline f32 Width(TextElem* text_elem, const char* text, ILayout* l) { return GetTextElemWidth(text_elem, text); }

static inline f32 Ease(f32 t) {
    if (t < kBetaNegativeOne) {
        return kBetaNegativeOne;
    } else if (t > 1.0f) {
        return 1.0f;
    } else if (t > 0.0f) {
        const f32 cubic = kBetaNegativeTwo * t;
        return t * (cubic * t) + 3.0f * t * t;
    } else {
        const f32 cubic = kBetaNegativeTwo * t;
        return t * (cubic * t) - 3.0f * t * t;
    }
}

// The pre-race intro: "stars needed", the time limit and the lap count slide in one after the other.
inline int BetaMaster::DrawIntro(int view) {
    f32 t = GetRaceProgress()->time;
    f32 end0 = 8.0f;
    f32 in0 = end0 - 0.8f;
    f32 full0 = in0 - 0.3f;
    f32 end1 = full0 - 0.15f;
    f32 in1 = end1 - 0.8f;
    f32 full1 = in1 - 0.3f;
    f32 end2 = full1 - 0.15f;
    f32 in2 = end2 - 0.8f;
    f32 full2 = in2 - 0.3f;
    TextElem* text_elem = Overlay()->Find("intro_head_0");
    TextElem* heading = Overlay()->Find("intro_head_1");
    if (t < full2) {
        UpdateDashHelper();
    }
    if (!IsTutorialTaskActive()) {
    if (t < end0) {
        f32 k = LerpRange(in0, full0, 0.0f, 1.0f, t);
        TextElem* body = Overlay()->Find("star_body_0");
        TextElem* denom = Overlay()->Find("score_denominator");
        DrawScoreOverlays(GetViewCar(view), 0);
        if (text_elem && heading && body && denom) {
            char buf[0x14];
            Blend(text_elem, heading, GetLocalizedString("PreRaceOverlay:STARS_NEEDED"), Ease(k), Overlay());
            FormatIntegerBuffer(buf, sizeof(buf), GetCurrentGradeThreshold());
            {
                TextElem e = *body;
                e.pos.x -= 0.5f * Width(&e, buf, Overlay());
                Blend(&e, denom, buf, Ease(k), Overlay());
            }
        }
    }
    if (t < end1) {
        int art = TimeArtIndex();
        f32 k;
        TextElem* body;
        TextElem* limit;
        DrawLayoutArtByName(Overlay(), "time_limit_art", "excite_artset", art);
        DrawLayoutArtByName(Overlay(), "stop_watch_art", "stop_watch_artset", 0);
        k = LerpRange(in1, full1, 0.0f, 1.0f, t);
        body = Overlay()->Find("time_body_0");
        limit = Overlay()->Find("time_limit");
        if (text_elem && heading && body && limit) {
            f32 left = 0.0f > timer.limit - timer.now ? 0.0f : timer.limit - timer.now;
            TextElem e;
            InterpolateTextElement(&e, body, limit, Ease(k));
            Blend(text_elem, heading, GetLocalizedString("PreRaceOverlay:TIME_LIMIT"), Ease(k), Overlay());
            FormatTimeDisplay(&e, left);
        }
    }
    if (t < end2) {
        f32 k = LerpRange(in2, full2, 0.0f, 1.0f, t);
        TextElem* body = GetLapBody(view);
        TextElem* unit = GetLapBody1(view);
        if (heading && heading && body && unit) {
            s32 laps;
            char buf[0x14];
            Blend(text_elem, heading, GetLocalizedString("PreRaceOverlay:NUMBER_OF_LAPS"), Ease(k), Overlay());
            laps = GetRaceProgress()->laps;
            FormatIntWithPrefix(buf, sizeof(buf), laps);
            {
                TextElem e = *body;
                e.pos.x -= 0.5f * Width(&e, buf, Overlay());
                Blend(&e, unit, buf, Ease(k), Overlay());
            }
            DrawPlayerLapCounter(view, 0, laps);
        }
    }
    }
    return 1;
}

inline f32 BetaMaster::GetIntroTime(void) { return GetNumPlayers() == 2 ? 5.0f : 9.0f; }

inline void BetaMaster::FillResults(ZoneResults* results) {
    RaceResults* res = (RaceResults*)results;
    BetaCar* beta_car;
    int i;
    GameMode::FillDefaultResults(results);
    DebugPrint("BetaRace: FillResults");
    beta_car = cars;
    for (i = 0; i < gCarBodyCount; i++) {
        s32 t = beta_car->result.total;
        res->e[i].score = t;
        DebugPrint("  car %d scored %d", i, t);
        beta_car++;
    }
}

extern RaceCarRec* gCarBodies[];  // race cars

extern "C" {
int GetRacerCount(void);
void* CreateChallengeSubTaskMgr(void);
void TeleportCarNearPlace(int car_index, int b);
void DrawPickups(void);
}

inline int BetaMaster::IsDone(void) const {
    RaceCarRec** race_car_slot = gCarBodies;
    int r;
    int any = 0;
    for (int i = 0; i < GetRacerCount(); i++) {
        if ((*race_car_slot)->car_type == kCarPlayer && IsCarActive(i)) {
            any = 1;
        }
        race_car_slot++;
    }
    r = 0;
    if (!any && HasGreenFlagStarted()) {
        r = 1;
    }
    return r;
}

inline void* BetaMaster::CreateDeityTaskMgr(void) {
    void* p = CreateChallengeSubTaskMgr();
    if (p) {
        return p;
    }
    return GameMode::CreateSubTaskMgr();
}

inline int BetaMaster::UsesStuckTimer(void) { return 1; }

inline void BetaMaster::RespawnCarNearPlace(int car_index, int place) { TeleportCarNearPlace(car_index, place); }

inline void BetaMaster::DrawModels(void) {
    if (coins.enabled) {
        DrawPickups();
    }
}


inline void BetaMaster::a4(void) {}

inline void BetaMaster::a0(void) {}

inline void BetaMaster::b0(void) {}

inline void BetaMaster::b1(void) {}

inline void BetaMaster::c1(void) {}

inline void BetaMaster::c3(void) {}

inline void BetaMaster::a3(void) {}


extern "C" {
// Where a car's sound plays: shared mix (0) or routed to that player's own output (2); sound.cpp tests it as a flag.
enum SoundRoute { SOUND_ROUTE_MIX = 0, SOUND_ROUTE_PLAYER = 2 };
void RouteSoundToPlayer(GameSound* s, int car, SoundRoute route);
void StartCarTurbo(RaceCarRec* car);
}


// HighScore: game/highscore.h.
HighScore* StatsGetHighScore(int slot, long event, long track, int a);

extern f32 gAcarStartMeter;  // starting meter of the ACAR

inline void BetaCar::Reset(void) {
    overtime = kBetaNegativeOne;
    result.score = 0;
    result.place = 0;
    result.table.index = -2;
    result.bonus = 0;
    result.timeLeft = 0;
    result.total = 0;
    result.grade = -1;
    result.dnf = 0;
    result.finishTime = kBetaNegativeOne;
    star = 0;
    shown = 0.0f;
    score = 0.0f;
    moving = 0;
    fade = 0.0f;
    fullFlash = 0.0f;
    for (int i = 0; i < sizeof(flash) / sizeof(flash[0]); i++) {
        flash[i] = 0.0f;
    }
    countUp = 0.0f;
    f5C = 0.0f;
    f60 = 0.0f;
    {
        EventDesc* d = GetPhysicsRaceOpts();
        EventDesc* e = GetPhysicsRaceOpts();
        HighScore* high_score = StatsGetHighScore(IdentGetCurrentSlot(), e->event, d->difficulty, 0);
        if (high_score) {
            shownInt = high_score->score;
        } else {
            shownInt = 0;
        }
    }
    meterSmooth = 0.0f;
    meter = 0.0f;
    if ((u32)gCarBodies[id]->type == 'ACAR') {
        meter = gAcarStartMeter;
    }
    fullTime = 0.0f;
    boosts = 1;
    f58 = 0.0f;
    maxBoosts = 1;
    meterObj->vf0C();
    {
        CarHud* car_hud = hud;
        SoundRoute pan;
        {
            StuntIter it(&car_hud->pending, 0);
            for (; it.Valid(); it.Next()) {
                it->age = 1000.0f;
                it->elapsed = 0.0f;
                it.Remove();
                car_hud->free.PushBack(it.Get());
            }
        }
        if (car_hud->current) {
            car_hud->free.PushBack(car_hud->current);
            car_hud->current = 0;
        }
        pan = IsReplayScreenActive() ? SOUND_ROUTE_MIX : SOUND_ROUTE_PLAYER;
        if (car_hud->bigSnd) {
            RouteSoundToPlayer(car_hud->bigSnd, car_hud->racer, pan);
        }
    }
    bA8 = 0;
    bA9 = 1;
    bAA = 0;
    {
        SoundRoute pan = IsReplayScreenActive() ? SOUND_ROUTE_MIX : SOUND_ROUTE_PLAYER;
        if (starSnd) {
            RouteSoundToPlayer(starSnd, id, pan);
        }
    }
}

inline void BetaMaster::a2(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        cars[i].Reset();
    }
    for (i = 0; i < stars.a.count; i++) {
        Pickup* t = stars.a.data[i];
        t->respawn = 0.0f;
        for (int j = 0; j < sizeof(t->hit) / sizeof(t->hit[0]); j++) {
            t->hit[j] = 0;
        }
        t->which = 0;
        if (t->kind == kPickupMulti) {
            t->switchLeft = t->switchTime;
        }
    }
    for (i = 0; i < bumps.a.count; i++) {
        Token* t = bumps.a.data[i];
        t->active = 1;
        t->start = -999.0f;
        t->Show();
    }
    for (i = 0; i < bumps2.a.count; i++) {
        Token* t = bumps2.a.data[i];
        t->active = 1;
        t->start = -999.0f;
        t->Show();
    }
    timer.running = 0;
    timer.now = 0.0f;
    StopSound(timer.tick);
    StopSound(timer.timeout);
    timer.timeout_played = 0;
    timer.limit = timer.limit0;
    skipAt = GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("early_finish_t", kBetaNegativeOne);
    for (i = 0; i < ARRAY_COUNT(anims); i++) {
        anims[i].Reset();
    }
}

extern "C" {
GameSound* CreateSoundDash(const char* name, int flags, int car, int pan);  // 3D sound
Meter* CreateTrackerArray(CarHud* hud, int car, f32* hispeed);
}

static inline void InitCarHud(CarHud* car_hud, int car, int acar) {
    int i;
    const char* big;
    const char* bonus = "fcount.sfx";
    big = "cheerhit.sfx";
    for (i = 0; i < 16; i++) {
        StuntEvent* event = &car_hud->pool[i];
        event->hud = car_hud;
        event->car = car;
        car_hud->free.PushFront(event);
    }
    car_hud->current = 0;
    car_hud->played = 0;
    car_hud->racer = car;
    if (acar) {
        car_hud->bonusSnd = 0;
    } else {
        car_hud->bonusSnd = CreateSoundDash(bonus, 1, car, 0);
    }
    if (car_hud->bonusSnd) {
        car_hud->bonusSnd->SetVolume(1.0f);
    }
    if (acar) {
        car_hud->bigSnd = 0;
    } else {
        car_hud->bigSnd = CreateSoundDash(big, 1, car, 2);
    }
    if (car_hud->bigSnd) {
        car_hud->bigSnd->SetVolume(1.0f);
    }
}

inline CarHud::~CarHud(void) {
    if (bigSnd) {
        delete bigSnd;
    }
    if (bonusSnd) {
        delete bonusSnd;
    }
}

inline CarHud::CarHud(int car, int acar) {
    free.tail = 0;
    free.head = 0;
    pending.tail = 0;
    pending.head = 0;
    InitCarHud(this, car, acar);
}

// PROVISIONAL: actual track-name input and/or consumed icon text workspace; original ownership/name unproven.
// PROVISIONAL: original stunt-list construction helper name/ownership.

inline void BetaMaster::InitCar(int i) {
        bool acar = (u32)gCarBodies[i]->type == 'ACAR';
        cars[i].hud = new ("stuntdash") CarHud(i, acar);
        cars[i].stunts = (new ("pr_stuntdash") StuntList);
        cars[i].master = this;
        cars[i].id = i;
        cars[i].mode = !acar;
        cars[i].tex[0] = LoadTextureByName("zonetex.tex", 0);
        cars[i].tex[1] = LoadTextureByName("zonetex4.tex", 0);
        {
            const char* trackName = GetTrack(GetEvent(GetPhysicsRaceOpts()->event)->track)->name;
            const char* star = "betatex2.tex";
            s32 set = 0;
            struct IconLookupBuffers {
                char key[0x40];
                char file[0x40];
            } text;
            SafeSprintf(text.key, sizeof(text.key), "icon_set");
            SyncOptionInt(IdentGetCurrentSlot() + 0xC, text.key, &set);
            if (!set) {
                cars[i].tex[2] = LoadTextureByName(star, 0);
            } else {
                char prefix[8];
                memset(prefix, 0, sizeof(prefix));
                strncpy(prefix, trackName, 3);
                SafeSprintf(text.file, sizeof(text.file), "%sstar1.tex", prefix, set);
                if (ResourceExists(text.file)) {
                    cars[i].tex[2] = LoadTextureByName(text.file, 0);
                } else {
                    DebugPrint("Couldn't find star icon texture %s!", text.file);
                    cars[i].tex[2] = LoadTextureByName(star, 0);
                }
            }
        }
        cars[i].meterObj = CreateTrackerArray(cars[i].hud, cars[i].id, &hispeedThresh);
        cars[i].fullSnd = 0;
        cars[i].starSnd = 0;
        if (!acar) {
            cars[i].starSnd = CreateSoundDash("boing.sfx", 1, cars[i].id, 2);
            if (cars[i].starSnd) {
                cars[i].starSnd->SetVolume(1.0f);
            }
            cars[i].fullSnd = CreateSoundDash("counter.sfx", 7, cars[i].id, 0);
        }
}

inline void BetaMaster::a1(void) {
    int i = 0;
    nCars = gCarBodyCount;
    for (; i < nCars; i++) {
        InitCar(i);
    }
    for (i = 0; i < bumps.a.count; i++) {
        Token* t = bumps.a.data[i];
        GetGroundHeightAt(t->pos[0], t->pos[2], &t->pos[1], 1);
    }
    for (i = 0; i < bumps2.a.count; i++) {
        Token* t = bumps2.a.data[i];
        GetGroundHeightAt(t->pos[0], t->pos[2], &t->pos[1], 1);
    }
    {
        EventDesc* d = GetPhysicsRaceOpts();
        f32 lim = CalculateTimeLimit(GetPhysicsRaceOpts()->event, d->difficulty);
        if (GetPhysicsRaceOpts()->flags & 1) {
            lim = 3600.0f;
        }
        timer.limit = lim;
        timer.limit0 = timer.limit;
    }
    if (GetPhysPlayerCount() > 1) {
        timer.finishTimeout = 30.99f;
    }
}

inline void BetaMaster::b2Body(StuntEvt* event, int car) {
    bool turbo;
    int i;
    u8* f;
    Pickup* pickup;
    BetaCar* beta_car;
    s32 h;
    if (cars[car].IsMeterFull()) {
        for (i = 0; i < stars.a.count; i++) {
            h = stars.a.data[i]->object_handle;
            if (h == event->Id()) {
                pickup = stars.a.data[i];
                if ((f32)__fabs(pickup->respawn) <= __float_epsilon[0] &&
                    FAbs(gCarBodies[car]->damage) <= __float_epsilon[0] && !IsTutorialDone()) {
                    pickup->hit[car] = 1;
                }
            }
        }
    }
    if (event->Type() == 's') {
        beta_car = &cars[car];
        f = &beta_car->bA8;
        turbo = gCarBodies[car]->turboTimeLeft > __float_epsilon[0];
        if (f[0]) {
            beta_car->meterObj->Crash(gCarBodies[beta_car->id]);
        }
        if (f[1]) {
            cars[car].Wipe();
        }
        if (turbo) {
            if (gBetaTurboMode == 1) {
                f[2] = 1;
            }
            if (gBetaTurboMode == 3) {
                f[3] = 1;
                f[1] = 1;
            }
        }
        cars[car].meterObj->Land(gCarBodies[beta_car->id]);
    }
}

inline void BetaMaster::b2(StuntEvt* event, int car) { b2Body(event, car); }

/* Helper name unproven */
static inline f32 TakePoints(Token* token, Body* body) {
    if (body == token->body && token->active) {
        token->active = 0;
        token->Hide();
        return token->body->Desc()->GetFloat("points", 10.0f);
    }
    return 0.0f;
}

/* Helper name unproven */
static inline int TakeInv(Token* token, Body* body, int car) {
    if (body == token->body && token->active) {
        RaceCarRec* race_car = GetRaceCarRec(car);
        if (race_car) {
            PickupEvent ev;
            const f32* position = body->Pos();
            ev.pos[0] = position[0];
            ev.pos[1] = position[1];
            ev.pos[2] = position[2];
            ev.vel[0] = race_car->vel.x;
            ev.vel[1] = race_car->vel.y;
            ev.vel[2] = race_car->vel.z;
            ev.heading = race_car->hint[0];
            ev.sfx = 0x96;
            AppendPhysEvent(10, &ev, sizeof(ev));
        }
        token->active = 0;
        token->Hide();
        return 1;
    }
    return 0;
}

inline void BetaMaster::c2(Body* body, int car) {
    int i;
    RaceCarRec* race_car = GetRaceCarRec(car);
    if (race_car && (f32)__fabs(race_car->damage) <= __float_epsilon[0] && IsCarActive(car) && !IsTutorialDone() && race_car->car_type == kCarPlayer) {
        for (i = 0; i < bumps.a.count; i++) {
            f32 pts = TakePoints(bumps.a.data[i], body);
            if (pts > 0.5f) {
                if (coinSnd) {
                    RouteSoundToPlayer(coinSnd, car, SOUND_ROUTE_MIX);
                    coinSnd->Play();
                }
                cars[car].score += pts;
            }
        }
        int j;
        for (j = 0; j < bumps2.a.count; j++) {
            if (TakeInv(bumps2.a.data[j], body, car)) {
                if (starSnd) {
                    RouteSoundToPlayer(starSnd, car, IsReplayScreenActive() ? SOUND_ROUTE_MIX : SOUND_ROUTE_PLAYER);
                    starSnd->Play();
                }
                StartCarTurbo(race_car);
                TutorialEvent(3, car, 0);
            }
        }
    }
}

inline void BetaMaster::c0(Body* body) {
    if (body->Desc()->Has("points")) {
        bumps.Push(new ("pointtoken") PointToken(body));
    } else if (body->Desc()->Has("invincibility")) {
        bumps2.Push(new ("inv_token") InvToken(body));
    }
}

inline StuntLine* StuntList::Alloc(void) { return &lines.a.data[lines.a.count++]; }

inline StuntEvent* CarHud::Alloc(void) {
    StuntEvent* n = free.head;
    if (n) {
        free.Unlink(n);
        pending.PushBack(n);
        n->running = 1;
        n->start = gPhysicsTime;
        n->elapsed = 0.0f;
        n->age = 0.0f;
        n->text0[0] = 0;
        n->text1[0] = 0;
        n->text2[0] = 0;
        n->ready = 0;
        n->type = -1;
        n->value = 0.0f;
        n->points = 0;
        n->scored = 1;
        return n;
    }
    return 0;
}
