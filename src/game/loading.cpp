// The loading screen before each race, and the tips camera behind it. A race (gamedo.cpp SetupGameDo) shows it twice:
// 1. The menus' load screen (loadscrn.cpp) calls LoadingBegin, which picks the title (the country, or "Tutorial"), the
//    subtitle (the event's name), the goals and a tip; loadscrn draws it and LOADING for 1 s, fading in from black.
// 2. Once the track has loaded, the race overlays (LoadTipsSequence) put it up again over the live track: the picture
//    (loadback.img) fades out at 0.3-1.3 s; the tips camera glides between the course's named views (camera3.val
//    tips_sequence: mostly 3 s holds and 60 s glides, looping). The race waits, green flag put off (deity), every truck
//    held braked (carbody), engines faded (engsnd), until remote 1's 2 button (OK) starts it (LoadingSkip: the race
//    restarts through black as the boxes slide off right); + opens Sound Options. Retry and the escape menu's Restart
//    don't show it again. Tutorials: no boxes, no wait; it fades out at 0.5-1.5 s.
// After the race: a black frame with only LOADING (loadscrn.cpp FinishLoadingScreen) as the menus come back.
// Boxes: Excite Race (1 player): Stars Required (grade B's cutoff, S's once the cup is passed), Time Limit (the race
// clock's), Laps; Challenge (Zone, Freestyle, Crush): a random tip of that mode; Versus (2 players): neither. Bars by
// difficulty: green 0 (Excite, Normal, Versus), red 1 (Super), blue 2 (Mirror). The tips camera also films the results
// from 4 s after the race ends (namedcam) and in tutorials. Unused: the record rows, GetRecordString (3 rows listed).
// Never true or seen: the command-line tests (none passed); the start-line camera (reachable courses have legs).
// Talks to: loadscrn, overlay, gameloop, tutorial, namedcam (the camera), pathcareer, betarace, grades, deity, physics.
#include "game/namedcam.h"
#include "game/cammgr.h"
#include "game/pathcareer.h"
#include "game/betarace.h"

struct HighScore;
#include "game/vidsetup.h"
#include "game/matrixutil.h"
#include <string.h>

#include "game/common.h"
#include "game/sfline.h"
#include "game/stattype.h"
#include "game/voldash.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include "game/highscore.h"
#include "game/res.h"
#include "game/stats.h"
#include "game/eve.h"
#include "game/difficulty.h"
#include "game/race.h"
#include "game/driver.h"
#include "game/physics.h"
#include "game/ident.h"
#include "game/keybd.h"
#include "game/random.h"
#include "game/gameloop.h"
#include "game/cmdline.h"
#include "game/kernel.h"
#include "game/loading.h"
#include "game/ovlayout.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/camblend.h"
#include "game/rmtx.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/dashhelper.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/eventtype.h"
#include "game/keycode.h"
#include "game/argb.h"
#include "game/round.h"
#include "game/floatops.h"

// One leg of the tips camera sequence.
struct TipCam {
    // The poses of the named cameras (camera3.val "namedcam") that "start_camera" and "end_camera" name; fovs are in
    // radians.
    ValMatrix start;  // offset 0x0
    ValMatrix end;    // offset 0x30
    f32 start_fov;   // offset 0x60
    f32 end_fov;     // offset 0x64
    // "duration": seconds the leg takes before the next one starts.
    f32 duration;    // offset 0x68
    // "hermite" (default no): ease the blend.
    u8 hermite;      // offset 0x6C
};

struct RaceGoals {
    // In seconds, from CalculateTimeLimit.
    f32 time_limit;  // offset 0x0
    // Stars Required: the grade_table cutoff of the career goal grade (B, or S once the cup is passed), else of the
    // table's passing grade.
    s32 stars;       // offset 0x4
    s32 laps;        // offset 0x8
};

#include "game/grades.h"
#include "game/strcopy.h"
#include "game/ease.h"
#include "game/v2.h"

class LocString;

#define MAX_TIP_CAMS 8
#define NO_TEXTURE -2

s32 gLoadingBarTopTexture = NO_TEXTURE;  // bar1_top.tex
s32 gLoadingBarBottomTexture = NO_TEXTURE;  // bar1_bot.tex
s32 gLoadingBarBackTopTexture = NO_TEXTURE;  // bar1bktop.tex
s32 gLoadingBarBackBottomTexture = NO_TEXTURE;  // bar1bkbot.tex
const char* gNoRecordText = "---";

TipCam gTipCams[MAX_TIP_CAMS];
RaceGoals gLoadingRaceGoals;
// gLoadingState is what LoadingFrame draws: nothing, the full loading screen or only the LOADING text. LoadingBegin
// sets it active, LoadingFinish done, LoadingShutdown idle. The in-race screen's flag is gLoadingActive.
enum LoadingState {
    kLoadingIdle = 0,    // no loading screen
    kLoadingActive = 1,  // loading
    kLoadingDone = 2     // done: only the text is drawn
};
s32 gLoadingState;  // LoadingState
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
GTextFont* gLoadingFont;  // uifnt_o.gtx
GTextFont* gLoadingDigitFont;  // digiface.gtx
gArtSet* gLoadingBackArt;  // loadback.img
gArtSet* gLoadingTipsBoxArt;  // tips_box.art
const char* gLoadingTipText;  // tip text
const char* gLoadingTitle;  // title
const char* gLoadingSubtitle;  // subtitle
s32 gLoadingEvent;  // event
s32 gLoadingDifficulty;  // difficulty

// Waits for race.res, then loads the loading screen's two fonts, its background and tips box art and the four loading
// bar textures.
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

// Goes idle and frees the bar textures, the fonts and the art.
void LoadingShutdown(void) {
    gLoadingState = kLoadingIdle;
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

// Starts skipping the loading screen: notes the time and restarts the physics.
void LoadingSkip(void) {
    gLoadingSkipping = 1;
    gLoadingSkipTime = GetMilliseconds();
    RestartPhysics();
}

// Starts the loading screen: both the start time and the tip camera's start are now, and it is active and not
// skipping.
void LoadingActivate(void) {
    gTipCameraStartTime = gLoadingStartTime = GetMilliseconds();
    gLoadingSkipTime = 0;
    gLoadingActive = 1;
    gLoadingSkipping = 0;
}

// Clears both the loading active flag and the skip flag.
void LoadingStop(void) {
    gLoadingActive = 0;
    gLoadingSkipping = 0;
}

// Draws the "Tips:LOADING" text at (230, -194) in the color.
void DrawLoadingText(u32 color) {
    static LocString s_loading("Tips:LOADING");

    DrawColoredText(s_loading.Get(), gLoadingFont, 230.0f, -194.0f, color, 0x12, 11.0f / 15.0f, 0.0f, 1.0f);
}

// Writes the string key of tip idx + 1 for the event type: TipsRing for Freestyle (3 ship), TipsZone (4), TipsCrush
// (4), else Tips (Excite: no Tips:T keys ship, and Excite shows no tip).
void GetTipKey(int idx, s32 type, char* buf, u32 size) {
    switch (type) {
    case kEventFreestyle:
        SafeSprintf(buf, size, "TipsRing:T%d_DESC", idx + 1);
        break;
    case kEventZone:
        SafeSprintf(buf, size, "TipsZone:T%d_DESC", idx + 1);
        break;
    case kEventCrush:
        SafeSprintf(buf, size, "TipsCrush:T%d_DESC", idx + 1);
        break;
    default:
        SafeSprintf(buf, size, "Tips:T%d_DESC", idx + 1);
        break;
    }
}

// Orthonormalizes the frame's rotation using positive Y as up, leaving its position alone.
void OrthonormalizeFrame(ValMatrix* f) {
    RVec3 up(0.0f, 1.0f, 0.0f);
    OrthonormalizeBasis(f->rot, up);
}

// Opens Sound Options (the volume dash) from loading with the escape-menu flag clear and no background draw callback.
void LoadingOpenOptions(void) {
    EnterVolumeDash(0);
}

// A value falling from 255 to 0 between 0.3 s and about 1.3 s after the loading started.
int GetLoadingFade(void) {
    s32 t = ((s32)(GetMilliseconds() - gLoadingStartTime) - 300) * 256 / 1000;

    t = MAX(t, 0);
    return 255 - MIN(t, 255);
}

// InitRaceOverlays calls it once per race (not on Retry or Restart): resets the clocks, reads up to 8 tips camera legs
// (not checked; Finland's Opt 3 has 8) from camera3.val's "tips_sequence" and puts the screen up, except in tutorials,
// which get only the fade out (LoadingFadeOut).
void LoadTipsSequence(void) {
    ValueTable* table;
    ValueNode* seq;
    ValueNode* node;
    int i;

    LoadingActivate();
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
                    // If camera2 is missing, GamePanic gets cam1's name but halts without displaying it.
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
    // Always 1 here: the three command-line options are never set (see top).
    gLoadingActive = !(OptCarImage() || OptCarIcon() || OptDirectToTrack());
    if (gLoadingTutorial) {
        gLoadingActive = 0;
        gLoadingFadingOut = 1;
    }
}

// Clears the active and skipping flags when the race overlays shut down.
void LoadingStopForOverlays(void) {
    LoadingStop();
}


// The tips camera and fov, for the loading screen, the tutorials and the results (namedcam.cpp, from 4 s after the race
// ends): a blend through the legs in turn, looping. With none, a 90-degree camera 10 m over the ground, 5 to 45 m down
// the track from the start line and back every 50 s; it is worked out each call but never shown (see top).
void GetTipsCamera(ValMatrix* out, f32* out_fov) {
    ValMatrix cam;
    V2 center;
    V2 dir;
    f32 k;
    f32 fov;
    s32 t;

    cam.Identity();
    GetStartLine(&center, &dir);
    FromGround(&cam.pos, &center);
    FromGround(&cam.rot.z, &dir);
    PSVECCrossProduct(&cam.rot.y, &cam.rot.z, &cam.rot.x);
    t = GetMilliseconds() - gLoadingStartTime;
    f32 phase = (t % 50000) / 50000.0f;
    f32 angle = 2.0f * M_PI * phase;
    k = 5.0f + 20.0f * (-(f32)cos(angle) + 1.0f);
    cam.pos.AddScaled(cam.rot.z, k);
    cam.pos.y = 10.0f + GetGroundHeightNoHint(cam.pos.x, cam.pos.z);
    fov = DegToRad(90.0f);
    if (gTipCamCount > 0) {
        TipCam* tc = &gTipCams[gCurrentTipCam];
        f32 s = 0.001f * (s32)(GetMilliseconds() - gTipCameraStartTime);

        if (s > tc->duration) {
            gCurrentTipCam = (gCurrentTipCam + 1) % gTipCamCount;
            gTipCameraStartTime = GetMilliseconds();
        }
        s = LerpRange(0.0f, tc->duration, 0.0f, 1.0f, s);
        if (tc->hermite) {
            s = Ease(s);
        }
        InterpolateCameraMatrix(&cam, &tc->start, &tc->end, s);
        OrthonormalizeFrame(&cam);
        fov = Lerp(tc->start_fov, tc->end_fov, s);
    }
    *out = cam;
    *out_fov = fov;
}

// Each frame (game_loop, before UpdateWorld): while skipping, ends the screen once the world fade is above 0xF0 or
// 1.2 s have passed; while it is still up, every view gets the tips camera (kCamSavedPose).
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
        ValMatrix cam;
        f32 fov;

        GetTipsCamera(&cam, &fov);
        SetSavedCameraPose(&cam, 0, fov);
        SetRacingCamera(kCamSavedPose, -1);
    }
}

// Draws the background art with the alpha, centered, 4/3 of the screen width wide (16:9 over 4:3) and the screen
// height high.
void DrawLoadingBackground(int alpha) {
    f32 width = ((16.0f / 9.0f) * gScreenWidth) / (4.0f / 3.0f);
    f32 height = gScreenHeight;

    DrawArtPictureRect(gLoadingBackArt, -0.5f * width, 0.5f * height, 0.0f, width, height, 0, (alpha << 24) | 0xFFFFFF);
}


// Unused: (see top) only the goals panel's record rows call it. Would write the player's record of that kind for the
// event and difficulty, or "---" when there is none.
void GetRecordString(u32 kind, char* buf, int size) {
    u32 value = StatsGetValue(IdentGetCurrentSlot(), kind, gLoadingEvent, gLoadingDifficulty, -1);

    if (value != 0xFFFFFFFF) {
        StatsFormatValue(kind, value, buf, size);
    } else {
        SafeStrCopy(buf, gNoRecordText, size);
    }
}

// Draws the bars at the left (back layer tinted by difficulty, color 0 in tutorials), the title and subtitle and,
// outside tutorials, the tip box (non-Excite events) or the goals panel (Excite, one player). alpha fades all of it but
// the bars' back layer and the tip text; the boxes slide right off as t goes to 1.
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
    color = ARGB(alpha, 0xFF, 0xFF, 0xFF);
    bar_colors[0] = 0xFF259327;
    bar_colors[1] = 0xFFB71B00;
    bar_colors[2] = 0xFF003FA8;
    bar_color = bar_colors[gLoadingDifficulty];
    if (gLoadingTutorial) {
        bar_color = 0;
    }
    // The title bar art (back layer tinted by difficulty, front layer faded by alpha), then the title and subtitle.
    DrawTexturedQuad(x0, y0, x1 - x0, y0 - y1, gLoadingBarBackTopTexture, 0.0f, 0.0f, 1.0f, 1.0f, bar_color);
    DrawTexturedQuad(x0, y1, x1 - x0, y1 - y2, gLoadingBarBackBottomTexture, 0.0f, 0.0f, 1.0f, 1.0f, bar_color);
    DrawTexturedQuad(x0, y0, x1 - x0, y0 - y1, gLoadingBarTopTexture, 0.0f, 0.0f, 1.0f, 1.0f, color);
    DrawTexturedQuad(x0, y1, x1 - x0, y1 - y2, gLoadingBarBottomTexture, 0.0f, 0.0f, 1.0f, 1.0f, color);
    LayoutToScreenPos(&title_x, &title_y, 65.0f, 40.0f, 2);
    LayoutToScreenPos(&sub_x, &sub_y, 65.0f, 84.0f, 2);
    DrawColoredText(gLoadingTitle, gLoadingFont, title_x, title_y, color, 9, 1.1f * (16.0f / 15.0f), 0.0f, 1.0f);
    DrawColoredText(gLoadingSubtitle, gLoadingFont, sub_x, sub_y, color, 9, 1.1f * (12.0f / 15.0f), 0.0f, 1.0f);
    show_goals = !gShowLoadingTip;
    // The tip panel (not in tutorials): in place at t = 0, moving right off the screen as t rises.
    if (!gLoadingTutorial && gShowLoadingTip) {
        f32 eased = Ease(t);
        f32 panelSlide = gScreenWidth * (4.0f * eased);
        f32 box_h = 140.0f;
        f32 box_y = 0.5f * box_h - 80.0f;
        f32 box_x = panelSlide - 225.0f;
        DrawNineSliceBox(((((alpha * 192) / 255) << 24) | 0xFFFFFF), box_x, box_y, 450.0f, box_h, gLoadingTipsBoxArt);

        static LocString s_title("Tips:TITLE");
        // The "Tip" title is measured but never drawn.
        CalculateTextWidth(gLoadingFont, s_title.Get(), 1.0f);
        DrawWrappedText(gLoadingTipText, gLoadingFont, -1, 0x11, 0, 20.0f + box_x, box_y - 50.0f, 410.0f,
                        1.1f * (7.0f / 15.0f), 0.0f, 1.0f);
    }
    // The goals panel (Excite, one player): Stars Required, Time Limit and Laps, top to bottom; it slides right off
    // the screen as t rises. Unused: (see top) the record rows, cases 0-7.
    if (!gLoadingTutorial && show_goals && GetNumPlayers() == 1) {
        f32 eased = Ease(t);
        f32 panel_x = gScreenWidth * (eased * 4.0f) - 160.0f;
        DrawNineSliceBox((((alpha * 192) / 255) << 24) | 0xFFFFFF, panel_x, 40.0f, 320.0f, 160.0f,
                         gLoadingTipsBoxArt);

        int rows[3] = {10, 8, 9};
        for (int i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
            int row = rows[i];
            const char* label = "";
            char value[0x40] = {0};
            f32 y;

            switch (row) {
            case 4:
                label = StatsGetLabel(kStatFinish);
                GetRecordString(kStatFinish, value, sizeof(value));
                break;
            case 0:
                label = StatsGetLabel(kStatJump);
                GetRecordString(kStatJump, value, sizeof(value));
                break;
            case 1:
                label = StatsGetLabel(kStatDrift);
                GetRecordString(kStatDrift, value, sizeof(value));
                break;
            case 2:
                label = StatsGetLabel(kStatCloseCall);
                GetRecordString(kStatCloseCall, value, sizeof(value));
                break;
            case 5:
                label = StatsGetLabel(kStatRaceTime);
                GetRecordString(kStatRaceTime, value, sizeof(value));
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
                HighScore* rec = StatsGetHighScore(IdentGetCurrentSlot(), gLoadingEvent, gLoadingDifficulty, 0);
                if (rec != NULL && rec->grade >= 0) {
                    SafeStrCopy(value, GetGradeDisplayName(rec->grade), sizeof(value));
                } else {
                    SafeStrCopy(value, gNoRecordText, sizeof(value));
                }
                label = GetLocalizedString("Records:LOAD_GRADE");
                break;
            }
            case 7: {
                HighScore* rec = StatsGetHighScore(IdentGetCurrentSlot(), gLoadingEvent, gLoadingDifficulty, 0);
                if (rec != NULL && rec->score >= 0) {
                    FormatIntWithPrefix(value, sizeof(value), rec->score);
                } else {
                    SafeStrCopy(value, gNoRecordText, sizeof(value));
                }
                label = GetLocalizedString("Records:LOAD_SCORE");
                break;
            }
            }
            // Only the time limit uses the digit font and a separate alignment offset
            y = -5.0f - 36.0f * i;
            DrawColoredText(label, gLoadingFont, 20.0f + panel_x, y, color, 0x11, 0.91 * (11.0 / 15.0), 0.0f, 1.0f);
            if (row != 8) {
                DrawColoredText(value, gLoadingFont, 320.0f + panel_x - 20.0f, y, color, 0x12, 0.91 * (11.0 / 15.0),
                                0.0f, 1.0f);
            } else {
                DrawColoredText(value, gLoadingDigitFont, 5.0f + (320.0f + panel_x - 20.0f), 1.0f + y, color, 0x12,
                                0.9009f, 0.0f, 1.0f);
            }
        }
    }
}

// While the in-race screen is up, draws it (its picture fading out first) and, unless Sound Options is open, the
// "+ Sound Options" and "2 OK" prompts; returns 1, which stops DrawRaceOverlay drawing the popup, tutorial and race
// overlays.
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

        DrawColoredText(s_options.Get(), gLoadingFont, -107.0f, -190.0f, -1, 0x14, 11.0f / 15.0f, 0.0f, 1.0f);
        DrawColoredText(s_continue.Get(), gLoadingFont, 107.0f, -190.0f, -1, 0x14, 11.0f / 15.0f, 0.0f, 1.0f);
    }
    return 1;
}

// While the loading screen is active (not skipping, no world fade, and the key from pad channel 0): 'X' (the 2
// button) skips it and Escape (the + button) calls LoadingOpenOptions, which opens the volume dash. Returns 1
// while it is active, even when the key did nothing.
int LoadingHandleKey(int key) {
    if (gLoadingActive) {
        if (!gLoadingSkipping && !GetWorldFadeAlpha() && !GetLastKeyChannel()) {
            switch (key) {
            case 'X':
                LoadingSkip();
                break;
            case kKeyEscape:
                LoadingOpenOptions();
                break;
            }
        }
        return 1;
    }
    return 0;
}

s32 gLastLoadingTip = -1;  // last tip shown

// The menus' load screen (loadscrn.cpp) calls it once per race: the title is the friendly name of the track's environ
// (its country; "Tutorial" for a tutorial event), the subtitle the event's friendly_name; the goals: laps, Stars
// Required (the cutoff of the career goal grade, B or S once the cup is passed, else of the table's passing grade; kept
// from the last race when the difficulty has no table, which no career event lacks), the time limit; a random tip of
// the event type, T1 up to the last that ships, all as likely in each draw (RandomInt(1, count): generator 1, 0 to
// count - 1), up to 10 draws to avoid the last tip's number; shown unless the event is kEventExcite.
void LoadingBegin(const EventInfo* info, s32 difficulty) {
    static char s_key[0x40];
    s32 type;
    EventInfo* ev;
    int count;
    int tries;
    int tip;

    gLoadingState = kLoadingActive;
    LoadingActivate();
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
    gShowLoadingTip = type != kEventExcite;
    ev = GetEvent(gLoadingEvent);
    GetTrack(ev->track);
    gLoadingRaceGoals.laps = ev->laps;
    ValueNode* table = ev->node->FindChild(GetDifficultyString("grade_table", gLoadingDifficulty, gLoadingEvent));
    if (table != NULL) {
        Grades grades(table);
        int grade = GetCareerPassingGrade();
        if (grade == -1) {
            grade = grades.passing;
        }
        gLoadingRaceGoals.stars = grades.GetThreshold(grade);
    }
    gLoadingRaceGoals.time_limit = CalculateTimeLimit(gLoadingEvent, difficulty);
    for (count = 0;; count++) {
        GetTipKey(count, type, s_key, sizeof(s_key));
        if (!LocaleLookupString(s_key)) {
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

// Clears the active and skipping flags on exit from the load screen.
void LoadingStopForLoadScreen(void) {
    LoadingStop();
}

// Draws the loading screen at full strength: the background, the screen and the text.
void DrawLoadingFull(void) {
    DrawLoadingBackground(0xFF);
    DrawLoadingScreen(0xFF, 0.0f);
    DrawLoadingText(-1);
}

// Sets the loading state to done so LoadingFrame draws only the loading text.
void LoadingFinish(void) {
    gLoadingState = kLoadingDone;
}

// Empty hook after the loading text frame finishes on return from a race.
void LoadingNop(void) {}

// Draws the localized loading text with color 0xFFFFFFFF and no background.
void DrawLoadingTextOnly(void) {
    DrawLoadingText(-1);
}

// Whether the loading screen is up and not being skipped; IsLoading also counts a skip.
BOOL IsLoadingWaiting(void) {
    return gLoadingActive && !gLoadingSkipping;
}

// Returns the loading active flag even when skipping is in progress.
BOOL IsLoading(void) {
    return gLoadingActive;
}

// Whether the loading screen is active and its fade is still above 0.
BOOL IsLoadingFading(void) {
    if (gLoadingActive) {
        return GetLoadingFade() > 0;
    }
    return 0;
}

// For a HOME menu opened while a race loads or unloads (homebtn.cpp DrawBlackFrame): draws a frame of the full screen
// (active) or only the LOADING text (done) instead of black; returns 1 when it did, 0 when idle.
BOOL LoadingFrame(void) {
    if (gLoadingState != kLoadingIdle) {
        ValMatrix ctx;

        ResetTransformMatrix(&ctx);
        BeginUIFrame(&ctx);
        switch (gLoadingState) {
        case kLoadingDone:
            DrawLoadingTextOnly();
            break;
        case kLoadingActive:
            DrawLoadingFull();
            break;
        }
        FinishUIFrame();
        return 1;
    }
    return 0;
}

// Whether the loading is over: not while fading out, else when it is not active or is being skipped.
BOOL IsLoadingDone(void) {
    if (gLoadingFadingOut) {
        return 0;
    }
    return !(gLoadingActive && !gLoadingSkipping);
}


// Tutorials only (only LoadTipsSequence starts it): draws the picture and screen at alpha 255 until 0.5 s after
// LoadTipsSequence, then falling to 0 at 1.5 s; from 1.5 s the fade out is over.
void LoadingFadeOut(void) {
    if (gLoadingFadingOut) {
        s32 dt = GetMilliseconds() - gLoadingStartTime;

        if (dt < 1500) {
            f32 s = MinF(1.0f, (dt - 500.0f) / 1000.0f);
            f32 a;
            int alpha;

            s = MaxF(s, 0.0f);
            a = Lerp(255.0f, 0.0f, s);
            alpha = Round(a);

            if (alpha > 0) {
                DrawLoadingBackground(alpha);
                DrawLoadingScreen(alpha, 0.0f);
            }
        } else {
            gLoadingFadingOut = 0;
        }
    }
}

// Loads the loading screen fonts, art and bar textures during application initialization.
void LoadingInitHook(void) {
    LoadingInit();
}

// Sets the loading state to idle and releases the loading screen textures, fonts and art.
void LoadingShutdownHook(void) {
    LoadingShutdown();
}
