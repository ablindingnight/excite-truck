// Crash recovery: after a crash the player shakes the remote to pump a boost bar
// (crashpump/crashbst/crashfail sounds); a full bar relaunches the car with a boost, otherwise it
// times out. Also scores the crash by the damage taken (crash.val "crash_scores") and draws the bar,
// the shake prompt and the white-out flash with crashlyt.val.
// Talks to: betarace and amaster (race rules), tutorial, sound, ovlayout, locale.
#include "game/amaster.h"
#include "game/updlist.h"
#include "game/mem.h"
#include "game/vidsetup.h"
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
#include "game/lerpv2.h"
#include "game/nearzero.h"
#include "game/mathutil.h"
#include "game/layoutart.h"
#include "game/artelem.h"
#include "game/raceopts.h"
#include "game/gart.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/plainvec.h"
#include <math.h>
#include "game/betarace.h"
#include "game/crashmode.h"

#include "game/updatable.h"

namespace {
class CrashMode;
}
extern CrashMode* gCrashMode;

struct CrashState {
    // Boost meter: 0.15 at the crash, +0.1 per throttle press in one-player races, full at 0.9; DrawGauge draws it.
    f32 pump;      // offset 0x0
    f32 time;      // offset 0x4: when the boost (or the timeout) happened
    // Set when the meter fills; the respawn then gives a 4.5 s boost.
    u8 boosted;    // offset 0x8
    // Seconds this crash has run; past gMinCrashScoreTime the crash score is picked (not in kEventZone events).
    f32 elapsed;   // offset 0xC
    // Crash score tally: set from speed at the crash, then speed and spin add to it until scored.
    f32 damage;    // offset 0x10
    // Set once the score is picked (and awarded, if any); the tally then stops.
    u8 scored;     // offset 0x14
    // Index of the last scores entry whose thresh the tally passed, or -1.
    s32 score;     // offset 0x18
};

struct CrashScore {
    // crash.val damage_thresh: CrashState::damage must exceed it.
    f32 thresh;     // offset 0x0
    // crash.val's name for the score; copied here and never read.
    char name[32];  // offset 0x4
    // Amount given to AwardBetaCar for this entry.
    f32 score;      // offset 0x24
};

#include "game/strcopy.h"
#include "game/eventtype.h"
#include "game/cartypes.h"

namespace {
class CrashMode : public Updatable {
public:
public:
    // InitializeCrashMode constructs this handler, loading the crash layout,
    // four textures, five sounds and the crash_scores table from crash.val.
    CrashMode(void) {
        gCrashMode = this;
        layout = LoadOverlayLayout("crashlyt.val");
        boostTex = LoadTextureByName("boost1.tex", 0);
        zoneTex = LoadTextureByName("zonetex.tex", 0);
        tapTex = LoadTextureByName("tapbut.tex", 0);
        betaTex = LoadTextureByName("betatex2.tex", 0);
        boostSnd = CreateSound2D("crashbst.sfx", kSndClassCountdown);
        for (int i = 0; i < 3; i++) {
            pumpSnd[i] = CreateSound2D("crashpump.sfx", kSndClassCountdown);
        }
        pumpIdx = 0;
        failSnd = CreateSound2D("crashfail.sfx", kSndClassCountdown);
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
    int DrawGauge(int view);

    CrashState cars[kRaceCarSlots];      // offset 0x4
    // "crashlyt.val": the overlay layout of the crash gauge and the whiteout.
    ILayout* layout;         // offset 0xE4
    // "zonetex.tex": loaded and released, never drawn.
    s32 zoneTex;             // offset 0xE8
    // "tapbut.tex": art for the tap prompt's arrow, buttons and impact marks.
    s32 tapTex;              // offset 0xEC
    // "boost1.tex": art of the boost bar.
    s32 boostTex;            // offset 0xF0
    // "betatex2.tex": loaded and released, never drawn.
    s32 betaTex;             // offset 0xF4
    // Played when the meter fills, for a player car outside replays.
    Sound2D* boostSnd;       // offset 0xF8
    // Three "crashpump.sfx" sounds used in turn, one per throttle press (player car, outside replays).
    Sound2D* pumpSnd[3];     // offset 0xFC
    s32 pumpIdx;             // offset 0x108
    // Played when the window runs out before the meter fills (player car, outside replays).
    Sound2D* failSnd;        // offset 0x10C
    // The crash_scores entries of crash.val; the shipped file has one (threshold 100, score 1).
    CrashScore scores[4];    // offset 0x110
    // Entries read into scores; the loader never checks for 4.
    s32 count;               // offset 0x1B0
};
}  // namespace

CrashMode* gCrashMode;
f32 gCrashStartDamage = 2.0f;
f32 gCrashSpeedDamage = 1.0f;
f32 gCrashSpinDamage = 100.0f;
f32 gMinCrashScoreTime = 0.1f;   // minimum time before a crash is scored
f32 gCrashRecoveryWindow = 1.5f;   // crash recovery window

// Zone skips the timed crash score test regardless of tutorial status. Other events test damage after 0.1 seconds.
static inline int IsTutorialCrash(void) { return GetPhysicsRaceOpts()->type == kEventZone; }

// In one view, draws the tap arrow between arrow_up and arrow_dn with color -1 only if both endpoints exist.
inline void DrawArt(ArtElem* art_elem, s32 tex) { DrawArtElem(art_elem, -1, tex); }

// Draws the tap button by name with color -1. Only phases strictly between 0.25 and 0.75 use button_dn.
inline void DrawArt(ILayout* layout, const char* name, s32 tex) { DrawArtElem(layout->FindArt(name), -1, tex); }

// Wraps four times scaled world time at one for the single-view tap prompt when recovery time is near zero.
inline f32 Fmod(f32 a, f32 b) { return fmod(a, b); }

// Returns a car body by unchecked index for the crash gauge and the crash update loop.
inline CarBody* Car(int i) { return gCarBodies[i]; }

// Creates the race's crash mode before updatable initialization. Its constructor installs the global instance.
void InitializeCrashMode(void) { new ("crashmode") CrashMode(); }

// Stripped helper: the game has 3.0f as this unit's first constant, so a never-called function
// used it here. DrawWhiteout and Update compute the same window inline.
static f32 PumpWindow(void) { return gCrashRecoveryWindow / 3.0f; }

// Draws the crash boost gauge for the view's car and returns 1, or returns 0 when the car has no damage. With several
// views it draws only "crashed"; otherwise the boost bar filled to the pump level, the flashing button prompt when the
// time left is 0, and after a boost "boost_text" blending into "boost_out".
inline int CrashMode::DrawGauge(int view) {
    int car = GetViewCar(view);
    if (NearZero(Car(car)->Damage())) {
        return 0;
    }
    if (GetViewCount() > 1) {
        DrawText(layout, "crashed");
        return 1;
    }
    CrashState* crash_state = &cars[car];
    layout->Edit();
    f32 fill = Clamp(crash_state->pump, 0.0f, 1.0f);
    f32 dur = gCrashRecoveryWindow / GetSlowMotionScale();
    f32 fade = dur / 7.0f;
    f32 now = GetWorldTime();
    f32 left = MaxF(0.0f, dur - (now - crash_state->time));
    // Draw the split boost gauge, and animate the tap prompt once the recovery countdown hits zero.
    if (left > dur - fade || !crash_state->boosted) {
        u32 c0 = PackRgba(0xFF, 0x1E, 0x64, 0xF0);
        u32 c1 = PackRgba(0xFF, 0xF0, 0x32, 0);
        LerpPackedColor(c0, c1, fill);
        DrawArt(layout, "bar_left", -1, boostTex);
        DrawArt(layout, "bar_right", -1, boostTex);
        ArtElem* left_fill = layout->FindArt("bar_fill_left");
        ArtElem* right_fill = layout->FindArt("bar_fill_right");
        if (left_fill && right_fill) {
            f32 split = left_fill->w / (left_fill->w + right_fill->w);
            f32 left_fraction = LerpRange(0.0f, split, 0.0f, 1.0f, fill);
            f32 right_fraction = LerpRange(split, 1.0f, 0.0f, 1.0f, fill);
            ArtElem fill_elem(*left_fill);
            fill_elem.w *= left_fraction;
            fill_elem.u1 *= left_fraction;
            DrawArtElem(&fill_elem, -1, boostTex);
            fill_elem = *right_fill;
            fill_elem.w *= right_fraction;
            fill_elem.u1 *= right_fraction;
            DrawArtElem(&fill_elem, -1, boostTex);
        }
        PackRgba(255.0f * fill, 0xFF, 0xFF, 0xFF);
        if (!crash_state->boosted) {
            DrawText(layout, "boost_text");
        }
        if (NearZero(left)) {
            f32 t = Fmod(4.0f * GetWorldTime() * GetSlowMotionScale(), 1.0f);
            f32 k;
            if (t < 0.5f) {
                k = LerpRange(0.0f, 0.5f, 0.0f, 1.0f, t);
            } else {
                k = LerpRange(0.5f, 1.0f, 1.0f, 0.0f, t);
            }
            u32 col = PackRgba(255.0f * k, 0xFF, 0xFF, 0xFF);
            DrawArt(layout, "impact_left", col, tapTex);
            DrawArt(layout, "impact_right", col, tapTex);
            if (t > 0.25f && t < 0.75f) {
                DrawArt(layout, "button_dn", tapTex);
            } else {
                DrawArt(layout, "button_up", tapTex);
            }
            k = Ease(k);
            ArtElem* up_arrow = layout->FindArt("arrow_up");
            ArtElem* down_arrow = layout->FindArt("arrow_dn");
            if (up_arrow && down_arrow) {
                ArtElem arrow(*up_arrow);
                SetV2(arrow.pos, LerpV2(up_arrow->pos, down_arrow->pos, k));
                DrawArt(&arrow, tapTex);
            }
            DrawText(layout, "press_text");
        }
    }
    // Blend the boost confirmation text outward while the post-boost countdown is still running.
    if (!NearZero(left) && crash_state->boosted) {
        f32 d = gCrashRecoveryWindow / GetSlowMotionScale();
        f32 k = Ease(LerpRange(d - fade, d - d / 2.0f, 0.0f, 1.0f, left));
        TextElem* text = layout->Find("boost_text");
        TextElem* out = layout->Find("boost_out");
        if (text && out) {
            text->DrawBlendedElement(out, k, GetLocalizedString("Crash:BOOST"));
        }
    }
    GetPhysicsRaceOpts();
    return 1;
}

// Calls the crash gauge for this view. Returns zero for near-zero damage and one otherwise.
int DrawBoostGauge(int view) {
    CrashMode* m = gCrashMode;
    return m->DrawGauge(view);
}

// Restarts car's crash recovery as it crashes (CrashCar calls it): pump 0.15, no boost or score, damage from its speed.
void InitCrashState(int car) {
    CrashState* crash_state = &gCrashMode->cars[car];
    CarBody* race_car = gCarBodies[car];
    crash_state->pump = 0.15f;
    crash_state->elapsed = 0.0f;
    crash_state->time = -100.0f;
    crash_state->boosted = 0;
    crash_state->damage = 20.0f * (gCrashStartDamage * PSVECMag(&race_car->vel)) / Mph(120.0f);
    crash_state->scored = 0;
    crash_state->score = -1;
}

// For a single player who is racing, with the physics running and the tutorial not done, draws a white flash over the
// screen width after a crash. The time left is the recovery window / 3 minus the time since the car's time mark (set
// when the boost fills or the crash window ends), plus 0.1 (not below 0); the alpha rises from 0 (time left window /
// 6 or more) to 255 (time left 0.1 or less), and nothing is drawn once the time left is 0.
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
        left = MaxF(left, x);
        if (!(FAbs(left) <= FLT_EPSILON)) {
            whiteout = m->layout->FindGart("whiteout");
            f32 t = Clamp((left - dur / 2.0f) / (0.1f - dur / 2.0f), 0.0f, 1.0f);
            whiteout->color = ((int)Lerp(0.0f, 255.0f, t) << 24) | 0xFFFFFF;
            whiteout->w = gScreenWidth / GetWidescreenScale();
            whiteout->DrawSolid();
        }
    }
}

// Frees what the constructor made (the sounds, textures and layout) and clears gCrashMode.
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

// The updatable Init pass adds nothing. Construction loads the crash display and Reset clears per-car state.
void CrashMode::Init(void) {}

// The End pass leaves crash resources in place. The destructor releases sounds, textures and layout.
void CrashMode::End(void) {}

// Clears every car's crash state: no pump, damage, boost or score, and the time mark at -100.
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

// Each physics step (not for race type flag 0x4000), for each crashed car: adds speed and spin to its crash damage and
// scores the crash once (not in a kEventZone event); throttle presses in the window (one player only) pump the bar to
// a boost, or the window runs out, and gCrashRecoveryWindow / 3 later the car respawns.
void CrashMode::Update(void) {
    int i;
    CarBody* race_car;
    int done;
    CrashState* crash_state;
    if (GetPhysicsRaceOpts()->type & 0x4000) {  // this bit disables CrashMode updates
        return;
    }
    for (i = 0; i < gCarBodyCount; i++) {
        race_car = Car(i);
        crash_state = &cars[i];
        if (FAbs(race_car->damage) <= FLT_EPSILON) {
            continue;
        }
        crash_state->elapsed += kFrameTime;
        // Accumulate crash damage from velocity and spin, awarding the threshold score once elapsed.
        if (!crash_state->scored) {
            f32 spin = PSVECMag(&race_car->avel);
            f32 speed = PSVECMag(&race_car->vel);
            crash_state->damage += kFrameTime * (gCrashSpeedDamage * speed + gCrashSpinDamage * spin);
            if (!IsTutorialCrash() && crash_state->elapsed > gMinCrashScoreTime) {
                crash_state->score = -1;
                for (int j = 0; j < count; j++) {
                    if (crash_state->damage > scores[j].thresh) {
                        crash_state->score = j;
                    }
                }
                if (crash_state->score >= 0) {
                    AwardBetaCar(i, kAwardCrashScore, scores[crash_state->score].score);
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
        // Handle single-player throttle pumping during the crash window, then respawn after recovery.
        if (crash_state->time < 0.0f && !crash_state->boosted) {
            if (race_car->throttle_just_pressed && since < window && GetPhysPlayerCount() == 1) {
                crash_state->pump += 0.1f;
                if (pumpSnd[pumpIdx] && race_car->def.type == kCarPlayer && !IsReplayScreenActive()) {
                    pumpSnd[pumpIdx]->Play();
                    pumpIdx = (pumpIdx + 1) % 3;
                }
            }
            if (crash_state->pump >= 0.9f) {
                crash_state->pump = 1.0f;
                crash_state->boosted = 1;
                crash_state->time = now;
                if (boostSnd && race_car->def.type == kCarPlayer && !IsReplayScreenActive()) {
                    boostSnd->Play();
                }
            } else if (since >= window) {
                crash_state->time = now;
                if (failSnd && race_car->def.type == kCarPlayer && !IsReplayScreenActive()) {
                    failSnd->Play();
                }
            } else {
                crash_state->pump = MaxF(crash_state->pump - kFrameTime / 6.0f, 0.15f);
            }
        } else {
            if (!crash_state->boosted) {
                crash_state->pump = MaxF(crash_state->pump - kFrameTime / 1.5f, 0.0f);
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
