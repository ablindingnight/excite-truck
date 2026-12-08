// Loading screen (0x8001FD7C-0x8002194C): the tips camera flythrough from camera3.val, the track
// title bars, a random loading tip, the race goals / records panel and the fade in and out. The
// "tips:" messages give the subject; the names are guesses.
#include <string.h>
#include "game/common.h"
#include "game/gart.h"
#include "game/camblend.h"
#include "game/rmtx.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/dashhelper.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"

// LdVec: rvec.h's RVec3.
// One leg of the tips camera sequence.
struct TipCam {
    RMtx start;  // offset 0x0
    RMtx end;    // offset 0x30
    f32 start_fov;   // offset 0x60
    f32 end_fov;     // offset 0x64
    f32 duration;    // offset 0x68
    u8 hermite;      // offset 0x6C
};

struct RaceGoals {
    f32 time_limit;  // offset 0x0
    s32 stars;       // offset 0x4
    s32 laps;        // offset 0x8
};

struct RecordEntry {
    s32 unk0;
    s32 score;  // offset 0x4
    s32 grade;  // offset 0x8
};

struct DrawContext {
    u8 unk0[0x38];
};

#ifdef __MWERKS__
// game/grades.h's Grades as retail's loading saw it: no user destructor (with one, a weak
// __dt__6GradesFv appears here that retail does not have).
class Grades {
public:
    Grades(ValueNode* table);
    int GetThreshold(int grade);

    s32 thresholds[5];  // offset 0x0
    s32 passing;        // offset 0x14
};
#else
#include "game/grades.h"
#endif

class LocString;

extern "C" {
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
int strcmp(const char* a, const char* b);
double cos(double x);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
const char* GetLocalizedString(const char* key);  // localize
int fn_80131264(const char* key);          // localized key exists
void WaitForResourceSet(const char* name);
void* gTextGetFont(const char* name);  // load font
void ReleaseGTextFont(void* font);
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
u32 GetMilliseconds(void);  // milliseconds
void RestartPhysics(void);
void DrawColoredText(const char* text, void* font, f32 x, f32 y, u32 color, int align, f32 scale, f32 a, f32 b);
f32 CalculateTextWidth(void* font, const char* text, f32 scale);
void DrawWrappedText(const char* text, void* font, u32 color, int align, int unk, f32 x, f32 y, f32 width,
                 f32 scale, f32 a, f32 b);
void DrawTexturedQuad(f32 x, f32 y, f32 w, f32 h, s32 tex, f32 u0, f32 v0, f32 u1, f32 v1, u32 color);
void LayoutToScreenPos(f32* out_x, f32* out_y, f32 x, f32 y, int mode);
int GetNamedCameraPose(const char* name, RMtx* frame, f32* fov);
void GetStartLine(f32* center, f32* dir);
f32 GetGroundHeightNoHint(f32 x, f32 z);
void SetSavedCameraPose(RMtx* cam, int unk, f32 fov);
}  // extern "C"
void SetRacingCamera(long, int);
extern "C" {
}  // extern "C"
void EnterVolumeDash(unsigned char);
extern "C" {
int GetWorldFadeAlpha(void);
int GetLastKeyChannel(void);
int IsWidescreen(void);
#ifdef __MWERKS__
int IsVolumeDashOpen(void);  // defined char in voldash.cpp; MWCC callees extend r3, retail callers read it whole
#else
char IsVolumeDashOpen(void);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void ResetTransformMatrix(DrawContext* ctx);
void DrawLoadingScreenElements(DrawContext* ctx);
void FinishUIFrame(void);
void FormatIntWithPrefix(char* buf, int size, s32 value);
void FormatTime(char* buf, int size, int digits, f32 time);
const char* GetDifficultyString(const char* fmt, s32 difficulty, s32 event);
int GetCareerPassingGrade(void);
f32 CalculateTimeLimit(s32 event, s32 difficulty);
int RandomInt(int lo, int hi);
}
const char* GetEventDisplayName(int event);

int IdentGetCurrentSlot(void);
u32 StatsGetValue(int identity, u32 type, s32 event, int slot, u32 def);
char* StatsFormatValue(u32 type, u32 value, char* buf, int size);
const char* StatsGetLabel(u32 type);
RecordEntry* StatsGetHighScore(int identity, s32 event, s32 key, int index);
int GetNumPlayers(void);
const char* GetGradeDisplayName(int grade);
const char* GetTrackFriendlyName(const char* name);
const char* GetTrackEnviron(const char* name);
BOOL OptDirectToTrack(void);
BOOL OptCarImage(void);
BOOL OptCarIcon(void);

#define MAX_TIP_CAMS 8
#define NO_TEXTURE -2

#define COPY_STRING(dst_, src_, size_)                  \
    {                                                   \
        const char* src = (src_);                       \
        int n = (size_);                                \
        char* dst = (dst_);                             \
        while ((*dst++ = *src++) != '\0') {             \
            if (--n <= 0) {                             \
                dst[-1] = '\0';                         \
                break;                                  \
            }                                           \
        }                                               \
    }


s32 gLoadingBarTopTexture = NO_TEXTURE;  // bar1_top.tex
s32 gLoadingBarBottomTexture = NO_TEXTURE;  // bar1_bot.tex
s32 gLoadingBarBackTopTexture = NO_TEXTURE;  // bar1bktop.tex
s32 gLoadingBarBackBottomTexture = NO_TEXTURE;  // bar1bkbot.tex
const char* lbl_80558D8C = "---";

ModuleTag lbl_8055D620;
u32 lbl_8055D628 = ARGB(0x7F, 0, 0, 0);
TipCam gTipCams[MAX_TIP_CAMS];
RaceGoals gLoadingRaceGoals;
s32 gLoadingState;  // 1 while loading, 2 when done
s32 gTipCamCount;  // tip cameras
s32 gCurrentTipCam;  // current tip camera
u32 gTipCameraStartTime;  // tip camera start time
u32 gLoadingStartTime;  // loading start time
u32 gLoadingSkipTime;  // skip time
bool gLoadingActive;  // active
bool gLoadingSkipping;  // skipping
u8 gLoadingTutorial;    // tutorial
bool gShowLoadingTip;  // show tip
bool gLoadingFadingOut;  // fading out
void* gLoadingFont;  // uifnt_o.gtx
void* gLoadingDigitFont;  // digiface.gtx
gArtSet* gLoadingBackArt;  // loadback.img
gArtSet* gLoadingTipsBoxArt;  // tips_box.art
const char* gLoadingTipText;  // tip text
const char* gLoadingTitle;  // title
const char* gLoadingSubtitle;  // subtitle
s32 gLoadingEvent;  // event
s32 gLoadingDifficulty;  // difficulty

void LoadingInit(void) {
    WaitForResourceSet("race.res");
    gLoadingFont = gTextGetFont("uifnt_o.gtx");
    gLoadingDigitFont = gTextGetFont("digiface.gtx");
    gLoadingBackArt = gArtGet("loadback.img");
    gLoadingTipsBoxArt = gArtGet("tips_box.art");
    gLoadingBarTopTexture = LoadTextureByName("bar1_top.tex", 0);
    gLoadingBarBottomTexture = LoadTextureByName("bar1_bot.tex", 0);
    gLoadingBarBackTopTexture = LoadTextureByName("bar1bktop.tex", 0);
    gLoadingBarBackBottomTexture = LoadTextureByName("bar1bkbot.tex", 0);
}

void LoadingShutdown(void) {
    gLoadingState = 0;
    gxForgetTexture(gLoadingBarBackBottomTexture);
    gLoadingBarBackBottomTexture = NO_TEXTURE;
    gxForgetTexture(gLoadingBarBackTopTexture);
    gLoadingBarBackTopTexture = NO_TEXTURE;
    gxForgetTexture(gLoadingBarTopTexture);
    gLoadingBarTopTexture = NO_TEXTURE;
    gxForgetTexture(gLoadingBarBottomTexture);
    gLoadingBarBottomTexture = NO_TEXTURE;
    ReleaseGTextFont(gLoadingFont);
    gLoadingFont = NULL;
    ReleaseGTextFont(gLoadingDigitFont);
    gLoadingDigitFont = NULL;
    gArtForget(gLoadingBackArt);
    gLoadingBackArt = NULL;
    gArtForget(gLoadingTipsBoxArt);
    gLoadingTipsBoxArt = NULL;
}

void LoadingSkip(void) {
    gLoadingSkipping = 1;
    gLoadingSkipTime = GetMilliseconds();
    RestartPhysics();
}

void LoadingResetTimers(void) {
    gTipCameraStartTime = gLoadingStartTime = GetMilliseconds();
    gLoadingSkipTime = 0;
    gLoadingActive = 1;
    gLoadingSkipping = 0;
}

void LoadingStop(void) {
    gLoadingActive = 0;
    gLoadingSkipping = 0;
}

void DrawLoadingText(u32 color) {
    static LocString s_loading("Tips:LOADING");

    DrawColoredText(s_loading.Get(), gLoadingFont, 230.0f, -194.0f, color, 0x12, 0.73333335f, 0.0f, 1.0f);
}

void GetTipKey(int idx, s32 type, char* buf, u32 size) {
    switch (type) {
    case 0x180303:
        SafeSprintf(buf, size, "TipsRing:T%d_DESC", idx + 1);
        break;
    case 0x180201:
        SafeSprintf(buf, size, "TipsZone:T%d_DESC", idx + 1);
        break;
    case 0x180304:
        SafeSprintf(buf, size, "TipsCrush:T%d_DESC", idx + 1);
        break;
    default:
        SafeSprintf(buf, size, "Tips:T%d_DESC", idx + 1);
        break;
    }
}

void OrthonormalizeFrame(RMtx* f) {
    RVec3 up(0.0f, 1.0f, 0.0f);
    RVec3 fwd;
    RVec3 newUp;
    RVec3 right;

    PSVECCrossProduct((const Vec*)&up, (const Vec*)&f->rot.z, (Vec*)&f->rot.x);
    PSVECCrossProduct((const Vec*)&f->rot.z, (const Vec*)&f->rot.x, (Vec*)&f->rot.y);
    right.Set(f->rot.x.x, f->rot.x.y, f->rot.x.z);
    fwd.Set(f->rot.z.x, f->rot.z.y, f->rot.z.z);
    PSVECCrossProduct((const Vec*)&fwd, (const Vec*)&right, (Vec*)&newUp);
    PSVECNormalize((const Vec*)&right, (Vec*)&right);
    PSVECNormalize((const Vec*)&newUp, (Vec*)&newUp);
    PSVECCrossProduct((const Vec*)&right, (const Vec*)&newUp, (Vec*)&fwd);
    f->rot.x = right;
    f->rot.y = newUp;
    f->rot.z = fwd;
}

void LoadingExit(void) {
    EnterVolumeDash(0);
}

int GetLoadingFade(void) {
    s32 t = ((s32)(GetMilliseconds() - gLoadingStartTime) - 300) * 256 / 1000;

    t = MAX(t, 0);
    return 255 - MIN(t, 255);
}

void LoadTipsSequence(void) {
    ValueTable* table;
    ValueNode* seq;
    ValueNode* node;
    int i;

    LoadingResetTimers();
    gTipCamCount = 0;
    gCurrentTipCam = 0;
    table = TryLoadValueTable("camera3.val");
    if (table != NULL) {
        if (table->HasChild("tips_sequence")) {
            seq = table->FindChild("tips_sequence");
            DebugPrint("tips: got tips sequence");
            for (i = 0; (node = seq->GetChildAt(i)) != NULL; i++) {
                if (strcmp(node->GetName(), "camera") == 0) {
                    const char* cam1 = node->GetValue("start_camera");
                    const char* cam2 = node->GetValue("end_camera");
                    TipCam* tc = &gTipCams[gTipCamCount++];

                    if (!GetNamedCameraPose(cam1, &tc->start, &tc->start_fov)) {
                        GamePanic("tips: can't find camera1 %s", cam1);
                    }
                    if (!GetNamedCameraPose(cam2, &tc->end, &tc->end_fov)) {
                        GamePanic("tips: can't find camera2 %s", cam1);
                    }
                    tc->duration = node->GetFloat("duration");
                    tc->hermite = node->GetBool("hermite", 0);
                }
            }
        } else {
            DebugPrint("tips: camera3 does not contain tips sequence");
        }
        FreeValueTable(table);
    }
    gLoadingFadingOut = 0;
    gLoadingActive = !(OptCarImage() || OptCarIcon() || OptDirectToTrack());
    if (gLoadingTutorial) {
        gLoadingActive = 0;
        gLoadingFadingOut = 1;
    }
}

void LoadingStop2(void) {
    LoadingStop();
}

static inline f32 SCurve(f32 t) {
    if (t < -1.0f) {
        return -1.0f;
    }
    if (t > 1.0f) {
        return 1.0f;
    }
    if (t > 0.0f) {
        return t * (-2.0f * t * t) + 3.0f * t * t;
    }
    return t * (-2.0f * t * t) - 3.0f * t * t;
}

static inline f32 LinStep(f32 x, f32 x0, f32 x1, f32 y0, f32 y1) {
    f32 t = (x - x0) / (x1 - x0);
    t = MIN(1.0f, t);
    t = MAX(t, 0.0f);
    return y0 + t * (y1 - y0);
}

void GetTipsCamera(RMtx* out, f32* out_fov) {
    RMtx cam;
    f32 center[2];
    f32 dir[2];
    f32 k;
    f32 fov;
    s32 t;

    Vec* right = (Vec*)&cam.rot.x;
    right->x = 1.0f;
    right->y = 0.0f;
    right->z = 0.0f;
    cam.rot.y.x = 0.0f;
    cam.rot.y.y = 1.0f;
    cam.rot.y.z = 0.0f;
    cam.rot.z.x = 0.0f;
    cam.rot.z.y = 0.0f;
    cam.rot.z.z = 1.0f;
    cam.pos.x = 0.0f;
    cam.pos.y = 0.0f;
    cam.pos.z = 0.0f;
    GetStartLine(center, dir);
    cam.pos.x = center[0];
    cam.pos.y = 0.0f;
    cam.pos.z = center[1];
    cam.rot.z.x = dir[0];
    cam.rot.z.y = 0.0f;
    cam.rot.z.z = dir[1];
    PSVECCrossProduct((const Vec*)&cam.rot.y, (const Vec*)&cam.rot.z, right);
    t = GetMilliseconds() - gLoadingStartTime;
    f32 phase = (t % 50000) / 50000.0f;
    f32 angle = 6.2831855f * phase;
    k = 5.0f + 20.0f * (1.0f + -(f32)cos(angle));
    cam.pos.x += cam.rot.z.x * k;
    cam.pos.y += cam.rot.z.y * k;
    cam.pos.z += cam.rot.z.z * k;
    cam.pos.y = 10.0f + GetGroundHeightNoHint(cam.pos.x, cam.pos.z);
    fov = 1.5707964f;
    if (gTipCamCount > 0) {
        TipCam* tc = &gTipCams[gCurrentTipCam];
        f32 s = 0.001f * (s32)(GetMilliseconds() - gTipCameraStartTime);

        if (s > tc->duration) {
            gCurrentTipCam = (gCurrentTipCam + 1) % gTipCamCount;
            gTipCameraStartTime = GetMilliseconds();
        }
        s = LinStep(s, 0.0f, tc->duration, 0.0f, 1.0f);
        if (tc->hermite) {
            s = SCurve(s);
        }
        InterpolateCameraMatrix(&cam, &tc->start, &tc->end, s);
        OrthonormalizeFrame(&cam);
        fov = tc->start_fov + s * (tc->end_fov - tc->start_fov);
    }
    *out = cam;
    *out_fov = fov;
}

void LoadingUpdate(void) {
    if (gLoadingActive && !gLoadingSkipping) {
        GetMilliseconds();
    }
    if (gLoadingActive && gLoadingSkipping) {
        if (GetWorldFadeAlpha() > 0xF0 || (s32)(GetMilliseconds() - gLoadingSkipTime) > 1200) {
            gLoadingSkipping = 0;
            gLoadingActive = 0;
        }
    }
    if (gLoadingActive) {
        RMtx cam;
        f32 fov;

        GetTipsCamera(&cam, &fov);
        SetSavedCameraPose(&cam, 0, fov);
        SetRacingCamera(0x15, -1);
    }
}

void DrawLoadingBackground(int alpha) {
    f32 width = ((16.0f / 9.0f) * gScreenWidth) / (4.0f / 3.0f);
    f32 height = gScreenHeight;

    DrawArtPictureRect(gLoadingBackArt, -0.5f * width, 0.5f * height, 0.0f, width, height, 0, (alpha << 24) | 0xFFFFFF);
}


void GetRecordString(u32 kind, char* buf, int size) {
    u32 value = StatsGetValue(IdentGetCurrentSlot(), kind, gLoadingEvent, gLoadingDifficulty, -1);

    if (value != 0xFFFFFFFF) {
        StatsFormatValue(kind, value, buf, size);
    } else {
        COPY_STRING(buf, lbl_80558D8C, size);
    }
}

static inline f32 ScreenLeft(void) {
    return -0.5f * gScreenWidth;
}

static inline f32 ScreenTop(void) {
    return 0.5f * gScreenHeight;
}

void DrawLoadingScreen(int alpha, f32 t) {
    f32 offset;
    f32 x0;
    f32 x1;
    f32 y0;
    f32 y1;
    f32 y2;
    u32 color;
    u32 bar_colors[3];
    u32 bar_color;
    f32 title_x;
    f32 title_y;
    f32 sub_x;
    f32 sub_y;
    BOOL show_goals;

    offset = IsWidescreen() ? -107.0f : 0.0f;
    x0 = -0.5f * gScreenWidth + offset;
    x1 = 256.0f + x0;
    y0 = 0.5f * gScreenHeight;
    y1 = y0 - 256.0f;
    y2 = y1 - 256.0f;
    color = (alpha << 24) | 0xFFFFFF;
    bar_colors[0] = 0xFF259327;
    bar_colors[1] = 0xFFB71B00;
    bar_colors[2] = 0xFF003FA8;
    bar_color = bar_colors[gLoadingDifficulty];
    if (gLoadingTutorial) {
        bar_color = 0;
    }
    DrawTexturedQuad(x0, y0, x1 - x0, y0 - y1, gLoadingBarBackTopTexture, 0.0f, 0.0f, 1.0f, 1.0f, bar_color);
    DrawTexturedQuad(x0, y1, x1 - x0, y1 - y2, gLoadingBarBackBottomTexture, 0.0f, 0.0f, 1.0f, 1.0f, bar_color);
    DrawTexturedQuad(x0, y0, x1 - x0, y0 - y1, gLoadingBarTopTexture, 0.0f, 0.0f, 1.0f, 1.0f, color);
    DrawTexturedQuad(x0, y1, x1 - x0, y1 - y2, gLoadingBarBottomTexture, 0.0f, 0.0f, 1.0f, 1.0f, color);
    LayoutToScreenPos(&title_x, &title_y, 65.0f, 40.0f, 2);
    LayoutToScreenPos(&sub_x, &sub_y, 65.0f, 84.0f, 2);
    DrawColoredText(gLoadingTitle, gLoadingFont, title_x, title_y, color, 9, 1.1733334f, 0.0f, 1.0f);
    DrawColoredText(gLoadingSubtitle, gLoadingFont, sub_x, sub_y, color, 9, 0.88000005f, 0.0f, 1.0f);
    show_goals = !gShowLoadingTip;
    if (!gLoadingTutorial && gShowLoadingTip) {
        f32 eased = SCurve(t);
        f32 panelSlide = gScreenWidth * (4.0f * eased);
        f32 box_h = 140.0f;
        f32 box_y = 0.5f * box_h - 80.0f;
        f32 box_x = panelSlide - 225.0f;
        DrawLoadingScreenBackground(((((alpha * 192) / 255) << 24) | 0xFFFFFF), box_x, box_y, 450.0f, box_h, gLoadingTipsBoxArt);

        static LocString s_title("Tips:TITLE");
        CalculateTextWidth(gLoadingFont, s_title.Get(), 1.0f);
        DrawWrappedText(gLoadingTipText, gLoadingFont, -1, 0x11, 0, 20.0f + box_x, box_y - 50.0f, 410.0f, 0.51333332f,
                    0.0f, 1.0f);
    }
    if (!gLoadingTutorial && show_goals && GetNumPlayers() == 1) {
        f32 eased = SCurve(t);
        f32 panelLeft = 160.0f;
        f32 panel_x = gScreenWidth * (eased * 4.0f) - panelLeft;
        DrawLoadingScreenBackground((((alpha * 192) / 255) << 24) | 0xFFFFFF, panel_x, 40.0f, 320.0f, panelLeft, gLoadingTipsBoxArt);

        int rows[3] = {10, 8, 9};
        int* row = rows;
        for (int i = 0; i < sizeof(rows) / sizeof(rows[0]); row++, i++) {
            int kind = *row;
            const char* label = "";
            char value[0x40] = {0};
            f32 y;

            switch (kind) {
            case 4:
                label = StatsGetLabel(0x22205);
                GetRecordString(0x22205, value, sizeof(value));
                break;
            case 0:
                label = StatsGetLabel(0x40901);
                GetRecordString(0x40901, value, sizeof(value));
                break;
            case 1:
                label = StatsGetLabel(0x40902);
                GetRecordString(0x40902, value, sizeof(value));
                break;
            case 2:
                label = StatsGetLabel(0x41206);
                GetRecordString(0x41206, value, sizeof(value));
                break;
            case 5:
                label = StatsGetLabel(0x20507);
                GetRecordString(0x20507, value, sizeof(value));
                break;
            case 3:
                value[0] = '\0';
                label = "";
                break;
            case 9:
                label = GetLocalizedString("Loading:LAPS");
                FormatIntWithPrefix(value, sizeof(value), gLoadingRaceGoals.laps);
                break;
            case 10:
                if (GetNumPlayers() == 1) {
                    label = GetLocalizedString("Loading:STARS");
                    FormatIntWithPrefix(value, sizeof(value), gLoadingRaceGoals.stars);
                } else {
                    value[0] = '\0';
                    label = "";
                }
                break;
            case 8:
                if (GetNumPlayers() == 1) {
                    label = GetLocalizedString("Loading:TIME_LIMIT");
                    FormatTime(value, sizeof(value), 2, gLoadingRaceGoals.time_limit);
                } else {
                    value[0] = '\0';
                    label = "";
                }
                break;
            case 6: {
                RecordEntry* rec = StatsGetHighScore(IdentGetCurrentSlot(), gLoadingEvent, gLoadingDifficulty, 0);
                if (rec != NULL && rec->grade >= 0) {
                    COPY_STRING(value, GetGradeDisplayName(rec->grade), sizeof(value));
                } else {
                    COPY_STRING(value, lbl_80558D8C, sizeof(value));
                }
                label = GetLocalizedString("Records:LOAD_GRADE");
                break;
            }
            case 7: {
                RecordEntry* rec = StatsGetHighScore(IdentGetCurrentSlot(), gLoadingEvent, gLoadingDifficulty, 0);
                if (rec != NULL && rec->score >= 0) {
                    FormatIntWithPrefix(value, sizeof(value), rec->score);
                } else {
                    COPY_STRING(value, lbl_80558D8C, sizeof(value));
                }
                label = GetLocalizedString("Records:LOAD_SCORE");
                break;
            }
            }
            y = -5.0f - 36.0f * i;
            DrawColoredText(label, gLoadingFont, 20.0f + panel_x, y, color, 0x11, 0.6673333f, 0.0f, 1.0f);
            if (kind != 8) {
                DrawColoredText(value, gLoadingFont, 320.0f + panel_x - 20.0f, y, color, 0x12, 0.6673333f, 0.0f, 1.0f);
            } else {
                DrawColoredText(value, gLoadingDigitFont, 5.0f + (320.0f + panel_x - 20.0f), 1.0f + y, color, 0x12, 0.9009f, 0.0f, 1.0f);
            }
        }
    }
}

int LoadingDraw(void) {
    int fade;
    f32 t;

    if (!gLoadingActive) {
        return 0;
    }
    fade = GetLoadingFade();
    if (fade > 0) {
        DrawLoadingBackground(fade);
    }
    if (fade > 0) {
        t = 0.0f;
    } else {
        t = GetWorldFadeAlpha() / 255.0f;
    }
    DrawLoadingScreen(0xFF, t);
    if (!IsVolumeDashOpen()) {
        static LocString s_continue("ResultsOverlay:PRESS_TO_CONTINUE");
        static LocString s_options("ResultsOverlay:PRESS_FOR_OPTIONS");

        DrawColoredText(s_options.Get(), gLoadingFont, -107.0f, -190.0f, -1, 0x14, 0.73333335f, 0.0f, 1.0f);
        DrawColoredText(s_continue.Get(), gLoadingFont, 107.0f, -190.0f, -1, 0x14, 0.73333335f, 0.0f, 1.0f);
    }
    return 1;
}

int LoadingHandleKey(int key) {
    if (gLoadingActive) {
        if (!gLoadingSkipping && !GetWorldFadeAlpha() && !GetLastKeyChannel()) {
            switch (key) {
            case 0x58:
                LoadingSkip();
                break;
            case 0x1B:
                LoadingExit();
                break;
            }
        }
        return 1;
    }
    return 0;
}

s32 gLastLoadingTip = -1;  // last tip shown

void LoadingBegin(EventInfo* __restrict info, s32 difficulty) {
    static char s_key[0x40];
    s32 type;
    EventInfo* ev;
    int count;
    int tries;
    int tip;

    gLoadingState = 1;
    LoadingResetTimers();
    gLoadingTitle = GetTrackFriendlyName(GetTrackEnviron(GetTrack(info->track)->name));
    gLoadingSubtitle = info->node->GetString("friendly_name", GetEventDisplayName(info->id));
    gLoadingTutorial = info->node->Has("tutorial");
    if (gLoadingTutorial) {
        gLoadingTitle = GetLocalizedString("TIPS:TutorialTitle");
    }
    type = info->type;
    s32 id = info->id;
    gLoadingDifficulty = difficulty;
    gLoadingEvent = id;
    gShowLoadingTip = type != 0x180302;
    ev = GetEvent(gLoadingEvent);
    GetTrack(ev->track);
    gLoadingRaceGoals.laps = ev->laps;
    {
        ValueNode* table = ev->node->FindChild(GetDifficultyString("grade_table", gLoadingDifficulty, gLoadingEvent));
        if (table != NULL) {
            Grades grades(table);
            int grade = GetCareerPassingGrade();
            if (grade == -1) {
                grade = grades.passing;
            }
            gLoadingRaceGoals.stars = grades.GetThreshold(grade);
        }
    }
    gLoadingRaceGoals.time_limit = CalculateTimeLimit(gLoadingEvent, difficulty);
    for (count = 0;; count++) {
        GetTipKey(count, type, s_key, sizeof(s_key));
        if (!fn_80131264(s_key)) {
            break;
        }
    }
    if (count == 0) {
        count = 1;
    }
    for (tries = 0; tries < 10; tries++) {
        tip = RandomInt(1, count);
        if (tip != gLastLoadingTip) {
            break;
        }
    }
    gLastLoadingTip = tip;
    GetTipKey(tip, type, s_key, sizeof(s_key));
    gLoadingTipText = GetLocalizedString(s_key);
}

void LoadingStop3(void) {
    LoadingStop();
}

void DrawLoadingFull(void) {
    DrawLoadingBackground(0xFF);
    DrawLoadingScreen(0xFF, 0.0f);
    DrawLoadingText(-1);
}

void LoadingFinish(void) {
    gLoadingState = 2;
}

void LoadingNop(void) {}

void DrawLoadingTextOnly(void) {
    DrawLoadingText(-1);
}

BOOL IsLoadingActive(void) {
    return gLoadingActive && !gLoadingSkipping;
}

BOOL IsLoading(void) {
    return gLoadingActive;
}

BOOL IsLoadingFading(void) {
    if (gLoadingActive) {
        return GetLoadingFade() > 0;
    }
    return 0;
}

BOOL LoadingFrame(void) {
    if (gLoadingState != 0) {
        DrawContext ctx;

        ResetTransformMatrix(&ctx);
        DrawLoadingScreenElements(&ctx);
        switch (gLoadingState) {
        case 2:
            DrawLoadingTextOnly();
            break;
        case 1:
            DrawLoadingFull();
            break;
        }
        FinishUIFrame();
        return 1;
    }
    return 0;
}

BOOL IsLoadingDone(void) {
    if (gLoadingFadingOut) {
        return 0;
    }
    return !(gLoadingActive && !gLoadingSkipping);
}


void LoadingFadeOut(void) {
    if (gLoadingFadingOut) {
        s32 dt = GetMilliseconds() - gLoadingStartTime;

        if (dt < 1500) {
            f32 s = MIN(1.0f, (dt - 500.0f) / 1000.0f);
            f32 a;
            int alpha;

            s = MAX(s, 0.0f);
            a = Lerp(255.0f, 0.0f, s);
            alpha = a < 0.0f ? a - 0.5f : 0.5f + a;

            if (alpha > 0) {
                DrawLoadingBackground(alpha);
                DrawLoadingScreen(alpha, 0.0f);
            }
        } else {
            gLoadingFadingOut = 0;
        }
    }
}

void LoadingInitHook(void) {
    LoadingInit();
}

void LoadingShutdownHook(void) {
    LoadingShutdown();
}
