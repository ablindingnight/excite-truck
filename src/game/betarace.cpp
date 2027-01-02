// Stunt race ("betarace"): BetaMaster is the GameMode of every Excite race (amaster.cpp). Score is in stars: a stunt
// the trackers rate (stunts.cpp; a big crash is one) pops up once it has ended and the truck is undamaged (a crash's
// even when damaged); its stars count when the pop-up closes (1.25 s) or at the finish; a crash loses stunts under way.
// An undamaged truck (not an 'ACAR', the AI) driving through a "?" bubble (code: stars, star) starts its action
// sequence, a terrain morph; a Star (invincibility token, bonusitems.val) starts turbo, back 10 s on. The clock runs
// from the green flag to the event's time limit override, else 1.5 x lap_time x laps rounded up to 15 s, ticking the
// last 30 s; out of time is a DNF (stunt stars 0, out-of-time screen). Place bonus, DNF or not: 50/25/15/10/5 for
// 1st-5th, then 0 (place_bonus.val); split screen pays only 1st, 15 + 1 a second while the other races on (clock cut to
// 31 s). Stars + bonus sets the grade (gradesched.cpp) and split-screen winner; time left never scores. Done when no
// player truck races. Draws its HUD (betalyt*.val), intro, results. Dead in the US: coins (no coin_file), point tokens
// (no loaded file places a Coin), puddles (no puddles.val or water pool), score_factor, drive boosts (no boost areas),
// meter value (IsMeterFull), boost count. Talks to: amaster, stunts, pickup, ring, ovlayout, locale, awards, model.
#include "game/pickup.h"
#include "game/remap.h"
#include "game/actseq.h"
#include "game/stats.h"
#include "game/v2ops.h"
#include "game/betarace.h"
#include "game/crashmode.h"

struct Remap;

struct HighScore;

class CarBody;
#include "game/orbit.h"
#include "game/ring.h"
#include "game/amaster.h"
#include "game/race.h"
#include "game/mem.h"
#include "game/matrixutil.h"
#include "game/mat3_inl.h"
#include <stdio.h>
#include <string.h>
#include "game/strcopy.h"
#include "game/vecmul.h"
#include "game/lerpv2.h"
#include "game/units.h"
#include <math.h>
#include <stdarg.h>
#include "game/common.h"
#include "game/racing.h"
#include "game/modelinfo.h"
#include "game/gtext.h"
#include "game/trackobj.h"
#include "game/trigf.h"
#include "game/options.h"
#include "game/replay.h"
#include "game/modeinl.h"
#include "game/ease.h"
#include "game/getenum.h"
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
#include "game/floatops.h"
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
#include "game/simplearray.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/raceprog.h"
#include "game/highscore.h"
#include "game/gamedb.h"
#include "game/gart.h"
#include <revolution/MTX/vec.h>
#include "game/nearzero.h"
#include "game/shapes.h"
#include "game/math_types.h"
#include "game/rvec.h"
#include "game/carbody.h"
#include "game/plainvec.h"

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#include "game/dashhelper.h"


// The results-screen art animation player.
#include "game/artplayer.h"
#include "game/stopsound.h"
#include "game/fixedstr.h"
#include "game/clamp01.h"
#include "game/round.h"
#include "game/textelem.h"
#include "game/layoutart.h"
#include "game/cartypes.h"
#include "game/stunttype.h"
#include "game/idealline.h"
// Layout elements (see ovlayout.cpp).
#include "game/artelem.h"
#include "game/raceresultentry.h"
#include "game/vec3_inl.h"
#include "game/carlisten.h"
#include "game/physlistener.h"
// One line of the stunt summary on the results screen.
#include "game/stuntdisp.h"
#include "game/rmtx.h"
#include "game/body.h"
#include "game/floor.h"
#include "game/configroot.h"
#include "game/partemit.h"
#include "game/mathutil.h"
// One named value the results animation can show: 1 = text, 2 = int, 3 = signal, 4 = model.
#include "game/valuebinding.h"
#include "game/tableref.h"
#include "game/dot.h"
#include "game/stub5.h"
#include "game/stunts.h"



// Marks the spinning pickup ring as unloaded before the first model load and matches the teardown value.
static inline s32 NoModel(void) { return -1; }

struct TextElem;

// FinishAnimation::Release and BetaMaster::UnloadOverlays delete a non-null
// object here and clear the pointer.
template <typename T>
static inline void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}



// Race event listeners BetaMaster registers itself with.

// A stunt reported by the stunt system.




struct CoinCar {
    // Coins are off (see top). Grade 0 would enable collection for a player until finish.
    u8 active;     // offset 0x0
    // Coins are off (see top). The unused bonanza_score totals coin points, not the number collected.
    s32 count;     // offset 0x4
    // Coins are off (see top). Each coin would start a 0.6 s star animation in one of four slots.
    f32 flash[4];  // offset 0x8
    // Coins are off (see top). The next coin would restart this flash slot and advance modulo four.
    u32 next;      // offset 0x18
};



namespace {
struct Coins {
    Coins(void);
    // When coins are enabled, releases any remaining coin object before
    // freeing the pickup manager and clearing the enabled flag.
    ~Coins(void) {
        if (enabled) {
            if (obj) {
                delete obj;
            }
            FreePickupObjMan();
            enabled = 0;
        }
    }
    // Results always pass zero coins to the finish animation because no US event supplies coin_file.
    s32 Count(int id) { return enabled ? cars[id].count : 0; }
    s32 Collect(int id);

    // Always zero in US races. Only an event with coin_file enables coin pickups and their score display.
    u8 enabled;       // offset 0x0
    // Unused per-car coin state. Reset clears it only when enabled, and no US event supplies coin_file.
    CoinCar cars[kRaceCarSlots];  // offset 0x4
    // LoadOverlays loads bonanza.val and UnloadOverlays frees it. DrawBonanza returns early without coin_file.
    ILayout* obj;     // offset 0xE4
    // Coins are off (see top), so never set or used. coin_value would default to 3 points per coin.
    s32 value;        // offset 0xE8
};
}  // namespace


// .sdata in address order (tuning values before the first function's strings).
f32 gBetaTimeLimitScale = 1.5f;
f32 scoreFactor = 1.0f;  // score factor
f32 gAiMeterFillScale = 0.3f;
f32 gAcarStartMeter = 0.3f;  // starting meter of the ACAR
s32 gBetaTurboMode = 3;

// Formats a time through tenths of a second and prints the result into the text element.
void FormatTimeDisplay(TextElem* text_elem, f32 secs) {
    char buf[0x20];
    FormatTime(buf, sizeof(buf), 3, secs);
    PrintTextElem(text_elem, "%s", buf);
}

// Times the pickup color calculation by physics frame. The spinning model ignores the resulting tint.
f32 GetSinePulse(int period) { return SinePulse(gPhysicsFrame, period); }

// For an active player view, visible pickups off cooldown compute a 64-frame tint pulse that the spin draw ignores.
f32 GetPickupColorPulse(void) { return GetSinePulse(64); }

namespace {
class BetaMaster;
class CarHud;
}

class BetaCar;




// Points for each finishing place, read from place_bonus.val (multiplayer: base + rate per second).
namespace {
struct PlaceBonus {
    // CarResult builds this table of finishing bonuses. If no table loads,
    // it falls back to one entry worth zero.
    PlaceBonus(void) {
        table = 0;
        n = 0;
        index = -1;
        multiBase = 1;
        multiRate = 1;
        ValueTable* file = LoadValueTable("place_bonus.val");
        if (file) {
            int ok = 0;
            ValueNode* node = file->FindChild("place_bonus");
            if (node) {
                int i;
                char buf[100];
                ok = 1;
                n = 1;
                for (;;) {
                    SafeSprintf(buf, sizeof(buf), "bonus_%d", n);
                    if (!node->Has(buf)) {
                        break;
                    }
                    n++;
                }
                table = new ("bonus_values") s32[n + 1];
                for (i = 0; i < n - 1; i++) {
                    SafeSprintf(buf, sizeof(buf), "bonus_%d", i + 1);
                    table[i] = node->GetIntValue(buf);
                }
                s32 last = n - 1;
                table[last] = 0;
                multiBase = node->GetInt("multi_base", multiBase);
                multiRate = node->GetInt("multi_rate", multiRate);
            }
            if (ok) {
                DebugPrint("betarace: loading place bonus from place_bonus.val");
            }
            FreeValueTable(file);
        }
        if (!table) {
            DebugPrint("betarace: place bonus not loaded");
            table = new ("bonus_values") s32[1];
            table[0] = 0;
            n = 1;
        }
    }
    // Destroying a BetaCar's result frees the place bonus array and zeros the
    // pointer and count if the array exists.
    ~PlaceBonus(void) {
        if (table) {
            delete[] table;
            table = 0;
            n = 0;
        }
    }
    // Returns the place bonus at the stored index, or zero if the index is negative or at least n.
    s32 Get(void) const {
        if (index >= 0 && index < n) {
            return table[index];
        }
        return 0;
    }

    // Place bonuses from place_bonus.val (bonus_1 first), then a 0; a single 0 if none loaded.
    s32* table;     // offset 0x0
    // Count including the final zero. US place_bonus.val gives six bonuses, so Get accepts indices 0 through 6.
    s32 n;          // offset 0x4
    // Zero-based finishing place that picks the entry: -1 at first, -2 after BetaCar::Reset.
    s32 index;      // offset 0x8
    // First place starts at multi_base in multiplayer. US place_bonus.val sets 15, overriding the default of 1.
    s32 multiBase;  // offset 0xC
    // "multi_rate" (default 1): with more than one player, added to first place's bonus per SinceFinish second.
    s32 multiRate;  // offset 0x10
};
}  // namespace


// Final placing and score of one car, as shown on the results screen.
struct CarResult {
    void Finish(const BetaCar* beta_car);
    void Compute(const BetaCar* beta_car);
    f32 SinceFinish(const BetaCar* beta_car);
    // Stores the supplied finish time only while the recorded time is negative.
    void SetFinish(f32 t) {
        if (finishTime < 0.0f) {
            finishTime = t;
        }
    }

    // Car's points without the place bonus, 0 on a DNF.
    s32 score;         // offset 0x0
    // Finishing place from the physics state, set by Finish; the lower one wins a tied total.
    s32 place;         // offset 0x4
    // Place-bonus values, indexed by place - 1.
    PlaceBonus table;  // offset 0x8
    // Whole seconds left on the race clock at the last Compute; 0 is shown as "-".
    s32 timeLeft;      // offset 0x1C
    // Place bonus: table's entry with one player; else first place's growing bonus, others 0.
    s32 bonus;         // offset 0x20
    // score plus bonus: shown, graded, sent to the awards and compared to pick the winner.
    s32 total;         // offset 0x24
    // Race clock at Finish; only written.
    f32 clock;         // offset 0x28
    // First multiplayer state-2 time mark, -1 until set. If already counting down, it is aligned to time left.
    f32 finishTime;    // offset 0x2C
    // Grade of total (FindGradeForScore), -1 for none.
    s32 grade;         // offset 0x30
    // Set by Retire (race time ran out): score counts 0, no score goes to the awards, out-of-time is drawn.
    u8 dnf;            // offset 0x34
};

class StuntLine;
class StuntList;

// A point or invincibility token: a track body whose desc has "points" or "invincibility" (BetaMaster::Added). It
// spins once it is live.

namespace {
class Token {
public:
    f32 TakePoints(Body* collider);
    int TakeInv(Body* collider, int car);
    // Keeps the body pointer and saves a copy of its position for Show.
    Token(Body* b) {
        const RVec3* p;
        body = b;
        p = b->Position();
        pos = *p;
    }
    // The pickup's physics body: hits are matched against it, and Hide, Show and UpdateToken move it.
    Body* body;      // offset 0x0
    // A hit clears this and hides the token. Only invincibility tokens return mid-race, after the ten-second deadline.
    u8 active;       // offset 0x4
    // Home position, saved from the body and then put through AddGroundHeightDeform; Show returns there.
    ValVec3 pos;      // offset 0x8
    // Physics time after which a hidden invincibility token returns: set 10 s ahead by Hide, -999 on restart.
    f32 start;       // offset 0x14
    // TakePoints and TakeInv move the token body to y = -9999 at rest,
    // sleep it, and set start to gPhysicsTime + 10.
    void Hide(void) {
        ValMatrix frame;
        frame.Identity();
        frame.pos.y = -9999.0f;
        body->SetState(&frame, RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
        body->SetAwake(0);
        start = gPhysicsTime + 10.0f;
    }
    // Passes the saved position, identity rotation and zero velocity and spin to the body.
    void Show(void) {
        ValMatrix frame;
        frame.Identity();
        frame.pos = pos;
        body->SetState(&frame, RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
    }
    // Unused point token. After collection it would stay hidden until reset because it rejects timed relaunch.
    virtual int Ready(void) { return 0; }  // vptr at 0x18
};

class PointToken : public Token {
public:
    // Unused point token. Points would take priority over invincibility. Saves the body's position for reset.
    PointToken(Body* b) : Token(b) {}
};

class InvToken : public Token {
public:
    // Saves the invincibility pickup's return point. Hiding moves only the body. Terrain can change the saved height.
    InvToken(Body* b) : Token(b) {}
    // Allows an inactive invincibility token to return once more than ten seconds have passed since collection.
    virtual int Ready(void) { return 1; }
};

// The results-screen animation of one player: place, bonus count-up, grade and stunt list.
class FinishAnimation {
public:
    // Both results slots start without animation or sounds so even an unused slot can be released.
    FinishAnimation(void) : anim(0), bonusSnd(0), noBonusSnd(0), transitionSnd(0) {}
    // Releases the animation and three sounds even if the results slot missed explicit teardown.
    ~FinishAnimation(void) { Release(); }
    // BetaMaster::Restart resets each finish display here. With an animation
    // loaded, it clears the signals and stops the animation and result sounds.
    void Reset(void) {
        if (anim) {
            state = 0;
            bonusStart = -1.0f;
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
    // Releases the finish animation and all three sounds. Clearing the
    // pointers lets the destructor repeat the overlay cleanup safely.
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

    // 0 start, 1 count, 2 wait, 3 exit, 4 done. X after CanContinue skips to 4 on DNF or split screen.
    s32 state;              // offset 0x0
    // First signal[0] time in state 1, initially -1. Only a positive timestamp starts the one-second bonus ramp.
    f32 bonusStart;         // offset 0x4
    // Plays a_beta_finish.val: made by Create, deleted by Release, 0 otherwise.
    ArtAnimManager* anim;       // offset 0x8
    // Set by HandleKey while state is 2: Update then resumes the animation for its exit.
    u8 go;                  // offset 0xC
    // Plays pr_score.sfx on start only for a positive place bonus.
    GameSound* bonusSnd;        // offset 0x10
    // Plays pr_score_nobonus.sfx at start for a zero or negative place bonus.
    GameSound* noBonusSnd;      // offset 0x14
    // pr_transition.sfx, played as the animation resumes for its exit.
    GameSound* transitionSnd;   // offset 0x18
    // Index of a_beta_finish.val in anim, for Start, PauseAnim and Resume.
    s32 animArg;            // offset 0x1C
    // Key signals of the art: [0] place_bonus starts the count, [1] grade pauses, [2] total_score ends.
    s32 signal[3];          // offset 0x20
    // Finishing place as text; bound to one of four place layouts, by player count and widescreen.
    FixedStr<0x14> place;   // offset 0x2C
    // Ordinal suffix of the place (GetOrdinalSuffix), bound beside it.
    FixedStr<5> suffix;     // offset 0x40
    // Place bonus text, counting up from 0.
    FixedStr<0x14> bonus;   // offset 0x45
    // Total less the place bonus; bound to "total_score_no_bonus".
    FixedStr<0x14> base;    // offset 0x59
    // Total score text; bound to "total_score".
    FixedStr<0x14> total;   // offset 0x6D
    // Grade name for the total less the place bonus, "" for none; bound to "grade_no_bonus".
    FixedStr<10> grade;     // offset 0x81
    // Grade name of the full total, "" for none; bound to "grade" with one player only.
    FixedStr<10> grade2;    // offset 0x8B
    // Labels of the up to 9 stunt result lines, "" past the last.
    FixedStr<0x14> stuntLabel[9];  // offset 0x95
    // Value texts of the same stunt lines, "" past the last.
    FixedStr<0x14> stuntValue[9];  // offset 0x149
    // Bonus heading: ResultsOverlay:FINISH_BONUS_<place> with one player, else WINNING_BONUS.
    FixedStr<0x28> title;   // offset 0x1FD
    // Seconds left on the clock as text, "-" for 0; bound to "time_bonus_value".
    FixedStr<0x14> count;   // offset 0x225
    // GetDifficultyLevel() + 1, bound to the art's difficulty_level.
    s32 difficulty_level;               // offset 0x23C
};
}

#define LOG_STATE(a, msg)                                                                                      DebugPrint("FinishAnimation: %s (tick %d, signal %d/%d/%d)", msg, gPhysicsFrame, (a)->signal[0],                         (a)->signal[1], (a)->signal[2])


// ---------------------------------------------------------------------------------------------------
// Stunt events queued on a car's HUD, an intrusive list of them and an iterator.

// Checks for slow motion when timing a stunt, its bonus sound and when its points join the score.
static inline int SlowMotion(void) { return GetPhysicsSpeedMode() == kPhysicsSlowMotion; }
// Slow motion stretches both the running stunt timer and the displayed stunt's sound and removal delays.
static inline f32 FrameDt(void) { return (SlowMotion() ? GetSlowMotionScale() : 1.0f) * kFrameTime; }

class StuntEvent : public StuntDisplay {
public:
    // CarHud builds its pool with each stunt event unlinked, idle and empty
    // before assigning the car and putting it on the free list.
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
    // Events live with the car's HUD. Expiry returns a slot to the free list without destroying it.
    virtual ~StuntEvent(void) {}
    // Uses vsprintf without a size limit to format the popup's 80-byte text0 buffer.
    virtual void Text0(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(text0, fmt, ap);
        va_end(ap);
    }
    // Uses vsprintf without a size limit to format the popup's 80-byte text1 buffer.
    virtual void Text1(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(text1, fmt, ap);
        va_end(ap);
    }
    // Uses vsprintf without a size limit to format the popup's 80-byte text2 buffer.
    virtual void Text2(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(text2, fmt, ap);
        va_end(ap);
    }
    // Stores stunt progress until the HUD rounds it down for a stopped, ready popup.
    virtual void SetValue(f32 v) { value = v; }
    // Stores the point value and marks the stunt event as scored.
    virtual void SetPoints(s32 p) {
        points = p;
        scored = 1;
    }
    // Identifies crash popups so the HUD can show them even while the car has damage.
    virtual void SetType(s32 t) { type = t; }
    // Stops elapsed time when the stunt hides its popup. A ready result can still be shown.
    virtual void Stop(void) { running = 0; }
    // First rank qualifies a stopped stunt for a free display slot. Only crashes can bypass the damage check.
    virtual void SetReady(u8 r) { ready = r; }
    // Advances elapsed time by the frame duration adjusted for slow motion only while the stunt event is running.
    void Tick(void) {
        if (running) {
            elapsed += FrameDt();
        }
    }
    // Keeps an ongoing stunt in the pending queue even if it already qualifies for a popup.
    int IsRunning(void) { return running; }
    // Once the stunt stops, a false result sends its slot straight back to the free list.
    int IsReady(void) { return ready; }
    // Pending artwork draws only whole stars. The HUD rounds progress down before showing the result.
    f32 Value(void) { return value; }
    // Matches pending and completed stunts to their artwork and lets crash results bypass the damage check.
    s32 Type(void) { return type; }
    // Restarts the fade clock when a queued result gets the display slot, excluding time spent waiting.
    void Start(void) { start = gPhysicsTime; }
    // Counts display time in slow-motion-adjusted steps, starting only when this popup becomes current.
    void Age(void) { age += FrameDt(); }
    // The HUD checks once for a bonus sound after 0.2 seconds and returns the slot after 1.25 seconds.
    f32 GetAge(void) { return age; }
    // Positive points enable the result artwork. The HUD collects the award when the popup expires.
    s32 Points(void) { return points; }
    // Supplies the start time for drawing fades. Sound and expiry use the separately accumulated age.
    f32 GetStart(void) { return start; }
    // Provides the regular label for a scoring popup with fewer than five stars.
    char* GetText1(void) { return text1; }
    // Scoring results with at least five stars use the super label for both the opening zoom and the blend.
    char* GetText0(void) { return text0; }

    // 1 from Alloc until Stop; Tick counts while set, and a crash drops the pending stunts still running.
    u8 running;         // offset 0x4
    // Set once the stunt reaches its first rank; a stopped stunt that is not ready is dropped unscored.
    u8 ready;           // offset 0x5
    // Popup age. Past 0.2 s it tries the count sound. Past 1.25 s it pays out unless already collected at the finish.
    f32 age;            // offset 0x8
    // Tick adds frame time while running. No code uses the accumulated value.
    f32 elapsed;            // offset 0xC
    // Physics time of Alloc, reset when it becomes current; the pop-up's draw ages from it.
    f32 start;          // offset 0x10
    // Super label for a positive-scoring popup with at least five stars. A spin can append its angle.
    char text0[0x50];   // offset 0x14
    // Regular label for a positive-scoring popup below five stars. A spin can append its angle.
    char text1[0x50];   // offset 0x64
    // Points as text with commas (Text2 from stunts.cpp); never read back.
    char text2[0x50];   // offset 0xB4
    // Progress for the star row. Advance floors it once stopped and ready. Exactly five triggers the cheer if present.
    f32 value;          // offset 0x104
    // Points it is worth, added when its pop-up ends or at a finish.
    s32 points;         // offset 0x108
    // Stunt type; picks the star row, name and icon drawn for it; -1 until set.
    s32 type;           // offset 0x10C
    // Car index from CarHud's constructor; never read.
    s32 car;            // offset 0x110
    // Set to 1 by Alloc and SetPoints; never read.
    s32 scored;         // offset 0x114
    // The CarHud whose pool holds it; never read.
    class CarHud* hud;  // offset 0x118
    StuntEvent* next;   // offset 0x11C
    StuntEvent* prev;   // offset 0x120
};


struct StuntQueue {
    // CarHud builds its free list in reverse pool order. The first event
    // inserted becomes both head and tail.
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
    // StuntIter::Remove and CarHud::Alloc detach an event here. The queue
    // repairs both ends as needed and clears the event's links.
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
    // Appends an event to the queue. CarHud uses the tail for pending
    // events and for events returned to the free list.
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
    // Positions the iterator at queue->head when reverse is 0 or
    // queue->tail otherwise; CarHud and BetaCar::Reset pass 0.
    StuntIter(StuntQueue* queue, int reverse) {
        list = queue;
        if (!reverse) {
            Set(queue->head);
        } else {
            Set(queue->tail);
        }
    }
    // Tests for a current pending stunt even when the previous one was removed and returned to the pool.
    StuntEvent* Valid(void) { return cur; }
    // Advances to the saved next stunt, refreshes both links and reports whether a current stunt remains.
    int Next(void) {
        Set(next);
        return cur != 0;
    }
    // Saves both neighbors before the current stunt can be unlinked.
    // Next uses the saved link even after the event returns to the free list.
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
    // Returns the same event after unlinking so the HUD can recycle it before advancing the iterator.
    StuntEvent* Get(void) { return cur; }
    // Gives the HUD access to the queued event itself so ticking and reset change the pooled copy.
    StuntEvent* operator->(void) { return cur; }
    // Detaches the current stunt without advancing. The saved next pointer survives reuse of the removed slot.
    void Remove(void) { list->Unlink(cur); }

    StuntQueue* list;  // offset 0x0
    StuntEvent* cur;   // offset 0x4
    StuntEvent* next;  // offset 0x8
    // Previous link saved by Set; never read.
    StuntEvent* prev;  // offset 0xC
};

namespace {
class CarHud : public StuntFactory {
public:
    CarHud(int car, int acar);
    virtual ~CarHud(void);
    virtual StuntEvent* Alloc(void);
    f32 Advance(void);
    // Ends the stunts on show and returns the points to add: a finish banks the finished ones,
    // a crash throws away the running ones and returns 0 (the game's Wipe adds that 0.0f to the score).
    f32 EndStunts(bool crashed) {
        f32 add = 0.0f;
        if (!crashed && current) {
            add += current->points;
            free.PushBack(current);
            current = 0;
        }
        StuntIter it(&pending, 0);
        for (; it.Valid(); it.Next()) {
            if ((it->running != 0) == crashed) {
                if (!crashed && it->ready) {
                    add += it->points;
                }
                it.Remove();
                free.PushBack(it.Get());
            }
        }
        return add;
    }
    // The 16 StuntEvents that the free and pending queues are built from.
    StuntEvent pool[16];   // offset 0x4
    // Unused events; Alloc takes the head.
    StuntQueue free;       // offset 0x1244
    // Events handed out and waiting: running stunts and stopped ones not yet shown.
    StuntQueue pending;    // offset 0x124C
    // The finished stunt whose pop-up is on show, 0 for none; its points are added when it ends.
    StuntEvent* current;   // offset 0x1254
    // fcount.sfx after 0.2 s or on a multiplayer bonus change. ACAR gets no sound.
    GameSound* bonusSnd;       // offset 0x1258
    // cheerhit.sfx, played when a stunt of five stars becomes the pop-up; 0 for an 'ACAR'.
    GameSound* bigSnd;         // offset 0x125C
    // Set once the current popup passes 0.2 s, even if there is no bonus sound to play.
    u8 played;             // offset 0x1260
    u8 pad1261[0x1268 - 0x1261];
    // Car index for sound routing and the damage check. Damage holds back all but crash popups.
    s32 racer;             // offset 0x1268
};
}  // namespace

class StuntLine : public StuntDisplay {
public:
    // All 16 results rows are built with the list. Each results pass refills them from slot zero.
    StuntLine(void) {}
    // The list owns these rows and their inline strings. Refilling the results leaves the rows alive.
    virtual ~StuntLine(void) {}
    // Uses vsprintf without a size limit to format the line's 80-byte label buffer.
    virtual void Text0(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(label, fmt, ap);
        va_end(ap);
    }
    // Uses vsprintf without a size limit to format the line's 80-byte mid buffer.
    virtual void Text1(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(mid, fmt, ap);
        va_end(ap);
    }
    // Uses vsprintf without a size limit to format the line's 80-byte value buffer.
    virtual void Text2(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vsprintf(value, fmt, ap);
        va_end(ap);
    }
    // Results ignore fractional progress and show the formatted point total supplied through Text2.
    virtual void SetValue(f32 v) {}
    // Stores the stunt total, though the results animation reads the separately formatted score string.
    virtual void SetPoints(s32 v) { points = v; }
    // Ignores the type supplied during results collection. The row already has its display label.
    virtual void SetType(s32 t) {}
    // Unused results callback. Only live stunt popups receive a stop request.
    virtual void Stop(void) {}
    // Results accept every allocated row, so reaching the first rank need not mark this line ready.
    virtual void SetReady(u8 r) {}
    // The stunt's stats label (Text0), shown as a results line.
    char label[0x50];  // offset 0x4
    // Times the stunt was scored (Text1 "%d"); never read.
    char mid[0x50];    // offset 0x54
    // Total points as text with commas (Text2), shown beside label on the results.
    char value[0x50];  // offset 0xA4
    // Total points of the stunt (SetPoints); never read.
    s32 points;           // offset 0xF4
};

class StuntList : public StuntFactory {
public:
    // Deleting a car's results list destroys all 16 embedded rows, including those unused in the last pass.
    virtual ~StuntList(void) {}
    virtual StuntLine* Alloc(void);
    // The finish animation reads the populated rows in allocation order, then clears any unused labels and values.
    const StuntLine* Line(int i) const { return &lines.data[i]; }
    // Result lines of the stunts, emptied by BetaCar::Results and refilled through Alloc.
    FixedSimpleArray<StuntLine, 16> lines;  // offset 0x4
};



// Still in the race: not finished (state 3) and not knocked out.
static inline bool StillRacing(DState* state) {
    return state->mode != 3 && !state->impaired;
}




struct TexRef {
    // Drops one trigglow.tex reference per pickup. Only the last pickup also releases the shared models.
    ~TexRef(void) { gxForgetTexture(h); }
    // Texture handle, forgotten by the destructor.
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
    // Five shades; only c[0] and c[1] are read (DrawBig), and spin pickups draw without the colour.
    Color c[5];
};

inline void UseColor(const Color& c);

// A "?" morph trigger (a bubble) on the track, kept in BetaMaster::stars; the models are shared by all of them.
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
    // BetaMaster deletes its pickups at teardown. The last one releases the
    // shared texture and five models.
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
    void DrawModel(Color col, bool spin);
    void DrawQuestion(Color col);
    Palette* GetPalette(void);
    void Update(void);
    int Take(const CarBody* race_car);

    // Ground-snapped, deformed bound centre for effects and drawing. Spin pickups use hits, never the 5 m test.
    ValVec3 pos;            // offset 0x0
    // Action sequences picked by which: [0] is the node's own; [1] is set only for multi pickups (none).
    ActionSequence* objs[2];         // offset 0xC
    // Index into objs and offset into colors; only multi pickups toggle it, so it stays 0.
    s32 which;             // offset 0x14
    // Multi pickups only, which none is: seconds until which flips.
    f32 switchLeft;        // offset 0x18
    // "switch_time" (default 2 s) of multi pickups; never set here as none is multi.
    f32 switchTime;        // offset 0x1C
    // trigglow.tex, loaded and released with the pickup; nothing draws with it.
    TexRef tex;            // offset 0x20
    // The "bound" points' centre on the ground; only written.
    ValVec3 mid;            // offset 0x24
    // Ground hint used to snap mid; nothing else reads it.
    s16 track[2];          // offset 0x30
    // Retake wait (s): Take sets the reset time; falls with trigger_resets or off lap, >= a frame while not ready.
    f32 respawn;           // offset 0x34
    // Always kPickupSpin: the "type" value is read and then overwritten.
    s32 kind;              // offset 0x38
    // Green, red and blue palettes; GetPalette indexes kind + which, which is past the end for spin pickups.
    Palette colors[3];     // offset 0x3C
    // Read as colors[3] by GetPalette for spin pickups; never written, and the colour goes unused.
    u8 pad78[0x8C - 0x78];
    // Ten colours set by the constructor; nothing reads them.
    u32 glow[10];          // offset 0x8C
    // Spin trigger box on surface 1000. Uses bubble model bounds, with half.z corrected to hz after construction.
    BoxShape* vol;  // offset 0xB4
    // The box's matrix in the world (AddSolObj): Update moves and turns it, DrawModel draws with it.
    ValMatrix* solid_object;               // offset 0xB8
    // Heading of the racing line at the pickup; Update adds a 30 degree wobble to it.
    f32 angle;             // offset 0xBC
    // Object handle of the box; BetaMaster::b2Body matches a hit's event id against it.
    s32 object_handle;               // offset 0xC0
    // Per car: set by a box hit if the car is no ACAR, respawn and damage are 0 and !IsTutorialDone() (true only in a
    // tutorial, once its current challenge or the challenge list is done; 0 in other events); Take clears it.
    u8 hit[kRaceCarSlots];             // offset 0xC4
    // Gates the take effect and sound; drawing also needs respawn 0 and an active view car that is not an ACAR.
    u8 visible;            // offset 0xCC
    // The node's name; only written.
    const char* name;      // offset 0xD0
};
}

struct Puddle {
    // Copies the puddle position and radius and records whether the puddle came from a file.
    Puddle(const ValVec3* position, f32 rad, u8 fromFile) {
        pos.Set(*position);
        r = rad;
        from_file = fromFile;
    }
    // Centre of the puddle; the car test uses x and z only.
    ValVec3 pos;  // offset 0x0
    // Radius: a grounded car inside it, while its meter counts full, has its engine heat lowered.
    f32 r;   // offset 0xC
    // Unused: no puddle is made in the US (no puddles.val or water3d.val ships). 1 for puddles.val's, which
    // DrawGround draws; 0 for AddBetaRacePuddle's (waterpool).
    u8 from_file;  // offset 0x10
};

class Body;


extern f32 gAiMeterFillScale;
extern s32 gBetaTurboMode;

// What the race keeps about one car (0xC0, eight of them in BetaMaster).
class BetaCar {
public:
    void Update(SimpleArray<Pickup*>* stars, SimpleArray<Puddle*>* puddles);
    void DrawHud(ILayout* layout, int view) const;
    int IsMeterFull(void) const;
    void DrawResults(ILayout* layout, int view);
    void DrawOutOfTime(void);
    int Results(FinishAnimation* animation);
    void SetResultsView(FinishAnimation* animation);
    void DrawWinner(ILayout* layout) const;
    void Reset(void);
    // BetaMaster uses this on crashes and certain surface hits. It halves the
    // meter, resets the tracker and takes one boost, leaving at least one.
    void Wipe(void) {
        fullFlash = 0.0f;
        meter = 0.5f * meter;
        star = 0;
        score += hud->EndStunts(true);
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
    void Finish(const CarBody* race_car);

    s32 id;              // offset 0x0
    // 0 for an 'ACAR', else 1: IsMeterFull returns this as its answer and never looks at meter.
    s32 mode;            // offset 0x4
    // The car's stunt pop-ups and their sounds (CarHud), made by InitCar.
    CarHud* hud;         // offset 0x8
    // Stunt result lines, filled by meterObj for the finish animation.
    StuntList* stunts;   // offset 0xC
    // The car's stunt trackers (CreateTrackerArray): meter rate, stunt scoring, crashes and landings.
    Meter* meterObj;     // offset 0x10
    // Points from stunts and point tokens, rounded for results unless DNF. No US event enables the coin bonus.
    f32 score;           // offset 0x14
    // Shown score: rises at most 1000 * kFrameTime plus half the rest a frame; snaps to score if inactive after green.
    f32 shown;           // offset 0x18
    // Stunt meter 0 to 1, halved by Wipe; it only feeds meterSmooth (IsMeterFull goes by mode).
    f32 meter;           // offset 0x1C
    // meter smoothed by a tenth per frame; never read.
    f32 meterSmooth;     // offset 0x20
    // Saved best score, 0 if none; high_score_title needs a higher shown one, a passing grade, 2+ cars, no tutorial.
    s32 highScore;       // offset 0x24
    // Set if score differs from the previous shown value by more than epsilon, before stepping shown. Drives fade.
    u8 moving;           // offset 0x28
    // 0 to 1, rising while moving and falling otherwise; never read.
    f32 fade;            // offset 0x2C
    // Seconds the meter has counted full; past 3, with no pickups in the race, boosts grows every frame.
    f32 fullTime;        // offset 0x30
    // Boost count, 1 or more: each "?" taken adds one, Wipe takes one; read only for maxBoosts and flash[0].
    s32 boosts;          // offset 0x34
    // Highest boosts reached; never read.
    s32 maxBoosts;       // offset 0x38
    // Never raised. Both full tests use the same fixed car mode. Update counts down the value but no display reads it.
    f32 fullFlash;       // offset 0x3C
    // Message timers: [1] nice landing, [2] turbo jump, [3] thrown. Wipe sets [0], which nothing shows; [4] stays 0.
    f32 flash[5];        // offset 0x40
    // Accumulates time while rounded shown beats highScore. Drives the 2 Hz title pulse and resets only on Reset.
    f32 countUp;         // offset 0x54
    // Reset clears it. Update clears it again unless the inactive-car branch returns early. No reader.
    f32 f58;             // offset 0x58
    // Only zeroed by Reset; never read.
    f32 f5C;             // offset 0x5C
    // Only zeroed by Reset; never read.
    f32 f60;             // offset 0x60
    // Physics time the race time ran out or the car finished, -1 before; its one test changes nothing.
    f32 overtime;        // offset 0x64
    BetaMaster* master;  // offset 0x68
    // Results computed at finish or retirement and recomputed on inactive updates after the green flag.
    CarResult result;    // offset 0x6C
    // Sequence of the "?" taken this update. A non-null one starts forward at its pickup and is cleared that frame.
    ActionSequence* star;          // offset 0xA4
    // Turbo mode stays 3. Turbo enables a tracker crash on surface s until the first turbo crash.
    u8 crash_affects_meter;              // offset 0xA8
    // Allows Wipe on surface s. Mode 3 turbo suppresses it until the first turbo crash re-enables it.
    u8 crash_penalty_enabled;              // offset 0xA9
    // Stops meter filling; only b2Body in turbo mode 1 sets it, and the mode stays 3.
    u8 meter_fill_disabled;              // offset 0xAA
    // Set by b2Body (turbo, mode 3, surface 's'); cleared once turbo is off.
    u8 turbo_crash_seen;              // offset 0xAB
    // boing.sfx, played when a visible "?" pickup is taken; 0 for an 'ACAR'.
    GameSound* starSnd;      // offset 0xAC
    // counter.sfx, made for a player car; it is only ever stopped, never played.
    GameSound* fullSnd;      // offset 0xB0
    // zonetex.tex and zonetex4.tex, never drawn with, and in [2] the score-star icon texture DrawStunts draws with.
    s32 tex[3];          // offset 0xB4
};




// Turns coins on when the race event has "coin_file" (no shipped event does): starts the pickups and reads
// coin_value, each coin's worth.
inline Coins::Coins(void) {
    ValueNode* node;
    enabled = 0;
    node = GetRaceEventInfo()->node;
    if (node->Has("coin_file")) {
        InitPickups();
        obj = 0;
        value = node->GetInt("coin_value", 3);
        enabled = 1;
    }
}

// The race clock: time limit from the event, the finish timeout and the warning sounds.
namespace {
struct RaceTimer {
    // BetaMaster's race timer reads time_limit (default 300 s) and
    // finish_timeout, creates clocktick.sfx and timeout.sfx, and resets state.
    RaceTimer(void) {
        limit = GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("time_limit", 300.0f);
        limit0 = limit;
        finishTimeout = GetDifficultyFloat("finish_timeout");
        tick = CreateSound2D("clocktick.sfx", kSndClassCountdown);
        timeout = CreateSound2D("timeout.sfx", kSndClassCountdown);
        now = 0.0f;
        running = 0;
        StopSound(tick);
        StopSound(timeout);
        timeout_played = 0;
        limit = limit0;
    }
    // Releases the tick and timeout sounds when BetaMaster destroys its timer.
    ~RaceTimer(void) {
        if (tick) {
            delete tick;
        }
        if (timeout) {
            delete timeout;
        }
    }

    // Race clock in seconds, advanced a frame at a time while running.
    f32 now;            // offset 0x0
    // "finish_timeout" of the difficulty (30.99 with more than one player): the final countdown.
    f32 finishTimeout;  // offset 0x4
    // Race expires only past this time. Extend sets now plus finishTimeout only if outside the final countdown.
    f32 limit;          // offset 0x8
    // The limit as Start set it; Restart puts it back.
    f32 limit0;         // offset 0xC
    // Counts after green outside tutorials. Cleared when no unfinished player remains within time.
    u8 running;             // offset 0x10
    // clocktick.sfx, looped during the final countdown (the last finishTimeout of the clock).
    GameSound* tick;        // offset 0x14
    // timeout.sfx, played once when the clock runs out.
    GameSound* timeout;     // offset 0x18
    // 1 once timeout has been played; Restart clears it.
    u8 timeout_played;             // offset 0x1C

    // True below finishTimeout seconds left: 30 solo, 30.99 in multiplayer. Exactly that much does not count.
    int Finishing(void) const { return limit - now < finishTimeout; }
    // Outside tutorials and active racer views, the elapsed clock slides into place for 0.6 seconds before countdown.
    f32 FinishTimeout(void) const { return finishTimeout; }
    // In multiplayer's countdown, results state 2 sets a new finish to the limit minus whole seconds left plus 0.1.
    f32 Limit(void) const { return limit; }
    // Returns the time left until the current limit, clamped to zero once the timer reaches it.
    f32 Left(void) const {
        f32 l = limit - now;
        return MaxF(0.0f, l);
    }
    // At equality the tick may play. Past the limit it stops and the timeout sound plays once if loaded.
    int Expired(void) const { return now > limit; }
    // BetaMaster::Update sets the time left to the finish timeout here unless
    // less time remains. Only that shorter case returns zero.
    int Extend(void) {
        if (!Finishing()) {
            limit = now + finishTimeout;
            return 1;
        }
        return 0;
    }
};
}  // namespace


namespace {
// The stunt race mode.
class BetaMaster : public GameMode, public IRaceListener, public IHitListener, public IPickupListener {
public:
    BetaMaster(void);
    virtual ~BetaMaster(void);
    virtual void LoadOverlays(void);
    virtual void UnloadOverlays(void);
    void LoadTuning(void);
    void LoadInfo(void);
    int LoadTriggers(void);
    void LoadEventTriggers(void);
    void LoadPuddles(void);
    virtual void Load(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual int GetOverlayFlags(int p);
    virtual void OnCarHitVolume(CarBody* race_car, int type, void* other);
    virtual void OnCarCrash(CarBody* race_car);
    virtual void OnCarContact(CarBody* race_car, CarBody* other_race_car, const ValVec3* p, const ValVec3* hit);
    virtual void OnCarFinish(CarBody* race_car, int i);
    virtual int HandleKey(int p, int key);
    virtual void DrawGround(void);
    // The effects pass walks pickups from either trigger source in load order before testing visibility and cooldown.
    Pickup* Star(int i) const { return stars.data[i]; }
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
    virtual void FillResults(RaceStandings* results);
    virtual int IsDone(void) const;
    virtual CSubTaskMgr* CreateDeityTaskMgr(void);
    virtual int UsesStuckTimer(void);
    virtual void RespawnCarNearPlace(int car_index, int place);
    virtual void DrawModels(void);
    virtual void Init(void);
    virtual void End(void);
    virtual void Start(void);
    virtual void Restart(void);
    virtual void Step(void);
    virtual void Added(SurfBody* unused_body);
    virtual void Removed(SurfBody* unused_body);
    virtual void Hit(SurfBody* event, int car, const RVec3* unused_impulse);
    void b2Body(SurfBody* event, int car);
    void InitCar(int i);  // One car's HUD/stunt/texture setup (inline, its locals number after a1's)
    virtual void Added(Body* body);
    virtual void Removed(Body* unused_body);
    virtual void Hit(Body* body, int car);
    virtual void Impulse(Body* unused_body, const RVec3* unused_point);
    // Maps each physics body to its own stunt and finish record, including the other car in a contact.
    BetaCar* CarFor(CarBody* race_car) { return &cars[race_car->index]; }
    // The finish screen is done only when every player animation has
    // reached state 4. An empty player list also counts as done.
    int AllDone(int n) const {
        int i;
        for (i = 0; i < n; i++) {
            if (anims[i].state != 4) {
                return 0;
            }
        }
        return 1;
    }
    // DrawEffects and IsDone count a car as active only while it is still racing
    // and the timer has not passed its limit.
    virtual int IsCarActive(int car) const {
        DState* state = GetDeityCar(car)->State();
        int r = 0;
        if (StillRacing(state) && !(timer.now > timer.limit)) {
            r = 1;
        }
        return r;
    }

    // gPhysicsTime at which the clock jumps to 30 s left (early_finish_t); only demo_eves.val sets it, so it stays -1.
    f32 skipAt;                      // offset 0x10
    // The race's "?" pickups (from trigger entries of a trigger file or the event), deleted with the master.
    FixedSimpleArray<Pickup*, 0x80> stars;  // offset 0x14
    // Always empty in the US: no puddles.val ships, and no water pool (no water3d.val) calls AddBetaRacePuddle.
    FixedSimpleArray<Puddle*, 0x40> puddles;  // offset 0x220
    // Tokens made from added bodies that have a "points" key.
    FixedSimpleArray<Token*, 0x20> pointTokens;  // offset 0x32C
    // Tokens made from added bodies that have an "invincibility" key (and no "points").
    FixedSimpleArray<Token*, 0x20> invTokens;  // offset 0x3B8
    // Plays pickup_coin.sfx on a qualifying point-token hit above 0.5 points, independently of the disabled coin bonus.
    GameSound* coinSnd;                  // offset 0x444
    // pickup_star.sfx, played to the car that takes an invincibility token.
    GameSound* starSnd;                  // offset 0x448
    // prerace.sfx, played 8 s before the green flag, only with one player, outside tutorials and replays.
    GameSound* preraceSnd;               // offset 0x44C
    // Set once the green flag is under 8 s away, even if the sound is skipped; Reset clears it.
    u8 prerace_started;                         // offset 0x450
    // Finish animations of the two players.
    FinishAnimation anims[2];        // offset 0x454
    RaceTimer timer;                 // offset 0x8D4
    Coins coins;                     // offset 0x8F4
    // Makes DrawOverlay draw the times page; only ever set to 0.
    u8 show_times_page;                         // offset 0x9E0
    BetaCar cars[kRaceCarSlots];                 // offset 0x9E4
    // Number of cars Start set up (gCarBodyCount).
    s32 nCars;                       // offset 0xFE4
};
}

// ---------------------------------------------------------------------------------------------------
// The stunt column, the stunt pop-up, and the score stars of a car's HUD (shared by the race HUD
// and the replay overlay).

class LocString;

struct StuntKind {
    // Stunt type (kStunt...) this entry matches.
    s32 type;          // offset 0x0
    // Word in the layout names: the "<name>_star" art and "stunt_<name>" text.
    const char* name;  // offset 0x4
    // 0 in all six entries; never read.
    s32 x8;            // offset 0x8
    // Matches one of six stunt kinds for the pending row and for the completed stars' starting position.
    int Is(s32 t) const { return type == t; }
};


struct StuntCIter {
    // DrawStunts starts at the head of the pending queue. Reverse iteration starts at the tail.
    StuntCIter(StuntQueue* queue, int reverse) {
        list = queue;
        if (!reverse) {
            Set(queue->head);
        } else {
            Set(queue->tail);
        }
    }
    // Lets drawing inspect queued stunt progress and kind without advancing or removing the event.
    StuntEvent* operator->(void) { return cur; }
    // Moves to the saved next stunt, refreshes both links and returns whether the new current event exists.
    int Next(void) {
        Set(next);
        return cur != 0;
    }
    // Keeps the current stunt and its neighbors together as the HUD walks
    // the pending queue. A null event clears all three pointers.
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
    // Ends the pending star pass at the last link. A scoring result can still draw when the queue is empty.
    StuntEvent* Valid(void) { return cur; }

    // Queue given to the constructor; never read.
    StuntQueue* list;  // offset 0x0
    StuntEvent* cur;   // offset 0x4
    StuntEvent* next;  // offset 0x8
    // Previous link saved by Set; never read.
    StuntEvent* prev;  // offset 0xC
};

// Only a whole pending star within float epsilon gets drawn. Both car modes bypass the meter comparison.
inline int NearEq(f32 a, f32 b) { return (f32)__fabs(a - b) <= FLT_EPSILON; }
// The meter (it gates the "?" pickups) counts as full in mode 1, never in mode 0, otherwise when it reads 1.
inline int BetaCar::IsMeterFull(void) const { return mode == 0 ? 0 : mode == 1 ? 1 : NearEq(meter, 1.0f); }
// Reads alpha. The super label keeps each endpoint's opacity and the expanding stars fade toward transparent.
inline u8 ColR(u32 color) { return color >> 24; }
// Reads blue. The super label takes zero blue from the accent and expanding stars keep their own blue.
inline u8 ColA(u32 color) { return color; }
// Reads green. The super label takes zero green from the accent and expanding stars keep their own green.
inline u8 ColB(u32 color) { return color >> 8; }
// Reads red. The super label takes 0xC1 from the accent and expanding stars keep their own red.
inline u8 ColG(u32 color) { return color >> 16; }


ILayout* gBetaLayout;
ILayout* gBetaLayout2Player;
ILayout* gBetaMultiLayout;
ILayout* gBetaResultsLayout;
ILayout* gBetaResultsLayout2Player;
f32 hispeedThresh;  // high-speed threshold
GTextFont* gBetaDigitFont;
s32 gSpinTriggerModel = NoModel();  // the spin-trigger model, loaded on first use
s32 gPickupsAlive;  // pickups alive


namespace {
// Draws a car's stunt HUD: for the first pending stunt of each kind worth more than 0.5, its "stunt_<kind>" text and a
// star per whole point (translucent while the racer slot camera is on); for the stunt being scored, its text between
// hi_score_target and big_hi_score_target and its stars flying to hi_score_stars and then to score_star_art.
inline void DrawStunts(const BetaCar* beta_car, ILayout* layout, int view) {
    int i;
    s32 tx = beta_car->tex[2];
    int pal;
    StuntEvent* cur;
    CarHud* car_hud = beta_car->hud;
    layout->FindGart("stunt_column_info");
    static LocString sAir("Stunt:AIR");
    static LocString sOffroad("Stunt:OFFROAD");
    static LocString sDrift("Stunt:DRIFT");
    static LocString sTree("Stunt:TREE_RUN");
    static LocString sTurboTree("Stunt:TURBO_TREE_RUN");
    static LocString sRing("Stunt:RING");
    static LocString s360("Stunt:360");
    static const StuntKind kinds[6] = {
        {kStuntAir, "air", 0}, {kStuntOffroad, "off", 0}, {kStuntDrift, "drift", 0},
        {kStuntTreeRun, "tree", 0}, {kStuntRing, "ring", 0}, {kStunt360, "360", 0},
    };
    pal = IsCameraRacerSlotActive(view);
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
                            s.ScaleAroundCenter(LerpRange(0.0f, 1.0f, 3.0f, 1.0f, f));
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
    // Round the stunt value and outline the text at five stars or more
    cur = car_hud->current;
    if (cur) {
        f32 now = GetWorldTime();
        f32 age = (now - cur->GetStart()) * (GetPhysicsSpeedMode() == kPhysicsSlowMotion ? GetSlowMotionScale() : 1.0f);
        f32 fadeIn = LerpRange(0.5f, 1.1f, 0.0f, 1.0f, age);
        f32 fadeOut = LerpRange(1.1f, 1.25f, 0.0f, 1.0f, age);
        s32 n = RoundToNearestInt(cur->Value());
        if (cur->Points() > 0) {
            f32 a = Clamp(fadeIn, 0.0f, 1.0f);
            f32 sc = LerpRange(0.0f, 1.0f, 1.0f, 1.5f, a);
            const char* names[3] = {"hi_score_target", "big_hi_score_target",
                                    n >= 5 ? cur->GetText0() : cur->GetText1()};
            ArtElem* stars;
            if (n >= 5) {
                f32 p = LerpRange(0.0f, 1.1f, 0.0f, 1.0f, age);
                u32 c0 = PackRgba(0xFF, 0xC1, 0, 0);
                SetOutlineColor(PackRgba(0xFF, 0xFF, 0xFF, 0xFF));
                if (p < 0.3f) {
                    TextElem* t;
                    p = LerpRange(0.0f, 0.3f, 0.0f, 1.0f, p);
                    t = layout->Find("hi_score_target");
                    if (t) {
                        TextElem te = *t;
                        f32 al;
                        te.scale = LerpRange(0.0f, 1.0f, 3.0f * te.scale, te.scale, p);
                        al = Lerp(0.0f, 1.0f, p);
                        te.color = PackRgba(255.0f * al, ColG(c0), ColB(c0), ColA(c0));
                        DrawTextElementf(&te, "%s", cur->GetText0());
                    }
                } else {
                    TextElem* t1;
                    TextElem* t2;
                    p = LerpRange(0.8f, 1.0f, 0.0f, 1.0f, p);
                    t1 = layout->Find(names[0]);
                    t2 = layout->Find(names[1]);
                    if (t1 && t2) {
                        TextElem e1 = *t1;
                        TextElem e2 = *t2;
                        e1.color = PackRgba(ColR(e1.color), ColG(c0), ColB(c0), ColA(c0));
                        e2.color = PackRgba(ColR(e2.color), ColG(c0), ColB(c0), ColA(c0));
                        e1.DrawBlendedElement(&e2, p, "%s", names[2]);
                    }
                }
                SetDefaultOutlineColor();
            } else {
                TextElem* t1 = layout->Find(names[0]);
                TextElem* t2 = layout->Find(names[1]);
                if (t1 && t2) {
                    t1->DrawBlendedElement(t2, a, "%s", names[2]);
                }
            }
            // Start at the stunt icon if present and close the gaps between stars on the way to the counter
            stars = layout->FindArt("hi_score_stars");
            if (stars) {
                ArtElem st;
                if (NearZero(fadeOut)) {
                    f32 p = LerpRange(0.0f, 0.2f, 0.0f, 1.0f, age);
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
                        st.w = sc * Lerp(s2.w, st.w, p);
                        st.h = sc * Lerp(s2.h, st.h, p);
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
                        f32 sc2 = LerpRange(0.0f, 1.0f, 1.5f, 1.0f, fadeOut);
                        ArtElem s3 = *stars;
                        st = *sa;
                        st.w = sc2 * Lerp(s3.w, st.w, fadeOut);
                        st.h = sc2 * Lerp(s3.h, st.h, fadeOut);
                        s3.pos.x = s3.pos.x - st.w * n / 2.0f;
                        s3.pos.y = s3.pos.y - 0.5f * st.h;
                        SetV2(st.pos, LerpV2(s3.pos, st.pos, fadeOut));
                    }
                }
                ArtElem base = st;
                u32 col = layout->Find("star_color_1")->color;
                int i;
                for (i = 0; i < n; i++) {
                    DrawArtElem(&base, col, tx);
                    if (n >= 5) {
                        f32 r = LerpRange(0.0f, 0.7f, 0.0f, 1.0f, fadeIn);
                        ArtElem b2 = base;
                        f32 red;
                        u32 c2;
                        b2.ScaleAroundCenter(1.0f + 6.0f * r);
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
    DrawLayoutArtByName(layout, "stunts_art", "excite_artset", 6);
}
}  // namespace

// The game's data keeps this label after the name table.
namespace {
static char kCleanRaceName[] = "Clean Race";
}  // namespace

// Fills the results strings (place, bonus, base and total score, time left, grades, stunt rows; the bonus counts up
// over 1 s) and steps the finish animation: it starts with the bonus or no-bonus sound, signal 0 starts the count,
// signal 1 pauses until go, signal 2 stops it. Returns 1 until it stops, or 0 with no animation.
int FinishAnimation::Update(const CarResult* result, const StuntList* stunts, s32 coins) {
    const StuntLine* stunt_line;
    int i;
    s32 place_bonus;
    s32 shown;
    if (!anim) {
        return 0;
    }
    s32 finish_place = result->place;
    SafeSprintf(place.s, sizeof(place.s), "%d", finish_place);
    suffix.Set(GetOrdinalSuffix(finish_place));
    if (GetPhysPlayerCount() == 1) {
        char buf[0x32];
        SafeSprintf(buf, sizeof(buf), "ResultsOverlay:FINISH_BONUS_%d", result->place);
        title.Set(GetLocalizedString(buf));
    } else {
        title.Set(GetLocalizedString("ResultsOverlay:WINNING_BONUS"));
    }
    // Format placement, animated finish-bonus tally, base/total scores, grades, and stunt breakdown rows.
    place_bonus = result->bonus;
    shown = 0;
    if (place_bonus && bonusStart > 0.0f) {
        f32 clockNow = gPhysicsTime;
        f32 t = Ramp(clockNow - bonusStart, 0.0f, 1.0f);
        shown = Lerp(0.0f, 0.5f + place_bonus, t);
    }
    FormatIntegerBuffer(bonus.s, sizeof(bonus.s), shown);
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
    if (result->grade != -1) {
        grade2.Set(GetGradeDisplayName(result->grade));
    } else {
        grade2.Set("");
    }
    for (i = 0; i < stunts->lines.count; i++) {
        stunt_line = stunts->Line(i);
        stuntLabel[i].Set(stunt_line->label);
        stuntValue[i].Set(stunt_line->value);
    }
    for (; i < ARRAY_COUNT(stuntLabel); i++) {
        SafeStrCopy(stuntLabel[i].s, "", sizeof(stuntLabel[i].s));
        SafeStrCopy(stuntValue[i].s, "", sizeof(stuntValue[i].s));
    }
    // Pause the finish overlay after the bonus animation and wait for go before playing the exit.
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

// Records the race clock and place for BetaCar::Retire and BetaCar::Finish,
// then computes the result with a zero-based place index.
void CarResult::Finish(const BetaCar* beta_car) {
    s32 finish_place;
    clock = beta_car->master->timer.now;
    finish_place = GetRaceCarRec(beta_car->id)->src->State()->place;
    place = finish_place;
    table.index = finish_place - 1;
    Compute(beta_car);
}

// Works out the car's score (0 when dnf), place bonus, total, time left and grade. With one player the bonus is
// place_bonus.val's for its place; with more, only first place gets one: multi_base plus multi_rate times SinceFinish.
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

// Race-clock time past the finishTime SetFinish noted: 0 before one is noted, and never negative. Compute's multiplayer
// bonus and DrawBonusStar use it.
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

// Moves the stunt pop-ups on and returns the points of one that just ended.
inline f32 CarHud::Advance(void) {
    StuntIter it(&pending, 0);
    while (it.Valid()) {
        it->Tick();
        if (!it->IsRunning()) {
            if (it->IsReady()) {
                it->SetValue(Floor(it->Value()));
                if (!current) {
                    if (NearZero(GetRaceCarRec(racer)->Damage()) || it->Type() == kStuntCrash) {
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

// BetaCar calls this each update. It returns zero: coins are off (see top).
// If enabled for an active car, it would add the type 1 count times coin_value to the car total, return that gain
// and light one of four flash slots per coin in rotation.
inline s32 Coins::Collect(int id) {
    if (enabled) {
        CoinCar* car = &cars[id];
        if (car->active) {
            PickupCounts f = CollectPickups(id);
            for (int i = 0; i < 4; i++) {
                if (car->flash[i] > 0.0f) {
                    car->flash[i] -= kFrameTime;
                }
            }
            const s32 count = f.n[1];
            s32 gain = count * value;
            car->count += gain;
            for (int i = 0; i < count; i++) {
                car->flash[car->next] = 0.6f;
                car->next = (car->next + 1) % 4;
            }
            return gain;
        }
    }
    return 0;
}

// Sends effect `id` at a point, with the car's speed.
static inline void SpawnEffect(const ValVec3& pos, const CarBody* car, int id) {
    Spawn ev;
    ev.pos = pos;
    ev.vel.Set(car->vel);
    ev.slot = car->hint[0];
    ev.id = id;
    AppendPhysEvent(10, &ev, sizeof(ev));
}

// Whether the car takes this pickup now: a spin trigger it has driven through, or any other within 5 metres.
inline int Pickup::Take(const CarBody* race_car) {
    if (kind == kPickupSpin) {
        if (FAbs(respawn) <= FLT_EPSILON) {
            int index = race_car->index;
            if (hit[index]) {
                if (visible) {
                    SpawnEffect(pos, race_car, 0x97);
                }
                respawn = ActSeqGetResetTime(objs[which]);
                hit[index] = 0;
                return 1;
            }
        }
        return 0;
    }
    if (FAbs(respawn) <= FLT_EPSILON && PSVECSquareDistance(&race_car->mtx.pos, &pos) < 25.0f) {
        respawn = ActSeqGetResetTime(objs[which]);
        return 1;
    }
    return 0;
}

// Steps a car: adds coin and finished-stunt points, moves the shown score toward it; after the green flag an inactive
// car only works out its result. Else, unless going the wrong way (deity flag 4), the trackers rate stunts (Rate); any
// truck but an 'ACAR' ("full" meter) takes a "?" it drove through; then popup requests (hints 2-4, which TryShowPopup
// refuses: it starts only 7 and 8), drive boost, turbo flags.
void BetaCar::Update(SimpleArray<Pickup*>* stars, SimpleArray<Puddle*>* puddles) {
    f32 add;
    int boosting;
    int over;
    CarBody* race_car;
    ValVec3 lastPos;
    f32 cur = MaxF(shown, 0.0f);
    s32 gain = master->coins.Collect(id);
    add = hud->Advance();
    score += add + gain;
    // Flag whether the displayed score still needs to tick toward the actual score.
    f32 previousShown = shown;
    int m = !(FAbs(score - previousShown) <= FLT_EPSILON);
    moving = m;
    flash[0] = MaxF(flash[0] - kFrameTime, 0.0f);
    flash[1] = MaxF(flash[1] - kFrameTime, 0.0f);
    flash[2] = MaxF(flash[2] - kFrameTime, 0.0f);
    flash[3] = MaxF(flash[3] - kFrameTime, 0.0f);
    flash[4] = MaxF(flash[4] - kFrameTime, 0.0f);
    if (moving) {
        f32 t = (4.0f / kFramesPerSecond) + fade;
        fade = MinF(1.0f, t);
    } else {
        f32 t = fade - (4.0f / kFramesPerSecond);
        fade = MaxF(0.0f, t);
    }
    f32 d = score - shown;
    if (d > 1000.0f * kFrameTime) {
        d = 1000.0f * kFrameTime + 0.5f * (d - 1000.0f * kFrameTime);
    }
    shown += d;
    if (Round(shown) > highScore) {
        countUp += kFrameTime;
    }
    StopSound(fullSnd);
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
    // Going the wrong way (deity flag 4) resets the trackers and stops them rating stunts (and the meter filling)
    int wasFull = IsMeterFull();
    boosting = 0;
    if (GetDeityCarByIndex(id)->State()->flags & 4) {
        meterObj->Start(race_car);
        meterObj->Reset();
        boosting = 1;
    }
    meterObj->SetActive(!meter_fill_disabled && !boosting);
    if (!boosting && !meter_fill_disabled) {
        f32 k = (u32)race_car->type == 'ACAR' ? gAiMeterFillScale : 1.0f;
        f32 rate = meterObj->Rate(race_car);
        rate *= k;
        meter = MinF(1.0f, meter + 0.0004f * rate);
    }
    meterSmooth += 0.1f * (meter - meterSmooth);
    // Decay the full-meter flash timer toward zero.
    fullFlash = 0.0f > (fullFlash - kFrameTime) ? 0.0f : (fullFlash - kFrameTime);
    if (IsMeterFull()) {
        int j;
        int busy;
        int i;
        if (!wasFull) {
            if (race_car->def.type == kCarPlayer) {
                TryShowPopup(2, 1);
            }
            fullFlash = 2.0f;
        }
        fullTime += kFrameTime;
        busy = stars->count != 0;
        if (fullTime > 3.0f && !busy) {
            boosts++;
            meter = 0.0f;
            meterSmooth = 0.0f;
            maxBoosts = MaxI(boosts, maxBoosts);
        }
        for (j = 0; j < puddles->count; j++) {
            Puddle* puddle = puddles->data[j];
            const RVec3& pos = race_car->mtx.pos;
            if (Sq(pos.x - puddle->pos.x) + Sq(pos.z - puddle->pos.z) < Sq(puddle->r) ? race_car->groundedWheels > 0 : 0) {
                f32 v = race_car->engineHeat - 0.1f;
                race_car->engineHeat = MaxF(0.0f, v);
            }
        }
        for (i = 0; i < stars->count; i++) {
            Pickup* pickup = stars->data[i];
            if (pickup->Take(race_car)) {
                if (pickup->visible) {
                    if (starSnd) {
                        starSnd->Play();
                    }
                }
                lastPos.Set(pickup->pos);
                star = pickup->objs[pickup->which];
                meter = 0.0f;
                TutorialEvent(4, id, 0);
            }
        }
    } else {
        fullTime = 0.0f;
    }
    if (star) {
        if (race_car->def.type == kCarPlayer) {
            TryShowPopup(3, 1);
        }
        StartActionSequenceWithRumble(star, 1, 1, &lastPos);
        AwardBetaCar(id, kAwardStarSequence, *(f32*)&star);
        star = 0;
        boosts++;
        maxBoosts = MaxI(boosts, maxBoosts);
    }
    if (GetDeityCarByIndex(id)->State()->mode == 0 && race_car->def.type == kCarPlayer &&
        race_car->speed > Mph(100.0f)) {
        TryShowPopup(4, 1);
    }
    f58 = 0.0f;
    SetPlayerBoostFlag(id, meterObj->AirRanked());
    f32 v = 0.0f;
    if (meterObj->Pending(&v)) {
        race_car->StartDriveBoost(v);
    }
    // Turbo mode 3 routes a crash to the meter only until turbo_crash_seen is set
    int turbo = race_car->IsTurboOn();
    if (gBetaTurboMode < 0 || gBetaTurboMode >= 4) {
        gBetaTurboMode = 0;
    }
    crash_affects_meter = 0;
    crash_penalty_enabled = 1;
    if (turbo) {
        if (gBetaTurboMode == 3 && !turbo_crash_seen) {
            crash_affects_meter = 1;
            crash_penalty_enabled = 0;
        } else if (gBetaTurboMode == 1 || gBetaTurboMode == 2) {
            crash_affects_meter = 1;
            crash_penalty_enabled = 0;
        } else if (gBetaTurboMode == 0) {
            crash_penalty_enabled = 0;
        }
    } else {
        meter_fill_disabled = 0;
        turbo_crash_seen = 0;
    }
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

namespace {

// Draws the "bonanza" coin title and count. For each of the car's coin flashes it draws one star per point of the
// coin's value, flying from star_0 through star_1 to star_2 over the flash's 0.6 s.
inline void DrawBonanza(BetaMaster* master, int id) {
    Coins* coins = &master->coins;
    if (!coins->enabled || !coins->obj) {
        return;
    }
    CoinCar* car = &coins->cars[id];
    if (!car->active) {
        return;
    }
    char buf[0x14];
    DrawText(coins->obj, "bonanza_title");
    FormatIntegerBuffer(buf, sizeof(buf), car->count);
    DrawLayoutTextF(coins->obj, "bonanza_score", buf);
    GartElem* start_star = coins->obj->FindGart("star_0");
    GartElem* mid_star = coins->obj->FindGart("star_1");
    GartElem* end_star = coins->obj->FindGart("star_2");
    for (int k = 0; k < ARRAY_COUNT(car->flash); k++) {
        if (car->flash[k] > -FLT_EPSILON) {
            f32 u = 1.0f - car->flash[k] / 0.6f;
            f32 stage_times[4] = {0.0f, 0.166f, 0.416f, 1.0f};
            int seg = 0;
            f32 t = 0.0f;
            int j = 0;
            for (seg = 0; seg < 3; seg++) {
                if (stage_times[seg] - FLT_EPSILON < u && stage_times[seg + 1] > u) {
                    break;
                }
            }
            t = LerpRange(stage_times[seg], stage_times[seg + 1], 0.0f, 1.0f, u);
            GartElem star_elem;
            f32 w = start_star->w;
            switch (seg) {
            case 0:
                star_elem = *start_star;
                break;
            case 1:
                star_elem = *start_star;
                star_elem.pos.x = Lerp(start_star->pos.x, mid_star->pos.x, 2.0f * Ease(0.5f + 0.5f * t) - 1.0f);
                star_elem.pos.y = Lerp(start_star->pos.y, mid_star->pos.y, t);
                break;
            case 2:
                star_elem = *end_star;
                star_elem.pos.x = Lerp(mid_star->pos.x, end_star->pos.x, 2.0f * Ease(0.5f * t));
                star_elem.pos.y = Lerp(mid_star->pos.y, end_star->pos.y, t);
                w = Lerp(w, 0.0f, t);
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

// Draws a car's race HUD: high_score_title once the shown score beats the saved high score at a passing grade, the
// score and the stunts; with the racer slot camera on, only the boost gauge (and the finish timer with 2+ players);
// otherwise the finish timer, bonanza coins, landing messages and, outside tutorials, the time and lap HUD.
void BetaCar::DrawHud(ILayout* layout, int view) const {
    CarBody* race_car = GetRaceCarRec(id);
    DState* info = race_car->src->State();
    IdealFollower* ideal = race_car->src->Ideal();
    int out = (info->flags >> 2) & 1;
    s32 pts = Round(shown);
    int grade = FindGradeForScore(pts);
    int pal;
    if (!IsTutorialTaskActive() && gCarBodyCount > 1 && pts > highScore && grade <= GetPassingGrade() && grade >= 0) {
        TextElem* t = layout->Find("high_score_title");
        if (t) {
            f32 phase = 2.0f * M_PI * countUp / 0.5f;
            TextElem e = *t;
            e.color = LerpPackedColor(0xFFFFFF00, 0xFF00FF00, 0.5f + 0.5f * (f32)sin(phase));
            DrawTextElemDefault(&e);
        }
    }
    if (!IsTutorialTaskActive()) {
        DrawScoreOverlays(id, pts);
    }
    f32 lapLen = GetCenterLineLength();
    f32 base = ideal->travel;
    f32 d = (info->lap - 1) * lapLen;
    d += base;
    f32 y = MaxF(d, 0.0f);
    f32 x = GetTotalLaps();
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
                f32 left = MaxF(0.0f, master->timer.limit - master->timer.now);
                f32 k =
                    LerpRange(1.0f, 0.8f, 0.0f, 1.0f, (f32)fmod(left, 1.0)); // flash over the last 0.2 of each second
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
    DrawBonanza(master, id);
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
            if (!(FAbs(flash[3]) <= FLT_EPSILON)) {
                a = flash[3];
                s = sThrown.Get();
            } else if (!(FAbs(flash[2]) <= FLT_EPSILON)) {
                a = flash[2];
                s = sTurbo.Get();
            } else if (!(FAbs(flash[1]) <= FLT_EPSILON)) {
                a = flash[1];
                s = sNice.Get();
            } else if (!(FAbs(flash[4]) <= FLT_EPSILON)) {
                a = flash[4];
                s = sSpin.Get();
            }
            if (s) {
                e.color |= (int)(255.0f * Clamp(a / 0.5f, 0.0f, 1.0f)) << 24;
                DrawTextElementf(&e, s);
            }
        }
    }
    if (IsTutorialTaskActive()) {
        return;
    }
    // The elapsed-time display moves toward the finish timer over the 0.6 s before the countdown.
    f32 lo = 0.6f + master->timer.FinishTimeout();
    f32 k = Lerp(0.0f, 1.0f, Clamp((master->timer.Left() - lo) / (master->timer.FinishTimeout() - lo), 0.0f, 1.0f));
    f32 limit = master->timer.limit;
    f32 elapsed =
        limit - MaxF(0.0f, master->timer.limit - master->timer.now);
    int art;
    TextElem* text_elem;
    TextElem* finish_timer;
    TextElem* time_limit;
    art = TimeArtIndex();
    DrawLayoutArtByName(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, "time_limit_art", "excite_artset",
                        art);
    time_limit = layout->Find("time_limit");
    if (time_limit) {
        FormatTimeDisplay(time_limit, limit);
    }
    DrawLayoutArtByName(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, "stop_watch_art",
                        "stop_watch_artset", 0);
    text_elem = layout->Find("time_counter");
    finish_timer = layout->Find("finish_timer");
    if (text_elem && finish_timer && !master->timer.Finishing()) {
        TextElem e;
        e.InterpolateElement(text_elem, finish_timer, k);
        FormatTimeDisplay(&e, elapsed);
    }
    DrawLapTitleOverlay(id);
}

// Draws the replay's stunt list before the score. Active cars show
// the rounded running value and other cars show their final total.
void BetaCar::DrawResults(ILayout* layout, int view) {
    s32 pts = Round(shown);
    DrawStunts(this, layout, view);
    if (master->IsCarActive(id)) {
        DrawScoreOverlays(id, pts);
    } else {
        DrawScoreOverlays(id, result.total);
    }
}

// Draws the out-of-time overlay only when the car's result is marked DNF.
void BetaCar::DrawOutOfTime(void) {
    if (result.dnf) {
        DrawOutOfTimeOverlay();
    }
}

// Resets stunts->lines.count, fills stunts from meterObj, and returns animation->Update with the car's coin count.
int BetaCar::Results(FinishAnimation* animation) {
    stunts->lines.count = 0;
    meterObj->Fill(stunts);
    Coins* coins = &master->coins;
    return animation->Update(&result, stunts, coins->Count(id));
}

// For a car that did not DNF, draws the finish animation: scaled 1.5 at (8.5, 39) with 2 players, else with no
// transform.
void BetaCar::SetResultsView(FinishAnimation* animation) {
    GetWorldTime();
    if (!result.dnf) {
        if (GetNumPlayers() == 2) {
            ArtAnimManager* anim_manager = animation->anim;
            ArtXform anim_xform;
            anim_xform.scale = 1.5f;
            anim_xform.pos.x = 8.5f;
            anim_xform.pos.y = 39.0f;
            anim_xform.pos.z = 0.0f;
            if (anim_manager) {
                anim_manager->Draw(&anim_xform);
            }
        } else if (animation->anim) {
            animation->anim->Draw(0);
        }
        if (overtime >= 0.0f) {
            return;
        }
    }
}

// Picks the best of master's nCars cars, by highest result.total and then lowest result.place, and draws the
// layout's "winner" text if it is this car, else "loser". (BetaMaster::DrawClosure calls it.)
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


// With 1 s or more left on master->timer, draws "star_art" on a 1 s loop: fading in at "bonus_star_start_<n>", then
// moving to "bonus_star_end_<n>". (BetaMaster::DrawPlayerClosure calls it.)
void BetaCar::DrawBonusStar(ILayout* layout, int n) {
    f32 left = master->timer.Left();
    if (!(left < 1.0f)) {
        char buf[100];
        GartElem* from_star;
        GartElem* to_star;
        f32 t;
        SafeSprintf(buf, sizeof(buf), "bonus_star_start_%d", n);
        from_star = layout->FindGart(buf);
        SafeSprintf(buf, sizeof(buf), "bonus_star_end_%d", n);
        to_star = layout->FindGart(buf);
        t = result.SinceFinish(this);
        if (from_star && to_star) {
            GartElem star_elem;
            f32 phase = fmod(t, 1.0);
            if (phase < 0.5f) {
                star_elem = *from_star;
                star_elem.color = LerpPackedColor(star_elem.color & 0xFFFFFF, star_elem.color,
                                                  LerpRange(0.0f, 0.25f, 0.0f, 1.0f, phase));
            } else {
                f32 f = 2.0f * phase - 1.0f;
                f32 q = f * f;
                f32 s = 1.0f - Sq(1.0f - f);
                star_elem = *from_star;
                star_elem.pos.x = Lerp(from_star->pos.x, to_star->pos.x, s);
                star_elem.pos.y = Lerp(from_star->pos.y, to_star->pos.y, q);
                star_elem.w = Lerp(from_star->w, to_star->w, q);
                star_elem.h = Lerp(from_star->h, to_star->h, q);
                star_elem.color = LerpPackedColor(from_star->color, to_star->color, f);
            }
            DrawLayoutArtPart(layout, &star_elem, "star_art", 0);
        }
    }
}

// Retirement marks the result DNF before Finish. The awards system ignores
// the elapsed time because Retire passes zero for valid.
void BetaCar::Retire(void) {
    f32 left;
    result.dnf = 1;
    result.Finish(this);
    left = master->timer.Left();
    RecordAwardRaceTime(id, 0, master->timer.limit - left);
}

// OnCarFinish's step: banks the car's finished stunts, works out its result and, unless a DNF, gives it to the awards.
void BetaCar::Finish(const CarBody* race_car) {
    meterObj->Stop(race_car);
    score += hud->EndStunts(false);
    overtime = gPhysicsTime;
    result.Finish(this);
    if (!result.dnf) {
        s32 total = result.total;
        s32 grade = result.grade;
        f32 left;
        DebugPrint("betarace: car %d finished at %d points", id, total);
        PushRaceScoreAndGrade(id, total, grade);
        left = master->timer.Left();
        RecordAwardRaceTime(id, 1, master->timer.limit - left);
    }
}

BetaMaster* gBetaMaster;
extern ILayout* gBetaLayout;
extern ILayout* gBetaLayout2Player;
extern ILayout* gBetaMultiLayout;
extern ILayout* gBetaResultsLayout;
extern ILayout* gBetaResultsLayout2Player;
extern GTextFont* gBetaDigitFont;

// Sets gBetaMaster, loads the five layouts, joins the physics, car and race listeners, makes the three sounds and
// gBetaDigitFont, then calls OnBetaMasterInit and InitRings.
inline BetaMaster::BetaMaster(void) {
    gBetaMaster = this;
    gBetaLayout = LoadOverlayLayout("betalyt.val");
    gBetaLayout2Player = LoadOverlayLayout("betalyt_2.val");
    gBetaMultiLayout = LoadOverlayLayout(IsWidescreen() ? "beta_multi_fs_ws.val" : "beta_multi_fs.val");
    gBetaResultsLayout = LoadOverlayLayout("betares.val");
    gBetaResultsLayout2Player = LoadOverlayLayout("betares_2.val");
    show_times_page = 0;
    nCars = 0;
    AddPhysicsListener(this);
    AddCarListener(this);
    AddRaceListener(this);
    coinSnd = CreateSound2D("pickup_coin.sfx", kSndClassCountdown);
    starSnd = CreateSound2D("pickup_star.sfx", kSndClassCountdown);
    preraceSnd = CreateSound2D("prerace.sfx", kSndClassCountdown);
    prerace_started = 0;
    gBetaDigitFont = gTextGetFont("digiface.gtx");
    OnBetaMasterInit();
    InitRings();
}


// Creates the Excite race controller and registers it for physics, surface hits and pickup events.
GameMode* CreateBetaMaster(const RaceSetup*) { return new ("betamaster") BetaMaster; }


// When gBetaMaster exists, passes v and kind to car id's meterObj->Award, first setting flash[3], flash[1] or
// flash[2] to 1.5 for a terrain launch, a good landing or a jump boost (a good landing also calls TryShowPopup(1, 1)
// for a kCarPlayer car, which shows nothing: TryShowPopup starts only 7 and 8).
void AwardBetaCar(int id, int kind, f32 v) {
    BetaMaster* master = gBetaMaster;
    if (master) {
        BetaCar* beta_car = &master->cars[id];
        if (beta_car) {
            f32 amount = v;
            switch (kind) {
            case kAwardTerrainLaunch:
                beta_car->flash[3] = 1.5f;
                break;
            case kAwardGoodLanding:
                beta_car->flash[1] = 1.5f;
                if (GetRaceCarRec(id)->def.type == kCarPlayer) {
                    TryShowPopup(1, 1);
                }
                break;
            case kAwardJumpBoost:
                beta_car->flash[2] = 1.5f;
                break;
            case kAwardBoostAreaJump:
            case kAwardBadLanding:
            case kAwardStarSequence:
            case kAwardCrashScore:
            case kAwardRings:
            case kAwardAirSpins:
            case kAwardAirSpinProgress:
                break;
            }
            beta_car->meterObj->Award(amount, GetRaceCarRec(id), kind);
        }
    }
}

// During turbo, PreStep requests stunt reentry when no tracker reports a total: only CloseCallTracker's can be
// nonzero, its flag for a tree hit in turbo.
// The test also returns zero without a master.
s32 GetBetaMeterTotal(int id) {
    BetaMaster* master = gBetaMaster;
    if (master) {
        return master->cars[id].meterObj->Total();
    }
    return 0;
}

// Unused: its one caller, the WaterPool constructor, needs water3d.val, which does not ship. When gBetaMaster is set,
// appends a puddle with from_file cleared.
void AddBetaRacePuddle(const ValVec3* pos, f32 radius) {
    BetaMaster* master = gBetaMaster;
    if (master) {
        master->puddles.Push(new ("puddle") Puddle(pos, radius, 0));
    }
}

// Unused popup 3 draw hook. TryShowPopup rejects the request because it only lets ids 7 and 8 reach StartPopup.
void DrawBetaPopupStub(int, int, int) {}

extern f32 gBetaTimeLimitScale;

// The game's data keeps this track name before the lap-limit strings.
namespace {
static char kHomeTrack[] = "scotland";
}  // namespace

// Returns the event's time limit at difficulty: the node's override for it if it has one, else gBetaTimeLimitScale *
// lap_time * laps rounded up to a multiple of 15 (or "time_limit", 300, if the track table does not load).
f32 CalculateTimeLimit(int event, int difficulty) {
    char buf[0x104];
    EventInfo* event_info;
    Track* t;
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

// Frees what the mode holds (font, layouts, sounds, each car's meter, HUD and textures, "?" pickups, puddles, tokens),
// leaves the listeners, clears gBetaMaster, then calls OnBetaMasterShutdown and ShutdownRings.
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
    for (int i = 0; i < stars.count; i++) {
        delete stars[i];
    }
    for (int i = 0; i < puddles.count; i++) {
        delete puddles[i];
    }
    for (int i = 0; i < pointTokens.count; i++) {
        delete pointTokens[i];
    }
    for (int i = 0; i < invTokens.count; i++) {
        delete invTokens[i];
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
    OnBetaMasterShutdown();
    ShutdownRings();
}



// Creates one finish animation.
inline void FinishAnimation::Create(void) {
    anim = new ("artanim_man") ArtAnimManager(2);
    Setup();
}

// InitRaceOverlays creates both finish animations here, then loads the coins layout.
inline void BetaMaster::LoadOverlays(void) {
    int i;
    for (i = 0; i < ARRAY_COUNT(anims); i++) {
        anims[i].Create();
    }
    coins.obj = LoadOverlayLayout("bonanza.val");
}

// Adds a_beta_finish.val to the animation manager with its bindings (the place_bonus, grade and total_score signals,
// the results strings, background_box and difficulty_level), fills the strings with sample values and makes the
// pr_score, pr_score_nobonus and pr_transition sounds.
inline void FinishAnimation::Setup(void) {
    bool multi = GetPhysPlayerCount() > 1;
    int ws = IsWidescreen();
    int i;
    ValueBinding table[40] = {
        MakeIntCmd("place_bonus", &signal[0]),
        MakeIntCmd("grade", &signal[1]),
        MakeIntCmd("total_score", &signal[2]),
        // Bind the place and suffix to just one layout. The other three pairs get empty strings.
        CreateCommandWithText("place", !multi && !ws ? place.Get() : ""),
        CreateCommandWithText("place_suffix", !multi && !ws ? suffix.Get() : ""),
        CreateCommandWithText("place_ws", !multi && ws ? place.Get() : ""),
        CreateCommandWithText("place_suffix_ws", !multi && ws ? suffix.Get() : ""),
        CreateCommandWithText("place_mp", multi && !ws ? place.Get() : ""),
        CreateCommandWithText("place_suffix_mp", multi && !ws ? suffix.Get() : ""),
        CreateCommandWithText("place_ws_mp", multi && ws ? place.Get() : ""),
        CreateCommandWithText("place_suffix_ws_mp", multi && ws ? suffix.Get() : ""),
        CreateCommandWithText("place_bonus", bonus.Get()),
        CreateCommandWithText("total_score_no_bonus", base.Get()),
        CreateCommandWithText("total_score", total.Get()),
        CreateCommandWithText("grade_no_bonus", grade.Get()),
        CreateCommandWithText("grade", multi ? "" : grade2.Get()),
        CreateCommandWithText("grade_title", multi ? "" : GetLocalizedString("ResultsOverlay:GRADE")),
        CreateCommandWithText("stunt_label_1", stuntLabel[0].Get()),
        CreateCommandWithText("stunt_value_1", stuntValue[0].Get()),
        CreateCommandWithText("stunt_label_2", stuntLabel[1].Get()),
        CreateCommandWithText("stunt_value_2", stuntValue[1].Get()),
        CreateCommandWithText("stunt_label_3", stuntLabel[2].Get()),
        CreateCommandWithText("stunt_value_3", stuntValue[2].Get()),
        CreateCommandWithText("stunt_label_4", stuntLabel[3].Get()),
        CreateCommandWithText("stunt_value_4", stuntValue[3].Get()),
        CreateCommandWithText("stunt_label_5", stuntLabel[4].Get()),
        CreateCommandWithText("stunt_value_5", stuntValue[4].Get()),
        CreateCommandWithText("stunt_label_6", stuntLabel[5].Get()),
        CreateCommandWithText("stunt_value_6", stuntValue[5].Get()),
        CreateCommandWithText("stunt_label_7", stuntLabel[6].Get()),
        CreateCommandWithText("stunt_value_7", stuntValue[6].Get()),
        CreateCommandWithText("stunt_label_8", stuntLabel[7].Get()),
        CreateCommandWithText("stunt_value_8", stuntValue[7].Get()),
        CreateCommandWithText("stunt_label_9", stuntLabel[8].Get()),
        CreateCommandWithText("stunt_value_9", stuntValue[8].Get()),
        CreateCommandWithText("time_bonus_value", count.Get()),
        CreateCommandWithText("finish_bonus_label", title.Get()),
        MakeModelNameCmd("background_box", multi ? "pr_box1_mp.mod" : "pr_box1.mod"),
        MakeModelIntCmd("difficulty_level", &difficulty_level),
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
    animArg = anim->Add("a_beta_finish.val", table);
    bonusSnd = CreateSound2D("pr_score.sfx", kSndClassCountdown);
    noBonusSnd = CreateSound2D("pr_score_nobonus.sfx", kSndClassCountdown);
    transitionSnd = CreateSound2D("pr_transition.sfx", kSndClassCountdown);
}

class Trigger;

extern f32 hispeedThresh;  // high-speed threshold
extern f32 scoreFactor;  // score factor


// ShutdownRaceOverlays deletes the coins layout, then releases finish
// animations 1 and 0 in that order.
inline void BetaMaster::UnloadOverlays(void) {
    int i;
    SafeDelete(coins.obj);
    for (i = 1; i >= 0; i--) {
        anims[i].Release();
    }
}

// Reads the speed threshold and the score factor from the "betarace" table.
inline void BetaMaster::LoadTuning(void) {
    TableRef ref("betarace", "info");
    ValueNode* const n = ref.node;
    if (n) {
        hispeedThresh = Mph(n->GetFloat("hispeed_thresh", 130.0f));
        scoreFactor = n->GetFloat("score_factor", 1.0f);
        DebugPrint("betarace: score_factor = %1.2f", scoreFactor);
    }
}

// Sets the default speed threshold, then loads the tuning.
inline void BetaMaster::LoadInfo(void) {
    hispeedThresh = Mph(130.0f);
    LoadTuning();
}

// Loads the pickups of the event's trigger file that fit the difficulty. Returns 0 when there is no such file.
inline int BetaMaster::LoadTriggers(void) {
    ValueTable* triggerFile =
        TryLoadValueTable(GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("trigger_file", "triggers.val"));
    if (triggerFile) {
        ValueNode* n;
        for (int triggerIndex = 0; (n = triggerFile->GetChild(triggerIndex)) != 0; triggerIndex++) {
            int d = GetDifficultyLevel();
            int node_difficulty =
                n->Has("difficulty_level") ? GetDifficultyLevelIndex(n->GetValue("difficulty_level")) : d;
            if (node_difficulty == d) {
                stars.Push(new ("trigger") Pickup(n));
            }
        }
        FreeValueTable(triggerFile);
        return 1;
    }
    return 0;
}

// Loads the pickups written in the event itself.
inline void BetaMaster::LoadEventTriggers(void) {
    ValueNode* ev = GetEvent(GetPhysicsRaceOpts()->event)->node;
    ValueNode* n;
    for (int fallbackIndex = 0; (n = ev->GetChildAt(fallbackIndex)) != 0; fallbackIndex++) {
        if (n->Has("bound0")) {
            Pickup* pickup = new ("trigger") Pickup(n);
            stars.Push(pickup);
        }
    }
}

// Loads the puddles: the circle around each bound's points.
inline void BetaMaster::LoadPuddles(void) {
    ValueTable* puddleFile = TryLoadValueTable("puddles.val");
    if (puddleFile) {
        ValueNode* n;
        for (int puddleIndex = 0; (n = puddleFile->GetChild(puddleIndex)) != 0; puddleIndex++) {
            V2 pts[32];
            char buf[0x20];
            ValVec3 pos;
            V2C d;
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
                pts[k] = n->GetPoint(buf);
                c.x += pts[k].x;
                c.y += pts[k].y;
            }
            ScaleVector2f(&c, &c, 1.0f / k);
            maxd = 0.0f;
            for (j = 0; j < k; j++) {
                d.Set(pts[j].x - c.x, pts[j].y - c.y);
                maxd = MaxF(maxd, Len2(d.x, d.y));
            }
            r = sqrt(maxd);
            f32 z = c.y;
            h = GetGroundHeightNoHint(c.x, z);
            pos.x = c.x;
            pos.y = h;
            pos.z = z;
            puddles.Push(new ("puddle") Puddle(&pos, r, 1));
        }
        FreeValueTable(puddleFile);
    }
}

// LoadArenaMaster tries event triggers if the trigger file fails to load.
// Both paths try to load puddles.
inline void BetaMaster::Load(void) {
    LoadInfo();
    if (!LoadTriggers()) {
        LoadEventTriggers();
    }
    LoadPuddles();
}


// Remaps the image of each of model's elements to tex for model instance id (LoadPickupModels uses it).
static inline void RemapModelTexture(const char* model, int id, const char* tex) {
    ModelInfo* info = LoadModelInfo(model);
    Remap remap;
    memset(&remap, 0, sizeof(remap));
    SafeStrCopy(remap.to, tex, 16);
    remap.inst = id;
    for (int i = 0; i < info->nElems; i++) {
        SafeStrCopy(remap.from, GetImageRefName(&info->elems[i]), 16);
        AddModelRemaps(&remap, 1);
    }
    ReleaseModelInfo(info);
}

// Loads the models and zdraw.tex that the pickups share (Pickup's constructor calls it when no pickup is alive).
static inline void LoadPickupModels(void) {
    const char* bar = "morphbar.mod";
    const char* ring = "morphring1.mod";
    const char* qst = "morphqst.mod";
    RemapModelTexture(bar, 1, "sat.tex");
    RemapModelTexture(ring, 1, "sat.tex");
    RemapModelTexture(qst, 1, "sat.tex");
    gSpinTriggerModel = mrModelLoad(ring, 1, 0);
    gMorphBarModel = mrModelLoad(bar, 0, 0);
    gMorphQstModel = mrModelLoad(qst, 0, 0);
    gPickupBubbleModel = mrModelLoad("morph_bubble.mod", 0, 0);
    gPickupQuestionModel = mrModelLoad("morph_qmark.mod", 0, 0);
    gPickupZDrawTexture = LoadTextureByName("zdraw.tex", 0);
}

// Builds a "?" trigger from node: trigglow.tex, the node's action sequence and "visible"; "type" is read but kind is
// then set to kPickupSpin. Sits on the ground at the centre of the "boundN" points, with a "spinvol" solid box sized
// from morph_bubble.mod (the first pickup loads it); keeps the racing line's heading in angle for Update to turn it by.
inline Pickup::Pickup(ValueNode* node) {
    V2 c;
    V2 dir;
    V2 fwd;
    char buf[0x20];
    int k;
    IdealFollower* trk;
    tex.h = LoadTextureByName("trigglow.tex", 0);
    name = node->GetName();
    objs[0] = LoadActionSequence(node->GetName());
    const char* types = "bank\0jump\0misc\0spin\0multi";
    kind = GetEnumOr(node, "type", types, 2);
    visible = node->GetBool("visible", 1);
    kind = kPickupSpin;
    if (kind == kPickupMulti) {
        if (node->Has("second_actseq")) {
            objs[1] = LoadActionSequence(node->GetValue("second_actseq"));
        } else {
            DebugPrint(
                "!! Warning: Morph trigger %s is marked as a 'multi' trigger, but has no \"second_actseq\" value!",
                node->GetName());
            objs[1] = objs[0];
        }
        switchTime = node->GetFloat("switch_time", 2.0f);
    }
    if (gPickupsAlive++ == 0) {
        LoadPickupModels();
    }
    // pos and mid snap to ground at the mean of the bound points. Only pos.y goes to AddGroundHeightDeform.
    c.x = 0.0f;
    c.y = 0.0f;
    for (k = 0;;) {
        sprintf(buf, "bound%d", k);
        if (!node->Has(buf)) {
            break;
        }
        k++;
        ValPoint p = node->GetPoint(buf);
        c.x += p.x;
        c.y += p.y;
    }
    c.x *= 1.0f / k;
    pos.x = c.x;
    c.y *= 1.0f / k;
    pos.z = c.y;
    pos.y = 0.0f;
    SnapToGround(&pos);
    AddGroundHeightDeform(pos.x, pos.z, &pos.y, 1);
    FromGround(&mid, &c);
    ResetGroundHint(track);
    SnapToGroundWithHint(track, &mid);
    angle = 0.0f;
    colors[0].c[0] = 0xFF00FF00;
    colors[0].c[1] = 0xFF64FF64;
    colors[0].c[2] = 0x6000FF00;
    colors[0].c[3] = 0x6064FF64;
    colors[0].c[4] = 0xFF00D200;
    colors[1].c[0] = 0xFFFF0000;
    colors[1].c[1] = 0xFFFF6464;
    colors[1].c[2] = 0x60FF0000;
    colors[1].c[3] = 0x60FF6464;
    colors[1].c[4] = 0xFFD20000;
    colors[2].c[0] = 0xFF0000FF;
    colors[2].c[1] = 0xFF6464FF;
    colors[2].c[2] = 0x600000FF;
    colors[2].c[3] = 0x606464FF;
    colors[2].c[4] = 0xFF0000D2;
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
    // Derive the pickup heading from the racing line but leave the trigger box axes unrotated
    trk = GetUtilCenterline();
    if (kind == kPickupSpin) {
        f32 box[6];
        ValMatrix m;
        ValVec3 cr;
        f32 hx;
        f32 hz;
        f32 hy;
        GetModelBox(gPickupBubbleModel, box);
        m.Identity();
        m.pos = pos;
        V2C xz(pos.x, pos.z);
        const ILPos& ts = LocateOnRacingLine(trk, &xz);
        IdealPoint* s0 = ts.seg;
        f32 len;
        dir.x = s0->dir.x + ts.t * (s0->next->dir.x - s0->dir.x);
        dir.y = Lerp(s0->dir.y, s0->next->dir.y, ts.t);
        len = sqrt(Len2(dir.x, dir.y));
        dir.x *= 1.0f / len;
        dir.y *= 1.0f / len;
        fwd.x = m.rot.z.x;
        fwd.y = m.rot.z.z;
        ValVec3 b;
        ValVec3 a;
        FromGround(&a, &dir);
        FromGround(&b, &fwd);
        PSVECCrossProduct(&b, &a, &cr);
        bool ccw = cr.y > 0.0f;
        if (ccw) {
            angle = acos(Dot2D(dir.x, dir.y, fwd.x, fwd.y));
        } else {
            angle = -(f32)acos(Dot2D(dir.x, dir.y, fwd.x, fwd.y));
        }
        hx = 1.0f + 1.5f * (box[1] - box[0]) / 2.0f;
        hz = 1.0f + 1.5f * (box[5] - box[4]) / 2.0f;
        hy = 1.0f + (box[3] - box[2]);
        // Collision trigger box surrounding the spinning pickup.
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

// Resets the coins and pickups (when coins are on), the rings and the pre-race sound; ResetMasterState calls it.
inline void BetaMaster::Reset(void) {
    OnBetaMasterReset();
    if (coins.enabled) {
        memset(coins.cars, 0, sizeof(coins.cars));
        DisablePickupGroups(1);
        ResetPickups();
    }
    ResetRingSystem();
    StopSound(preraceSnd);
    prerace_started = 0;
}



extern f32 gSpinTriggerWobbleSpeed;  // spin trigger wobble speed


// Marks the token active and shows it at its saved position. Only invincibility tokens pass the relaunch test.
static inline void LaunchToken(Token* token) {
    token->active = 1;
    token->Show();
}

// Spins a live token in place. A taken invincibility token (the only kind whose Ready() is 1) is launched again once
// `start` has passed.
static inline void UpdateToken(Token* token) {
    if (token->active) {
        ValMatrix frame;
        f32 angle;
        f32 c;
        f32 s;
        frame.Identity();
        frame.pos.x = token->pos.x;
        frame.pos.y = token->pos.y;
        frame.pos.z = token->pos.z;
        angle = BumpAngle(M_PI, gPhysicsTime);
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
        LaunchToken(token);
    }
}

// Each race update turns the "?" bubble back and forth. Its wait to reappear counts down if the bubble can
// reset or the leading player's lap is outside the terrain change's active laps. Until the change can start,
// at least one tick remains on the wait, so the bubble cannot appear or be taken.
// Unused: a bubble could alternate between two changes, but the game gives each bubble just one.
inline void Pickup::Update(void) {
    if (solid_object) {
        ValMatrix* body = solid_object;
        f32 ang;
        f32 w;
        f32 time = gPhysicsTime;
        w = (f32)sin(2.0f * M_PI * (f32)fmod(gSpinTriggerWobbleSpeed * time, 1.0));
        w *= DegToRad(30.0f);
        ang = w + this->angle;
        body->pos.x = this->pos.x;
        body->pos.y = this->pos.y;
        body->pos.z = this->pos.z;
        solid_object->rot.SetRotY(ang);
    }
    if (ActSeqTriggerResets(objs[which]) || ActSeqOutsideActiveLaps(objs[which])) {
        f32 object_frame = respawn - kFrameTime;
        if (0.0f > object_frame) {
            object_frame = 0.0f;
        }
        respawn = object_frame;
    }
    if (!ActSeqCanStart(objs[which])) {
        f32 object_frame = respawn;
        respawn = MaxF(object_frame, kFrameTime);
    }
    if (kind == kPickupMulti) {
        switchLeft -= kFrameTime;
        if (switchLeft < 0.0f) {
            which = 1 - which;
            switchLeft = switchTime;
        }
    }
}

// Steps the stunt race each frame: the "?" pickups, the pre-race sound 8 s before the green flag and the clock at it,
// each car (retired when out of time; ring stunts scored; a finished player's results, whose pause in split screen
// cuts the clock to 31 s), the tokens, then the clock (stopped when no player is racing) and its sounds.
inline void BetaMaster::Update(void) {
    int found;
    f32 lead;
    for (int i = 0; i < stars.count; i++) {
        stars[i]->Update();
    }
    found = 0;
    // Start pre-race audio during the lead-in and start the race timer at the green flag outside tutorials.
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
    // Check timeouts, enable pickups, award ring bonuses and advance player finish overlays.
    for (int i = 0; i < gCarBodyCount; i++) {
        BetaCar* beta_car = &cars[i];
        beta_car->Update(&stars, &puddles);
        if (!IsCarFinished(i)) {
            int over = timer.now > timer.limit;
            if (over) {
                if (!beta_car->result.dnf) {
                    beta_car->Retire();
                }
            } else if (GetRaceCarRec(i)->def.type == kCarPlayer) {
                s32 n;
                found = 1;
                if (FindGradeForScore((s32)beta_car->score) == 0 && coins.enabled) {
                    EnablePickupGroups(1);
                    coins.cars[i].active = 1;
                }
                if (GetNumPlayers() == 1) {
                    OnBetaMasterUpdatePlayerCar(GetRaceCarRec(i));
                }
                n = CountPlayerRingEffects(i);
                if (n > 0) {
                    AwardBetaCar(i, kAwardRings, n);
                }
            }
        } else if (GetRaceCarRec(i)->def.type == kCarPlayer) {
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
                            f32 left = timer.Left();
                            beta_car->result.SetFinish(timer.Limit() - (Floor(left) - 0.1f));
                        }
                    }
                }
            }
        }
    }
    for (int k = 0; k < pointTokens.count; k++) {
        UpdateToken(pointTokens[k]);
    }
    for (int k = 0; k < invTokens.count; k++) {
        UpdateToken(invTokens[k]);
    }
    if (skipAt > 0.0f && gPhysicsTime > skipAt) {
        timer.running = 1;
        timer.now = timer.limit - 30.0f;
        skipAt = -1.0f;
    }
    if (!found) {
        timer.running = 0;
        StopSound(timer.tick);
    }
    // Advance the race countdown clock, play tick/timeout audio, and update the turtle catchup state.
    if (timer.running) {
        timer.now += kFrameTime;
        if (timer.Expired()) {
            StopSound(timer.tick);
            if (timer.timeout && !timer.timeout_played) {
                timer.timeout->Play();
                timer.timeout_played = 1;
            }
        } else if (timer.tick && timer.Finishing() && !timer.tick->playing) {
            timer.tick->PlayLoop();
        }
    }
    if (found) {
        f32 left = timer.limit - timer.now;
        CheckTurtleEnabled(MaxF(0.0f, left));
    }
}

// An active tutorial uses its own overlay flags. Otherwise the player
// count selects the flags and bit 0x40 is cleared.
inline int BetaMaster::GetOverlayFlags(int p) {
    int f;
    if (IsTutorialTaskActive()) {
        return 0x5608;
    }
    f = GetPhysPlayerCount() > 1 ? 0x160B : 0x564B;
    f &= ~0x40;
    return f;
}

// Forwards a type 1003 volume hit from ResolveShapeContact to the meter
// if the race car has a BetaCar.
inline void BetaMaster::OnCarHitVolume(CarBody* race_car, int type, void* other) {
    if (type == 1003) {
        BetaCar* beta_car = CarFor(race_car);
        if (beta_car) {
            beta_car->meterObj->Bump(race_car, type, other);
        }
    }
}

// Calls Wipe on the BetaCar for race_car when CarFor returns non-null.
inline void BetaMaster::OnCarCrash(CarBody* race_car) {
    BetaCar* beta_car = CarFor(race_car);
    if (beta_car) {
        beta_car->Wipe();
    }
}

// Scores a car-to-car contact: each car's meterObj->Hit gets PSVECMag(hit) and the other car's index; when both
// are kCarPlayer only one does, race_car if it is faster, else other_race_car. (HandleCarContact calls it.)
inline void BetaMaster::OnCarContact(CarBody* race_car, CarBody* other_race_car, const ValVec3* p, const ValVec3* hit) {
    f32 mag = PSVECMag(hit);
    int fa = 1;
    int fb = 1;
    if (race_car->def.type == kCarPlayer && other_race_car->def.type == kCarPlayer) {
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

// A car has finished (deity calls it as the car completes its last lap; the tutorial too): BetaCar::Finish records
// its result, and with coins on the car stops collecting them. idx is not used.
inline void BetaMaster::OnCarFinish(CarBody* race_car, int idx) {
    BetaCar* beta_car = CarFor(race_car);
    if (beta_car) {
        beta_car->Finish(race_car);
    }
    int i = race_car->index;
    if (coins.enabled) {
        coins.cars[i].active = 0;
    }
}

// On 'X' once CanContinue: ends each view's finish animation (state 4) when there are several views or its car is a
// DNF, else lets one waiting in state 2 go on. Returns 0 (HandleMasterKey calls it).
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


// Draws a red upright line at each puddle from puddles.val, not AddBetaRacePuddle's (DrawRaceGroundMarkings calls it).
inline void BetaMaster::DrawGround(void) {
    int car = GetViewCar(GetCurrentViewIndex());
    BetaCar* beta_car = &cars[car];
    if (beta_car) {
        // Tests the meter but discards the result. The puddle draw below does not depend on it.
        int on = beta_car->IsMeterFull();
    }
    u32 col = kRed;
    for (int i = 0; i < puddles.count; i++) {
        Puddle* puddle = puddles[i];
        if (puddle->from_file) {
            ValVec3 endpoints[2] = {puddle->pos, puddle->pos};
            endpoints[0].y -= 0.75f;
            endpoints[1].y += 0.75f;
            DrawLineSegment(&endpoints[0], &endpoints[1], col, puddle->r);
        }
    }
}


// ---------------------------------------------------------------------------------------------------
// Drawing the morph triggers. Every one is a spin trigger: a question mark in a bubble (DrawSpin). The
// multi kind's turning question mark and the other kinds' ring gadget never draw; morphbar.mod is never drawn.

f32 GetPickupColorPulse(void);

inline Color LerpColor(Color a, Color b, f32 t);
inline void DrawMorph(const RVec3& pos, int tex, int realClock);
inline void DrawSpin(const RVec3& pos, const ValMatrix* src);


// Draws a visible pickup while the player's meter is full.
inline void BetaMaster::DrawBig(Pickup* pickup, int on) {
    if (NearZero(pickup->respawn) && on && pickup->visible) {
        pickup->Draw(LerpColor(pickup->GetPalette()->c[1], pickup->GetPalette()->c[0], GetPickupColorPulse()));
    }
}

// Draws the current view's effects: while its car is still active and its meter full, each pickup in stars with visible
// set that is not respawning (DrawBig); then the ring sets (UpdateRingSet). DrawArenaEffects calls it.
inline void BetaMaster::DrawEffects(void) {
    int car = GetViewCar(GetCurrentViewIndex());
    if (IsCarActive(car)) {
        BetaCar* beta_car = &cars[car];
        if (beta_car) {
            int on = beta_car->IsMeterFull();
            for (int i = 0; i < stars.count; i++) {
                DrawBig(Star(i), on);
            }
        }
    }
    OnBetaMasterDrawEffects();
    UpdateRingSet();
}

// The bubble models (spinning question mark or morph gadget) share one drawing helper.
inline void Pickup::DrawModel(Color col, bool spin) {
    if (spin) {
        UseColor(col);
        DrawSpin(RVec3(pos.x, pos.y, pos.z), solid_object);
    } else {
        DrawMorph(RVec3(pos.x, 1.25f + pos.y, pos.z), 0, 0);
    }
}

// Unused: a trigger that alternates between two actions would turn its question mark (morphqst.mod)
// once every two seconds of game time. The game sets every course trigger here to the spin type.
// A spin trigger instead draws morph_qmark.mod in a bubble while the truck in view is active with a
// full meter and the trigger is visible and ready to collect.
inline void Pickup::DrawQuestion(Color col) {
    Color old_ambient = SetRenderAmbientColor(col);
    int old_light = SetRenderLightColor(0);
    RVec3 at;
    at = RVec3(pos.x, 1.25f + pos.y, pos.z);
    f32 angle = 2.0f * M_PI * (f32)fmod(0.5f * GetWorldTime(), 1.0);
    ValMatrix m;
    m.pos = at;
    m.rot.SetRotY(angle);
    DrawWholeModel(gMorphQstModel, &m);
    SetRenderLightColor(old_light);
    SetRenderAmbientColor(old_ambient);
}

// Draws the pickup: a spin trigger with DrawSpin (UseColor is empty, so col is unused), a multi one as the turning
// question mark and others as the morph gadget, both lit by col. The constructor makes every pickup a spin trigger.
inline void Pickup::Draw(Color col) {
    if (kind == kPickupSpin) {
        DrawModel(col, true);
    } else if (kind == kPickupMulti) {
        DrawQuestion(col);
    } else {
        int old_light;
        Color old_ambient = SetRenderAmbientColor(col);
        old_light = SetRenderLightColor(0);
        DrawModel(col, false);
        SetRenderLightColor(old_light);
        SetRenderAmbientColor(old_ambient);
    }
}


// The morph gadget: two rings turning against each other, each step 0.75 times smaller.
inline void DrawMorph(const RVec3& pos, int tex, int realClock) {
    ValVec3 p;
    Mat3 sc;
    ValMatrix b;
    ValMatrix a;
    Mat3 q;
    f32 t;
    f32 a1;
    f32 a2;
    f32 s;
    s32* ring;
    p.Set(pos.x, pos.y, pos.z);
    t = realClock ? 0.001f * GetMilliseconds() : GetWorldTime();
    a1 = 2.0f * M_PI * (f32)fmod(1.5f * t, 1.0);
    a2 = 2.0f * M_PI * (f32)fmod(0.5f * t, 1.0);
    ring = &gSpinTriggerModel;
    s = 0.75f;
    sc.SetScale(s);
    b.pos = p;
    a.pos = p;
    b.rot.SetRotY(a1);
    a.rot.SetRotY(a2);
    if (tex) {
        DrawModelWithTexture(*ring, &a, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &a);
    }
    Mat3Mul(&b.rot, &b.rot, &sc);
    if (tex) {
        DrawModelWithTexture(*ring, &b, gPickupZDrawTexture);
    } else {
        DrawWholeModel(*ring, &b);
    }
    b.rot.SetRotX(a1);
    a.rot.SetRotX(a2);
    s *= 0.75f;
    sc.SetScale(s);
    Mat3Mul(&a.rot, &a.rot, &sc);
    s *= 0.75f;
    sc.SetScale(s);
    Mat3Mul(&b.rot, &b.rot, &sc);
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
    // The Y quarter turn reuses the scaled X pair, bringing the scales to 0.75^6 and 0.75^8.
    q.SetRotY(M_PI / 2.0f);
    Mat3Mul(&b.rot, &b.rot, &q);
    Mat3Mul(&a.rot, &a.rot, &q);
    s *= 0.75f;
    sc.SetScale(s);
    Mat3Mul(&a.rot, &a.rot, &sc);
    s *= 0.75f;
    sc.SetScale(s);
    Mat3Mul(&b.rot, &b.rot, &sc);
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

// Scales all three basis vectors of the matrix in place by the same factor.
static inline void ScaleRot(Mat3* m, f32 s) {
    ScaleVector(&m->x, m->x, s);
    ScaleVector(&m->y, m->y, s);
    ScaleVector(&m->z, m->z, s);
}

// Draws gPickupBubbleModel at src and gPickupQuestionModel at src turned about its own box centre, both with the
// x axis negated when GetWorldRaceOpts()->flags & 2; pos is not read. (Pickup::DrawModel calls it.)
inline void DrawSpin(const RVec3& pos, const ValMatrix* src) {
    ValMatrix a;
    ValMatrix b;
    f32 box[6];
    GetCameraMatrix();
    a = *src;
    b = a;
    GetModelBox(gPickupQuestionModel, box);
    // Center the question-mark pickup model within its bounding box.
    const f32 halfz = (box[5] - box[4]) / 2.0f;
    const f32 deltay = box[3] - box[2];
    ValV3 c(box[0] + (box[1] - box[0]) / 2.0f, box[2] + deltay / 2.0f, box[4] + halfz);
    ValVec3 n;
    ScaleVector(&n, c, -1.0f);
    MulVecM(&n, &n, &b.rot);
    f32 lift = 0.0f;
    AddVec3(&b.pos, b.pos, n);
    AddVec3(&b.pos, b.pos, c);
    b.pos.y += lift;
    a.pos.y += lift;
    // Scale both pickup display rotations by 1 (this changes nothing, like the lift of 0 above).
    f32 rotationScale = 1.0f;
    ScaleRot(&b.rot, rotationScale);
    ScaleRot(&a.rot, rotationScale);
    if (GetWorldRaceOpts()->flags & 2) {
        a.rot.x.x = -a.rot.x.x;
        a.rot.x.y = -a.rot.x.y;
        a.rot.x.z = -a.rot.x.z;
        b.rot.x.x = -b.rot.x.x;
        b.rot.x.y = -b.rot.x.y;
        b.rot.x.z = -b.rot.x.z;
    }
    DrawWholeModel(gPickupQuestionModel, &b);
    DrawWholeModel(gPickupBubbleModel, &a);
}

// The spinning pickup calls this with its interpolated tint, but the draw keeps the existing color state.
inline void UseColor(const Color& c) {}

// Blends the pickup colours for BetaMaster::DrawBig one byte at a time.
inline Color LerpColor(Color a, Color b, f32 t) {
    Color c;
    ((u8*)&c)[0] = Lerp(((u8*)&a)[0], ((u8*)&b)[0], t);
    ((u8*)&c)[1] = Lerp(((u8*)&a)[1], ((u8*)&b)[1], t);
    ((u8*)&c)[2] = Lerp(((u8*)&a)[2], ((u8*)&b)[2], t);
    ((u8*)&c)[3] = Lerp(((u8*)&a)[3], ((u8*)&b)[3], t);
    return c;
}

// Spin forces index 3 just past the three declared palettes. Reset keeps which at zero and the draw ignores the tint.
inline Palette* Pickup::GetPalette(void) { return &colors[kind + which]; }


// Draws the times page when it is showing; otherwise edits the 1 or 2 player layout and draws the HUD of the view's
// car and the award popup.
inline void BetaMaster::DrawOverlay(int view) const {
    if (show_times_page) {
        DrawTimesPage();
        return;
    }
    (GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout)->Edit();
    const BetaCar* beta_car = &cars[GetViewCar(view)];
    if (beta_car) {
        beta_car->DrawHud(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, view);
        DrawAwardPopup(0);
    }
}

// Draws the view car's results using gBetaLayout2Player when two views are active or gBetaLayout otherwise.
inline void BetaMaster::DrawReplayOverlay(int view) {
    BetaCar* beta_car = &cars[GetViewCar(view)];
    if (beta_car) {
        beta_car->DrawResults(GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout, view);
    }
}

// Suppresses the shared boost gauge because the car HUD draws it directly for an active racer camera.
inline int BetaMaster::ShowsBoostGauge(void) { return 0; }

// True when each view's car is a DNF or has its finish animation waiting (state 2); HandleKey, DrawClosure and the
// closure overlay's Continue button ask it.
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

// Enables the finish overlay for both results and timeouts. CanContinue separately gates advancement.
inline int BetaMaster::HasClosure(void) { return 1; }

// ClosureOverlay::Draw calls this to drive the race finish screen, binding
// results animations or out-of-time text, winner banners and continue UI.
inline int BetaMaster::DrawClosure(int view) const {
    // The slot is const in the game, but this override updates the cars and
    // the finish animations, so it works through a non-const view of itself.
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

// In split screen, while any view's car is still active, draws this view's car's bonus star (DrawBonusStar);
// ClosureOverlay::DrawPlayer calls it.
inline void BetaMaster::DrawPlayerClosure(int view) {
    int n = GetViewCount();
    if (n > 1) {
        bool any = false;
        int i;
        for (i = 0; i < n; i++) {
            any |= IsCarActive(GetViewCar(i));
        }
        if (any) {
            cars[GetViewTargetCar(view)].DrawBonusStar(gBetaMultiLayout, view);
        }
    }
}

// Unused times page. Its flag stays clear, so the overlay draws the car HUD and award popup instead.
inline int BetaMaster::DrawTimesPage(void) const { return 1; }


// The intro uses the split layout for exactly two views, even though its duration depends on player count.
static inline ILayout* Overlay(void) { return GetViewCount() == 2 ? gBetaLayout2Player : gBetaLayout; }

// Uses text as the format string and interpolates the two elements at t for drawing. Ignores the layout.
static inline void Blend(const TextElem* text_elem, const TextElem* other_text_elem, const char* text, f32 t,
                         ILayout* l) {
    text_elem->DrawBlendedElement(other_text_elem, t, text);
}
// Centers the grade target and lap count using the text element's metrics. The layout argument is unused.
static inline f32 Width(TextElem* text_elem, const char* text, ILayout* l) { return GetTextElemWidth(text_elem, text); }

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
    // Skip all three intro panels during a tutorial but leave the dash helper independent.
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
            TextElem e = *body;
            e.pos.x -= 0.5f * Width(&e, buf, Overlay());
            Blend(&e, denom, buf, Ease(k), Overlay());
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
            f32 left = timer.Left();
            TextElem e;
            e.InterpolateElement(body, limit, Ease(k));
            Blend(text_elem, heading, GetLocalizedString("PreRaceOverlay:TIME_LIMIT"), Ease(k), Overlay());
            FormatTimeDisplay(&e, left);
        }
    }
    // The lap panel checks heading twice and passes the unchecked text_elem to Blend.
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
            TextElem e = *body;
            e.pos.x -= 0.5f * Width(&e, buf, Overlay());
            Blend(&e, unit, buf, Ease(k), Overlay());
            DrawPlayerLapCounter(view, 0, laps);
        }
    }
    }
    return 1;
}

// Normal intros allow five seconds for two players and nine otherwise. Tutorials supply their own timing.
inline f32 BetaMaster::GetIntroTime(void) { return GetNumPlayers() == 2 ? 5.0f : 9.0f; }

// Fills the default standings, then gives each car its result total as its score (FillArenaResults calls it).
inline void BetaMaster::FillResults(RaceStandings* results) {
    BetaCar* beta_car;
    int i;
    GameMode::FillDefaultResults(results);
    DebugPrint("BetaRace: FillResults");
    beta_car = cars;
    for (i = 0; i < gCarBodyCount; i++) {
        s32 t = beta_car->result.total;
        results->entries[i].score = t;
        DebugPrint("  car %d scored %d", i, t);
        beta_car++;
    }
}



// True once the green flag has started and no kCarPlayer car is still active (not finished or impaired, time not
// up); UpdateArenaMaster and IsArenaDone ask it.
inline int BetaMaster::IsDone(void) const {
    CarBody** race_car_slot = gCarBodies;
    int r;
    int any = 0;
    for (int i = 0; i < GetRacerCount(); i++) {
        if ((*race_car_slot)->def.type == kCarPlayer && IsCarActive(i)) {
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

// InitDeity gets a challenge task manager here if available, otherwise the
// result of GameMode::CreateSubTaskMgr.
inline CSubTaskMgr* BetaMaster::CreateDeityTaskMgr(void) {
    CSubTaskMgr* p = CreateChallengeSubTaskMgr();
    if (p) {
        return p;
    }
    return GameMode::CreateSubTaskMgr();
}

// Enables flag 4 after 30 consecutive updates moving backward along the line faster than 16 km/h.
inline int BetaMaster::UsesStuckTimer(void) { return 1; }

// Players move to a safe point on their line; AI may just repair in place. The place argument has no effect.
inline void BetaMaster::RespawnCarNearPlace(int car_index, int place) { TeleportCarNearPlace(car_index, place); }

// Draws pickups only when coins are enabled.
inline void BetaMaster::DrawModels(void) {
    if (coins.enabled) {
        DrawPickups();
    }
}


// Unused physics end hook. Arena teardown unregisters this controller before the end notification.
inline void BetaMaster::End(void) {}

// Unused physics init hook. Registration comes after the broadcast, and Start sets up the cars.
inline void BetaMaster::Init(void) {}

// Ignores new surfaces. The separate Body callback registers invincibility tokens. Its points branch is unused.
inline void BetaMaster::Added(SurfBody* unused_body) {}

// No surface record to remove. The hit callback passes the surface directly to the car contact handler.
inline void BetaMaster::Removed(SurfBody* unused_body) {}

// Obstacle removal leaves token entries in their lists. The race controller deletes them at teardown.
inline void BetaMaster::Removed(Body* unused_body) {}

// Ignores impulses. An undamaged active player can take invincibility on contact unless a tutorial has ended.
inline void BetaMaster::Impulse(Body* unused_body, const RVec3* unused_point) {}

// The unpaused physics notification does no race work here. Update advances pickups and the race clock.
inline void BetaMaster::Step(void) {}


// SoundRoute: game/sound.h.


// HighScore: game/highscore.h.

extern f32 gAcarStartMeter;  // starting meter of the ACAR

// Clears the result and the race state (score, star = the "?" taken, meter, flashes; boosts back to 1); highScore
// takes the slot's saved high score for event and difficulty (0 if none); an 'ACAR' meter starts at gAcarStartMeter.
// The HUD's pending stunts and its current one go back to the free list, and the five-star cheer and the pickup boing
// are routed to the car's player (to the mix in a replay).
inline void BetaCar::Reset(void) {
    overtime = -1.0f;
    result.score = 0;
    result.place = 0;
    result.table.index = -2;
    result.bonus = 0;
    result.timeLeft = 0;
    result.total = 0;
    result.grade = -1;
    result.dnf = 0;
    result.finishTime = -1.0f;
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
    HighScore* high_score = StatsGetHighScore(IdentGetCurrentSlot(), GetPhysicsRaceOpts()->event, GetPhysicsRaceOpts()->difficulty, 0);
    if (high_score) {
        highScore = high_score->score;
    } else {
        highScore = 0;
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
    meterObj->Init();
    // Reset the timing of pending stunts before recycling them. The current stunt goes back as is.
    CarHud* car_hud = hud;
    SoundRoute pan;
    StuntIter it(&car_hud->pending, 0);
    for (; it.Valid(); it.Next()) {
        it->age = 1000.0f;
        it->elapsed = 0.0f;
        it.Remove();
        car_hud->free.PushBack(it.Get());
    }
    if (car_hud->current) {
        car_hud->free.PushBack(car_hud->current);
        car_hud->current = 0;
    }
    pan = IsReplayScreenActive() ? SOUND_ROUTE_MIX : SOUND_ROUTE_PLAYER;
    if (car_hud->bigSnd) {
        car_hud->bigSnd->RouteToPlayer(car_hud->racer, pan);
    }
    crash_affects_meter = 0;
    crash_penalty_enabled = 1;
    meter_fill_disabled = 0;
    pan = IsReplayScreenActive() ? SOUND_ROUTE_MIX : SOUND_ROUTE_PLAYER;
    if (starSnd) {
        starSnd->RouteToPlayer(id, pan);
    }
}

// Puts the race back to its start: resets the cars, "?" pickups, tokens and anims, stops and rewinds the timer
// (limit back to limit0) and sets skipAt from the event's "early_finish_t".
inline void BetaMaster::Restart(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        cars[i].Reset();
    }
    for (i = 0; i < stars.count; i++) {
        Pickup* t = stars[i];
        t->respawn = 0.0f;
        for (int j = 0; j < sizeof(t->hit) / sizeof(t->hit[0]); j++) {
            t->hit[j] = 0;
        }
        t->which = 0;
        if (t->kind == kPickupMulti) {
            t->switchLeft = t->switchTime;
        }
    }
    for (i = 0; i < pointTokens.count; i++) {
        Token* t = pointTokens[i];
        t->active = 1;
        t->start = -999.0f;
        t->Show();
    }
    for (i = 0; i < invTokens.count; i++) {
        Token* t = invTokens[i];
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
    skipAt = GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("early_finish_t", -1.0f);
    for (i = 0; i < ARRAY_COUNT(anims); i++) {
        anims[i].Reset();
    }
}


// Frees the HUD's bigSnd and bonusSnd sounds during BetaMaster teardown.
inline CarHud::~CarHud(void) {
    if (bigSnd) {
        delete bigSnd;
    }
    if (bonusSnd) {
        delete bonusSnd;
    }
}

// Puts the 16 pool StuntEvents for car on the free list and, unless acar, creates bonusSnd "fcount.sfx" and bigSnd
// "cheerhit.sfx" at volume 1. (BetaMaster::InitCar creates it.)
inline CarHud::CarHud(int car, int acar) {
    free.tail = 0;
    free.head = 0;
    pending.tail = 0;
    pending.head = 0;
    int i;
    const char* big;
    const char* bonus = "fcount.sfx";
    big = "cheerhit.sfx";
    for (i = 0; i < 16; i++) {
        StuntEvent* event = &pool[i];
        event->hud = this;
        event->car = car;
        free.PushFront(event);
    }
    current = 0;
    played = 0;
    racer = car;
    if (acar) {
        bonusSnd = 0;
    } else {
        bonusSnd = CreateSoundDash(bonus, kSndClassCountdown, car, 0);
    }
    if (bonusSnd) {
        bonusSnd->SetVolume(1.0f);
    }
    if (acar) {
        bigSnd = 0;
    } else {
        bigSnd = CreateSoundDash(big, kSndClassCountdown, car, 2);
    }
    if (bigSnd) {
        bigSnd->SetVolume(1.0f);
    }
}

// At race start, sets up each truck's stunt display and scoring. The special icon setting uses the course's
// star picture if available, otherwise the normal star. Skips sound setup for computer opponents.
// Player trucks get a sound for taking a visible "?" bubble and a counter sound that never plays.
// Unused: remote trucks and trailers would get the same sounds as player trucks.
inline void BetaMaster::InitCar(int i) {
        bool acar = (u32)gCarBodies[i]->type == 'ACAR';
        cars[i].hud = new ("stuntdash") CarHud(i, acar);
        cars[i].stunts = (new ("pr_stuntdash") StuntList);
        cars[i].master = this;
        cars[i].id = i;
        cars[i].mode = !acar;
        cars[i].tex[0] = LoadTextureByName("zonetex.tex", 0);
        cars[i].tex[1] = LoadTextureByName("zonetex4.tex", 0);
        const char* trackName = GetTrack(GetEvent(GetPhysicsRaceOpts()->event)->track)->name;
        const char* star = "betatex2.tex";
        s32 set = 0;
        char key[0x40];
        char file[0x40];
        SafeSprintf(key, sizeof(key), "icon_set");
        SyncOptionInt(IdentGetCurrentSlot() + 0xC, key, &set);
        if (!set) {
            cars[i].tex[2] = LoadTextureByName(star, 0);
        } else {
            char prefix[8];
            memset(prefix, 0, sizeof(prefix));
            strncpy(prefix, trackName, 3);
            SafeSprintf(file, sizeof(file), "%sstar1.tex", prefix, set);
            if (ResourceExists(file)) {
                cars[i].tex[2] = LoadTextureByName(file, 0);
            } else {
                DebugPrint("Couldn't find star icon texture %s!", file);
                cars[i].tex[2] = LoadTextureByName(star, 0);
            }
        }
        cars[i].meterObj = CreateTrackerArray(cars[i].hud, cars[i].id, &hispeedThresh);
        cars[i].fullSnd = 0;
        cars[i].starSnd = 0;
        if (!acar) {
            cars[i].starSnd = CreateSoundDash("boing.sfx", kSndClassCountdown, cars[i].id, 2);
            if (cars[i].starSnd) {
                cars[i].starSnd->SetVolume(1.0f);
            }
            cars[i].fullSnd = CreateSoundDash("counter.sfx", kSndClassGearChange, cars[i].id, 0);
        }
}

// Sets up every car, puts the bump and invincibility tokens on the ground, and sets the timer limit from the event's
// time limit (3600 when flag 1 is set); with more than one physics player the finish timeout is 30.99.
inline void BetaMaster::Start(void) {
    int i = 0;
    nCars = gCarBodyCount;
    for (; i < nCars; i++) {
        InitCar(i);
    }
    for (i = 0; i < pointTokens.count; i++) {
        Token* t = pointTokens[i];
        AddGroundHeightDeform(t->pos.x, t->pos.z, &t->pos.y, 1);
    }
    for (i = 0; i < invTokens.count; i++) {
        Token* t = invTokens[i];
        AddGroundHeightDeform(t->pos.x, t->pos.z, &t->pos.y, 1);
    }
    EventDesc* d = GetPhysicsRaceOpts();
    f32 lim = CalculateTimeLimit(GetPhysicsRaceOpts()->event, d->difficulty);
    if (GetPhysicsRaceOpts()->flags & 1) {
        lim = 3600.0f;
    }
    timer.limit = lim;
    timer.limit0 = timer.limit;
    if (GetPhysPlayerCount() > 1) {
        timer.finishTimeout = 30.99f;
    }
}

// For car touching surface body event: with a full meter it marks the "?" pickups with the event's id hit (not
// respawning, car undamaged, !IsTutorialDone); on surface 's' it runs Crash and Wipe as its flags say, then Land.
inline void BetaMaster::b2Body(SurfBody* event, int car) {
    bool turbo;
    int i;
    u8* f;
    Pickup* pickup;
    BetaCar* beta_car;
    s32 h;
    if (cars[car].IsMeterFull()) {
        for (i = 0; i < stars.count; i++) {
            h = stars.data[i]->object_handle;
            s32 event_id = event->GetEventId();
            if (h == event_id) {
                pickup = stars.data[i];
                // __fabs returns double; convert its magnitude to f32 before the float tolerance test.
                if ((f32)__fabs(pickup->respawn) <= FLT_EPSILON &&
                    FAbs(gCarBodies[car]->damage) <= FLT_EPSILON && !IsTutorialDone()) {
                    pickup->hit[car] = 1;
                }
            }
        }
    }
    if (event->GetSurface() == 's') {
        beta_car = &cars[car];
        f = &beta_car->crash_affects_meter;
        turbo = gCarBodies[car]->IsTurboOn();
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

// Ignores the impulse. The meter test gates pickups, and surface 's' (a tree hit) runs the trackers' tree-hit Land.
inline void BetaMaster::Hit(SurfBody* event, int car, const RVec3* unused_impulse) { b2Body(event, car); }

namespace {
// TakePoints hides and deactivates a matching active token and returns its points (default 10).
// Otherwise it returns zero. BetaMaster::Hit adds the points to the score only above 0.5.
inline f32 Token::TakePoints(Body* collider) {
    if (collider == body && active) {
        active = 0;
        Hide();
        return body->Desc()->GetFloat("points", 10.0f);
    }
    return 0.0f;
}

// Takes this invincibility token when collider is its live body: spawns effect 0x96 there with car's motion, hides
// it for UpdateToken to relaunch later and returns 1; else 0. BetaMaster::Hit calls it for the invTokens.
inline int Token::TakeInv(Body* collider, int car) {
    if (collider == body && active) {
        CarBody* race_car = GetRaceCarRec(car);
        if (race_car) {
            SpawnEffect(*collider->Position(), race_car, 0x96);
        }
        active = 0;
        Hide();
        return 1;
    }
    return 0;
}

}  // namespace

// For an undamaged active player car, unless IsTutorialDone (see Pickup::hit): collects points from the point tokens
// (none in the US; score grows by points above 0.5, with the coin sound) and the Star tokens (pickup_star.sfx, turbo).
inline void BetaMaster::Hit(Body* body, int car) {
    int i;
    CarBody* race_car = GetRaceCarRec(car);
    if (race_car && FAbs(race_car->damage) <= FLT_EPSILON && IsCarActive(car) && !IsTutorialDone() &&
        race_car->def.type == kCarPlayer) {
        for (i = 0; i < pointTokens.count; i++) {
            f32 pts = pointTokens[i]->TakePoints(body);
            if (pts > 0.5f) {
                if (coinSnd) {
                    coinSnd->RouteToPlayer(car, SOUND_ROUTE_MIX);
                    coinSnd->Play();
                }
                cars[car].score += pts;
            }
        }
        int j;
        for (j = 0; j < invTokens.count; j++) {
            if (invTokens[j]->TakeInv(body, car)) {
                if (starSnd) {
                    starSnd->RouteToPlayer(car, IsReplayScreenActive() ? SOUND_ROUTE_MIX : SOUND_ROUTE_PLAYER);
                    starSnd->Play();
                }
                race_car->StartTurbo();
                TutorialEvent(3, car, 0);
            }
        }
    }
}

// NotifyAllListeners adds a point or invincibility token here when the body
// has the matching key. Points take priority if both keys exist.
inline void BetaMaster::Added(Body* body) {
    if (body->Desc()->Has("points")) {
        pointTokens.Push(new ("pointtoken") PointToken(body));
    } else if (body->Desc()->Has("invincibility")) {
        invTokens.Push(new ("inv_token") InvToken(body));
    }
}

// Hands out the next of 16 result rows and counts it for display. The caller must keep the fill within capacity.
inline StuntLine* StuntList::Alloc(void) { return &lines.data[lines.count++]; }

// Moves the head of the free list to the back of pending and returns it set up as a running stunt (start
// gPhysicsTime, texts cleared, type -1, scored 1); returns 0 when free is empty.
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
