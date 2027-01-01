// Shared race displays for stars, engine heat, lap titles and results. The event supplies the score.
// Excite Race, Versus and Challenge use the star display. An active Tutorial skips the normal race score.
// Two views select separate score and results layouts. With one player the score also shows the target
// for the required grade. At 1000 stars or more the score uses a picture from star_1k.art instead of digits.
// In an Excite Race replay the display uses the running score for an active truck and the final total otherwise.
// The grade code runs and remembers each player's grade, but neither score layout has a grade circle,
// title or letter to draw. The sound for a grade change is created but never played.
// The heat display gives the overheating message priority over the high heat warning, even during its fade.
// The lap title slides through four poses over 0.8 seconds on laps two and three, using final lap text
// on the last lap. It skips the first lap and laps beyond the race length.
// Results can show a continue prompt. A truck that did not finish gets both timeout and disqualification text.
// Overlay reset clears the heat and lap records and expires the shared grade timers. It keeps the grades.
// Talks to: overlay, racing, betarace, zone, ringchal, crushmaster, gradesched, locale, ovlayout, sound.
#include "game/raceopts.h"
#include "game/mem.h"
#include "game/physics.h"
#include <math.h>
#include "game/common.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/difficulty.h"
#include "game/driver.h"
#include "game/stdoverlay.h"
#include "game/gtext.h"
#include "game/ovlayout.h"
#include "game/world.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/raceprog.h"
#include "game/carinfo.h"
#include "game/carbody.h"
#include "macros.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/layoutart.h"

// Interval timer on the race clock; its inline methods are shared with zone and crushmaster.
#include "game/timer.h"
#include "game/clamp01.h"

namespace {

class Overlay {
public:
    // Provides virtual deletion for the six standard overlays, with no shared cleanup in the base.
    virtual ~Overlay(void) {}
    virtual void Draw(int a, int b) = 0;    // 0xC
    // Leaves the score, continue and out-of-time overlays unchanged when the standard overlays reset.
    virtual void Reset(void) {}  // 0x10
};

class ScoreOverlay : public Overlay {
public:
    // Loads betatex2.tex for the score star. The score overlay releases it on destruction.
    ScoreOverlay(void) { tex = LoadTextureByName("betatex2.tex", 0); }
    virtual ~ScoreOverlay(void);
    virtual void Draw(int player, int score);

    // betatex2.tex, the texture for "score_star_art".
    s32 tex;  // offset 0x4
    // Never used.
    u32 unk8;
};

struct HeatState {
    // gPhysicsTime when the overheating began; after 1 s the text moves to "overheat_text_end".
    f32 start;  // offset 0x0
    // Full opacity while overheating. The level then falls by a fixed step per draw.
    f32 level;  // offset 0x4
    // The truck's engineHeat; over 0.66 with no text up, "overheat_warn" is drawn.
    f32 engine_heat;   // offset 0x8
};

class OverheatOverlay : public Overlay {
public:
    virtual ~OverheatOverlay(void);
    virtual void Draw(int player, int unused);
    virtual void Reset(void);

    HeatState state[kRaceCarSlots];  // offset 0x4
};

class GradeOverlay : public Overlay {
public:
    // Requests gradeup.sfx in the countdown class and initializes each grade slot to -1.
    GradeOverlay(void) : popTimer(0.8f), fadeTimer(0.5f) {
        sound = CreateSound2D("gradeup.sfx", kSndClassCountdown);
        for (int i = 0; i < sizeof(grades) / sizeof(grades[0]); i++) {
            grades[i] = -1;
        }
    }
    virtual ~GradeOverlay(void);
    virtual void Draw(int player, int score);
    virtual void Reset(void);

    s32 grades[kRaceCarSlots];    // offset 0x4: each player's grade at the last Draw; -1 until the first
    // gradeup.sfx: created and deleted but never played.
    GameSound* sound;     // offset 0x24
    // A change to a grade below 4 starts it, a 0.8 s scale pop; reaching 4 starts fadeTimer (0.5 s).
    Timer popTimer;   // offset 0x28
    Timer fadeTimer;  // offset 0x30
};

struct LapState {
    // The last lap seen; a rise restarts the title, timed from start.
    s32 lap;    // offset 0x0
    f32 start;  // offset 0x4
};

class LapTitleOverlay : public Overlay {
public:
    virtual ~LapTitleOverlay(void);
    virtual void Draw(int player, int unused);
    virtual void Reset(void);

    LapState state[kRaceCarSlots];  // offset 0x4
};

class ContinueOverlay : public Overlay {
public:
    virtual ~ContinueOverlay(void);
    virtual void Draw(int a, int b);
};

class OutOfTimeOverlay : public Overlay {
public:
    virtual ~OutOfTimeOverlay(void);
    virtual void Draw(int a, int b);
};

}  // namespace

ILayout* gOverlayBetaLayout;
ILayout* gOverlayBetaLayout2Player;
ILayout* gOverlayResultsLayout;
ILayout* gOverlayResultsLayout2Player;
ILayout* gOverlayLapTitleLayout;
Overlay* gStandardOverlays[6];

// Selects the two-player beta layout for exactly two views and the standard beta layout otherwise.
static inline ILayout* GetLayout(void) {
    return GetViewCount() == 2 ? gOverlayBetaLayout2Player : gOverlayBetaLayout;
}

// Finds a named text element in the two-player results layout for two views or the standard results layout otherwise.
static inline TextElem* FindResItem(const char* name) {
    return (GetViewCount() == 2 ? gOverlayResultsLayout2Player : gOverlayResultsLayout)->Find(name);
}

// Turns the physics frame into a 0-to-1 sine wave for the heat warning colors, with a 64-frame period in PulseFast.
f32 Pulse(int period) { return SinePulse(gPhysicsFrame, period); }

// Returns a sine pulse from zero to one that repeats every 64 physics frames.
f32 PulseFast(void) {
    return Pulse(64);
}

// Stores the timer duration, leaving the start time untouched.
Timer::Timer(f32 duration) {
    this->len = duration;
}

// Returns the current physics time used to start the timer and measure elapsed time.
f32 Timer::Now(void) const {
    return gPhysicsTime;
}

// Divides elapsed physics time by the timer duration and clamps the fraction to the range from zero to one.
f32 Timer::Progress(void) const {
    return Clamp((Now() - start) / len, 0.0f, 1.0f);
}

// Loads the beta (one and two player), results (one and two player) and lap title layouts and makes the six standard
// overlays (score, overheat, grade, lap title, continue, out of time).
void InitOverlays(void) {
    gOverlayBetaLayout = LoadOverlayLayout("betalyt.val");
    gOverlayBetaLayout2Player = LoadOverlayLayout("betalyt_2.val");
    gOverlayResultsLayout = LoadOverlayLayout("betares.val");
    gOverlayResultsLayout2Player = LoadOverlayLayout("betares_2.val");
    gOverlayLapTitleLayout = LoadOverlayLayout("laptitle.val");
    gStandardOverlays[0] = new ("ScoreOverlay") ScoreOverlay;
    gStandardOverlays[1] = new ("OverheatOverlay") OverheatOverlay;
    gStandardOverlays[2] = new ("GradeOverlay") GradeOverlay;
    gStandardOverlays[3] = new ("LapTitleOverlay") LapTitleOverlay;
    gStandardOverlays[4] = new ("ContinueOverlay") ContinueOverlay;
    gStandardOverlays[5] = new ("OutOfTimeOverlay") OutOfTimeOverlay;
}

// Deletes the five layouts and the six standard overlays.
void ShutdownOverlays(void) {
    delete gOverlayLapTitleLayout;
    gOverlayLapTitleLayout = NULL;
    delete gOverlayResultsLayout;
    gOverlayResultsLayout = NULL;
    delete gOverlayResultsLayout2Player;
    gOverlayResultsLayout2Player = NULL;
    delete gOverlayBetaLayout;
    gOverlayBetaLayout = NULL;
    delete gOverlayBetaLayout2Player;
    gOverlayBetaLayout2Player = NULL;
    for (int i = 0; i < 6; i++) {
        delete gStandardOverlays[i];
        gStandardOverlays[i] = NULL;
    }
}

// Resets each standard overlay.
void ResetOverlays(void) {
    for (u32 i = 0; i < sizeof(gStandardOverlays) / sizeof(gStandardOverlays[0]); i++) {
        gStandardOverlays[i]->Reset();
    }
}

// Calls the score overlay and then the grade overlay with the same player index and score. Each checks its layout.
void DrawScoreOverlays(int view, int score) {
    gStandardOverlays[0]->Draw(view, score);
    gStandardOverlays[2]->Draw(view, score);
}

// Calls the overheat overlay for the supplied player with zero in the unused second argument.
void DrawOverheatOverlay(int player) {
    gStandardOverlays[1]->Draw(player, 0);
}

// Calls the lap title overlay for the supplied player with zero in the unused second argument.
void DrawLapTitleOverlay(int player) {
    gStandardOverlays[3]->Draw(player, 0);
}

// Calls the continue overlay with fixed arguments 9 and 17, both ignored by its draw method.
void DrawContinueOverlay(void) {
    gStandardOverlays[4]->Draw(9, 17);
}

// Calls the out-of-time overlay to draw the timed-out and disqualified text elements when present.
void DrawOutOfTimeOverlay(void) {
    gStandardOverlays[5]->Draw(0, 0);
}

// Drops the score overlay's texture reference through gxForgetTexture on destruction.
inline ScoreOverlay::~ScoreOverlay(void) {
    gxForgetTexture(tex);
}

// Draw the score background with picture 0 for easy, 2 for medium or 4 for hard, plus the star and score.
// With one player also draw the slash and the required grade's threshold, including a career override.
inline void ScoreOverlay::Draw(int player, int score) {
    ILayout* layout = GetLayout();
    int diff;
    int art;
    TextElem* text_elem;
    TextElem item;
    char total[20];
    char text[20];

    if (layout) {
        diff = GetDifficultyLevel();
        switch (diff) {
        case 0:
            art = 0;
            break;
        case 1:
            art = 2;
            break;
        case 2:
            art = 4;
            break;
        default:
            DebugPrint("stdoverlay: Couldn't find score art idx for difficulty %d, returning 0", diff);
            art = 0;
            break;
        }
        DrawLayoutArtByName(layout, "score_art", "excite_artset", art);
        DrawArt(layout, "score_star_art", layout->Find("star_color_1")->color, tex);
        FindGradeForScore(score);
        text_elem = layout->Find("score");
        if (text_elem) {
            item = *text_elem;
            int multi = GetNumPlayers() > 1;
            if (!multi) {
                DrawTextElemDefault(layout->Find("score_slash"));
                FormatIntegerBuffer(total, sizeof(total), GetCurrentGradeThreshold());
                DrawLayoutTextF(layout, "score_denominator", "%s", total);
            }
            FormatOutOfBoundsScore(text, sizeof(text), score);
            DrawTextElementf(&item, "%s", text);
        }
    }
}

// Needs no separate cleanup for the overheat display's per-car state.
inline OverheatOverlay::~OverheatOverlay(void) {}

// The race display needs the gauge enabled and an event with engine heat. It skips this while the camera
// circles a crash, or when the dashboard replaces the gauge for the player's own truck.
// Overheating sets the level to one. Otherwise each draw subtracts two physics frame times.
// Above 0.01 the level controls opacity. The pulsing message moves to its end pose between 1 and 1.4 seconds
// after onset. Only at or below 0.01 can heat above 0.66 show the separate warning.
inline void OverheatOverlay::Draw(int player, int unused) {
    CarBody* truck = GetRaceCarRec(player);
    TextElem* text_elem;
    s32 alpha;
    TextElem warn;
    int hot;
    HeatState* s = &state[player];
    TextElem* b;
    ILayout* layout;
    TextElem item;

    hot = truck->overheatTime > 0.0f;  // heat
    if (hot) {
        if (!((f32)fabs(s->level - 1.0f) <= FLT_EPSILON)) {
            s->start = gPhysicsTime;
        }
        s->level = 1.0f;
    } else {
        s->level = s->level - 2.0f * kFrameTime;
    }
    s->engine_heat = truck->engineHeat;  // current engine heat for the warning threshold
    layout = GetLayout();
    if (layout) {
        if (s->level > 0.01f) {
            alpha = 255.0f * s->level;
            text_elem = layout->Find("overheat_text");
            b = layout->Find("overheat_text_end");
            if (text_elem && b) {
                item.InterpolateElement(text_elem, b, LerpRange(1.0f, 1.4f, 0.0f, 1.0f, gPhysicsTime - s->start));
                item.color = LerpPackedColor(text_elem->color, b->color, PulseFast());
                item.color &= 0xFFFFFFu;  // retain RGB without alpha
                u32 aBits = (u32)alpha << 24;
                item.color |= aBits;
                u32 glowColor = LerpPackedColor(b->color, text_elem->color, PulseFast());
                glowColor &= 0xFFFFFFu;
                SetOutlineColor(glowColor | aBits);
                DrawTextElementf(&item, "%s", GetLocalizedString("RaceOverlay:OVERHEAT"));
                SetDefaultOutlineColor();
            }
        } else if (s->engine_heat > 0.66f) {
            text_elem = layout->Find("overheat_warn");
            if (text_elem) {
                warn = *text_elem;
                warn.color = LerpPackedColor(0xC0FFFFFF, 0xFFFF2020, PulseFast());
                DrawTextElemDefault(&warn);
            }
        }
    }
}

// Clears each player's start time (-999), level and engine heat.
inline void OverheatOverlay::Reset(void) {
    for (int i = 0; i < sizeof(state) / sizeof(state[0]); i++) {
        state[i].start = -999.0f;
        state[i].level = 0.0f;
        state[i].engine_heat = 0.0f;
    }
}

// Deletes the sound, if any.
inline GradeOverlay::~GradeOverlay(void) {
    if (sound) {
        delete sound;
    }
}

// Both score layouts lack the circle, title and grade elements. A grade change still starts a timer:
// a fade for the lowest grade, a pop for the others. Remember the grade even if there is nothing to draw.
inline void GradeOverlay::Draw(int player, int score) {
    int grade = FindGradeForScore(score);
    ILayout* layout = GetLayout();
    f32 scale;
    TextElem* text_elem;
    const char* name;
    u32 color;
    TextElem title;
    TextElem item;

    if (layout) {
        DrawLayoutArtByName(layout, "grade_circle", "grade_circle_artset", 0);
        if (grade <= 4 && grade >= 0) {
            if (grade != grades[player]) {
                if (grade == 4) {
                    fadeTimer.Start();
                } else {
                    popTimer.Start();
                }
            }
            scale = 2.0f - fadeTimer.Progress();
            text_elem = layout->Find("grade_title");
            if (text_elem) {
                title = *text_elem;
                title.scale *= scale;
                color = title.color;
                title.color = LerpPackedColor(color & 0xFFFFFF, color, fadeTimer.Progress());
                DrawTextElemDefault(&title);
            }
            if (grade >= 0) {
                text_elem = layout->Find("grade");
                if (text_elem) {
                    item = *text_elem;
                    name = GetGradeDisplayName(grade);
                    if (popTimer.Active()) {
                        name = GetGradeDisplayName(grade);
                        if (popTimer.Progress() > 0.5f) {
                            item.scale *= LerpRange(1.0f, 0.5f, 1.0f, 1.7f, popTimer.Progress());
                        } else {
                            item.scale *= LerpRange(0.5f, 0.0f, 1.7f, 1.0f, popTimer.Progress());
                        }
                    } else {
                        item.scale *= scale;
                        color = item.color;
                        item.color = LerpPackedColor(color & 0xFFFFFF, color, fadeTimer.Progress());
                    }
                    DrawTextElementf(&item, name);
                }
            }
        }
    }
    grades[player] = grade;
}

// Expires both timers (shared by all players). The remembered grades stay, so after a reset a timer starts only when a
// player's grade differs from the last one drawn.
inline void GradeOverlay::Reset(void) {
    fadeTimer.start = -999.0f;
    popTimer.start = -999.0f;
}

// Leaves lap title layout cleanup to ShutdownOverlays, which has already deleted the layout.
inline LapTitleOverlay::~LapTitleOverlay(void) {}

// Notes the time when the player's lap goes up. For 0.8 s after that, on laps 2 and 3 (and not past the race's laps),
// draws the two lap title texts (the lap left and right strings, or the final lap ones on the last lap) moving between
// four layout poses, the keys being at 0, 0.15, 0.65 and 0.8 s.
inline void LapTitleOverlay::Draw(int player, int unused) {
    char name[32];
    char leftText[32];
    char rightText[32];
    char key[30];
    TextElem** items;
    ILayout* layout;
    int seg;
    f32 now;
    RaceProgress* info;
    int side;
    f32 t;
    LapState* s;
    const char* str;
    CarInfo* racer;
    f32 elapsed;
    int i;
    racer = GetCarInfo(player);
    now = GetWorldTime();
    s = &state[player];

    if (racer->params.lap > s->lap) {
        s->start = now;
        s->lap = racer->params.lap;
    }
    layout = gOverlayLapTitleLayout;
    elapsed = now - state[player].start;
    f32 keys[4] = {0.0f, 0.15f, 0.65f, 0.8f};
    if (layout && elapsed < keys[3]) {
        TextElem* left[4];
        TextElem* right[4];

        for (side = 0; side < 2; side++) {
            items = side == 0 ? left : right;
            for (i = 0; i < 4; i++) {
                SafeSprintf(name, sizeof(name), "%s_%d", side == 0 ? "left" : "right", i);
                items[i] = layout->Find(name);
            }
        }
        info = GetRaceProgress();
        if (s->lap != 1 && s->lap <= 3) {
            if (s->lap < info->laps) {
                str = GetLocalizedString("BigText:LAP_LEFT");
                SafeStrCopy(leftText, str, 32);
                SafeSprintf(key, sizeof(key), "BigText:LAP_RIGHT_%d", s->lap);
                str = GetLocalizedString(key);
                SafeStrCopy(rightText, str, 32);
            } else if (info->laps == s->lap) {
                str = GetLocalizedString("BigText:FINAL_LEFT");
                SafeStrCopy(leftText, str, 32);
                str = GetLocalizedString("BigText:FINAL_RIGHT");
                SafeStrCopy(rightText, str, 32);
            } else if (info->laps + 1 == s->lap) {
                return;
            } else {
                return;
            }
            // Blend each half's own poses with the same segment index and fraction
            seg = 0;
            if (elapsed < keys[1]) {
                seg = 0;
            } else if (elapsed < keys[2]) {
                seg = 1;
            } else if (elapsed < keys[3]) {
                seg = 2;
            }
            t = LerpRange(keys[seg], keys[seg + 1], 0.0f, 1.0f, elapsed);
            SetOutlineColor(0xFFFFFFFF);
            left[seg]->DrawBlendedColoredElement(left[seg + 1], t, "%s", leftText);
            right[seg]->DrawBlendedColoredElement(right[seg + 1], t, "%s", rightText);
            SetDefaultOutlineColor();
        }
    }
}

// Clears each car's lap and start time (-999).
inline void LapTitleOverlay::Reset(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
        state[i].lap = 0;
        state[i].start = -999.0f;
    }
}

// Destroys the continue overlay without releasing the shared results layout.
inline ContinueOverlay::~ContinueOverlay(void) {}

// Draws the default text of the results layout's continue_prompt element if found.
inline void ContinueOverlay::Draw(int a, int b) {
    DrawTextElemDefault(FindResItem("continue_prompt"));
}

// Has no text to free because the results layout owns the timeout and disqualification messages.
inline OutOfTimeOverlay::~OutOfTimeOverlay(void) {}

// Draws the timed_out and disqualified text elements with DrawTextElemDefault.
inline void OutOfTimeOverlay::Draw(int a, int b) {
    DrawTextElemDefault(FindResItem("timed_out"));
    DrawTextElemDefault(FindResItem("disqualified"));
}
