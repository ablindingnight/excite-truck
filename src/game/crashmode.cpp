// Crash recovery, for every truck in every mode, from a wreck (CrashCar, cardmg.cpp: a hard hit, a world contact upside
// down, or sinking; it sets damage 0.5 and calls InitCrashState) to the respawn. Times are game seconds: while your
// truck is wrecked in one-player play, the crash camera (racerslot.cpp) runs the game at 1/3 speed (1.5 s lasts 4.5 s).
// 1. Pump (the boost bar): 0.15 at the wreck, +0.1 per new press of the 2 button (throttle; crashpump.sfx), drains 1/6
//    a second. Only a human in a one-player game pumps: AI trucks never press; Versus ignores both players' presses.
//    The pump window: 1.5 s from the wreck, or 2.25 s while the truck still moves (over 8 mph or 0.2 rad/s of spin).
// 2. The bar at 0.9 (at least 8 presses) is a boost (crashbst.sfx), given as 4.5 s at the respawn; window out: a fail.
// 3. 0.5 s later the mode's RespawnCarNearPlace puts the truck back, damage 0. BetaMaster (betarace.cpp, the game mode
//    of Excite Race, Versus and Tutorial; deity.cpp): your truck onto the centre line where it is, 25 ft up, 60 mph;
//    an AI truck with a player truck behind it is repaired where it lies. Challenge (Gate, Ring, Crush): their files.
// NICE CRASH (a 1-star stunt, stunts.cpp): the speed-and-spin tally is above 100 (crash.val), judged 0.1 s in. Under
// BetaMaster any truck can score, AI too; Gate skips the test; Ring and Crush make it, but the award needs BetaMaster.
// Versus: full speed, "CRASHED!" only. Tutorial: your wreck before the pass fails the lesson; from the next tick the AI
// drives: no slow motion, pumping, gauge, flash, or score for any truck. Excite Race and Challenge draw the bar, Press
// prompt and white flash. Unused: the 0x4000 return (no event has it), PumpWindow, score names. Runs but does nothing:
// zonetex and betatex2 loads, the bar's colour blend. Talks to: amaster, betarace, tutorial, physics, ovlayout, sound.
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
    // The boost bar (see top): 0.15 at the wreck, +0.1 a press, draining to 0.15 (to 0 after a fail); 0.9 boosts (1.0).
    f32 pump;      // offset 0x0
    f32 time;      // offset 0x4: physics time of the boost or fail; -100 until then
    // Set when the meter fills; the respawn then gives a 4.5 s boost.
    u8 boosted;    // offset 0x8
    // Seconds this crash has run; past gMinCrashScoreTime the NICE CRASH test runs (not in Gate, kEventZone).
    f32 elapsed;   // offset 0xC
    // NICE CRASH tally: 0.75 x speed (m/s) at the wreck, then + (speed + 100 x spin in rad/s) x the tick, until judged.
    // Divide 20 times the initial tally factor of 2 by the game's value for 120 mph (about 53.33 m/s) to get 0.75.
    f32 damage;    // offset 0x10
    // Set once the score is picked (and awarded, if any); the tally then stops.
    u8 scored;     // offset 0x14
    // Index of the last scores entry whose thresh the tally passed, or -1.
    s32 score;     // offset 0x18
};

struct CrashScore {
    // crash.val damage_thresh: CrashState::damage must exceed it.
    f32 thresh;     // offset 0x0
    // crash.val's name for the score ("|Stunt:STUNT_CRASH_ADJ_1", "Nice Crash!"); copied here and never read.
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
// The NICE CRASH tally's weights: speed at the wreck, then speed and spin each tick (see CrashState::damage).
f32 gCrashStartDamage = 2.0f;
f32 gCrashSpeedDamage = 1.0f;
f32 gCrashSpinDamage = 100.0f;
f32 gMinCrashScoreTime = 0.1f;   // minimum time before a crash is scored
// A third of it (0.5 s) is the wait from the boost or fail to the respawn (Update, DrawWhiteout); DrawGauge's
// countdown is it over the slow-motion scale, also 3. The pump window is Update's own 1.5 s.
f32 gCrashRecoveryWindow = 1.5f;

// Despite the name, true only in a Gate challenge (kEventZone), where the NICE CRASH test is skipped. It has no
// visible effect: Gate has no BetaMaster, so the award would do nothing there either.
static inline int IsTutorialCrash(void) { return GetPhysicsRaceOpts()->type == kEventZone; }

// Draws the art element in its own colour (-1); DrawGauge draws the moving arrow of the Press prompt with it.
inline void DrawArt(ArtElem* art_elem, s32 tex) { DrawArtElem(art_elem, -1, tex); }

// Draws the layout's art `name` in its own colour; DrawGauge draws the prompt's button (button_up or button_dn).
inline void DrawArt(ILayout* layout, const char* name, s32 tex) { DrawArtElem(layout->FindArt(name), -1, tex); }

// fmod; DrawGauge takes the prompt's phase with it: 4 flashes a second of real time (world time x slow-motion scale).
inline f32 Fmod(f32 a, f32 b) { return fmod(a, b); }

// Returns a car body by unchecked index for the crash gauge and the crash update loop.
inline CarBody* Car(int i) { return gCarBodies[i]; }

// Creates the race's crash mode before updatable initialization. Its constructor installs the global instance.
void InitializeCrashMode(void) { new ("crashmode") CrashMode(); }

// Unused: no caller. It keeps 3.0f as this unit's first constant, as in the game; DrawWhiteout and Update work out
// window / 3 (the wait to the respawn, not the pump window) inline.
static f32 PumpWindow(void) { return gCrashRecoveryWindow / 3.0f; }

// Draws the crash gauge for the view's truck and returns 1, or 0 when it has no damage (no caller reads it). Several
// views: "CRASHED!" only. One: the bar filled to the pump with "BOOST!!!" by it; while undecided (time mark -100, so
// no time left) the flashing Press prompt; after a boost the bar goes and "BOOST!!!" grows to the centre, fading.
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
    // The split bar until a boost (and for the first 1/7 of the countdown after one); the Press prompt while no time
    // is left, which is while undecided: after the decision the respawn comes as the countdown ends.
    if (left > dur - fade || !crash_state->boosted) {
        // Runs but does nothing: the blended colour (and the PackRgba after the bar) is never used.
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
    GetPhysicsRaceOpts();  // runs but does nothing: the result is not used
    return 1;
}

// Calls the crash gauge for this view. Returns zero for near-zero damage and one otherwise.
int DrawBoostGauge(int view) {
    CrashMode* m = gCrashMode;
    return m->DrawGauge(view);
}

// Restarts car's crash recovery at a wreck (CrashCar calls it): pump 0.15, no boost or score, the tally from its speed.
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

// The white flash over a respawn, one-player games only: while view 0's truck races, unpaused, and no Tutorial lesson
// is over (a wreck fails a lesson not yet passed: no flash). Time left = 0.6 s (gCrashRecoveryWindow / 3 + 0.1) - time
// since the truck's mark (boost or fail; -100 until then: none); alpha rises from 0 at 0.25 s left to 255 at 0.1 s:
// white from 0.35 s after the mark, full from 0.5 (the respawn) to 0.6, then none. Replays draw their own frame.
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

// At race start and restart (ResetRacePhysics): clears every car's crash state, the time mark at -100.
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

// Each unpaused physics tick, for each truck with damage (a wreck; see top): the NICE CRASH tally and its one judgement
// (skipped in Gate), then presses of 2 in the pump window (one player only) fill the bar to a boost, or the window runs
// out, and gCrashRecoveryWindow / 3 later the mode's RespawnCarNearPlace puts the truck back.
void CrashMode::Update(void) {
    int i;
    CarBody* race_car;
    int done;
    CrashState* crash_state;
    if (GetPhysicsRaceOpts()->type & 0x4000) {  // Unused: (see top) no event type has bit 0x4000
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
        // The pump window: 1.5 s, or 2.25 s while the truck still moves (over 8 mph, or spinning over 0.2 rad/s).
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
                // The boost outlasts the respawn: no respawn path clears boostTime (CarBody::SetState keeps it).
                if (crash_state->boosted) {
                    race_car->boostTime = 4.5f;
                    race_car->driveBoostActive = 0;
                }
            }
        }
        // crash_place (its race place at the wreck) is passed, but it changes no mode's respawn.
        if (done) {
            GetGameMode()->RespawnCarNearPlace(i, race_car->crash_place);
        }
    }
}
