// Crash recovery (0x801DF6FC-0x801E06E4): after a crash the player shakes the remote to pump a boost bar
// (crashpump/crashbst/crashfail sounds); a full bar relaunches the car with a boost, otherwise it
// times out. Also scores the crash by the damage taken (crash.val "crash_scores") and draws the bar,
// the shake prompt and the white-out flash with crashlyt.val. Names are guesses apart from the
// strings.
// Talks to: betarace and amaster (race rules), tutorial, sound, ovlayout, locale.
#include <string.h>
#include "game/common.h"
#include "game/replay.h"
#include "game/modeinl.h"
#include "game/tutorial.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/ovlayout.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/units.h"
#include "game/gamemode.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/gart.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/plainvec.h"
#include <math.h>

extern "C" {
ILayout* LoadOverlayLayout(const char* name);    // load layout
Sound2D* CreateSound2D(const char* name, int flags);
void DrawArtElem(const ArtElem* art, u32 color, s32 tex);
void DrawBlendedTextElement(const TextElem* orig, const TextElem* item, const char* fmt, f32 t, ...);  // t is named in ovlayout's definition
void DrawGartElemSolid(const GartElem* e);
void AwardBetaCar(int id, int kind, f32 v);
int IsCarRacing(int car);
GameUI* GetGameMode(void);
void RegisterUpdatable(class Updatable* u);  // register
void DecrementUpdatableCount(class Updatable* u);  // unregister
extern RaceCarRec* gCarBodies[8];
extern s32 gCarBodyCount;  // number of cars
extern f32 gPhysicsTime;  // race time
extern s32 gScreenWidth;  // screen width
extern f32 __float_epsilon[];
}

// Out-of-line copies of shared inline helpers (defined in other units; called, not inlined, by retail).
int NearZero(f32 x);
void DrawText(ILayout* layout, const char* name);
void SetV2(V2& d, const V2& s);
f32 Remap(f32 x0, f32 x1, f32 y0, f32 y1, f32 x);


f32 Clamp(f32 x, f32 lo, f32 hi);
f32 Max(f32 a, f32 b);
V2 LerpV2(const V2& a, const V2& b, f32 t);

void* operator new(size_t size, const char* tag);

#ifdef __MWERKS__
// game/updatable.h's Updatable as retail's crashmode saw it: the pure destructor gives retail's zero slot in its Updatable table.
class Updatable {
public:
    Updatable(void) { RegisterUpdatable(this); }
    virtual ~Updatable(void) = 0;  // pure (retail vtable slot is 0) but defined below
    virtual void Init(void) = 0;
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void End(void) = 0;
};
#else
#include "game/updatable.h"
#endif

inline Updatable::~Updatable(void) { DecrementUpdatableCount(this); }

namespace {
class CrashMode;
}
extern CrashMode* gCrashMode;
extern f32 gCrashStartDamage;
extern f32 gCrashSpeedDamage;
extern f32 gCrashSpinDamage;
extern f32 gMinCrashScoreTime;
extern f32 gCrashRecoveryWindow;

struct CrashState {
    f32 pump;      // offset 0x0
    f32 time;      // offset 0x4: when the boost (or the timeout) happened
    u8 boosted;    // offset 0x8
    f32 elapsed;   // offset 0xC
    f32 damage;    // offset 0x10
    u8 scored;     // offset 0x14
    s32 score;     // offset 0x18
};

struct CrashScore {
    f32 thresh;     // offset 0x0
    char name[32];  // offset 0x4
    f32 score;      // offset 0x24
};

#include "game/strcopy.h"
#include "game/eventtype.h"
#include "game/cartypes.h"

namespace {
class CrashMode : public Updatable {
public:
public:
    CrashMode(void) {
        gCrashMode = this;
        layout = LoadOverlayLayout("crashlyt.val");
        boostTex = LoadTextureByName("boost1.tex", 0);
        zoneTex = LoadTextureByName("zonetex.tex", 0);
        tapTex = LoadTextureByName("tapbut.tex", 0);
        betaTex = LoadTextureByName("betatex2.tex", 0);
        boostSnd = CreateSound2D("crashbst.sfx", 1);
        for (int i = 0; i < 3; i++) {
            pumpSnd[i] = CreateSound2D("crashpump.sfx", 1);
        }
        pumpIdx = 0;
        failSnd = CreateSound2D("crashfail.sfx", 1);
        count = 0;
        ValueTable* table = LoadValueTable("crash.val");
        if (table) {
            ValueNode* node = table->FindChild("crash_scores");
            ValueNode* child;
            for (int i = 0; (child = node->GetChildAt(i)) != 0; i++) {
                if (strcasecmp(child->GetName(), "score") == 0) {
                    f32 score = child->GetFloat("score");
                    const char* name = child->GetValue("name");
                    f32 thresh = child->GetFloat("damage_thresh");
                    CrashScore* s = &scores[count++];
                    s->thresh = thresh;
                    SafeStrCopy(s->name, name, 0x20);
                    s->score = score;
                }
            }
            FreeValueTable(table);
        }
    }
    virtual ~CrashMode(void);
    virtual void Init(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void End(void);

    CrashState cars[8];      // offset 0x4
    ILayout* layout;         // offset 0xE4
    s32 zoneTex;             // offset 0xE8
    s32 tapTex;              // offset 0xEC
    s32 boostTex;            // offset 0xF0
    s32 betaTex;             // offset 0xF4
    Sound2D* boostSnd;       // offset 0xF8
    Sound2D* pumpSnd[3];     // offset 0xFC
    s32 pumpIdx;             // offset 0x108
    Sound2D* failSnd;        // offset 0x10C
    CrashScore scores[4];    // offset 0x110
    s32 count;               // offset 0x1B0
};
}  // namespace

CrashMode* gCrashMode;
f32 gCrashStartDamage = 2.0f;
f32 gCrashSpeedDamage = 1.0f;
f32 gCrashSpinDamage = 100.0f;
f32 gMinCrashScoreTime = 0.1f;   // minimum time before a crash is scored
f32 gCrashRecoveryWindow = 1.5f;   // crash recovery window

static inline int IsTutorialCrash(void) { return GetPhysicsRaceOpts()->type == kEventZone; }

inline RaceCarRec* Car(int i);
inline void DrawArt(ArtElem* art_elem, s32 tex);
inline void DrawArt(ILayout* layout, const char* name, s32 tex);
inline f32 Fmod(f32 a, f32 b);
inline void DrawArt(ILayout* l, const char* name, u32 color, s32 tex);

extern "C" {

void InitializeCrashMode(void) { new ("crashmode") CrashMode(); }

static inline void DrawFill(CrashMode* m, ArtElem* left_fill, ArtElem* right_fill, f32 fill) {
    f32 split = left_fill->w / (left_fill->w + right_fill->w);
    f32 left_fraction = Remap(0.0f, split, 0.0f, 1.0f, fill);
    f32 right_fraction = Remap(split, 1.0f, 0.0f, 1.0f, fill);
    ArtElem fill_elem(*left_fill);
    fill_elem.w *= left_fraction;
    fill_elem.u1 *= left_fraction;
    DrawArtElem(&fill_elem, -1, m->boostTex);
    fill_elem = *right_fill;
    fill_elem.w *= right_fraction;
    fill_elem.u1 *= right_fraction;
    DrawArtElem(&fill_elem, -1, m->boostTex);
}

// Stripped helper (name unproven): retail pools 3.0f FIRST in .sdata2, before this unit's first float user below.
// A never-called static function is dropped by the compiler but keeps its constant in creation order (FACTS:
// strings/constants of linker-stripped functions, romfont); DrawWhiteout and Update compute the same window inline.
static f32 PumpWindow(void) { return gCrashRecoveryWindow / 3.0f; }

int DrawBoostGauge(int view) {
    TextElem* out;
    TextElem* text;
    ArtElem* left_fill;
    ArtElem* right_fill;
    ArtElem* art_elem;
    ArtElem* down_arrow;
    int car;
    CrashMode* m;
    CrashState* crash_state;
    f32 dur;
    f32 left;
    f32 fade;
    f32 fill;
    m = gCrashMode;
    car = GetViewCar(view);
    if (NearZero(Car(car)->F2690())) {
        return 0;
    }
    if (GetViewCount() > 1) {
        DrawText(m->layout, "crashed");
        return 1;
    }
    crash_state = &m->cars[car];
    m->layout->Edit();
    fill = Clamp(crash_state->pump, 0.0f, 1.0f);
    dur = gCrashRecoveryWindow / GetSlowMotionScale();
    fade = dur / 7.0f;
    f32 now = GetWorldTime();
    left = Max(0.0f, dur - (now - crash_state->time));
    if (left > dur - fade || !crash_state->boosted) {
        u32 c0 = PackRgba(0xFF, 0x1E, 0x64, 0xF0);
        u32 c1 = PackRgba(0xFF, 0xF0, 0x32, 0);
        LerpPackedColor(c0, c1, fill);
        DrawArt(m->layout, "bar_left", -1, m->boostTex);
        DrawArt(m->layout, "bar_right", -1, m->boostTex);
        left_fill = m->layout->FindArt("bar_fill_left");
        right_fill = m->layout->FindArt("bar_fill_right");
        if (left_fill && right_fill) {
            DrawFill(m, left_fill, right_fill, fill);
        }
        PackRgba(255.0f * fill, 0xFF, 0xFF, 0xFF);
        if (!crash_state->boosted) {
            DrawText(m->layout, "boost_text");
        }
        if (NearZero(left)) {
            f32 k;
            f32 t = Fmod(4.0f * GetWorldTime() * GetSlowMotionScale(), 1.0f);
            if (t < 0.5f) {
                k = Remap(0.0f, 0.5f, 0.0f, 1.0f, t);
            } else {
                k = Remap(0.5f, 1.0f, 1.0f, 0.0f, t);
            }
            u32 col = PackRgba(255.0f * k, 0xFF, 0xFF, 0xFF);
            DrawArt(m->layout, "impact_left", col, m->tapTex);
            DrawArt(m->layout, "impact_right", col, m->tapTex);
            if (t > 0.25f && t < 0.75f) {
                DrawArt(m->layout, "button_dn", m->tapTex);
            } else {
                DrawArt(m->layout, "button_up", m->tapTex);
            }
            k = SmoothStepSigned(k);
            art_elem = m->layout->FindArt("arrow_up");
            down_arrow = m->layout->FindArt("arrow_dn");
            if (art_elem && down_arrow) {
                ArtElem e(*art_elem);
                V2 p = LerpV2(art_elem->pos, down_arrow->pos, k);
                SetV2(e.pos, p);
                DrawArt(&e, m->tapTex);
            }
            DrawText(m->layout, "press_text");
        }
    }
    if (!NearZero(left) && crash_state->boosted) {
        f32 d = gCrashRecoveryWindow / GetSlowMotionScale();
        f32 k = SmoothStepSigned(Remap(d - fade, d - d / 2.0f, 0.0f, 1.0f, left));
        text = m->layout->Find("boost_text");
        out = m->layout->Find("boost_out");
        if (text && out) {
            DrawBlendedTextElement(text, out, GetLocalizedString("Crash:BOOST"), k);
        }
    }
    GetPhysicsRaceOpts();
    return 1;
}

}  // extern "C"

inline void DrawArt(ArtElem* art_elem, s32 tex) { DrawArtElem(art_elem, -1, tex); }

// ArtElem's copy, after its uses as DrawArt above, so this unit calls the out-of-line weak copy (retail's kept copy
// is betarace's).
#include "game/artelemcopy.h"
#include "game/mathutil.h"



inline void DrawArt(ILayout* layout, const char* name, s32 tex) { DrawArtElem(layout->FindArt(name), -1, tex); }

inline f32 Fmod(f32 a, f32 b) { return fmod(a, b); }

#include "game/layoutart.h"

inline RaceCarRec* Car(int i) { return gCarBodies[i]; }

extern "C" {

void InitCrashState(int car) {
    CrashState* crash_state = &gCrashMode->cars[car];
    RaceCarRec* race_car = gCarBodies[car];
    crash_state->pump = 0.15f;
    crash_state->elapsed = 0.0f;
    crash_state->time = -100.0f;
    crash_state->boosted = 0;
    crash_state->damage = 20.0f * (gCrashStartDamage * PSVECMag(&race_car->vel)) / Mph(120.0f);
    crash_state->scored = 0;
    crash_state->score = -1;
}

void DrawWhiteout(void) {
    int car;
    f32 dur;
    GartElem* whiteout;
    f32 left;
    CrashMode* m;
    m = gCrashMode;
    car = GetViewCar(0);
    if (GetPhysPlayerCount() == 1 && IsCarRacing(car) && !IsPhysicsPaused() && !IsTutorialDone()) {
        dur = gCrashRecoveryWindow / 3.0f;
        f32 x = 0.1f + (dur - (GetWorldTime() - m->cars[car].time));
        left = 0.0f;
        left = (left > x) ? left : x;
        if (!((f32)__fabs(left) <= __float_epsilon[0])) {
            whiteout = m->layout->FindBox("whiteout");
            f32 t = MaxF(MinF(1.0f, (left - dur / 2.0f) / (0.1f - dur / 2.0f)), 0.0f);
            whiteout->color = ((int)Lerp(0.0f, 255.0f, t) << 24) | 0xFFFFFF;
            whiteout->w = (f32)gScreenWidth / GetWidescreenScale();
            DrawGartElemSolid(whiteout);
        }
    }
}

}  // extern "C"

CrashMode::~CrashMode(void) {
    if (failSnd) {
        delete failSnd;
    }
    for (int i = 0; i < 3; i++) {
        if (pumpSnd[i]) {
            delete pumpSnd[i];
        }
    }
    if (boostSnd) {
        delete boostSnd;
    }
    gxForgetTexture(betaTex);
    gxForgetTexture(tapTex);
    gxForgetTexture(zoneTex);
    gxForgetTexture(boostTex);
    gCrashMode = 0;
    delete layout;
}

void CrashMode::Init(void) {}

void CrashMode::End(void) {}

void CrashMode::Reset(void) {
    for (int i = 0; i < gCarBodyCount; i++) {
        CrashState* crash_state = &cars[i];
        crash_state->boosted = 0;
        crash_state->time = -100.0f;
        crash_state->elapsed = 0.0f;
        crash_state->damage = 0.0f;
        crash_state->scored = 0;
        crash_state->score = -1;
        crash_state->pump = 0.0f;
    }
}


void CrashMode::Update(void) {
    int i;
    RaceCarRec* race_car;
    int done;
    CrashState* crash_state;
    if (GetPhysicsRaceOpts()->type & 0x4000) {
        return;
    }
    for (i = 0; i < gCarBodyCount; i++) {
        race_car = Car(i);
        crash_state = &cars[i];
        if ((f32)__fabs(race_car->damage) <= __float_epsilon[0]) {
            continue;
        }
        crash_state->elapsed += 0.016683352f;
        if (!crash_state->scored) {
            f32 spin = PSVECMag(&race_car->avel);
            f32 speed = PSVECMag(&race_car->vel);
            crash_state->damage += 0.016683352f * (gCrashSpeedDamage * speed + gCrashSpinDamage * spin);
            if (!IsTutorialCrash() && crash_state->elapsed > gMinCrashScoreTime) {
                crash_state->score = -1;
                for (int j = 0; j < count; j++) {
                    if (crash_state->damage > scores[j].thresh) {
                        crash_state->score = j;
                    }
                }
                if (crash_state->score >= 0) {
                    AwardBetaCar(i, 4, scores[crash_state->score].score);
                }
                crash_state->scored = 1;
            }
        }
        f32 speed = race_car->speed;
        f32 now = gPhysicsTime;
        f32 since = now - race_car->crash_time;
        f32 window = 1.5f;
        if (speed > Mph(8.0f) || PSVECDotProduct(&race_car->avel, &race_car->avel) > 0.2f * 0.2f) {
            window *= 1.5f;
        }
        done = 0;
        if (crash_state->time < 0.0f && !crash_state->boosted) {
            if (race_car->throttle_pressed && since < window && GetPhysPlayerCount() == 1) {
                crash_state->pump += 0.1f;
                if (pumpSnd[pumpIdx] && race_car->car_type == kCarPlayer && !IsReplayScreenActive()) {
                    pumpSnd[pumpIdx]->Play();
                    pumpIdx = (pumpIdx + 1) % 3;
                }
            }
            if (crash_state->pump >= 0.9f) {
                crash_state->pump = 1.0f;
                crash_state->boosted = 1;
                crash_state->time = now;
                if (boostSnd && race_car->car_type == kCarPlayer && !IsReplayScreenActive()) {
                    boostSnd->Play();
                }
            } else if (since >= window) {
                crash_state->time = now;
                if (failSnd && race_car->car_type == kCarPlayer && !IsReplayScreenActive()) {
                    failSnd->Play();
                }
            } else {
                crash_state->pump = MaxF(crash_state->pump - 0.016683351f / 6.0f, 0.15f);
            }
        } else {
            if (!crash_state->boosted) {
                crash_state->pump = MaxF(crash_state->pump - 0.016683351f / 1.5f, 0.0f);
            }
            if (now - crash_state->time > gCrashRecoveryWindow / 3.0f) {
                done = 1;
                if (crash_state->boosted) {
                    race_car->boostTime = 4.5f;
                    race_car->driveBoostActive = 0;
                }
            }
        }
        if (done) {
            GetGameMode()->RespawnCarNearPlace(i, race_car->crash_place);
        }
    }
}
