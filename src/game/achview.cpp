// Achievement screens for categories 1-7 of achieve.cpp (names, totals there; 0, Lifetime Score, has none). A row
// (AchView, one category) has a level: how many of its 5 thresholds (achievements.val, each level with a trophy model)
// the count reaches, 0-5. Rows (gAchievementCategories): 1 Lifetime Wins, 2 Lifetime S Grades, 3 Super Air, 4 Super
// Tree Runs, 5 Super Drifts, 7 Super Truck Smashes, 6 Super Rings. Controls (remote sideways, d-pad at the left;
// rjoy.cpp turns the d-pad a quarter): d-pad up/down as the player sees it (the remote's Right/Left) are Up/Down; 2 is
// Confirm, 1 is Back. Only the first remote spins the trophy (d-pad left/right, remote Up/Down, held) and tilts it.
// 1. Tally, Excite Race only (TallyRunAchievements; pathcareer.cpp, after an event with a run not quit, before the
//    commit): each row whose total (q.total: saved + this event's kept runs) differs from its saved q.profile opens
//    ep_achieve.lyt, no Back. Fully open and 0.8 s (UI clock) in, the count climbs 12 a second; Confirm before its end
//    skips to it, a later one closes. A new level shows the trophy ("trophy_present", its sound); Confirm idles 1.5 s.
// 2. Browse (Records > Achievements, recscreen.cpp): ach_viewer.lyt from row 0, no count (empty session). Up/Down go to
//    the previous/next row, wrapping; Back leaves. Shows the row's trophy (level 1+) and the 7 level bars; at level 2+
//    Confirm opens ep_trophy.lyt: Up/Down step through the levels reached, Back returns.
// Dead: demo +50 (gAchievementDemo never set), ShowAllTrophyLevels' branches (returns 0), the 500 rate (no category 0),
// the pad.x/y tilt (remotes always set 0x20). No effect: title_1-7 (no widget), the -2 wait loop. Talks to: achieve,
// uiapi, uianime, widgetwin, uiobjs, joy, mrender, locale.
#include "game/gx.h"
#include "game/achieve.h"
#include "game/drtex.h"
#include "game/modeinl.h"
#include "game/mrender.h"
#include "game/mem.h"
#include "game/uiobjs.h"
#include <revolution/MTX/vec.h>
#include "game/common.h"
#include "game/texture.h"
#include "game/bonepose.h"
#include "game/vecmul.h"
#include "game/achquery.h"
#include "game/uiapi.h"
#include "game/res.h"
#include "game/window.h"
#include "game/widgetwin.h"
#include "game/uianime.h"
#include "game/model.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/sqrtf.h"
#include "game/trigf.h"
#include "macros.h"
#include "game/menustate.h"
#include "game/buildquery.h"
#include <string.h>
#include "game/rvec.h"
#include "game/math_types.h"
#include "game/mat3_inl.h"
#include "game/vec3_inl.h"
#include "game/uicontext.h"
#include <math.h>
#include "game/achview.h"
#include "game/evpath.h"


#include "game/strcopy.h"
#include "game/strcat.h"
#include "game/keycode.h"
#include "game/joy.h"
#include "game/trackmod.h"
#include "game/menucustomview.h"
#include "game/viewport.h"

// Widget groups of the achievement screens, as "ach_viewer.lyt" (browse) and "ep_achieve.lyt" (tally) number them.
enum AchViewGroup {
    kAchGroupContinue = 0xD,       // the "Generic:CONTINUE" prompt (ep_achieve.lyt only)
    kAchGroupBack = 0xE,           // the "Generic:BACK" prompt (ach_viewer.lyt only)
    kAchGroupBackTrophy = 0xF,     // the "#back_trophy" model: the browser's trophy (ach_viewer.lyt only)
    // A rectangle and the "#trophy" model (ach_viewer.lyt adds a CONTINUE). Shown only on a tally's new level.
    kAchGroupTrophy = 0x10,
    kAchGroupViewTrophies = 0x11,  // the "Achievements2:VIEW_TROPHIES" prompt (ach_viewer.lyt only)
    kAchGroupValueOfNext = 0x14,   // "#achievement_value / #next_level_value"
    kAchGroupValueOnly = 0x15      // "#achievement_value" alone
};

extern UIObjectsImpl* gAchievementViewObjects;
extern bool gAchViewShown;
extern f32 gAchViewFade;

// Creates the achievement view's UI objects and adds three sounds. Only the tally sound has looping enabled.
void LoadAchievementSounds(void) {
    gAchievementViewObjects = CreateUIObjects();
    gAchievementViewObjects->AddSound("achieve_enter", "a_achieve.sfx", 0);
    gAchievementViewObjects->AddSound("achieve_trophy", "a_trophy1.sfx", 0);
    gAchievementViewObjects->AddSound("achieve_tally", "a_tally.sfx", 1);
}

// Deletes the shared achievement view UI objects and clears their global pointer.
void DeleteAchievementView(void) {
    delete gAchievementViewObjects;
    gAchievementViewObjects = 0;
}

// Always off. The trophy popup requires a level above one and opens at the row's level instead of forcing five.
u32 ShowAllTrophyLevels(void) { return 0; }

// Achievement categories in viewer order.
struct AchCategoryRef {
    // Category id passed to the name, level and query calls. The table lists id 7 before id 6.
    s32 category;
    // Art file for achievement_icon and the seven icon slots. The art widget uses the text binding as its path.
    const char* name;
};
AchCategoryRef gAchievementCategories[7] = {
    {1, "ach_1st.art"}, {2, "ach_aaa.art"}, {3, "ach_air.art"}, {4, "ach_trun.art"},
    {5, "ach_drft.art"}, {7, "ach_hits.art"}, {6, "ach_ring.art"},
};


// Trophy size per level.
struct TrophySizes {
    // Size per level 1 to 5: Place uses 4.3 * s / 2 as the radius that sets how far in front of the camera it goes.
    f32 s[5];
};

extern const TrophySizes gTrophySizes = {0.75f, 0.8f, 0.85f, 0.95f, 1.0f};
extern const MenuDesc gTrophyPopupMenu = {"ep_trophy.lyt", 0, 0, 0, 0};

extern f32 gTrophyAngle;     // trophy spin angle
extern ValVec3 gTrophyViewDir;  // smoothed view direction
extern const f32 kTrophyViewFov;

// Fixed-capacity name buffer.
// CopyFrom is a bounded copy that always terminates.
template<int N> struct NameBuffer {
    char text[N];
    // Exposes the writable name array for copies, comparisons, threshold formatting and caption bindings.
    operator char*() { return text; }
    // Offers read-only access on a const buffer. The viewer uses the mutable conversion at every conversion site.
    operator const char*() const { return text; }
    // Copies into the fixed array with room for a terminator, using 20 bytes for the threshold and 50 for model names.
    void CopyFrom(const char* src) { SafeStrCopy(text, src, N); }
};
typedef char AchievementNameSize20[(sizeof(NameBuffer<20>) == 20) ? 1 : -1];
typedef char AchievementNameSize50[(sizeof(NameBuffer<50>) == 50) ? 1 : -1];

inline void LerpVec3(ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t);
inline f32 TrophyDotProduct(const ValVec3* a, const ValVec3* b);
inline void smooth_trophy_view_direction(Mat3* rot, ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t);

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
inline const Mat3* fn_8025B134(const Mat3* m);
}

inline void CopyTrophyRotation(Mat3* d, const Mat3* s);
inline f32 GetRangeMidpoint(f32* r);

namespace {

// The trophy model shown in the achievement viewer.
class AchievementTrophyModel : public MenuCustomView {
public:
    // Starts the trophy view hidden with no model and an identity rotation.
    // It loads the environment texture and sets the initial level number to 5.
    AchievementTrophyModel(void) {
        handle = -1;
        rot.Identity();
        model[0] = 0;
        level[0] = 0;
        env = LoadTextureByName("tr_env.tex", 0);
        shown = 0;
        levelNum = 5;
    }
    // Unloads the trophy model if present and always forgets its environment texture.
    virtual ~AchievementTrophyModel(void) {
        if (handle != -1) {
            mrModelUnload(handle);
            handle = -1;
        }
        gxForgetTexture(env);
    }
    // Resets rotation to identity and calls Load with the stored model name, even when the name is empty.
    virtual void Reset(void) {
        rot.Identity();
        Load(model);
    }
    // Resets rotation and empties the model and level names without unloading the model.
    virtual void Close(void) {
        rot.Identity();
        model[0] = 0;
        level[0] = 0;
    }
    // Loads the trophy model "*uiaction.res/<name>.mo0" (replacing the old one) and resets its rotation.
    virtual void Load(const char* name) {
        if (handle != -1) {
            mrModelUnload(handle);
            handle = -1;
        }
        if (*name && strlen(name)) {
            char buf[64];
            SafeStrCopy(buf, "*uiaction.res/", 64);
            StrNCat(buf, name, 64);
            if (strrchr(buf, '.')) {
                char* dot = strrchr(buf, '.');
                *dot = 0;
            }
            StrNCat(buf, ".mo0", 64);
            if (ResourceExists(buf)) {
                handle = mrModelLoad(buf, 0, 0);
            }
        }
        rot.Identity();
    }
    // Updates the visible trophy model.
    virtual void Update(int x, int y, int w, int h, f32 dt) {
        if (handle == -1 || !shown) {
            return;
        }
        Turn(dt);
    }
    // Draws the placed trophy lit from a fixed direction, then restores the lighting and the perspective.
    virtual void Draw(void) {
        if (handle == -1 || !shown) {
            return;
        }
        Place();
        RVec3 dir(0.2f, -0.7f, 0.7f);
        u32 oldAmb = SetRenderAmbientColor(0xFF646464);
        u32 oldDiff = SetRenderLightColor(0xFFB4B4B4);
        f32 oldSpec = SetRenderLightScale(1.0f);
        ValVec3 saved = *GetLightDirection();
        SetRenderLightDirection(&dir);
        SetEnvMapActive(1);
        LoadEnvironmentMapTexture(GetGxTexture(env));
        Perspective persp(0.1f, 100.0f, kTrophyViewFov);
        DrawWholeModel(handle, &xform);
        SetEnvMapActive(0);
        SetRenderLightDirection(&saved);
        SetRenderLightScale(oldSpec);
        SetRenderLightColor(oldDiff);
        SetRenderAmbientColor(oldAmb);
    }
    // Turns the trophy, pad channel 0 (the first remote) only: the player's d-pad left/right (the remote's Up/Down,
    // kJoyLeft/Right) spin it half a turn a second; its accelerometer, smoothed, sets the up axis; basis rebuilt.
    void Turn(f32 dt) {
        JoyStatus pad;
        if (ReadJoyStatus(&pad, 0)) {
            f32 plus = (pad.dir & 2) ? 1.0f : 0.0f;
            f32 minus = (pad.dir & 8) ? -1.0f : 0.0f;
            gTrophyAngle += dt * (M_PI * (minus + plus));
            RVec3 v;
            if (pad.info.b & 0x20) {
                v = *(const RVec3*)&pad.acc;
            } else {
                // Unused: a connected remote always has 0x20 (rjoy.cpp ORs it in on connecting; nothing clears it).
                v.Set(pad.x, -SqrtF(MaxF(0.0f, 1.0f - SquareFloat(pad.x) + SquareFloat(pad.y))), pad.y);
            }
            smooth_trophy_view_direction(&rot, &gTrophyViewDir, &gTrophyViewDir, &v, dt);
            rot.y.Set(gTrophyViewDir.x, -gTrophyViewDir.y, gTrophyViewDir.z);
            NormalizeVec3(&rot.y);
        }
        RVec3 side(1.0f, 0.0f, 0.0f);
        RVec3 fwd(0.0f, 0.0f, 1.0f);
        f32 tilt = AbsFloat(TrophyDotProduct(&side, &rot.y));
        AbsFloat(TrophyDotProduct(&rot.y, &fwd));
        if (tilt > 0.707f) {
            RVec3 a;
            RVec3 b;
            RVec3 c;
            ValVec3 r;
            CalculateVectorCrossProduct(&c, side, rot.y);
            CalculateVectorCrossProduct(&a, rot.y, c);
            CalculateVectorCrossProduct(&b, rot.y, fwd);
            LerpVec3(&r, &a, &b, LerpRange(0.707f, 0.996f, 0.0f, 1.0f, tilt));
            CalculateVectorCrossProduct(&rot.z, r, rot.y);
            NormalizeVec3(&rot.z);
            CalculateVectorCrossProduct(&rot.x, rot.y, rot.z);
        } else {
            CalculateVectorCrossProduct(&rot.z, side, rot.y);
            NormalizeVec3(&rot.z);
            CalculateVectorCrossProduct(&rot.x, rot.y, rot.z);
        }
        Mat3 spin;
        Mat3RotY(&spin, gTrophyAngle);
        Mat3Mul(&rot, &spin, &rot);
        Mat3Mul(&rot, &rot, &GetCameraMatrix()->rot);
    }
    // Places the trophy: scaled to the view and moved in front of the camera so its size class fills the screen.
    void Place(void) {
        Mat3 scale;
        f32 bounds[6];
        CopyTrophyRotation(&xform.rot, fn_8025B134(&rot));
        const UIContext* ui = GetTopUIContext();
        SetScaleMtx33(&scale, ui->scale, ui->scale, ui->scale);
        Mat3Mul(&xform.rot, &xform.rot, &scale);
        GetModelBox(handle, bounds);
        TrophySizes sizes = gTrophySizes;
        int level = levelNum;
        if (level <= 0) {
            DebugPrint("AchievementTrophyModel: bad level value %d", level);
        } else {
            f32 r = 4.3f * sizes.s[level - 1] / 2.0f;
            f32 d = r / SinF(0.5f * kTrophyViewFov);
            f32 nearD = 0.1f + r;
            const ValMatrix* cam = GetCameraMatrix();
            AddScaledVec3(&xform.pos, cam->pos, cam->rot.z, MaxF(d, nearD));
            RVec3 c;
            c.Set(GetRangeMidpoint(bounds), GetRangeMidpoint(bounds + 2), GetRangeMidpoint(bounds + 4));
            RotateBoneVector(&c, &c, &xform);
            SubtractVec3(&xform.pos, xform.pos, c);
            AddVec3(&xform.pos, xform.pos, ui->xf.pos);
        }
    }

    // Level model name stored by SetTrophy; only Reset reads it, to Load it again. Empty when the level has none.
    char model[50];    // offset 0x4
    // "Level %d" text for a level above 0, else empty. Nothing in the code reads it back.
    char level[20];    // offset 0x36
    // Update and Draw need this and a loaded model. The back view starts with it set only while browsing.
    bool shown;        // offset 0x4A
    // 0 before the first level. Place would skip positioning at 0 or below, but no model loads at level 0 (no name).
    s32 levelNum;      // offset 0x4C
    // Model handle from mrModelLoad, or -1 when none is loaded.
    s32 handle;        // offset 0x50
    // Place sets rotation and scale before DrawWholeModel. Only a positive level updates the position.
    ValMatrix xform;        // offset 0x54
    // Trophy orientation: identity on load and reset, rebuilt by Turn while shown, copied into xform by Place.
    Mat3 rot;          // offset 0x84
    // "tr_env.tex" texture handle: Draw loads it as the environment map and the destructor forgets it.
    s32 env;           // offset 0xA8
};

// Sets a trophy view's level, its model name (for Reset) and the unread "Level %d" text.
static inline void SetTrophy(AchievementTrophyModel* m, s32 cat, s32 level) {
    m->levelNum = level;
    const char* name = AchievementsGetLevelModel(cat, level);
    if (name) {
        SafeStrCopy(m->model, name, 50);
    } else {
        m->model[0] = 0;
    }
    if (level > 0) {
        SafeSprintf(m->level, 0x14, "Level %d", level);
    } else {
        m->level[0] = 0;
    }
}

// The trophy's menu widget: the viewer, the level and its caption.
class TrophyController : public UICustomControl {
public:
    // Stores the view and category, sets level and shownLevel to lvl and starts with empty text.
    TrophyController(AchievementTrophyModel* v, s32 cat, s32 lvl) {
        view = v;
        category = cat;
        level = lvl;
        text[0] = 0;
        shownLevel = lvl;
    }
    // The popup deletes its controller after the dialog. The borrowed trophy model stays with the caller.
    virtual ~TrophyController(void) {}
    // Copies level to shownLevel, calls SetTrophy and formats the level model name into text.
    virtual void Enter(void) {
        s32 lvl = level;
        shownLevel = lvl;
        SetTrophy(view, category, lvl);
        SafeSprintf(text, 0x50, "%s", AchievementsGetLevelModel(category, shownLevel));
    }
    // Each UI frame: a reached row i (i <= level) shows group i, its bar and "#cnt<i>" threshold; a locked row shows
    // the bar of group i + 10 with no number; the shown level's row also lights group i + 5 (ep_trophy.lyt).
    virtual void Update(void) {
        for (int i = 1; i <= 5; i++) {
            if (shownLevel == i) {
                UIShowGroup(i + 5);
            } else {
                UIHideGroup(i + 5);
            }
            if (i <= level) {
                UIShowGroup(i);
                UIHideGroup(i + 10);
            } else {
                UIShowGroup(i + 10);
                UIHideGroup(i);
            }
        }
    }
    // Moves the shown level by level_step within [1, level]; the error sound when it can't move.
    void StepLevel(int level_step) {
        int old = shownLevel;
        shownLevel = old + level_step;
        shownLevel = MinI(MaxI(shownLevel, 1), level);
        if (old != shownLevel) {
            SetTrophy(view, category, shownLevel);
            SafeSprintf(text, 0x50, "%s", AchievementsGetLevelModel(category, shownLevel));
        } else {
            SuppressKeySound();
            PlayUISound(kUISoundError);
        }
    }
    // Down steps to a lower trophy level and Up to a higher one.
    // Both keys count as handled even at the ends of the range.
    virtual int Key(int key) {
        switch (key) {
        case kKeyDown:
            StepLevel(-1);
            return 1;
        case kKeyUp:
            StepLevel(1);
            return 1;
        }
        return 0;
    }

    AchievementTrophyModel* view;  // offset 0x18
    // Unlocked level: StepLevel stops here and Update lights the rows up to it. Set from the row's level.
    s32 level;         // offset 0x1C
    // Model name watched by the trophy widget. Enter and successful level changes rewrite it. Blocked steps do not.
    char text[0x50];   // offset 0x20
    s32 category;      // offset 0x70
    // Level on show, moved by Down and Up between 1 and level; Update shows group 5 + this.
    s32 shownLevel;    // offset 0x74
};

// One achievement category shown in the viewer.
class AchView : public UICustomControl {
public:
    // Reads the saved count (q.profile) and the total with the session (q.total); levelUp when their levels
    // differ. Browsing they are equal (the session is empty at the main menu).
    AchView(int idx, int cat, f32 rate) {
        index = idx;
        q.category = cat;
        tallyRate = rate;
        tally = 0.0f;
        AchievementsQuery(&q);
        // Unused: demo mode (+50 to the total); gAchievementDemo is only ever set to 0 (evpath.cpp).
        if (gAchievementDemo) {
            q.total = q.profile + 50;
        }
        int bestLevel = AchievementsGetLevel(q.category, q.total);
        int currentLevel = AchievementsGetLevel(q.category, q.profile);
        levelUp = currentLevel != bestLevel;
        Refresh();
    }
    // The tally and menu loops each own a local row. Its inline name buffers need no separate release.
    virtual ~AchView(void) {}
    // Gives the popup the achievement category stored in the query, which is separate from the row index.
    s32 Category(void) const { return q.category; }
    // Supplies the displayed achievement level for both the popup controller and its initial trophy model.
    s32 Level(void) const { return level; }
    // On opening: shown back to q.profile, result -1000; a tally starts its loop sound at volume 0. Hides the trophy
    // panel and CONTINUE and remembers the model name.
    virtual void Enter(void) {
        Refresh();
        started = 1;
        closing = 0;
        result = -1000;
        if (counting) {
            gAchievementViewObjects->SetSoundVolume("achieve_tally", 0.0f);
            gAchievementViewObjects->PlaySound("achieve_tally");
        }
        UIHideGroup(kAchGroupTrophy);
        UIHideGroup(kAchGroupContinue);
        previousModelName.CopyFrom(modelName);
    }
    // Closing the custom control leaves the achievement row unchanged for the enclosing tally or viewer loop.
    virtual void Exit(void) {}
    // Each UI frame: "trophy_present" on a new model name; the count climbs to q.total (tally sound at the window's
    // fade); at its end, a level-up plays the trophy sound and shows the panel; then the value and prompt groups.
    virtual void Update(void) {
        if (strcasecmp(previousModelName, modelName) != 0 && modelName.text[0]) {
            StartSpecialUiAnime("trophy_present");
            previousModelName.CopyFrom(modelName);
        }
        if (gAchViewShown && tally >= 0.8f) {
            f32 next = shown + tallyRate * GetUIFrameTime();
            f32 best = q.total;
            shown = MinF(best, next);
        }
        u8 wasStarted = started;
        started = (s32)(shown + FLT_EPSILON) < q.total;
        tally += GetUIFrameTime();
        if (started) {
            f32 x = gAchViewFade;
            f32 vol = MinF(1.0f, x);
            gAchievementViewObjects->SetSoundVolume("achieve_tally", vol);
        } else if (wasStarted) {
            gAchievementViewObjects->StopSound("achieve_tally");
            if (counting && levelUp) {
                gAchievementViewObjects->PlaySound("achieve_trophy");
                UIShowGroup(kAchGroupTrophy);
                tally = 0.0f;
            }
        }
        if (closing) {
            StopSpecialUiAnime("trophy_present");
            SetWidgetWindowResult(result);
        }
        ShowValue();
        if (level >= AchievementsGetLevelCount(q.category)) {
            UIShowGroup(kAchGroupValueOnly);
            UIHideGroup(kAchGroupValueOfNext);
        } else {
            UIShowGroup(kAchGroupValueOfNext);
            UIHideGroup(kAchGroupValueOnly);
        }
        if (level == 0 || counting) {
            UIHideGroup(kAchGroupBackTrophy);
        } else {
            UIShowGroup(kAchGroupBackTrophy);
        }
        if (counting) {
            UIHideGroup(kAchGroupBack);
        } else {
            UIShowGroup(kAchGroupBack);
        }
        if (level < 2 || counting) {
            UIHideGroup(kAchGroupViewTrophies);
        } else {
            UIShowGroup(kAchGroupViewTrophies);
        }
        if (started || Flashing()) {
            UIHideGroup(kAchGroupContinue);
        } else {
            UIShowGroup(kAchGroupContinue);
        }
    }
    // Tally: Confirm skips the count, then (after any level-up hold) closes with -2; other keys are ignored. Browse:
    // Back -1, Up 1, Down 2 (previous/next row), Confirm 3 (trophy popup) at level 2+, else the error sound.
    virtual int Key(int key) {
        if (started || Flashing()) {
            SuppressKeySound();
        }
        switch (key) {
        case kKeyEnter:
            if (counting) {
                if (started) {
                    shown = (f32)q.total;
                } else if (!Flashing()) {
                    closing = 1;
                    result = -2;
                }
            } else if ((level > 1 || ShowAllTrophyLevels()) && !Flashing()) {
                result = 3;
                closing = 1;
            } else {
                PlayUISound(kUISoundError);
                return 0;
            }
            break;
        case kKeyEscape:
            if (!counting) {
                closing = 1;
                result = -1;
            } else {
                return 0;
            }
            break;
        case kKeyUp:
            if (!counting) {
                closing = 1;
                result = 1;
                SkipWindowCloseSound();
            } else {
                return 0;
            }
            break;
        case kKeyDown:
            if (!counting) {
                closing = 1;
                result = 2;
                SkipWindowCloseSound();
            } else {
                return 0;
            }
            break;
        default:
            return 0;
        }
        return 1;
    }

    // Restores the displayed count from the profile value, then updates the value text and achievement level.
    void Refresh(void) {
        shown = (f32)q.profile;
        ShowValue();
    }

    // tally < 1.5 on a level-up row: for 1.5 s after the count ends (tally reset to 0) CONTINUE hides, Confirm idles.
    bool Flashing(void) { return tally < 1.5f && levelUp; }

    // Shows the tallied value, the next level's threshold and the trophy model.
    void ShowValue(void) {
        s32 v;
        int show;
        v = (s32)(shown + FLT_EPSILON);
        FormatIntWithPrefix(valueText, 0x14, v);
        show = 1;
        if (counting && (started || !levelUp)) {
            show = 0;
        }
        level = AchievementsGetLevel(q.category, v);
        s32 next = AchievementsGetLevelThreshold(q.category, level + 1);
        if (next >= 0) {
            FormatIntWithPrefix(nextText, 0x14, next);
        } else {
            nextText.CopyFrom("");
        }
        const char* model = AchievementsGetLevelModel(q.category, level);
        if (model && show) {
            modelName.CopyFrom(model);
        } else {
            modelName.CopyFrom("");
        }
    }

    // This category's id, saved count and new total. A tally counts from profile up to total.
    AchQuery q;          // offset 0x18
    // Row in gAchievementCategories, 0 to 6; picks the category's icon art.
    s32 index;           // offset 0x24
    // Shown count. A tally climbs it from q.profile to q.total once the view is up and tally >= 0.8; Confirm can skip.
    f32 shown;           // offset 0x28
    // The shown count as text, bound to the "achievement_value" caption.
    char valueText[20];  // offset 0x2C
    // Next level's threshold as text for the "next_level_value" caption; empty when there is no next level.
    NameBuffer<20> nextText;   // offset 0x40
    // Count added to shown per second: 12 in the tally run, 0 when browsing.
    f32 tallyRate;       // offset 0x54
    // Set while the shown count is still below q.total: Enter sets it (even in the browser), Update recomputes it.
    bool started;        // offset 0x58
    // Set by Key to leave; Update then stops the trophy anime and passes result to the window.
    u8 closing;          // offset 0x59
    u8 pad5A[0x2];
    // Closing returns -2 after tally and hold. Browse gives -1 Back, 1 Up, 2 Down, 3 for trophies above level 1.
    s32 result;          // offset 0x5C
    // Name watched by the trophy model widgets. Empty at level 0, while a tally counts, or if it earns no level.
    NameBuffer<50> modelName;  // offset 0x60
    // Enter saves the current name. Update starts trophy_present and replaces it only for a new nonempty name.
    NameBuffer<50> previousModelName;
    // 1 for the tally run, 0 for browsing: picks the layout and which keys close the view.
    u8 counting;         // offset 0xC4
    // True when q.total gives another level than q.profile; a tally then ends with the trophy sound and hold.
    u8 levelUp;          // offset 0xC5
    u8 padC6[0x2];
    // Level reached by the shown count, set by ShowValue; also this category's bar value in the viewer.
    s32 level;           // offset 0xC8
    // UI seconds. Counting needs the view shown and 0.8 s elapsed. A level-up finish resets it for the 1.5 s hold.
    f32 tally;           // offset 0xCC
};

// The two-sided trophy's menu widget: a view and the row it shows.
class TrophyFace : public UICustomControl {
public:
    // Keeps the view and row pointers and copies the row's category and level.
    TrophyFace(AchievementTrophyModel* v, AchView* row) {
        view = v;
        owner = row;
        category = row->q.category;
        level = row->level;
    }
    // Front and back controls borrow the row and trophy models. Neither releases them on leaving the viewer.
    virtual ~TrophyFace(void) {}
    // Sets the trophy from the face's stored category and level on entry.
    virtual void Enter(void) {
        s32 lvl = level;
        SetTrophy(view, category, lvl);
    }
    // Shows the trophy for the owner's new level while levelUp is set
    // and started is still clear. Both faces use the owner's category.
    virtual void Update(void) {
        AchView* o = owner;
        if (o->levelUp && !o->started) {
            level = o->level;
            category = o->q.category;
            SetTrophy(view, category, level);
            view->shown = 1;
        }
    }

    AchievementTrophyModel* view;  // offset 0x18
    // Both faces take the model name from this row and set shown after a level-up. The tally has only a front widget.
    AchView* owner;    // offset 0x1C
    s32 category;      // offset 0x20
    s32 level;         // offset 0x24
};

}  // namespace

void AchViewTick(int x, f32* out, f32 v);

// Browse only, Confirm at level 2+: ep_trophy.lyt, opening at the row's level; Up/Down step levels 1 to it. Returns
// the dialog result (-1 on Back); MenuDoAchievementsViewer opens it again until Back.
int DrawAchievementTrophyView(AchView* av) {
    AchievementTrophyModel view;
    TrophyController* ctl;
    if (ShowAllTrophyLevels()) {
        ctl = new ("trophycontroller") TrophyController(&view, av->Category(), 5);
    } else {
        ctl = new ("trophycontroller") TrophyController(&view, av->Category(), av->Level());
    }
    SetTrophy(&view, av->Category(), av->Level());
    view.shown = 1;
    char counts[32][5];
    for (int i = 1; i <= 5; i++) {
        SafeSprintf(counts[i - 1], 0x20, "%d", AchievementsGetLevelThreshold(av->q.category, i));
    }
    MenuItem items[] = {
        MenuItem(AchViewTick),
        MenuItem(0, UIMAP_CONTROL, ctl, 0, 0),
        MenuItem("trophy", UIMAP_MODEL_VIEW, &view, 0, 0),
        CaptionItem("trophy", ctl->text, 0),
        CaptionItem("achievement_title", AchievementsGetCategoryName(av->q.category), 0),
        CaptionItem("achievement_icon", gAchievementCategories[av->index].name, 0),
        CaptionItem("cnt1", counts[0], 0),
        CaptionItem("cnt2", counts[1], 0),
        CaptionItem("cnt3", counts[2], 0),
        CaptionItem("cnt4", counts[3], 0),
        CaptionItem("cnt5", counts[4], 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = gTrophyPopupMenu;
    desc.items = items;
    SetPendingUiAnimeReverse();
    SkipWindowCloseSound();
    int dialog_result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    delete ctl;
    return dialog_result;
}

// Window fade callback: runs the UI anim tick, saves v as gAchViewFade and sets gAchViewShown for phase x == 2 only
// (widgetwin.cpp: 0 lengths, 1 fading in, 2 fully open, 3 closing).
void AchViewTick(int x, f32* out, f32 v) {
    UiAnimeTick(x, out, v);
    gAchViewFade = v;
    gAchViewShown = x == 2;
}

// One row's screen. Tally: ep_achieve.lyt (value / next, the gain, the front trophy on a new level; the "new" anims
// when it levels up). Browse: ach_viewer.lyt (back trophy, value / next, the 7 level bars; no front trophy).
int RenderAchievementViewer(AchView* av) {
    gAchViewShown = 0;
    AchievementTrophyModel front;
    front.shown = false;
    AchievementTrophyModel back;
    back.shown = !av->counting;
    TrophyFace frontFace(&front, av);
    TrophyFace backFace(&back, av);
    SetTrophy(&front, av->q.category, av->level);
    SetTrophy(&back, av->q.category, av->level);
    char toNext[0x20];
    SafeSprintf(toNext, 0x20, "%d %s", av->q.total - av->q.profile, GetLocalizedString("Achievements:UP") + 1);
    // Bars: this row gets icon anim 9, back anim 8 and its live level; the others 10, 11 and the level of q.total for a
    // lower category id, else of q.profile. Only ach_viewer.lyt has bars; browsing, total = profile: the pick is moot.
    s32 iconAnim[7];
    s32 barAnim[7];
    s32 levels[7];
    const s32* vals[7];
    for (u32 i = 0; i < 7; i++) {
        s32 cat = gAchievementCategories[i].category;
        if (cat == av->q.category) {
            iconAnim[i] = 9;
            barAnim[i] = 8;
            vals[i] = &av->level;
        } else {
            iconAnim[i] = 10;
            barAnim[i] = 11;
            AchQuery q;
            q.category = cat;
            AchievementsQuery(&q);
            levels[i] = AchievementsGetLevel(cat, av->q.category > cat ? q.total : q.profile);
            vals[i] = &levels[i];
        }
    }
    if (av->counting && av->levelUp) {
        SetUiAnimFile("a_ep_achieve_new.val");
    }
    // Bind front/back trophy previews, active category stats, and all seven category level bars.
    MenuItem items[] = {
        MenuItem(AchViewTick),
        MenuItem("achievement_custom", UIMAP_CONTROL, av, 0, 0),
        MenuItem(0, UIMAP_CONTROL, &frontFace, 0, 0),
        MenuItem(0, UIMAP_CONTROL, &backFace, 0, 0),
        MenuItem("trophy", UIMAP_MODEL_VIEW, &front, 0, 0),
        CaptionItem("trophy", frontFace.owner->modelName, 0),
        MenuItem("back_trophy", UIMAP_MODEL_VIEW, &back, 0, 0),
        CaptionItem("back_trophy", backFace.owner->modelName, 0),
        CaptionItem("achievement_icon", gAchievementCategories[av->index].name, 0),
        CaptionItem("achievement_title", AchievementsGetCategoryName(av->q.category), 0),
        CaptionItem("achievement_value", av->valueText, 0),
        CaptionItem("next_level_value", av->nextText, 0),
        CaptionItem("increment_amt", toNext, 0),
        MenuItem("back_1", UIMAP_ANIM_INDEX, &barAnim[0], 0, 0),
        MenuItem("icon_1", UIMAP_ANIM_INDEX, &iconAnim[0], 0, 0),
        MenuItem("bars_1", UIMAP_INT, vals[0], 0, 0),
        CaptionItem("icon_1", gAchievementCategories[0].name, 0),
        CaptionItem("title_1", AchievementsGetCategoryName(gAchievementCategories[0].category), 0),
        MenuItem("back_2", UIMAP_ANIM_INDEX, &barAnim[1], 0, 0),
        MenuItem("icon_2", UIMAP_ANIM_INDEX, &iconAnim[1], 0, 0),
        MenuItem("bars_2", UIMAP_INT, vals[1], 0, 0),
        CaptionItem("icon_2", gAchievementCategories[1].name, 0),
        CaptionItem("title_2", AchievementsGetCategoryName(gAchievementCategories[1].category), 0),
        MenuItem("back_3", UIMAP_ANIM_INDEX, &barAnim[2], 0, 0),
        MenuItem("icon_3", UIMAP_ANIM_INDEX, &iconAnim[2], 0, 0),
        MenuItem("bars_3", UIMAP_INT, vals[2], 0, 0),
        CaptionItem("icon_3", gAchievementCategories[2].name, 0),
        CaptionItem("title_3", AchievementsGetCategoryName(gAchievementCategories[2].category), 0),
        MenuItem("back_4", UIMAP_ANIM_INDEX, &barAnim[3], 0, 0),
        MenuItem("icon_4", UIMAP_ANIM_INDEX, &iconAnim[3], 0, 0),
        MenuItem("bars_4", UIMAP_INT, vals[3], 0, 0),
        CaptionItem("icon_4", gAchievementCategories[3].name, 0),
        CaptionItem("title_4", AchievementsGetCategoryName(gAchievementCategories[3].category), 0),
        MenuItem("back_5", UIMAP_ANIM_INDEX, &barAnim[4], 0, 0),
        MenuItem("icon_5", UIMAP_ANIM_INDEX, &iconAnim[4], 0, 0),
        MenuItem("bars_5", UIMAP_INT, vals[4], 0, 0),
        CaptionItem("icon_5", gAchievementCategories[4].name, 0),
        CaptionItem("title_5", AchievementsGetCategoryName(gAchievementCategories[4].category), 0),
        MenuItem("back_6", UIMAP_ANIM_INDEX, &barAnim[5], 0, 0),
        MenuItem("icon_6", UIMAP_ANIM_INDEX, &iconAnim[5], 0, 0),
        MenuItem("bars_6", UIMAP_INT, vals[5], 0, 0),
        CaptionItem("icon_6", gAchievementCategories[5].name, 0),
        CaptionItem("title_6", AchievementsGetCategoryName(gAchievementCategories[5].category), 0),
        MenuItem("back_7", UIMAP_ANIM_INDEX, &barAnim[6], 0, 0),
        MenuItem("icon_7", UIMAP_ANIM_INDEX, &iconAnim[6], 0, 0),
        MenuItem("bars_7", UIMAP_INT, vals[6], 0, 0),
        CaptionItem("icon_7", gAchievementCategories[6].name, 0),
        CaptionItem("title_7", AchievementsGetCategoryName(gAchievementCategories[6].category), 0),
        sMenuEnd,
    };
    MenuDesc desc = {av->counting ? "ep_achieve.lyt" : "ach_viewer.lyt", items, 0, 0, 0};
    SetPendingUiAnimeReverse();
    if (av->counting) {
        SkipWindowCloseSound();
    }
    // The wait loop below runs but never waits: Key gives -2 only when Flashing() is false, tally only grows after
    // that, and the loop tests the same.
    int dialog_result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    int wait = 1;
    while (wait) {
        switch (dialog_result) {
        case -2: {
            int busy = av->tally < 1.5f && av->levelUp;
            if (!busy) {
                wait = 0;
            }
            break;
        }
        default:
            wait = 0;
            break;
        }
    }
    return dialog_result;
}

void LoadAchievementSounds(void);
void DeleteAchievementView(void);
int RenderAchievementViewer(AchView* av);
int DrawAchievementTrophyView(AchView* av);

// Points the trophy view straight down and sets its starting spin angle.
static inline void ResetTrophyView(void) {
    gTrophyViewDir.x = 0.0f;
    gTrophyViewDir.y = -1.0f;
    gTrophyViewDir.z = 0.0f;
    gTrophyAngle = DegToRad(18.0f);
}

// Tally (pathcareer.cpp, after an Excite Race event with a run not quit, before AchievementsCommitSession): each row
// in table order whose total differs from its saved count gets its screen.
void TallyRunAchievements(void) {
    LoadAchievementSounds();
    ResetTrophyView();
    int i = 0;
    // The test below is always true: BuildMode returns kBuildRetail (buildquery.h).
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        for (; i < 7; i++) {
            // Unused: the 500 rate (category 0); the table has only categories 1-7, so the tally counts 12 a second.
            AchView v(i, gAchievementCategories[i].category, gAchievementCategories[i].category == 0 ? 500.0f : 12.0f);
            v.counting = 1;
            if (v.q.total != v.q.profile) {
                gAchievementViewObjects->PlaySound("achieve_enter");
                RenderAchievementViewer(&v);
            }
        }
    }
    DeleteAchievementView();
}

// Browse (records menu, recscreen.cpp): from row 0, Up/Down go to the previous/next row (wrapping), Confirm opens the
// trophy popup, Back leaves.
void MenuDoAchievementsViewer(void) {
    LoadAchievementSounds();
    ResetTrophyView();
    int i = 0;
    int run = 1;
    while (run) {
        AchView viewer(i, gAchievementCategories[i].category, 0.0f);
        viewer.counting = 0;
        int dialog_result = RenderAchievementViewer(&viewer);
        switch (dialog_result) {
        case 1:
            i = (i + 6) % 7;
            break;
        case 2:
            i = (i + 1) % 7;
            break;
        case 3:
            while (DrawAchievementTrophyView(&viewer) != -1) {
            }
            break;
        case -1:
            run = 0;
            break;
        default:
            GamePanic("MenuDoAchievementsViewer: bad return value %d from do_accumulate_single_achievement",
                      dialog_result);
            break;
        }
    }
    DeleteAchievementView();
}

// Linearly interpolates X, Y and Z from the first vector to the second with the same fraction.
inline void LerpVec3(ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t) {
    SetVec(&out->x, Lerp(a->x, b->x, t), Lerp(a->y, b->y, t), Lerp(a->z, b->z, t));
}

// Computes a dot product. Turn uses the absolute side result for the tilt test and discards the forward result.
inline f32 TrophyDotProduct(const ValVec3* a, const ValVec3* b) { return PSVECDotProduct(a, b); }

// Interpolates the trophy view direction toward the controller vector with a factor of
// min(1, 4.1 * dt). Turn updates the rotation afterward.
inline void smooth_trophy_view_direction(Mat3* rot, ValVec3* out, const ValVec3* a, const ValVec3* b, f32 t) {
    f32 s = 4.1f * t;
    f32 k = MinF(1.0f, s);
    out->x = Lerp(a->x, b->x, k);
    out->y = Lerp(a->y, b->y, k);
    out->z = Lerp(a->z, b->z, k);
}

UIObjectsImpl* gAchievementViewObjects;
f32 gTrophyAngle;
extern const f32 kTrophyViewFov = DegToRad(15.0f);  // trophy view field of view
bool gAchViewShown;
f32 gAchViewFade;
ValVec3 gTrophyViewDir;

// Computes the midpoint by adding half the difference to the first endpoint.
inline f32 GetRangeMidpoint(f32* r) {
    f32 d = r[1] - r[0];
    f32 out = r[0];
    out += d / 2.0f;
    return out;
}

// Copies all three axes into the display transform before Place applies the UI scale to the copy.
inline void CopyTrophyRotation(Mat3* d, const Mat3* s) { *d = *s; }

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
// Passes the model rotation pointer straight through to the copy in Place.
inline const Mat3* fn_8025B134(const Mat3* m) { return m; }
}

