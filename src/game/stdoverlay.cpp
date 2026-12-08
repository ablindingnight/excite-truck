// Standard race HUD overlays (0x8001DA5C-0x8001EF38, "stdoverlay" in its debug message): score, overheat
// warning, grade, lap title, continue prompt and out-of-time text, drawn from the betalyt/betares/laptitle
// layout sets. Class and function names are guesses.
#include <math.h>
#include "game/common.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/raceprog.h"
#include "game/carinfo.h"
#include "game/carbody.h"
#include "macros.h"
#include "game/strcopy.h"
#include "game/mathutil.h"

void* operator new(size_t size, const char* tag);



extern "C" {
double sin(double x);
double fabs(double x);
void DebugPrint(const char* fmt, ...);  // debug print
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
const char* GetLocalizedString(const char* key);  // localize
ILayout* LoadOverlayLayout(const char* name);
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
GameSound* CreateSound2D(const char* name, int flags);
int GetViewCount(void);
int GetDifficultyLevel(void);
void DrawLayoutArtByName(ILayout* layout, const char* name, const char* set, int index);
void DrawArtElem(ArtElem* art, u32 color, s32 tex);
int FindGradeForScore(int score);
void DrawTextElemDefault(TextElem* item);
int GetCurrentGradeThreshold(void);
void FormatIntegerBuffer(char* buf, int size, int value);
void FormatOutOfBoundsScore(char* buf, int size, int value);
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...);
void DrawTextElementf(TextElem* item, const char* fmt, ...);
RaceCarRec* GetRaceCarRec(int player);
void InterpolateTextElement(TextElem* out, TextElem* a, TextElem* b, f32 t);
u32 LerpPackedColor(u32 a, u32 b, f32 t);
void SetInputMask(u32 color);
void SetDefaultOutlineColor(void);
CarInfo* GetCarInfo(int player);
f32 GetWorldTime(void);
void ValidateAndFormatTextElement(TextElem* a, TextElem* b, const char* fmt, f32 t, ...);
}

int GetNumPlayers(void);
const char* GetGradeDisplayName(int grade);

extern s32 gPhysicsFrame;  // frame counter
extern f32 gPhysicsTime;  // current time
extern f32 __float_epsilon[];

static inline s32 LoadScoreTex(void) {
    return LoadTextureByName("betatex2.tex", 0);
}

static inline GameSound* LoadGradeSound(void) {
    return CreateSound2D("gradeup.sfx", 1);
}

// Interval timer on the race clock; its inline methods are shared with zone and crushmaster.
#include "game/timer.h"
#include "game/clamp01.h"

namespace {

class Overlay {
public:
    virtual ~Overlay(void) {}
    virtual void Update(int a, int b) = 0;  // 0xC
    virtual void Reset(void);               // 0x10
};

class ScoreOverlay : public Overlay {
public:
    ScoreOverlay(void) { tex = LoadScoreTex(); }
    virtual ~ScoreOverlay(void);
    virtual void Update(int player, int score);

    s32 tex;  // offset 0x4
    u32 unk8;
    void DrawStars(ILayout* layout);
};

struct HeatState {
    f32 start;  // offset 0x0
    f32 level;  // offset 0x4
    f32 rate;   // offset 0x8
};

class OverheatOverlay : public Overlay {
public:
    virtual ~OverheatOverlay(void);
    virtual void Update(int player, int unused);
    virtual void Reset(void);

    HeatState state[8];  // offset 0x4
};

class GradeOverlay : public Overlay {
public:
    GradeOverlay(void) : popTimer(0.8f), fadeTimer(0.5f) {
        sound = LoadGradeSound();
        for (int i = 0; i < sizeof(grades) / sizeof(grades[0]); i++) {
            grades[i] = -1;
        }
    }
    virtual ~GradeOverlay(void);
    virtual void Update(int player, int score);
    virtual void Reset(void);

    s32 grades[8];    // offset 0x4
    GameSound* sound;     // offset 0x24
    Timer popTimer;   // offset 0x28
    Timer fadeTimer;  // offset 0x30
};

struct LapState {
    s32 lap;    // offset 0x0
    f32 start;  // offset 0x4
};

class LapTitleOverlay : public Overlay {
public:
    virtual ~LapTitleOverlay(void);
    virtual void Update(int player, int unused);
    virtual void Reset(void);

    LapState state[8];  // offset 0x4
};

class ContinueOverlay : public Overlay {
public:
    virtual ~ContinueOverlay(void);
    virtual void Update(int a, int b);
};

class OutOfTimeOverlay : public Overlay {
public:
    virtual ~OutOfTimeOverlay(void);
    virtual void Update(int a, int b);
};

}  // namespace

ModuleTag lbl_8055D5E8;
static UnkStatic123 lbl_80358668;
UnkStatic7F lbl_8055D5F0;

ILayout* gOverlayBetaLayout;
ILayout* gOverlayBetaLayout2Player;
ILayout* gOverlayResultsLayout;
ILayout* gOverlayResultsLayout2Player;
ILayout* gOverlayLapTitleLayout;
Overlay* gStandardOverlays[6];

static inline ILayout* GetLayout(void) {
    return GetViewCount() == 2 ? gOverlayBetaLayout2Player : gOverlayBetaLayout;
}

static inline ILayout* GetResLayout(void) {
    return GetViewCount() == 2 ? gOverlayResultsLayout2Player : gOverlayResultsLayout;
}

static inline TextElem* FindResItem(const char* name) {
    return GetResLayout()->Find(name);
}




f32 Pulse(int period) {
    f32 s = sin(6.2831855f * (f32)(gPhysicsFrame % period) / (f32)period);
    return 0.5f + 0.5f * s;
}

f32 PulseFast(void) {
    return Pulse(64);
}

Timer::Timer(f32 duration) {
    this->len = duration;
}

f32 Timer::Now(void) const {
    return gPhysicsTime;
}

f32 Timer::Progress(void) const {
    return Clamp01((Now() - start) / len);
}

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

void ResetOverlays(void) {
    for (u32 i = 0; i < sizeof(gStandardOverlays) / sizeof(gStandardOverlays[0]); i++) {
        gStandardOverlays[i]->Reset();
    }
}

void Overlay::Reset(void) {}

void UpdateScoreOverlays(int a, int b) {
    gStandardOverlays[0]->Update(a, b);
    gStandardOverlays[2]->Update(a, b);
}

void UpdateOverheatOverlay(int player) {
    gStandardOverlays[1]->Update(player, 0);
}

void UpdateLapTitleOverlay(int player) {
    gStandardOverlays[3]->Update(player, 0);
}

void UpdateContinueOverlay(void) {
    gStandardOverlays[4]->Update(9, 17);
}

void UpdateOutOfTimeOverlay(void) {
    gStandardOverlays[5]->Update(0, 0);
}

inline ScoreOverlay::~ScoreOverlay(void) {
    gxForgetTexture(tex);
}

/* Helper name unproven */
inline void ScoreOverlay::DrawStars(ILayout* layout) {
    s32 t = tex;
    u32 color = layout->Find("star_color_1")->color;
    DrawArtElem(layout->FindArt("score_star_art"), color, t);
}

inline void ScoreOverlay::Update(int player, int score) {
    ILayout* layout = GetLayout();
    int diff;
    int art;
    TextElem* p;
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
        DrawStars(layout);
        FindGradeForScore(score);
        p = layout->Find("score");
        if (p) {
            item = *p;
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

inline OverheatOverlay::~OverheatOverlay(void) {}

#pragma push
#pragma opt_propagation off
inline void OverheatOverlay::Update(int player, int unused) {
    RaceCarRec* truck = GetRaceCarRec(player);
    TextElem* a;
    s32 alpha;
    TextElem warn;
    int hot;
    HeatState* s = &state[player];
    TextElem* b;
    ILayout* layout;
    TextElem item;

    hot = truck->f2588 > 0.0f;  // heat
    if (hot) {
        if (!((f32)fabs(s->level - 1.0f) <= __float_epsilon[0])) {
            s->start = gPhysicsTime;
        }
        s->level = 1.0f;
    } else {
        s->level = s->level - 0.033366702f;
    }
    s->rate = truck->f25A0;  // heat rate
    layout = GetLayout();
    if (layout) {
        if (s->level > 0.01f) {
            alpha = 255.0f * s->level;
            a = layout->Find("overheat_text");
            b = layout->Find("overheat_text_end");
            if (a && b) {
                InterpolateTextElement(&item, a, b, Lerp(0.0f, 1.0f, Clamp01(InvLerp(1.0f, 1.4f, gPhysicsTime - s->start))));
                item.color = LerpPackedColor(a->color, b->color, PulseFast());
                item.color &= 0xFFFFFFu;
                item.color |= static_cast<u32>(alpha) << 24;
                u32 glowAlpha = alpha;
                glowAlpha <<= 24;
                u32 glowColor = LerpPackedColor(b->color, a->color, PulseFast());
                glowColor &= 0xFFFFFFu;
                SetInputMask(glowColor | glowAlpha);
                DrawTextElementf(&item, "%s", GetLocalizedString("RaceOverlay:OVERHEAT"));
                SetDefaultOutlineColor();
            }
        } else if (s->rate > 0.66f) {
            a = layout->Find("overheat_warn");
            if (a) {
                warn = *a;
                warn.color = LerpPackedColor(0xC0FFFFFF, 0xFFFF2020, PulseFast());
                DrawTextElemDefault(&warn);
            }
        }
    }
}
#pragma pop

inline void OverheatOverlay::Reset(void) {
    for (int i = 0; i < sizeof(state) / sizeof(state[0]); i++) {
        state[i].start = -999.0f;
        state[i].level = 0.0f;
        state[i].rate = 0.0f;
    }
}

inline GradeOverlay::~GradeOverlay(void) {
    if (sound) {
        delete sound;
    }
}

inline void GradeOverlay::Update(int player, int score) {
    int grade = FindGradeForScore(score);
    ILayout* layout = GetLayout();
    f32 scale;
    TextElem* p;
    const char* name;
    u32 color;
    int popping;
    f32 t;
    TextElem title;
    TextElem item;

    if (layout) {
        DrawLayoutArtByName(layout, "grade_circle", "grade_circle_artset", 0);
        if (grade <= 4 && grade >= 0) {
            if (grade != grades[player]) {
                if (grade == 4) {
                    fadeTimer.start = fadeTimer.Now();
                } else {
                    popTimer.start = popTimer.Now();
                }
            }
            scale = 2.0f - fadeTimer.Progress();
            p = layout->Find("grade_title");
            if (p) {
                title = *p;
                title.scale *= scale;
                color = title.color;
                title.color = LerpPackedColor(color & 0xFFFFFF, color, fadeTimer.Progress());
                DrawTextElemDefault(&title);
            }
            if (grade >= 0) {
                p = layout->Find("grade");
                if (p) {
                    item = *p;
                    name = GetGradeDisplayName(grade);
                    t = popTimer.Now() - popTimer.start;
                    popping = 0;
                    if (t >= 0.0f && t < popTimer.len) {
                        popping = 1;
                    }
                    if (popping) {
                        name = GetGradeDisplayName(grade);
                        if (popTimer.Progress() > 0.5f) {
                            item.scale *= Lerp(1.0f, 1.7f, Clamp01(InvLerp(1.0f, 0.5f, popTimer.Progress())));
                        } else {
                            item.scale *= Lerp(1.7f, 1.0f, Clamp01(InvLerp(0.5f, 0.0f, popTimer.Progress())));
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

inline void GradeOverlay::Reset(void) {
    fadeTimer.start = -999.0f;
    popTimer.start = -999.0f;
}

inline LapTitleOverlay::~LapTitleOverlay(void) {}

inline void LapTitleOverlay::Update(int player, int unused) {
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
                *items++ = layout->Find(name);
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
            seg = 0;
            if (elapsed < keys[1]) {
                seg = 0;
            } else if (elapsed < keys[2]) {
                seg = 1;
            } else if (elapsed < keys[3]) {
                seg = 2;
            }
            t = Lerp(0.0f, 1.0f, Clamp01(InvLerp(keys[seg], keys[seg + 1], elapsed)));
            SetInputMask(0xFFFFFFFF);
            ValidateAndFormatTextElement(left[seg], left[seg + 1], "%s", t, leftText);
            ValidateAndFormatTextElement(right[seg], right[seg + 1], "%s", t, rightText);
            SetDefaultOutlineColor();
        }
    }
}

inline void LapTitleOverlay::Reset(void) {
    state[0].lap = 0;
    state[0].start = -999.0f;
    state[1].lap = 0;
    state[1].start = -999.0f;
    state[2].lap = 0;
    state[2].start = -999.0f;
    state[3].lap = 0;
    state[3].start = -999.0f;
    state[4].lap = 0;
    state[4].start = -999.0f;
    state[5].lap = 0;
    state[5].start = -999.0f;
    state[6].lap = 0;
    state[6].start = -999.0f;
    state[7].lap = 0;
    state[7].start = -999.0f;
}

inline ContinueOverlay::~ContinueOverlay(void) {}

inline void ContinueOverlay::Update(int a, int b) {
    DrawTextElemDefault(FindResItem("continue_prompt"));
}

inline OutOfTimeOverlay::~OutOfTimeOverlay(void) {}

inline void OutOfTimeOverlay::Update(int a, int b) {
    DrawTextElemDefault(FindResItem("timed_out"));
    DrawTextElemDefault(FindResItem("disqualified"));
}
