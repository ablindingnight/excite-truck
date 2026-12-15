// Interludes (0x801C2F58-0x801CB2D8): scripted race intros/outros from "intrlude.val" ("action_list"
// of timed events: camera moves, fades, sounds, car teleports, AI think orders, waits and text), plus the
// in-game interlude editor (menus driven by the debug keyboard, an input line, an event list that can be
// re-timed and reordered, and export to "intrlude.txt"). Every function is written; the player state at
// gInterludePlayer is still addressed by offsets in places. Names are guesses apart from the strings.
// Talks to: phystask (car placement), cammgr (camera takeover), world, dashhelper, file.
#include "game/matrixutil.h"
#include <stdlib.h>

#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/interlude.h"
#include "game/race.h"
#include "game/aiwidth.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/raceopts.h"
#include "game/file.h"
#include "game/mem.h"
#include "game/res.h"
#include "game/uitext.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/dbgdraw.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/buildquery.h"
#include "game/carbody.h"
#include "game/camview.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/respawn.h"
#include "game/idealline.h"
#include "game/mathutil.h"
#include "game/rotvec.h"
#include "game/plainvec.h"
#include "game/v2.h"
#include "game/units.h"
#include "game/clamp01.h"
#include "game/ease.h"
#include "game/quat.h"
#include <math.h>
#include "game/keycode.h"


// A ground-plane (x, z) vector.
struct IV2 : V2 {
    IV2(void) {}
    IV2(f32 x_, f32 y_) {
        x = x_;
        y = y_;
    }
    IV2(const IV2& o) {
        x = o.x;
        y = o.y;
    }
};

static inline IV2 XZ(const ValVec3& v) { return IV2(v.x, v.z); }

static inline IV2 operator-(const IV2& a, const IV2& b) {
    IV2 r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    return r;
}

static inline IV2& operator-=(IV2& a, const IV2& b) {
    a.x -= b.x;
    a.y -= b.y;
    return a;
}


// One timed event: 0x30C bytes, kept sorted by (time, order).
struct InterludeEvent {
    f32 time;   // offset 0x0: < -1 = deleted
    s32 order;  // offset 0x4: tie-break between events at the same time
    s32 type;   // offset 0x8
    u8 body[0x300];
};

struct SoundEvent {
    f32 time;
    s32 order;
    s32 type;
    s32 sample;   // offset 0xC: -1 = random
    s32 soundType;  // offset 0x10: speech, music
    u8 overlap;     // offset 0x14
    u8 imm;         // offset 0x15: immediate
};

struct TextEvent {
    f32 time;
    s32 order;
    s32 type;
    char title[0x100];  // offset 0xC
    char text[0x200];   // offset 0x10C
};

struct WaitEvent {
    f32 time;
    s32 order;
    s32 type;
    s32 kind;           // offset 0xC
    u32 mask;           // offset 0x10
    char who[0x100];    // offset 0x14
    char except[0x100]; // offset 0x114
    ValVec3 pt;           // offset 0x214
};

struct ThinkEvent {
    f32 time;
    s32 order;
    s32 type;
    u32 mask;           // offset 0xC
    char who[0x100];    // offset 0x10
    char except[0x100]; // offset 0x110
    s32 kind;           // offset 0x210
    s32 param;          // offset 0x214
    f32 speed;          // offset 0x218
    f32 x;              // offset 0x21C
    f32 z;              // offset 0x220
};

struct TeleportEvent {
    f32 time;
    s32 order;
    s32 type;
    u32 mask;           // offset 0xC
    char who[0x100];    // offset 0x10
    char except[0x100]; // offset 0x110
    s32 where;          // offset 0x210
    f32 speed;          // offset 0x214
    IV2 pt;           // offset 0x218: world point (x, z)
    f32 yaw;            // offset 0x220
    IV2 offset;       // offset 0x224: second car, from pt
};

struct DebugEvent {
    f32 time;
    s32 order;
    s32 type;
    char msg[0x100];  // offset 0xC
};

struct ShowEvent {
    f32 time;
    s32 order;
    s32 type;
    char title[0x100];  // offset 0xC
    char text[0x200];   // offset 0x10C
};

struct CamEvent {
    f32 time;
    s32 order;
    s32 type;
    ValVec3 origin;  // offset 0xC
    MatRows rot;     // offset 0x18
    ValVec3 v;       // offset 0x3C: per second, in the start frame
    ValVec3 av;      // offset 0x48: per second (axis * angle)
    f32 fov;       // offset 0x54
    f32 end;       // offset 0x58
    u8 accel;      // offset 0x5C
    s32 target;    // offset 0x60: car the camera follows, -1 = none
    s32 camType;   // offset 0x64: world, start, car
    s32 interpType;  // offset 0x68: linear, hermite
    f32 interpTime;  // offset 0x6C
};

// CamPose: common.h's PlainValMatrix (rotation rows + origin; Mat() for the Mat3 helpers).
// The camera move being played (the player state starts with it).
struct CamPlay {
    f32 start;       // offset 0x0
    f32 end;         // offset 0x4
    ValVec3 origin;    // offset 0x8
    MatRows rot;       // offset 0x14
    ValVec3 v;         // offset 0x38
    ValVec3 av;        // offset 0x44
    f32 fov;         // offset 0x50
    u8 accel;        // offset 0x54
    s32 target;      // offset 0x58
    s32 camType;     // offset 0x5C
    s32 interpType;  // offset 0x60
    f32 interpTime;  // offset 0x64
};

// The on-screen message an event shows.
struct Message {
    const char* title;  // offset 0x0
    const char* text;   // offset 0x4
    f32 time;           // offset 0x8: < 0 = none
};

struct DebugMenuEntry {
    const char* label;     // offset 0x0
    void (*fn)(void);      // offset 0x4
    s32 next;              // offset 0x8: menu to open, 0x22 = back
    bool* check;           // offset 0xC: shown as a check box when set
};

struct Menu {
    DebugMenuEntry* items;    // offset 0x0
    const char* title;  // offset 0x4
    s32 count;          // offset 0x8
    s32 padC;
};

class ValueNodeV {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
};

void* operator new[](size_t size, const char* name);
void operator delete[](void* p);

extern "C" {
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
void* GetViewCamera(int view);
void SetRenderCamera(void* cam);
void SetupViewProjection(int cam);
void InverseTransformPoint(ValVec3* out, const ValVec3* p, const f32* m);
void DrawCenteredTextWithBackground(const char* s);
void DrawCenteredText(const char* s);
int ValueFileLoadHumanReadable(const char* txt, const char* val, const char* qrs);
void PhysicsUpdate(void);
u8* GetRaceCarRec(int car);
void PlaceCarOnGround(void* placement, void* pos, const f32* dir);
void PlaceCarOnLine(CarPlace* placement, LineFollower* follower, f32 side, f32 dist);
void StopInterludeSong(void);
void fn_8020C8FC(void);
int GetUITextHeight(void);
int FileCreate(const char* name);
}

extern f32 gPhysicsTime;    // time
extern f32 __float_epsilon[];  // FLT_EPSILON
extern f32 gCameraFov;
extern PlainValMatrix gFreeCamPose;   // current camera

extern bool gInterludeEditorHidden;     // hidden
extern u8 gInterludePausePending;
extern u8 gInterludeActive;     // active
extern u8 gInterludeDone;
extern f32 gInterludeTimeOffset;    // start offset
extern u8 gInterludeFading;
extern s8 lbl_8055E818;
extern s8 lbl_8055E819;
extern s32 gInterludeFadeFrame;  // fade frame
extern u8 gInterludeSongNonOverlapping;
extern s32 gInterludeEventCount;    // events
extern s32 gInterludeEventIndex;
extern InterludeEvent* gInterludeActionList; // the event list
extern u8 gInterludeResetting;
extern s32 gInterludeResetFrames;
extern s32 gInterludeCarCount;    // cars
extern s32 gInterludeLeaderIndex;
extern bool gInterludeCameraOff;
extern u8 gGlobalEventTimeOn;     // global event time on
extern f32 gInterludeGlobalEventTime;    // global event time
extern s32 gInterludeNameOverride;
extern s32 gInterludeMenuIndex;    // current menu
extern s32 gInterludeMenuItemIndex;    // current item
extern s32 gInterludeEditorKeySlot;    // editor key slot
extern s32 gSelectedInterludeEvent;    // selected event
extern s32 gInterludeListPage;    // first listed event
extern f32 gInterludeCamTransitionTime;  // editor camera transition time
extern f32 gInterludeCameraFov;
extern u8 gInterludeTextInputOn;     // editing
extern u8 gInterludeEventListOpen;     // listing
extern u8 gInterludePicking;
extern u8 gInterludeAwaitingFacePoint;
extern u8 gInterludeShowValidEntries;
extern u8 lbl_8055E83D;
extern bool gInterludeSoundOverlap;
extern bool gInterludeSoundImmediate;
extern bool gInterludeSoundMusic;
extern bool gInterludeSoundRandom;
extern s32 gInterludeSoundSample;
extern s32 gInterludeTeleportWhere;
extern f32 gInterludeTeleportSpeed;
extern s32 gInterludeWaitKind;
extern s32 gInterludeThinkKind;
extern f32 gInterludeThinkSpeed;
extern f32 gInterludeThinkX;
extern f32 gInterludeThinkZ;
extern s32 gInterludeThinkParam;
extern void (*gInterludePickCallback)(void);
extern Menu* gInterludeMenus;
extern s32 gInterludePrevMenuIndex;

// One car's standing AI order, set by think events: 0 = none, 1 = follow the line, 2 = drive to a point,
// 3 = follow a car, 4 = follow a car along the line, 5 = drive a donut.
struct AIOrder {
    s32 kind;   // offset 0x0
    s32 param;  // offset 0x4: cars ahead to follow
    f32 speed;  // offset 0x8
    f32 x;      // offset 0xC
    f32 z;      // offset 0x10
};

// The interlude editor's state (this file's .bss, in address order).
struct PlayerState {
    CamPlay play;  // offset 0x0
    PlainValMatrix prev;  // offset 0x68: the pose blended from
    f32 prevFov;   // offset 0x98
};
PlayerState gInterludePlayer;
Message gInterludeMessage;
AIOrder gInterludeCarOrders[8];       // each car's standing order
PlainValMatrix gInterludeLastCamPoses[4];       // each view's last camera pose
ValVec3 gInterludeCarHeadings[4];         // each view's car heading
char gInterludeStatusLine[0x130];      // status line
char gInterludeInputLine[0x100];      // input line
PlainValMatrix gInterludeCameraStart;
PlainValMatrix gInterludeCameraEnd;
ValVec3 gInterludeSavedCursor;
ValVec3 gInterludeLastTeleportPoint;
ValVec3 gInterludeCursor;            // cursor
ValVec3 lbl_80438274;
char gInterludeWaitWho[0x100];      // wait: who
char gInterludeWaitExcept[0x100];      // wait: except
ValVec3 gInterludeTeleportPoint;
ValVec3 gInterludeTeleportFacePoint;
ValVec3 gInterludeTeleportOffset;
char gInterludeThinkWho[0x100];      // think: who
char gInterludeThinkExcept[0x100];      // think: except
extern "C" u8 gInterludeEditorKeys[];

static const char* const gInterludeEventTypeNames = "debug\0camera\0effect\0sound\0teleport\0think\0wait\0text\0\0\0\0";
static const char* const gInterludeWhereNames = "world_pt\0entry\0start";
static const char* const gInterludeHowNames = "park\0line\0target\0follow\0line_follow\0donut";
static const char* const gInterludeWhatNames = "cross_pt";
static const char* const gInterludeSoundTypeNames = "speech\0music";
static const char* const gInterludeCameraTypeNames = "world\0start\0car\0\0\0\0";
static const char* const gInterludeInterpTypeNames = "linear\0hermite\0\0\0\0";

// The interlude script's enums, in the order of the name lists above (read with GetEnum/GetEnumOr).
enum InterludeEventType {
    kIlEventDebug = 0,
    kIlEventCamera = 1,
    kIlEventEffect = 2,
    kIlEventSound = 3,
    kIlEventTeleport = 4,
    kIlEventThink = 5,
    kIlEventWait = 6,
    kIlEventText = 7
};

enum InterludeWhere {  // teleport "where"
    kIlWhereWorldPt = 0,
    kIlWhereEntry = 1,
    kIlWhereStart = 2
};

enum InterludeHow {  // think "how"; the car's AIOrder kind takes the same values
    kIlHowPark = 0,
    kIlHowLine = 1,
    kIlHowTarget = 2,
    kIlHowFollow = 3,
    kIlHowLineFollow = 4,
    kIlHowDonut = 5
};

enum InterludeWhat {  // wait "what"
    kIlWhatCrossPt = 0
};

enum InterludeSoundType {
    kIlSoundSpeech = 0,
    kIlSoundMusic = 1
};

enum InterludeCameraType {
    kIlCamWorld = 0,
    kIlCamStart = 1,
    kIlCamCar = 2
};

enum InterludeInterpType {
    kInterpLinear = 0,
    kInterpHermite = 1
};

// IFrame: common.h's PlainValMatrix.

static inline void RotToQuat(const Mat3* r, Quat* q) {
    const f32(*m)[3] = (const f32(*)[3])r;
    f32* v;
    int i;
    int j;
    int k;
    f32 tr = m[2][2] + (m[0][0] + m[1][1]);
    if (tr > 0.0f) {
        f32 s = sqrt(tr + 1.0f);
        q->w = 0.5f * s;
        s = 0.5f / s;
        q->x = (m[1][2] - m[2][1]) * s;
        q->y = (m[2][0] - m[0][2]) * s;
        q->z = (m[0][1] - m[1][0]) * s;
    } else {
        // The largest diagonal entry picks the axis. Retail reads m[0][0] and m[1][1] again here, which MWCC does
        // only through a pointer that is not const (interlude AddInterludeCameraEvent EXACT, 2026-11-17); one helper with m
        // declared before v/i/j/k, not a nested one.
        f32 (*a)[3] = (f32(*)[3])r;
        v = &q->x;
        i = 0;
        if (a[1][1] > a[0][0]) {
            i = 1;
        }
        if (a[2][2] > a[i][i]) {
            i = 2;
        }
        j = (i + 1) % 3;
        k = (j + 1) % 3;
        f32 s = sqrt(a[i][i] - (a[j][j] + a[k][k]) + 1.0f);
        v[i] = 0.5f * s;
        s = 0.5f / s;
        q->w = (a[j][k] - a[k][j]) * s;
        v[j] = (a[i][j] + a[j][i]) * s;
        v[k] = (a[i][k] + a[k][i]) * s;
    }
}

static inline void FrameToQuat(const PlainValMatrix* f, Quat* q) { RotToQuat(&f->basis, q); }

extern "C" {

int CompareInterludeEvents(const void* a, const void* b);
f32 TruncateToHundredths(f32 t);
u32 ParseWhoName(const char* who);
void LoadInterlude(const char* name);
void TransposeMat3(Mat3* m);
void BuildInterludeEditorMenus(void);
void SetInterludeTextInput(int on);
void WriteInterludeEvent(const InterludeEvent* event, int fd);
const char* GetNthPackedString(const char* strings, int n);
void DrawInterludeText(int x, int y, const char* text, int color);
void DrawInterludeEventDetails(const InterludeEvent* event, int x, int y, int h);

f32 PowInt(int n, f32 x) {
    f32 r = 1.0f;
    for (int i = 0; i < n; i++) {
        r *= x;
    }
    return r;
}

// Blends two camera frames: orientation through quaternion slerp, position linearly.


void BlendInterludeCameras(PlainValMatrix* out, const PlainValMatrix* a, const PlainValMatrix* b, f32 t) {
    Quat qa;
    Quat qb;
    Quat q;
    ValVec3 pos;
    FrameToQuat(a, &qa);
    FrameToQuat(b, &qb);
    QuatSlerp(&q, &qa, &qb, t);
    WriteQuaternionMatrix(out->basis, &q);
    pos.Set(Lerp(a->origin.x, b->origin.x, t), Lerp(a->origin.y, b->origin.y, t), Lerp(a->origin.z, b->origin.z, t));
    out->origin = pos;
}

// Rounds to hundredths.
f32 TruncateToHundredths(f32 t) {
    f32 d = PowInt(2, 10.0f);
    return (f32)(int)(t * PowInt(2, 10.0f)) / d;
}

int FloatsNearlyEqual(f32 a, f32 b) { return (f32)__fabs(a - b) <= __float_epsilon[0]; }

f32 RadiansToDegrees(f32 x) { return 180.0f * x / 3.1415927f; }

int IsInterludeCarInMask(u32 mask, int car) { return (mask & (1 << car)) != 0; }

f32 gInterludeDuration = 30.0f;  // interlude duration

// A "who" name to a car mask: nobody, all, last, first, player, the eve leader, even or odd lineup
// slots, or a lineup index (counted from the end when negative).
u32 ParseWhoName(const char* who) {
    if (strcmp(who, "nobody") == 0) {
        return 0;
    }
    if (strcmp(who, "all") == 0) {
        return 0xFFFFFFFF;
    }
    if (strcmp(who, "last") == 0) {
        return 1 << (gInterludeCarCount - 1);
    }
    if (strcmp(who, "0") == 0 || strcmp(who, "first") == 0) {
        return 1;
    }
    if (strcmp(who, "player") == 0) {
        return 1 << GetPlayerCarIndex(0);
    }
    if (strcmp(who, "eve_leader") == 0) {
        return 1 << gInterludeLeaderIndex;
    }
    if (strcmp(who, "even") == 0) {
        u32 mask = 0;
        for (int i = 0; i < gInterludeCarCount; i += 2) {
            mask |= 1 << i;
        }
        return mask;
    }
    if (strcmp(who, "odd") == 0) {
        u32 mask = 0;
        for (int i = 1; i < gInterludeCarCount; i += 2) {
            mask |= 1 << i;
        }
        return mask;
    }
    int n = atoi(who);
    if (n > 0) {
        return 1 << n;
    }
    if (n < 0) {
        return 1 << (gInterludeCarCount - n);
    }
    DebugPrint("interlude: bad who %s", who);
    return 0;
}

u32 ParseWhoList(const char* list) {
    char buf[256];
    strcpy(buf, list);
    char* start = buf;
    char* token_end = start;
    u32 mask = 0;
    for (;;) {
        int done = 0;
        while (*token_end != ' ' && *token_end != '\0') {
            token_end++;
        }
        if (*token_end == '\0') {
            done = 1;
        }
        *token_end = '\0';
        mask |= ParseWhoName(start);
        if (done) {
            break;
        }
        start = ++token_end;
    }
    return mask;
}

int GetSingleCarFromMask(u32 mask) {
    for (int i = 0; i < gInterludeCarCount; i++) {
        if (mask == (1 << i)) {
            return i;
        }
    }
    return -1;
}

void PlaceInterludeCar(CarPlace* placement, f32 line_offset, f32 yaw) {
    IdealFollower* centerline = GetUtilCenterline();
    IdealPoint* start_point;
    for (start_point = centerline->line->start; start_point && start_point->type; start_point = start_point->next) {
    }
    f32 y = start_point ? start_point->dist : 0.0f;
    PlaceCarOnLine(placement, centerline, 0.0f, y + line_offset);
    Mat3 r;
    Mat3FromEuler(&r, RVec3(0.0f, yaw, 0.0f));
    Mat3Mul(&placement->place.basis, &r, &placement->place.basis);
}

void PlaceCarWithYaw(void* a, void* b, f32 ang) {
    f32 dir[2];
    f32 c = cos(ang);
    dir[0] = sin(ang);
    dir[1] = c;
    PlaceCarOnGround(a, b, dir);
}

f32 GetInterludeTime(void) {
    f32 t = gPhysicsTime;
    return gInterludeTimeOffset + t;
}

int CompareInterludeEvents(const void* pa, const void* pb) {
    const InterludeEvent* a = (const InterludeEvent*)pa;
    const InterludeEvent* b = (const InterludeEvent*)pb;
    if (b->time < -1.0f) {
        return -1;
    }
    if (a->time < -1.0f) {
        return 1;
    }
    if (FloatsNearlyEqual(a->time, b->time)) {
        return a->order - b->order;
    }
    if (a->time < b->time) {
        return -1;
    }
    return 1;
}

void RemoveInterludeEvent(int event_index) {
    memset(&gInterludeActionList[event_index], 0, sizeof(InterludeEvent));
    gInterludeActionList[event_index].time = -999.0f;
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    gInterludeEventCount--;
}

InterludeEvent* AddInterludeEvent(void) {
    InterludeEvent* event = &gInterludeActionList[gInterludeEventCount++];
    if (gGlobalEventTimeOn) {
        event->time = gInterludeGlobalEventTime;
    } else {
        event->time = TruncateToHundredths(GetInterludeTime());
    }
    int order = 0;
    for (int i = 0; i < gInterludeEventCount - 1; i++) {
        if (FloatsNearlyEqual(event->time, gInterludeActionList[i].time) && gInterludeActionList[i].order > order) {
            order = gInterludeActionList[i].order;
        }
    }
    event->order = order + 1;
    return event;
}

ValueNodeV* GetInterludeEventNode(void) { return (ValueNodeV*)GetEvent(GetPhysicsRaceOpts()->event)->node; }

#include "game/getenum.h"

// Default point, a temporary built in place (the two-float twin of plainvec.h's ValV3).

// Helper name unproven: copies a point read from the table (the result stays a plain temporary).
static inline void CopyP(IV2* d, const ValPoint& s) {
    d->x = s.x;
    d->y = s.y;
}


// Loads the interlude for this event (or the override name) from the .val file: its duration and its
// "action" tables.
// Default vector, a temporary built in place.

void LoadInterlude(const char* name) {
    memset(gInterludeActionList, 0, 64 * sizeof(InterludeEvent));
    for (int i = 0; i < 64; i++) {
        gInterludeActionList[i].time = -999.0f;
    }
    f32 last = 0.0f;
    gInterludeLeaderIndex = 0;
    gInterludeEventCount = 0;
    if (!ResourceExists(name)) {
        DebugPrint("interlude: can't find %s", name);
        GamePanic("Interlude: Couldn't find interlude file %s!!!", name);
        return;
    }
    ValueTable* value_table = LoadValueTable(name);
    const char* table = gInterludeNameOverride ? (const char*)gInterludeNameOverride
                        : GetInterludeEventNode()->Has("interlude_name") ? GetInterludeEventNode()->GetValue("interlude_name")
                                                               : GetEventTypeName(GetPhysicsRaceOpts()->type);
    if (!value_table->HasChild(table)) {
        DebugPrint("interlude: can't find %s", table);
        table = "default";
    }
    if (!value_table->HasChild(table)) {
        DebugPrint("interlude: can't find %s", table);
        FreeValueTable(value_table);
        GamePanic("Interlude: Couldn't find interlude %s in val file %s!!!", table, name);
        return;
    }
    ValueNode* root = value_table->FindChild(table);
    gInterludeDuration = root->GetFloat("duration");
    int order = 0;
    for (int i = 0;; i++) {
        ValueNode* node = root->GetChildAt(i);
        if (!node) {
            break;
        }
        if (strcmp(node->GetName(), "action") != 0) {
            continue;
        }
        if (gInterludeEventCount >= 64) {
            GamePanic("intrlude: too many events!");
        }
        InterludeEvent* event = &gInterludeActionList[gInterludeEventCount++];
        int type = node->GetEnum("type", gInterludeEventTypeNames);
        event->type = type;
        event->time = TruncateToHundredths(node->GetFloat("t", last));
        event->time = TruncateToHundredths(event->time + node->GetFloat("dt", 0.0f));
        if (!FloatsNearlyEqual(event->time, last)) {
            order = 0;
        }
        order = event->order = node->GetInt("order", order + 1);
        last = event->time;
        switch (type) {
        case kIlEventDebug:
            strncpy(((DebugEvent*)event)->msg, node->GetValue("msg"), 0x17);
            break;
        case kIlEventCamera: {
            CamEvent* camera_event = (CamEvent*)event;
            f32 fov = node->GetFloat("fov", 90.0f);
            camera_event->fov = 0.017453292f * fov;
            const ValVec3& o = node->GetVec3("origin");
            camera_event->origin.x = o.x;
            camera_event->origin.y = o.y;
            camera_event->origin.z = o.z;
            // Bound here, not in a helper: retail keeps this result right below o's on the stack.
            const ValVec3& dir = node->GetVec3("dir");
            SetRotVec(&camera_event->rot, dir);
            camera_event->v = node->GetVec3Or("v", ValV3(0.0f, 0.0f, 0.0f));
            camera_event->av = node->GetVec3Or("av", ValV3(0.0f, 0.0f, 0.0f));
            camera_event->end = TruncateToHundredths(camera_event->time + node->GetFloat("duration", 9999.0f));
            camera_event->accel = node->GetBool("accel", 1);
            camera_event->target = GetSingleCarFromMask(ParseWhoList(node->GetString("who", "nobody")));
            camera_event->camType = GetEnumOr(node, "camera_type", gInterludeCameraTypeNames, 0);
            camera_event->interpType = GetEnumOr(node, "interp_type", gInterludeInterpTypeNames, 1);
            camera_event->interpTime = node->GetFloat("interp_time", 0.0f);
            break;
        }
        case kIlEventEffect:  // no fields to read (retail's jump table sends 2 straight to the loop step, not to the default)
            break;
        case kIlEventSound: {
            SoundEvent* sound_event = (SoundEvent*)event;
            sound_event->sample = node->GetInt("sample", -1);
            sound_event->soundType = GetEnumOr(node, "sound_type", gInterludeSoundTypeNames, 0);
            sound_event->overlap = node->GetBool("overlap", 1);
            sound_event->imm = node->GetBool("immediate", 0);
            break;
        }
        case kIlEventTeleport: {
            TeleportEvent* t = (TeleportEvent*)event;
            t->speed = node->GetFloat("speed", 0.0f);
            strcpy(t->who, node->GetString("who", "all"));
            t->mask = ParseWhoList(t->who);
            strcpy(t->except, node->GetString("except", "nobody"));
            t->mask &= ~ParseWhoList(t->except);
            t->where = node->GetEnum("where", gInterludeWhereNames);
            switch (t->where) {
            case kIlWhereEntry:
                t->pt.x = node->GetFloat("offset", 0.0f);
                t->pt.y = node->GetFloat("spacing", 0.0f);
                t->yaw = node->GetFloat("yaw", 0.0f);
                break;
            case kIlWhereWorldPt: {
                // The point objects are all temporaries, so retail's stack holds them in statement order:
                // result, the by-value default (the `def` parameter of GetPointOr), then the default built in place.
                CopyP(&t->pt, node->GetPoint("pt"));
                t->yaw = node->GetFloat("yaw");
                CopyP(&t->offset, node->GetPointOr("offset", ValPoint(V2C(0.0f, 0.0f))));
                break;
            }
            case kIlWhereStart: {
                t->yaw = node->GetFloat("yaw", 0.0f);
                CopyP(&t->pt, node->GetPointOr("offset", ValPoint(V2C(0.0f, 0.0f))));
                break;
            }
            default:
                GamePanic("interlude: unhandled teleport where type %d", t->where);
                break;
            }
            break;
        }
        case kIlEventThink: {
            ThinkEvent* t = (ThinkEvent*)event;
            strcpy(t->who, node->GetString("who", "all"));
            t->mask = ParseWhoList(t->who);
            strcpy(t->except, node->GetString("except", "nobody"));
            t->mask &= ~ParseWhoList(t->except);
            t->kind = node->GetEnum("how", gInterludeHowNames);
            t->speed = node->GetFloat("speed", 0.0f);
            t->x = node->GetFloat("lat", 0.0f);
            t->z = node->GetFloat("lon", 0.0f);
            t->param = node->GetInt("param", 0);
            if (t->kind == kIlHowTarget) {
                ValPoint p = CopyValPoint(node->GetPoint("pt"));
                t->x = p.x;
                t->z = p.y;
            }
            break;
        }
        case kIlEventWait: {
            WaitEvent* wait_event = (WaitEvent*)event;
            wait_event->kind = node->GetEnum("what", gInterludeWhatNames);
            strcpy(wait_event->who, node->GetString("who", "all"));
            wait_event->mask = ParseWhoList(wait_event->who);
            strcpy(wait_event->except, node->GetString("except", "nobody"));
            wait_event->mask &= ~ParseWhoList(wait_event->except);
            switch (wait_event->kind) {
            case kIlWhatCrossPt: {
                wait_event->pt = node->GetVec3("pt");  // a plain temporary (retail: below the bound results)
                break;
            }
            default:
                GamePanic("interlude: unhandled wait type %d", wait_event->kind);
                break;
            }
            break;
        }
        case kIlEventText: {
            TextEvent* t = (TextEvent*)event;
            strncpy(t->text, node->GetValue("msg"), 0x1FF);
            strncpy(t->title, node->GetString("title", ""), 0xFF);
            break;
        }
        default:
            GamePanic("interlude: unhandled event type %d", type);
            break;
        }
    }
    DebugPrint("intrlude: %d events", gInterludeEventCount);
    FreeValueTable(value_table);
}

void ClearInterludeState(void) {
    gInterludeSongNonOverlapping = 0;
    gInterludeFading = 0;
    gInterludeActive = 0;
    gInterludeDone = 0;
    gInterludeEventCount = 0;
    gInterludeCarCount = 0;
    gInterludeLeaderIndex = 0;
    gInterludeTimeOffset = 0.0f;
    gInterludeMessage.time = -999.0f;
    gInterludeMessage.title = 0;
    void InitInterludeMenus(void);
    InitInterludeMenus();
}

void InitInterlude(void) {
    for (gInterludeCarCount = 0; GetRaceCarRec(gInterludeCarCount); gInterludeCarCount++) {
    }
    gInterludeActionList = new ("action_list") InterludeEvent[64];
    LoadInterlude("intrlude.val");
}

void FreeInterludeActionList(void) {
    void EndInterludeEditorMenus(void);
    EndInterludeEditorMenus();
    if (gInterludeActionList) {
        delete[] gInterludeActionList;
        gInterludeActionList = 0;
    }
}

void ResetInterlude(void) {
    gInterludeResetFrames = 0;
    gInterludeResetting = 1;
    gInterludeFading = 0;
    gInterludeEventIndex = 0;
    gInterludeDone = 0;
    gInterludeTimeOffset = 0.0f;
    memset(&gInterludePlayer, 0, sizeof(gInterludePlayer));
    PlayerState* player_state = &gInterludePlayer;
    player_state->play.rot.Identity();
    player_state->play.fov = 1.5707964f;
    player_state->prev.Identity();
    player_state->prevFov = 1.5707964f;
    gInterludeMessage.time = -999.0f;
    gInterludeMessage.title = 0;
    if (gInterludeEventCount == 0) {
        gInterludeActive = 0;
    } else {
        if (gInterludeSongNonOverlapping) {
            fn_8020C8FC();
            StopInterludeSong();
            gInterludeSongNonOverlapping = 0;
        }
        if ((gInterludeActive = (GetPhysicsFlags() >> 14) & 1) != 0) {
            memset(gInterludeCarOrders, 0, 0xA0);
            GetRaceCarRec(GetPlayerCarIndex(0));
        }
    }
}

// CarPlace, Respawn: game/respawn.h.


// The parts of a car body the AI orders read.
struct ICar {
    u8 pad0[0x3C];
    ValVec3 side;  // offset 0x3C
    u8 pad48[0xC];
    ValVec3 fwd;   // offset 0x54
    ValVec3 pos;   // offset 0x60
    s16 id;       // offset 0x6C
    u8 pad6E[2];
    ValMatrix frame;  // offset 0x70
    u8 padA0[0x118 - 0xA0];
    ValVec3 heading;  // offset 0x118
    u8 pad124[0x128 - 0x124];
    f32 yawRate;  // offset 0x128
    u8 pad12C[0x1F0 - 0x12C];
    s32 car_type;   // offset 0x1F0
    u8 pad1F4[0x274 - 0x1F4];
    Respawn pose;  // offset 0x274
    u8 pad2C4[0x25D4 - 0x2C4];
    f32 speed;  // offset 0x25D4
};

// Motion targets for the gas/brake controller (catchup).
struct IMotion {
    f32 p1, v1, a1;
    f32 p2, v2, a2;
};

class IRacer {
public:
    virtual void v00(void);
    virtual void v04(void);
    virtual void v08(void);
    virtual void v0C(void);
    virtual LineFollower* Follower(void);  // 0x18
};


extern "C" {
IRacer* GetDeityCar(int i);
void SetCarSteerInput(ICar* car, f32 steer);  // steer
void SetCarThrottle(ICar* car, f32 throttle);  // gas
void SetCarBrake(ICar* car, f32 brake);  // brake
void SetCarClutchEngagement(ICar* car, f32 engagement);
void SetCarHandbrake(ICar* car, f32 handbrake);
void fn_8018ADEC(ICar* car);
void SampleIdealLineAhead(LineFollower* follower, f32 distance, V2* outPos, V2* outDir, f32* outSpeed, void* outIl);
f32 CalculateCatchupAcceleration(IMotion* m);
}

static inline f32 ClampSigned(f32 v) { return MaxF(MinF(1.0f, v), -1.0f); }

struct RaceLen {
    u8 pad0[4];
    f32 len;  // offset 0x4
};

extern "C" {
int CountLoadingTerChunks(void);
void PhobPrint(const char* fmt, ...);
s32 GetPhysMessageSerial(void);
void PhysicsFadeOutResume(void);
void SpuPlayBankSpeech(u32 sample, int a);
void PlayInterludeSong(u32 sample);
int CarTypeIsReal(int type, RaceOpts* car);
void InitCarStart(Respawn* respawn, int car, s32 mode);
RaceLen* GetLeague(int i);
void fn_801B8048(CarPlace* placement, LineFollower* follower, f32 side, f32 dist);
void ResetTrailer(int car);
}

// Name unproven.

// The interlude player, once per frame: runs every event whose time has come, in order. A wait (cars to
// cross a point) or a fade still running holds the queue and pauses the clock.
void debug_event(void) {
    if (gInterludePausePending) {
        PausePhysics();
        gInterludePausePending = 0;
    }
    if (!gInterludeActive) {
        gInterludeDone = 0;
        return;
    }
    f32 t = GetInterludeTime();
    if (t > gInterludeDuration) {
        if (!gInterludeDone) {
            gInterludeDone = 1;
            DebugPrint("====== INTERLUDE: DONE at %1.1f! =======", t);
            StartPhysicsMode(0x8102, 0);
        }
        return;
    }
    gInterludeDone = 0;
    SetPhysicsSpeedMode(1);
    if (gInterludeFading) {
        gInterludeFading = GetWorldFadeAlpha() != 0;
    }
    CarPlace place;
    CarPlace* pl;
    int blocked = 0;
    if (gInterludeResetting && gInterludeResetFrames > 4 && !CountLoadingTerChunks()) {
        DebugPrint("interlude: reset completed");
        gInterludeResetting = 0;
    }
    if (gInterludeResetting) {
        gInterludeTimeOffset = -gPhysicsTime;
    }
    pl = &place;
    while (!blocked && gInterludeEventIndex < gInterludeEventCount) {
        InterludeEvent* event = &gInterludeActionList[gInterludeEventIndex];
        if (!(t >= event->time)) {
            break;
        }
        gInterludeEventIndex++;
        switch (event->type) {
        case kIlEventWait: {
            WaitEvent* wait_event = (WaitEvent*)event;
            switch (wait_event->kind) {
            case kIlWhatCrossPt:
                blocked = 1;
                for (int i = 0; i < gInterludeCarCount; i++) {
                    if (IsInterludeCarInMask(wait_event->mask, i)) {
                        ICar* car = (ICar*)GetRaceCarRec(i);
                        if (car) {
                            ValVec3 d;
                            d.x = car->frame.origin.x - wait_event->pt.x;
                            d.y = car->frame.origin.y - wait_event->pt.y;
                            d.z = car->frame.origin.z - wait_event->pt.z;
                            if (PSVECDotProduct(&d, &car->heading) > 0.1f) {
                                blocked = 0;
                            }
                        }
                    }
                }
                break;
            default:
                GamePanic("intrlude: unhandled wait type %d", wait_event->kind);
                break;
            }
            break;
        }
        case kIlEventDebug: {
            DebugEvent* d = (DebugEvent*)event;
            DebugPrint("debug_event: %s", d->msg);
            PhobPrint("%s", d->msg);
            break;
        }
        case kIlEventCamera: {
            CamEvent* camera_event = (CamEvent*)event;
            CamPlay* camera_play = &gInterludePlayer.play;
            camera_play->start = camera_event->time;
            camera_play->end = camera_event->end;
            camera_play->origin.x = camera_event->origin.x;
            camera_play->origin.y = camera_event->origin.y;
            camera_play->origin.z = camera_event->origin.z;
            camera_play->rot = camera_event->rot;
            camera_play->v.x = camera_event->v.x;
            camera_play->v.y = camera_event->v.y;
            camera_play->v.z = camera_event->v.z;
            camera_play->av.x = camera_event->av.x;
            camera_play->av.y = camera_event->av.y;
            camera_play->av.z = camera_event->av.z;
            camera_play->fov = camera_event->fov;
            camera_play->accel = camera_event->accel;
            camera_play->target = camera_event->target;
            camera_play->camType = camera_event->camType;
            camera_play->interpType = camera_event->interpType;
            camera_play->interpTime = camera_event->interpTime;
            break;
        }
        case kIlEventEffect:
            blocked = 1;
            if (!gInterludeFading) {
                gInterludeFading = 1;
                gInterludeFadeFrame = GetPhysMessageSerial();
                PhysicsFadeOutResume();
            } else if (gInterludeFadeFrame != GetPhysMessageSerial()) {
                blocked = 0;
            }
            break;
        case kIlEventSound: {
            SoundEvent* snd = (SoundEvent*)event;
            switch (snd->soundType) {
            case kIlSoundSpeech:
                SpuPlayBankSpeech(snd->sample, 0);
                break;
            case kIlSoundMusic:
                DebugPrint("interlude: song %u (I:%d, O:%d)", snd->sample, snd->imm, snd->overlap);
                if (snd->imm) {
                    fn_8020C8FC();
                }
                if (snd->sample == 0xFFFFFFFF) {
                    StopInterludeSong();
                } else {
                    PlayInterludeSong(snd->sample);
                }
                if (!snd->overlap) {
                    gInterludeSongNonOverlapping = 1;
                } else {
                    gInterludeSongNonOverlapping = 0;
                }
                break;
            }
            break;
        }
        case kIlEventTeleport: {
            TeleportEvent* tp = (TeleportEvent*)event;
            int k = 0;
            int i;
            for (i = 0; i < gInterludeCarCount; i++) {
                if (!IsInterludeCarInMask(tp->mask, i) || !CarTypeIsReal(((ICar*)GetRaceCarRec(i))->car_type, 0)) {
                    continue;
                }
                ICar* car = (ICar*)GetRaceCarRec(i);
                if (!car) {
                    break;
                }
                place.hint = -1;  // no line hint: find one
                place.place.Identity();
                switch (tp->where) {
                case kIlWhereEntry:
                    PlaceInterludeCar(pl, tp->pt.x + (f32)k * tp->pt.y, tp->yaw);
                    break;
                case kIlWhereWorldPt: {
                    IV2 pt;
                    pt.x = tp->pt.x + tp->offset.x * (f32)k;
                    pt.y = tp->pt.y + tp->offset.y * (f32)k;
                    PlaceCarWithYaw(pl, &pt, tp->yaw);
                    break;
                }
                case kIlWhereStart: {
                    // Retail copies the point as two words: a constructor-less copy (IV2's copy constructor moves floats).
                    ValPoint off = tp->pt;
                    if (GetPhysicsRaceOpts()->type & 0x100) {
                        Respawn pose = car->pose;
                        InitCarStart(&pose, i, car->car_type);
                        place = pose;
                    } else if (GetPhysicsRaceOpts()->type & 0x100) {
                        f32 spacing = 0.61f + (GetLeague(-1)->len + GetAiCarHalfLength());
                        fn_801B8048(pl, GetDeityCar(i)->Follower(), 0.0f, off.y + -spacing * (f32)k);
                    } else {
                        ValMatrix f;
                        f = car->pose.place;
                        Mat3 r;
                        Mat3FromEuler(&r, RVec3(0.0f, tp->yaw, 0.0f));
                        Mat3Mul(&f.basis, &r, &f.basis);
                        f32 ox = off.x;
                        f32 oy = off.y;
                        f.origin.x += f.basis.x.x * ox;
                        f.origin.y += f.basis.x.y * ox;
                        f.origin.z += f.basis.x.z * ox;
                        f.origin.x += f.basis.z.x * oy;
                        f.origin.y += f.basis.z.y * oy;
                        f.origin.z += f.basis.z.z * oy;
                        // Retail reads the two entries again for atan2: a const view is not merged with the reads above.
                        const ValMatrix& cf = f;
                        f32 yaw = Atan2F(cf.basis.z.x, cf.basis.z.z);
                        IV2 pt = XZ(f.origin);
                        PlaceCarWithYaw(pl, &pt, yaw);
                    }
                    break;
                }
                default:
                    GamePanic("interlude: unhandled teleport where %d", tp->where);
                    break;
                }
                f32 spd = tp->speed;
                place.vel.x = place.place.basis.z.x * spd;
                place.vel.y = place.place.basis.z.y * spd;
                place.vel.z = place.place.basis.z.z * spd;
                ((CarBody*)car)->SetState((const BodyState*)&place);
                if (CarTypeIsReal(car->car_type, 0) && (GetPhysicsRaceOpts()->type & 0x1400)) {
                    ResetTrailer(i);
                }
                k++;
            }
            break;
        }
        case kIlEventThink: {
            ThinkEvent* think_event = (ThinkEvent*)event;
            AIOrder* order = gInterludeCarOrders;
            for (int i = 0; i < gInterludeCarCount; order++, i++) {
                if (IsInterludeCarInMask(think_event->mask, i)) {
                    order->kind = think_event->kind;
                    order->param = think_event->param;
                    order->speed = think_event->speed;
                    order->x = think_event->x;
                    order->z = think_event->z;
                }
            }
            break;
        }
        case kIlEventText: {
            TextEvent* text_event = (TextEvent*)event;
            gInterludeMessage.title = text_event->text;
            gInterludeMessage.text = text_event->title;
            gInterludeMessage.time = gPhysicsTime;
            break;
        }
        default:
            DebugPrint("interlude: unhandled event type %d", event->type);
            break;
        }
        if (blocked) {
            gInterludeTimeOffset -= t - event->time;
            gInterludeEventIndex--;
            return;
        }
    }
}

// Drives the AI cars by their standing orders while an interlude runs.
void UpdateInterludeAiOrders(void) {
    f32 orderSpeed;
    if (gInterludeActive) {
        AIOrder* order = gInterludeCarOrders;
        for (int i = 0; i < 8; i++, order++) {
            ICar* car = (ICar*)GetRaceCarRec(i);
            if (!car) {
                return;
            }
            f32 speed = order->speed;
            SetCarHandbrake(car, 0.0f);
            SetCarClutchEngagement(car, 1.0f);
            fn_8018ADEC(car);
            SetCarSteerInput(car, 0.0f);
            LineFollower* line = GetDeityCar(i)->Follower();
            IV2 pos;
            pos.x = car->pos.x;
            pos.y = car->pos.z;
            line->Update(&pos);
            if (order->kind != kIlHowDonut && order->kind != kIlHowPark) {
                int ahead = 1;
                IV2 tgt(0.0f, 0.0f);
                if (order->param > 1) {
                    ahead = order->param;
                }
                ICar* lead = (ICar*)GetRaceCarRec((i + gInterludeCarCount - ahead) % gInterludeCarCount);
                if (order->kind == kIlHowTarget) {
                    tgt.x = order->x;
                    tgt.y = order->z;
                } else if (order->kind == kIlHowLine || order->kind == kIlHowLineFollow) {
                    f32 d = order->z;
                    if (5.0f > d) {
                        d = 5.0f;
                    }
                    IV2 dir;
                    SampleIdealLineAhead(line, d, &tgt, &dir, 0, 0);
                    f32 k = order->x;
                    tgt.x += dir.x * k;
                    tgt.y += dir.y * k;
                } else {
                    tgt.x = lead->pos.x;
                    tgt.y = lead->pos.z;
                    IV2 side(car->side.x, car->side.z);
                    f32 k = order->x;
                    tgt.x += side.x * k;
                    tgt.y += side.y * k;
                }
                tgt.x -= pos.x;
                tgt.y -= pos.y;
                ValVec3 to;
                to.x = tgt.x;
                to.y = 0.0f;
                to.z = tgt.y;
                f32 side = PSVECDotProduct(&to, &car->side);
                SetCarSteerInput(car, ClampSigned(0.1f * side + 0.9f * -car->yawRate));
                if (order->kind == kIlHowFollow || order->kind == kIlHowLineFollow) {
                    ValVec3 rel;
                    rel.x = lead->pos.x - car->pos.x;
                    rel.y = lead->pos.y - car->pos.y;
                    rel.z = lead->pos.z - car->pos.z;
                    f32 gap = PSVECDotProduct(&rel, &car->fwd) - order->z;
                    f32 carSpeed = car->speed;
                    f32 a = 0.5f + (order->speed - carSpeed);
                    IMotion m;
                    m.p2 = 0.0f;
                    f32 leadSpeed = lead->speed;
                    m.v2 = leadSpeed;
                    m.a2 = 0.0f;
                    m.p1 = -gap;
                    m.v1 = car->speed;
                    m.a1 = a;
                    f32 r = CalculateCatchupAcceleration(&m);
                    SetCarThrottle(car, Clamp01(10.0f * r));
                    SetCarBrake(car, Clamp01(-r));
                    orderSpeed = order->speed;
                    f32 leadNow = lead->speed;
                    f32 base = leadNow + 0.5f * (orderSpeed - leadNow);
                    if (gap > 0.0f) {
                        speed = base + 0.5f * (gap * order->speed);
                    } else {
                        speed = base + 2.0f * (gap * order->speed);
                    }
                }
            }
            if (order->kind == kIlHowDonut) {
                SetCarThrottle(car, 1.0f);
                SetCarBrake(car, 0.0f);
                SetCarSteerInput(car, ClampSigned(order->x));
            } else if (order->kind != kIlHowFollow && order->kind != kIlHowLineFollow) {
                f32 cur = car->speed;
                if (!((f32)__fabs(speed) <= __float_epsilon[0])) {
                    SetCarThrottle(car, Clamp01(0.5f * (speed - cur)));
                    SetCarBrake(car, Clamp01(0.5f * (cur - speed)));
                } else {
                    SetCarThrottle(car, 0.0f);
                    SetCarBrake(car, 1.0f);
                }
            }
            SetCarHandbrake(car, 0.0f);
            SetCarClutchEngagement(car, 1.0f);
            fn_8018ADEC(car);
        }
    }
}

int IsInterludePlaying(void) { return gInterludeActive; }


// What the listener hears from: the car and its saved view and heading.
/* The listener only reads the pose and heading, so its pointers are const. That matters for the code: taking
   `&table[idx]` as a const pointer is a different expression from the plain store address, so the optimizer does not
   share one address temporary with the copies, and the first store of each copy stays indexed (retail's
   `stwx` / `stfsx base,idx` followed by `add` for the remaining members). */
struct CamListen {
    s32 car;
    const PlainValMatrix* pose;
    const ValVec3* heading;
};

extern "C" {
void TransformPointByMtx(ValVec3* out, const ValVec3* p, const ValMatrix* m);
void SetSoundListener(CamListen* listener, int i);
}


static inline void MulVec(ValVec3* out, const ValVec3* in, Mat3* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        f32 y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        f32 z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        out->y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        out->z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
    }
}


// The interlude camera for view idx while an interlude plays (and the editor is not flying it): the
// current camera move at the current time, relative to the world, the start line or a car, blended in
// from the previous camera over the interpolation time. Returns 0 when not active.
/* Helper name unproven: acc += m * in. Both users kept the product in their own local; retail has the two
   products at the bottom of the frame in call order = the local of one helper. */
static inline void AddRotated(ValVec3* acc, const ValVec3* in, Mat3* m) {
    ValVec3 d;
    MulVec(&d, in, m);
    acc->x += d.x;
    acc->y += d.y;
    acc->z += d.z;
}

int ApplyInterludeCamera(CamView* view, int idx) {
    if (idx == 0) {
        gInterludeResetFrames++;
    }
    if (IsInterludePlaying() && !gInterludeCameraOff) {
        gFreeCamPose.origin.x = gInterludePlayer.play.origin.x;
        gFreeCamPose.origin.y = gInterludePlayer.play.origin.y;
        gFreeCamPose.origin.z = gInterludePlayer.play.origin.z;
        gFreeCamPose.basis = gInterludePlayer.play.rot;
        gCameraFov = gInterludePlayer.play.fov;
    }
    if (!IsInterludePlaying() || gInterludeCameraOff) {
        return 0;
    }
    if (!lbl_8055E818) {
        lbl_8055E818 = 1;
    }
    if (!lbl_8055E819) {
        lbl_8055E819 = 1;
    }
    memset(view, 0, sizeof(CamView));
    int car = GetPlayerCarIndex(idx);
    if (gInterludePlayer.play.target >= 0) {
        car = gInterludePlayer.play.target;
    }
    ICar* camera_car = (ICar*)GetRaceCarRec(car);
    view->flags |= 5;
    f32 dt;
    if (GetInterludeTime() > gInterludePlayer.play.end) {
        dt = gInterludePlayer.play.end - gInterludePlayer.play.start;
    } else {
        dt = GetInterludeTime() - gInterludePlayer.play.start;
    }
    f32 len = gInterludePlayer.play.end - gInterludePlayer.play.start;
    if (len > 0.1f) {
        f32 q = dt / len;
        f32 e = Ease(q);
        if (gInterludePlayer.play.accel) {
            dt = e * len;
        }
    }
    view->pose.origin.x = gInterludePlayer.play.origin.x;
    view->pose.origin.y = gInterludePlayer.play.origin.y;
    view->pose.origin.z = gInterludePlayer.play.origin.z;
    view->pose.basis = gInterludePlayer.play.rot;
    ValVec3 move;
    move.x = gInterludePlayer.play.v.x * dt;
    move.y = gInterludePlayer.play.v.y * dt;
    move.z = gInterludePlayer.play.v.z * dt;
    AddRotated(&view->pose.origin, &move, &view->pose.basis);
    ValVec3 turn;
    turn.x = gInterludePlayer.play.av.x * dt;
    turn.y = gInterludePlayer.play.av.y * dt;
    turn.z = gInterludePlayer.play.av.z * dt;
    Mat3 r;
    SetRotVec(&r, turn);
    MultiplyMat3(&view->pose.basis, &r, &view->pose.basis);
    if (gInterludePlayer.play.target >= 0) {
        PlainValMatrix rel;
        rel = view->pose;
        ValMatrix f;
        switch (gInterludePlayer.play.camType) {
        case kIlCamWorld:
            f.Identity();
            break;
        case kIlCamStart:
            f = camera_car->pose.place;
            break;
        case kIlCamCar:
            f = camera_car->frame;
            break;
        default:
            GamePanic("intrlude: unknown camtype %d", gInterludePlayer.play.camType);
            break;
        }
        if (gInterludePlayer.play.camType != kIlCamStart) {
            TransformPointByMtx(&view->pose.origin, &rel.origin, &f);
            Mat3Mul(&view->pose.basis, &rel.basis, &f.basis);
        } else {
            view->pose.origin = f.origin;
            // The frame's rotation is taken into a local first: retail forms its address before MulM's first
            // alias test branches (an address written in the call is only formed where the second test needs it).
            const Mat3* fm = &f.basis;
            MultiplyMat3(&view->pose.basis, &rel.basis, fm);
            AddRotated(&view->pose.origin, &rel.origin, &view->pose.basis);
        }
    }
    if (!(FAbs(gInterludePlayer.play.interpTime) <= __float_epsilon[0]) && dt < gInterludePlayer.play.interpTime) {
        f32 u = dt / gInterludePlayer.play.interpTime;
        if (gInterludePlayer.play.interpType == kInterpHermite) {
            u = Ease(u);
        }
        BlendInterludeCameras(&view->pose, &gInterludePlayer.prev, &view->pose, u);
        gInterludePlayer.play.fov = gInterludePlayer.prevFov + u * (gInterludePlayer.play.fov - gInterludePlayer.prevFov);
    } else {
        gInterludePlayer.prev = view->pose;
        f32 fovv = gInterludePlayer.play.fov;
        gInterludePlayer.prevFov = fovv;
    }
    view->fov = gInterludePlayer.play.fov;
    gInterludeLastCamPoses[idx] = view->pose;
    gInterludeCarHeadings[idx] = camera_car->heading;
    view->car = car;
    view->modeA = 0xB;
    view->modeB = 0xB;
    view->carId = camera_car->id;
    CamListen listener;
    listener.car = car;
    listener.pose = &gInterludeLastCamPoses[idx];
    listener.heading = &gInterludeCarHeadings[idx];
    SetSoundListener(&listener, 0);
    return 1;
}

void ApplyInterludeFade(s32* alpha) {
    if (gInterludeActive) {
        f32 t = GetInterludeTime();
        if (t < 1.0f) {
            f32 v = 255.0f * (1.0f - t);
            int a = *alpha;
            int x = (int)(v < 0.0f ? v - 0.5f : 0.5f + v);
            if (x > a) {
                a = x;
            }
            *alpha = a >= 255 ? 255 : a;
        }
    }
}

void UpdateInterludeMessage(void) {
    Message* msg = &gInterludeMessage;
    if (msg->time >= 0.0f) {
        if (gPhysicsTime < msg->time || gPhysicsTime - msg->time > 10.0f) {
            gInterludeMessage.time = -999.0f;
            gInterludeMessage.title = 0;
            gInterludeMessage.text = 0;
        } else {
            const char* message_text = msg->text;
            if (strlen(message_text)) {
                DrawCenteredTextWithBackground(message_text);
            }
            message_text = gInterludeMessage.title;
            if (strlen(message_text)) {
                DrawCenteredText(message_text);
            }
        }
    }
}

int FindCarNearPoint(const ValVec3* point) {
    int found = -1;
    for (int i = 0; i < gInterludeCarCount; i++) {
        if (PSVECSquareDistance((const Vec*)(GetRaceCarRec(i) + 0x60), point) < 2.25f) {
            found = i;
            break;
        }
    }
    return found;
}

void interlude_no_action(void) {}

void StartInterludeTextMessage(void) { SetInterludeTextInput(1); }

void AppendPickedCarIndex(void) { sprintf(gInterludeInputLine, "%s %d", gInterludeInputLine, FindCarNearPoint(&gInterludeCursor)); }

void SetInterludeCameraHere(void) {
    gInterludeCameraStart = gFreeCamPose;
    gInterludeCameraFov = gCameraFov;
}

void SetInterludeDestination(void) {
    gInterludeCameraEnd = gFreeCamPose;
    SetInterludeTextInput(1);
}

// A rotation as axis * angle.
static inline void RotToAxisAngle(const Mat3* m, ValVec3* out) {
    Quat q;
    RotToQuat(m, &q);
    f32 ang = acos(q.w);
    f32 sn = sin(ang);
    if ((f32)__fabs(sn) > __float_epsilon[0]) {
        f32 k = 2.0f * ang / sn;
        out->x = q.x * k;
        out->y = q.y * k;
        out->z = q.z * k;
    } else {
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
    }
}

static inline void InitCameraEvent(CamEvent* camera_event, PlainValMatrix* cur) {
    camera_event->fov = gInterludeCameraFov;
    camera_event->origin.x = cur->origin.x;
    camera_event->origin.y = cur->origin.y;
    camera_event->origin.z = cur->origin.z;
    camera_event->rot = cur->basis;
    camera_event->end = camera_event->time + gInterludeCamTransitionTime;
    camera_event->accel = 1;
    if (gInterludeCamTransitionTime > 0.01f) {
        Mat3 inv;
        PlainValMatrix rel;  // the destination pose in the current camera's frame (one 0x30 object in retail)
        inv = cur->basis;
        TransposeMat3(&inv);
        Mat3Mul(&rel.basis, &gInterludeCameraEnd.basis, &inv);
        InverseTransformPoint(&rel.origin, &gInterludeCameraEnd.origin, (const f32*)cur);
        RotToAxisAngle(&rel.basis, &camera_event->av);
        f32 inv1 = 1.0f / gInterludeCamTransitionTime;
        camera_event->av.x *= inv1;
        camera_event->av.y *= inv1;
        camera_event->av.z *= inv1;
        f32 inv2 = 1.0f / gInterludeCamTransitionTime;
        camera_event->v.x = rel.origin.x * inv2;
        camera_event->v.y = rel.origin.y * inv2;
        camera_event->v.z = rel.origin.z * inv2;
    } else {
        camera_event->av.x = 0.0f;
        camera_event->av.y = 0.0f;
        camera_event->av.z = 0.0f;
        camera_event->v.x = 0.0f;
        camera_event->v.y = 0.0f;
        camera_event->v.z = 0.0f;
    }
}

// Add camera: a move from the current editor camera to the destination one over the transition time,
// stored as linear and angular velocities in the current camera's frame.
void AddInterludeCameraEvent(void) {
    gInterludeCamTransitionTime = atof(gInterludeInputLine);
    CamEvent* camera_event = (CamEvent*)AddInterludeEvent();
    camera_event->type = 1;
    InitCameraEvent(camera_event, &gInterludeCameraStart);
    sprintf(gInterludeStatusLine, "Camera added at %.2f seconds", camera_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    SetInterludeTextInput(0);
}

void TransposeMat3(Mat3* m) {
    f32 s;
    s = m->x.y;
    m->x.y = m->y.x;
    m->y.x = s;
    s = m->x.z;
    m->x.z = m->z.x;
    m->z.x = s;
    s = m->y.z;
    m->y.z = m->z.y;
    m->z.y = s;
}

void CancelInterludeEditorMenu(void) { SetInterludeTextInput(0); }

void AddInterludeFadeEvent(void) {
    InterludeEvent* fade_event = AddInterludeEvent();
    fade_event->type = 2;
    sprintf(gInterludeStatusLine, "Fadeout added at %.2f seconds", fade_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
}

void AddInterludeTextEvent(void) {
    TextEvent* text_event = (TextEvent*)AddInterludeEvent();
    text_event->type = 7;
    strncpy(text_event->text, gInterludeInputLine, 0x1FF);
    sprintf(gInterludeStatusLine, "Text message added at %.2f seconds", text_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    SetInterludeTextInput(0);
}

void CancelInterludeMenu(void) { SetInterludeTextInput(0); }

void OpenInterludeEventList(void) { gInterludeEventListOpen = 1; }

void CloseInterludeEventList(void) { gInterludeEventListOpen = 0; }

void DeleteSelInterludeEvent(void) {
    if (gInterludeEventCount > 0) {
        RemoveInterludeEvent(gSelectedInterludeEvent);
        if (gSelectedInterludeEvent > gInterludeEventCount - 1) {
            gSelectedInterludeEvent = gInterludeEventCount - 1;
        }
    }
}

void MoveInterludeEventUp(void) {
    s32 sel = gSelectedInterludeEvent;
    int other = sel - 1;
    int n = gInterludeEventCount;
    if (n != 0 && other >= 0 && other < n) {
        if (FloatsNearlyEqual(gInterludeActionList[sel].time, gInterludeActionList[other].time)) {
            InterludeEvent* b = &gInterludeActionList[other];
            int t = gInterludeActionList[sel].order;
            gInterludeActionList[sel].order = b->order;
            b->order = t;
            qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
        }
    }
}

void MoveInterludeEventDown(void) {
    s32 sel = gSelectedInterludeEvent;
    int other = sel + 1;
    int n = gInterludeEventCount;
    if (n != 0 && other >= 0 && other < n) {
        if (FloatsNearlyEqual(gInterludeActionList[sel].time, gInterludeActionList[other].time)) {
            InterludeEvent* b = &gInterludeActionList[other];
            int t = gInterludeActionList[sel].order;
            gInterludeActionList[sel].order = b->order;
            b->order = t;
            qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
        }
    }
}

void BeginInterludeTimeEdit(void) {
    SetInterludeTextInput(1);
    sprintf(gInterludeInputLine, "%.2f", gInterludeActionList[gSelectedInterludeEvent].time);
}

/* Helper name unproven */
static inline CamEvent* AsCameraEvent(InterludeEvent* events, int index) {
    return (CamEvent*)&events[index];
}

void SetInterludeEventTime(void) {
    if (gInterludeEventCount > 0) {
        f32 t = atof(gInterludeInputLine);
        int order = 0;
        for (int i = 0; i < gInterludeEventCount; i++) {
            if (FloatsNearlyEqual(gInterludeActionList[i].time, t) && gInterludeActionList[i].order > order) {
                order = gInterludeActionList[i].order;
            }
        }
        InterludeEvent* events = gInterludeActionList;
        const int index = gSelectedInterludeEvent;
        CamEvent* camera_event = AsCameraEvent(events, index);
        if (camera_event->type == kIlEventCamera) {
            camera_event->end = t + (camera_event->end - events[index].time);
        }
        gInterludeActionList[gSelectedInterludeEvent].time = TruncateToHundredths(t);
        gInterludeActionList[gSelectedInterludeEvent].order = order + 1;
        qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    }
    SetInterludeTextInput(0);
}

void ShiftInterludeEventTimes(void) {
    if (gInterludeEventCount > 0) {
        f32 time_shift = atof(gInterludeInputLine);
        int i = gSelectedInterludeEvent;
        if (time_shift + gInterludeActionList[i].time < 0.0f) {
            sprintf(gInterludeStatusLine, "Invalid time change!!!");
        } else {
            for (; i < gInterludeEventCount; i++) {
                gInterludeActionList[i].time = TruncateToHundredths(time_shift + gInterludeActionList[i].time);
            }
            qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
        }
    }
    SetInterludeTextInput(0);
}

void ToggleInterludeSoundOverlap(void) { gInterludeSoundOverlap = !gInterludeSoundOverlap; }

void ToggleInterludeSoundImmediate(void) { gInterludeSoundImmediate = !gInterludeSoundImmediate; }

void ToggleInterludeSoundMusic(void) { gInterludeSoundMusic = !gInterludeSoundMusic; }

void ToggleInterludeSoundRandom(void) { gInterludeSoundRandom = !gInterludeSoundRandom; }

void SetInterludeSample(void) {
    gInterludeSoundSample = atoi(gInterludeInputLine);
    gInterludeSoundRandom = 0;
    SetInterludeTextInput(0);
}

void AddInterludeSoundEvent(void) {
    char buf[16];
    SoundEvent* sound_event = (SoundEvent*)AddInterludeEvent();
    sound_event->type = 3;
    sound_event->imm = gInterludeSoundImmediate;
    sound_event->overlap = gInterludeSoundOverlap;
    sound_event->soundType = gInterludeSoundMusic != 0;
    if (gInterludeSoundRandom) {
        sound_event->sample = -1;
    } else {
        sound_event->sample = gInterludeSoundSample;
    }
    if (gInterludeSoundRandom) {
        strcpy(buf, "RANDOM");
    } else {
        sprintf(buf, "%u", gInterludeSoundSample);
    }
    sprintf(gInterludeStatusLine, "Sound sample %s added at %.2f seconds", buf, sound_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
}

void StartInterludeCarPick(void) {
    gInterludeShowValidEntries = 1;
    SetInterludeTextInput(1);
    gInterludePicking = 1;
    gInterludePickCallback = AppendPickedCarIndex;
}

void SelectTeleportToStart(void) {
    StartInterludeCarPick();
    gInterludeTeleportWhere = 2;
}

void SelectTeleportToPoint(void) {
    gInterludePicking = 1;
    gInterludePickCallback = interlude_no_action;
    gInterludeTeleportWhere = 0;
}

void SaveInterludeCursor(void) { gInterludeSavedCursor = gInterludeCursor; }

void SetInterludeTeleportPoint(void) {
    gInterludeTeleportPoint = gInterludeCursor;
    gInterludeAwaitingFacePoint = 1;
    gInterludeLastTeleportPoint = gInterludeCursor;
    gInterludePickCallback = SaveInterludeCursor;
}

void SetInterludeTeleportFacePoint(void) {
    gInterludeTeleportFacePoint = gInterludeCursor;
    gInterludeAwaitingFacePoint = 0;
    gInterludePickCallback = interlude_no_action;
    lbl_8055E83D = 1;
}

void StartInterludeSecondCarPick(void) {
    gInterludeTeleportOffset = gInterludeCursor;
    gInterludePicking = 0;
    gInterludePickCallback = interlude_no_action;
    lbl_8055E83D = 0;
    StartInterludeCarPick();
}

void SetTeleportOffset(void) {
    gInterludeTeleportOffset.Set(0.0f, 0.0f, atof(gInterludeInputLine));
    strcpy(gInterludeInputLine, "");
}

void SetTeleportWho(void) {
    strcpy(gInterludeWaitWho, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitWho[0]) {
        strcpy(gInterludeWaitWho, "nobody");
    }
}

void SetInterludeWaitExcept(void) {
    strcpy(gInterludeWaitExcept, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitExcept[0]) {
        strcpy(gInterludeWaitExcept, "nobody");
    }
    gInterludePickCallback = interlude_no_action;
    gInterludePicking = 0;
}

void ResetInterludeEntry(void) {
    lbl_8055E83D = 0;
    gInterludeShowValidEntries = 0;
    gInterludeAwaitingFacePoint = 0;
    gInterludePicking = 0;
    gInterludePickCallback = interlude_no_action;
    strcpy(gInterludeWaitWho, "");
    strcpy(gInterludeWaitExcept, "");
    SetInterludeTextInput(0);
}

// The signed angle from a to b (both normalised first unless already unit length).
static inline f32 Angle(const IV2& b, const IV2& a) {
    const IV2* pa = &a;
    const IV2* pb = &b;
    IV2 na;
    IV2 nb;
    f32 la = a.x * a.x + a.y * a.y;
    if (!((f32)__fabs(la - 1.0f) <= __float_epsilon[0])) {
        na = a;
        f32 inv = 1.0f / (f32)sqrt(la);
        na.x *= inv;
        na.y *= inv;
        pa = &na;
    }
    f32 by = b.y;
    f32 bx = b.x;
    f32 lb = bx * bx + by * by;
    if (!((f32)__fabs(lb - 1.0f) <= __float_epsilon[0])) {
        nb = b;
        f32 inv = 1.0f / (f32)sqrt(lb);
        nb.x *= inv;
        nb.y *= inv;
        pb = &nb;
    }
    return atan2(pa->x * pb->y - pb->x * pa->y, pa->x * pb->x + pa->y * pb->y);
}

// Add teleport: who/except, where (0 = world point facing a direction, 2 = starting positions) and speed.
void AddInterludeTeleportEvent(void) {
    gInterludeTeleportSpeed = Mph((f32)atof(gInterludeInputLine));
    SetInterludeTextInput(0);
    TeleportEvent* teleport_event = (TeleportEvent*)AddInterludeEvent();
    teleport_event->type = 4;
    teleport_event->where = gInterludeTeleportWhere;
    strcpy(teleport_event->who, gInterludeWaitWho);
    strcpy(teleport_event->except, gInterludeWaitExcept);
    teleport_event->mask = ParseWhoList(teleport_event->who);
    teleport_event->mask &= ~ParseWhoList(teleport_event->except);
    teleport_event->speed = gInterludeTeleportSpeed;
    switch (teleport_event->where) {
    case kIlWhereStart:
        teleport_event->yaw = 0.0f;
        teleport_event->pt = XZ(gInterludeTeleportOffset);
        break;
    case kIlWhereWorldPt:
    {
        teleport_event->pt = XZ(gInterludeTeleportPoint);
        teleport_event->offset = XZ(gInterludeTeleportOffset);
        teleport_event->offset -= teleport_event->pt;
        IV2 dir = XZ(gInterludeTeleportFacePoint) - XZ(gInterludeTeleportPoint);
        teleport_event->yaw = Angle(IV2(0.0f, 1.0f), dir);
        break;
    }
    case kIlWhereEntry:
    default:
        GamePanic("Interlude Editor: I'm not set up to handle where type %d", teleport_event->where);
        break;
    }
    sprintf(gInterludeStatusLine, "Added teleport to (%.2f, %.2f) at %.2f", gInterludeTeleportPoint.x, gInterludeTeleportPoint.z, teleport_event->time);
    ResetInterludeEntry();
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
}

void SelectWaitCrossPoint(void) {
    gInterludeWaitKind = 0;
    StartInterludeCarPick();
}

void SetInterludeWaitWho(void) {
    strcpy(gInterludeWaitWho, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitWho[0]) {
        strcpy(gInterludeWaitWho, "all");
    }
}

void SetWaitExcept(void) {
    strcpy(gInterludeWaitExcept, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitExcept[0]) {
        strcpy(gInterludeWaitExcept, "nobody");
    }
    SetInterludeTextInput(0);
    gInterludePickCallback = interlude_no_action;
    gInterludePicking = 1;
}

void AddInterludeWaitEvent(void) {
    gInterludePicking = 0;
    WaitEvent* wait_event = (WaitEvent*)AddInterludeEvent();
    wait_event->type = 6;
    wait_event->kind = gInterludeWaitKind;
    strcpy(wait_event->who, gInterludeWaitWho);
    strcpy(wait_event->except, gInterludeWaitExcept);
    wait_event->mask = ParseWhoList(wait_event->who);
    wait_event->mask &= ~ParseWhoList(wait_event->except);
    wait_event->pt.x = gInterludeCursor.x;
    wait_event->pt.y = gInterludeCursor.y;
    wait_event->pt.z = gInterludeCursor.z;
    sprintf(gInterludeStatusLine, "Added wait at %.2f", wait_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
}

void SelectThinkPark(void) {
    gInterludeThinkKind = 0;
    StartInterludeCarPick();
}

void SetInterludeThinkMoveToPoint(void) {
    gInterludePicking = 1;
    gInterludePickCallback = interlude_no_action;
    gInterludeThinkKind = 2;
}

void SetInterludeThinkFollow(void) {
    gInterludeThinkKind = 3;
    gInterludeThinkZ = 5.0f;
    gInterludeThinkX = 0.0f;
    gInterludePicking = 1;
    gInterludePickCallback = AppendPickedCarIndex;
    SetInterludeTextInput(1);
}

void SelectThinkFollowLine(void) {
    gInterludeThinkKind = 4;
    gInterludeThinkZ = 5.0f;
    gInterludeThinkX = 0.0f;
    gInterludePicking = 1;
    gInterludePickCallback = AppendPickedCarIndex;
    SetInterludeTextInput(1);
}

void SetInterludeThinkParam(void) {
    gInterludeThinkParam = atoi(gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
}

void SetInterludeThinkUseLine(void) {
    gInterludeThinkKind = 1;
    StartInterludeCarPick();
}

void SetThinkMovePoint(void) {
    gInterludeThinkX = gInterludeCursor.x;
    gInterludeThinkZ = gInterludeCursor.z;
    StartInterludeCarPick();
}

void SetInterludeThinkWho(void) {
    strcpy(gInterludeThinkWho, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeThinkWho[0]) {
        strcpy(gInterludeThinkWho, "all");
    }
}

void SetThinkExcept(void) {
    strcpy(gInterludeThinkExcept, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeThinkExcept[0]) {
        strcpy(gInterludeThinkExcept, "nobody");
    }
    gInterludePicking = 0;
    gInterludePickCallback = interlude_no_action;
    gInterludeShowValidEntries = 0;
}

void CancelInterludeThink(void) {
    strcpy(gInterludeThinkWho, "");
    strcpy(gInterludeThinkExcept, "");
    gInterludeThinkParam = 0;
    ResetInterludeEntry();
}

void AddInterludeThinkEvent(void) {
    gInterludeThinkSpeed = Mph((f32)atof(gInterludeInputLine));
    ThinkEvent* think_event = (ThinkEvent*)AddInterludeEvent();
    think_event->type = 5;
    think_event->kind = gInterludeThinkKind;
    strcpy(think_event->who, gInterludeThinkWho);
    strcpy(think_event->except, gInterludeThinkExcept);
    think_event->mask = ParseWhoList(think_event->who);
    think_event->mask &= ~ParseWhoList(think_event->except);
    think_event->x = gInterludeThinkX;
    think_event->z = gInterludeThinkZ;
    think_event->speed = gInterludeThinkSpeed;
    think_event->param = gInterludeThinkParam;
    sprintf(gInterludeStatusLine, "Added AI Think at %.2f", think_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    CancelInterludeThink();
}

void SetInterludeDuration(void) {
    f32 duration = atof(gInterludeInputLine);
    gInterludeDuration = duration;
    sprintf(gInterludeStatusLine, "Set interlude duration to %.2f", duration);
    SetInterludeTextInput(0);
}

void ReloadInterlude(void) {
    char path[256];
    const char* qrs = "qintrlud.qrs";
    const char* val = "qintrlud.val";
    if (ValueFileLoadHumanReadable("intrlude.txt", val, qrs)) {
        sprintf(path, "%s/%s", qrs, val);
        MemAllowWhenDisabled();
        LoadResourceSetNow(qrs);
        LoadInterlude(path);
        fn_8012BF24(qrs);
        MemForbidWhenDisabled();
        sprintf(gInterludeStatusLine, "Interlude Reloaded!!");
    } else {
        sprintf(gInterludeStatusLine, "Error trying to reload!!!");
    }
}

void DisableGlobalEventTime(void) {
    gGlobalEventTimeOn = 0;
    sprintf(gInterludeStatusLine, "Global event time disabled");
}

void SetGlobalEventTime(void) {
    gInterludeGlobalEventTime = TruncateToHundredths(atof(gInterludeInputLine));
    gGlobalEventTimeOn = 1;
    sprintf(gInterludeStatusLine, "All new events will be set at %.2f", gInterludeGlobalEventTime);
    CancelInterludeMenu();
}

static inline void SetItem(DebugMenuEntry* it, const char* label, void (*fn)(void), s32 next, bool* check) {
    it->label = label;
    it->fn = fn;
    it->next = next;
    it->check = check;
}

// Builds the editor menus (33 of them; item "next" = menu to open, 0x22 = back).
void BuildInterludeEditorMenus(void) {
    Menu* m;
    int i;  // the running item index (MWCC: its `i = 0` is the fresh zero each menu's first item uses)
    gInterludeMenus = new ("menu") Menu[33];
    memset(gInterludeMenus, 0, 528);
    m = &gInterludeMenus[0];
    m->title = "INTERLUDE EDITOR";
    m->count = 11;
    m->items = new ("mi") DebugMenuEntry[11];
    i = 0;
    SetItem(&m->items[i++], "Add text message...", StartInterludeTextMessage, 1, 0);
    SetItem(&m->items[i++], "Set camera here...", SetInterludeCameraHere, 2, 0);
    SetItem(&m->items[i++], "Add effect...", interlude_no_action, 3, 0);
    SetItem(&m->items[i++], "Add sound...", interlude_no_action, 4, 0);
    SetItem(&m->items[i++], "Teleport cars...", interlude_no_action, 5, 0);
    SetItem(&m->items[i++], "Set AI thinking...", interlude_no_action, 6, 0);
    SetItem(&m->items[i++], "Wait until...", interlude_no_action, 7, 0);
    SetItem(&m->items[i++], "List events...", OpenInterludeEventList, 11, 0);
    SetItem(&m->items[i++], "Set duration", StartInterludeTextMessage, 12, 0);
    SetItem(&m->items[i++], "Reload Interlude", interlude_no_action, 8, 0);
    SetItem(&m->items[i++], "Global event time...", interlude_no_action, 9, 0);
    m = &gInterludeMenus[9];
    m->title = "GLOBAL EVENT TIME";
    m->count = 3;
    m->items = new ("mi") DebugMenuEntry[3];
    i = 0;
    SetItem(&m->items[i++], "Set", StartInterludeTextMessage, 10, 0);
    SetItem(&m->items[i++], "Turn Off", DisableGlobalEventTime, 0, 0);
    SetItem(&m->items[i++], "Cancel", interlude_no_action, 0, 0);
    m = &gInterludeMenus[10];
    m->title = "SET GLOBAL TIME";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set", SetGlobalEventTime, 0, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeMenu, 0, 0);
    m = &gInterludeMenus[8];
    m->title = "REALLY RELOAD?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "No", interlude_no_action, 0, 0);
    SetItem(&m->items[i++], "Yes, Reload", ReloadInterlude, 0, 0);
    m = &gInterludeMenus[12];
    m->title = "SET DURATION";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set Duration", SetInterludeDuration, 0, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeMenu, 0, 0);
    m = &gInterludeMenus[1];
    m->title = "ENTER MSG TO DISPLAY";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set Message", AddInterludeTextEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeMenu, 0, 0);
    m = &gInterludeMenus[3];
    m->title = "EFFECTS";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Add Fadeout", AddInterludeFadeEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", interlude_no_action, 0, 0);
    m = &gInterludeMenus[2];
    m->title = "MOVE CAM TO DEST";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Ok-I'm at the destination", SetInterludeDestination, 32, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeEditorMenu, 0, 0);
    m = &gInterludeMenus[32];
    m->title = "TRANSITION TIME? (SECS)";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set Camera", AddInterludeCameraEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeEditorMenu, 0, 0);
    m = &gInterludeMenus[4];
    m->title = "TYPE OF SOUND";
    m->count = 7;
    m->items = new ("mi") DebugMenuEntry[7];
    i = 0;
    SetItem(&m->items[i++], "Music", ToggleInterludeSoundMusic, 4, &gInterludeSoundMusic);
    SetItem(&m->items[i++], "Random", ToggleInterludeSoundRandom, 4, &gInterludeSoundRandom);
    SetItem(&m->items[i++], "Overlap", ToggleInterludeSoundOverlap, 4, &gInterludeSoundOverlap);
    SetItem(&m->items[i++], "Immediate", ToggleInterludeSoundImmediate, 4, &gInterludeSoundImmediate);
    SetItem(&m->items[i++], "Set Sample...", StartInterludeTextMessage, 31, 0);
    SetItem(&m->items[i++], "Set Sound", AddInterludeSoundEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", interlude_no_action, 0, 0);
    m = &gInterludeMenus[31];
    m->title = "SET SAMPLE ID";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set Sample", SetInterludeSample, 4, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeMenu, 4, 0);
    m = &gInterludeMenus[5];
    m->title = "TELEPORT TYPE";
    m->count = 3;
    m->items = new ("mi") DebugMenuEntry[3];
    i = 0;
    SetItem(&m->items[i++], "Starting positions", SelectTeleportToStart, 13, 0);
    SetItem(&m->items[i++], "World point", SelectTeleportToPoint, 16, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[13];
    m->title = "OFFSET";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetTeleportOffset, 14, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[14];
    m->title = "TELEPORT WHO?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetTeleportWho, 15, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[15];
    m->title = "EXCEPT WHO?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetInterludeWaitExcept, 19, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[16];
    m->title = "TELEPORT WHERE?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetInterludeTeleportPoint, 17, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[17];
    m->title = "FACING WHERE?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetInterludeTeleportFacePoint, 18, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[18];
    m->title = "WHERE IS 2ND CAR?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", StartInterludeSecondCarPick, 14, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[19];
    m->title = "CAR SPEED?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", AddInterludeTeleportEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[6];
    m->title = "DO WHAT?";
    m->count = 6;
    m->items = new ("mi") DebugMenuEntry[6];
    i = 0;
    SetItem(&m->items[i++], "Move to point", SetInterludeThinkMoveToPoint, 23, 0);
    SetItem(&m->items[i++], "Park", SelectThinkPark, 24, 0);
    SetItem(&m->items[i++], "Use Line", SetInterludeThinkUseLine, 24, 0);
    SetItem(&m->items[i++], "Follow", SetInterludeThinkFollow, 27, 0);
    SetItem(&m->items[i++], "Follow with Line", SelectThinkFollowLine, 27, 0);
    SetItem(&m->items[i++], "Cancel", interlude_no_action, 0, 0);
    m = &gInterludeMenus[23];
    m->title = "TO WHERE?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetThinkMovePoint, 24, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeThink, 0, 0);
    m = &gInterludeMenus[27];
    m->title = "FOLLOW WHO?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetInterludeThinkParam, 24, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeThink, 0, 0);
    m = &gInterludeMenus[24];
    m->title = "WHO?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetInterludeThinkWho, 25, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeThink, 0, 0);
    m = &gInterludeMenus[25];
    m->title = "EXCEPT?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetThinkExcept, 26, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeThink, 0, 0);
    m = &gInterludeMenus[26];
    m->title = "SPEED";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", AddInterludeThinkEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeThink, 0, 0);
    m = &gInterludeMenus[7];
    m->title = "WAIT TYPE";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Cross Point", SelectWaitCrossPoint, 20, 0);
    SetItem(&m->items[i++], "Cancel", interlude_no_action, 0, 0);
    m = &gInterludeMenus[20];
    m->title = "WAIT FOR WHOM?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetInterludeWaitWho, 21, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[21];
    m->title = "EXCEPT FOR WHOM?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Continue", SetWaitExcept, 22, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[22];
    m->title = "WHAT POINT?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set wait point", AddInterludeWaitEvent, 0, 0);
    SetItem(&m->items[i++], "Cancel", ResetInterludeEntry, 0, 0);
    m = &gInterludeMenus[11];
    m->title = "EVENT LIST";
    m->count = 6;
    m->items = new ("mi") DebugMenuEntry[6];
    i = 0;
    SetItem(&m->items[i++], "Move up", MoveInterludeEventUp, 11, 0);
    SetItem(&m->items[i++], "Move down", MoveInterludeEventDown, 11, 0);
    SetItem(&m->items[i++], "Change time", BeginInterludeTimeEdit, 29, 0);
    SetItem(&m->items[i++], "Insert/Del time", StartInterludeTextMessage, 30, 0);
    SetItem(&m->items[i++], "Delete", interlude_no_action, 28, 0);
    SetItem(&m->items[i++], "Cancel", CloseInterludeEventList, 0, 0);
    m = &gInterludeMenus[28];
    m->title = "REALLY DELETE?";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Cancel", interlude_no_action, 11, 0);
    SetItem(&m->items[i++], "Delete", DeleteSelInterludeEvent, 11, 0);
    m = &gInterludeMenus[29];
    m->title = "SET TIME";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Set time", SetInterludeEventTime, 11, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeMenu, 11, 0);
    m = &gInterludeMenus[30];
    m->title = "SET TIME";
    m->count = 2;
    m->items = new ("mi") DebugMenuEntry[2];
    i = 0;
    SetItem(&m->items[i++], "Add time", ShiftInterludeEventTimes, 11, 0);
    SetItem(&m->items[i++], "Cancel", CancelInterludeMenu, 11, 0);
    gInterludeMenuIndex = 0;
    gInterludeMenuItemIndex = 0;
}

// DUMP_DATA gInterludeEditorKeys u8 count=55
u8 gInterludeEditorKeys[] = {
#include "dumpdata/gInterludeEditorKeys.inc"
};

void FreeInterludeMenus(void) {
    for (int i = 0; i < 0x21; i++) {
        delete[] gInterludeMenus[i].items;
        gInterludeMenus[i].items = 0;
    }
    delete[] gInterludeMenus;
    gInterludeMenus = 0;
}

void DrawInterludeText(int x, int y, const char* text, int color) { DrawUIText(x, y, text, color); }

void DrawInterludeRect(int x0, int y0, int x1, int y1, u32 color) { DrawUIRect(x0, y0, x1, y1, color); }

void DrawInterludeMessage(int x, int y) {
    BeginUIText();
    DrawInterludeText(x, y, gInterludeStatusLine, -1);
    EndUITextDraw();
}

void StepInterludeTenthSecond(void) {
    f32 end;
    f32 t0 = gPhysicsTime;
    ResumePhysics();
    end = 0.1f + t0;
    while (gPhysicsTime < end && gPhysicsTime >= t0) {
        PhysicsUpdate();
    }
    PausePhysics();
}

void SetInterludeTextInput(int on) {
    if (on) {
        strcpy(gInterludeInputLine, "");
        gInterludeEditorKeys[gInterludeEditorKeySlot] = 0x1E;
    } else {
        gInterludeEditorKeys[gInterludeEditorKeySlot] = 0xFF;
    }
    gInterludeTextInputOn = on;
}

#pragma push
#pragma opt_dead_assignments off
void RunInterludeMenuItem(void) {
    strcpy(gInterludeStatusLine, "");
    gInterludeMenus[gInterludeMenuIndex].items[gInterludeMenuItemIndex].fn();
    int m = gInterludeMenuIndex;
    const Menu& menu = gInterludeMenus[m];
    const int i = gInterludeMenuItemIndex;
    const unsigned offset = static_cast<unsigned>(i) * sizeof(DebugMenuEntry);
    const int n = reinterpret_cast<const DebugMenuEntry*>(reinterpret_cast<const u8*>(menu.items) + offset)->next;
    if (n == 0x22) {
        gInterludeMenuIndex = gInterludePrevMenuIndex;
    } else {
        gInterludePrevMenuIndex = m;
        gInterludeMenuIndex = n;
        if (m != n) {
            gInterludeMenuItemIndex = 0;
        }
    }
}
#pragma pop

void MoveInterludeMenuCursor(int step) {
    int i = gInterludeMenuItemIndex + step;
    gInterludeMenuItemIndex = i;
    if (i < 0) {
        gInterludeMenuItemIndex = gInterludeMenus[gInterludeMenuIndex].count - 1;
    } else if (i >= gInterludeMenus[gInterludeMenuIndex].count) {
        gInterludeMenuItemIndex = 0;
    }
}

void UpdateInterludeListPage(void) { gInterludeListPage = gSelectedInterludeEvent / 10; }

int HandleInterludeEditorKey(int key) {
    switch (key) {
    case kKeyEnter:
        RunInterludeMenuItem();
        break;
    case kKeyUp:
        MoveInterludeMenuCursor(-1);
        break;
    case kKeyDown:
        MoveInterludeMenuCursor(1);
        break;
    case kKeyBackspace:
    case kKeyDelete:
        if (strlen(gInterludeInputLine)) {
            gInterludeInputLine[strlen(gInterludeInputLine) - 1] = 0;
        }
        break;
    default:
        if ((key >= 'A' && key <= 'z') || (key >= '0' && key <= '9') || key == ':' || key == '.' ||
            key == ' ' || key == '-') {
            size_t n = strlen(gInterludeInputLine);
            if (n < 0xFF) {
                gInterludeInputLine[n] = key;
                int end = n + 1;
                gInterludeInputLine[end] = 0;
            }
        }
        break;
    }
    return 1;
}

void fn_801C9830(void) {}

void InitInterludeMenus(void) {
    BuildInterludeEditorMenus();
    for (int i = 0; i < 55; i++) {
        if (gInterludeEditorKeys[i] == 0xFF) {
            gInterludeEditorKeySlot = i;
            break;
        }
    }
    gInterludeTextInputOn = 0;
}

void EndInterludeEditorMenus(void) { FreeInterludeMenus(); }

const char* GetNthPackedString(const char* strings, int n) {
    for (int i = 0; i < n; i++) {
        while (*strings) {
            strings++;
        }
        strings++;
    }
    return strings;
}

// Writes one event as an "action" table of the interlude .val file.
void WriteInterludeEvent(const InterludeEvent* event, int fd) {
    FilePrintf(fd, "\ttable action\r\n");
    FilePrintf(fd, "\t\tt\t%.2f\r\n", event->time);
    switch (event->type) {
    case kIlEventDebug: {
        const DebugEvent* d = (const DebugEvent*)event;
        FilePrintf(fd, "\t\ttype\tdebug\r\n");
        FilePrintf(fd, "\t\tmsg\t%s\r\n", d->msg);
        break;
    }
    case kIlEventCamera: {
        const CamEvent* camera_event = (const CamEvent*)event;
        FilePrintf(fd, "\t\ttype\tcamera\r\n");
        FilePrintf(fd, "\t\tfov\t%.2f\r\n", RadiansToDegrees(camera_event->fov));
        FilePrintf(fd, "\t\torigin\t%.2f, %.2f, %.2f\r\n", camera_event->origin.x, camera_event->origin.y, camera_event->origin.z);
        ValVec3 dir;
        RotToAxisAngle(&camera_event->rot, &dir);
        FilePrintf(fd, "\t\tdir\t%.2f, %.2f, %.2f\r\n", dir.x, dir.y, dir.z);
        FilePrintf(fd, "\t\tv\t%.2f, %.2f, %.2f\r\n", camera_event->v.x, camera_event->v.y, camera_event->v.z);
        FilePrintf(fd, "\t\tav\t%.2f, %.2f, %.2f\r\n", camera_event->av.x, camera_event->av.y, camera_event->av.z);
        FilePrintf(fd, "\t\tduration\t%.2f\r\n", camera_event->end - camera_event->time);
        FilePrintf(fd, "\t\taccel\t%s\r\n", camera_event->accel ? "yes" : "no");
        break;
    }
    case kIlEventEffect:
        FilePrintf(fd, "\t\ttype\teffect\r\n");
        break;
    case kIlEventSound: {
        const SoundEvent* sound_event = (const SoundEvent*)event;
        FilePrintf(fd, "\t\ttype\tsound\r\n");
        FilePrintf(fd, "\t\tsound_type\t%s\r\n", GetNthPackedString(gInterludeSoundTypeNames, sound_event->soundType));
        FilePrintf(fd, "\t\toverlap\t%s\r\n", sound_event->overlap ? "yes" : "no");
        FilePrintf(fd, "\t\timmediate\t%s\r\n", sound_event->imm ? "yes" : "no");
        FilePrintf(fd, "\t\tsample\t%u\r\n", sound_event->sample);
        break;
    }
    case kIlEventTeleport: {
        const TeleportEvent* t = (const TeleportEvent*)event;
        FilePrintf(fd, "\t\ttype\tteleport\r\n");
        FilePrintf(fd, "\t\tspeed\t%.2f\r\n", t->speed);
        FilePrintf(fd, "\t\twho\t%s\r\n", t->who);
        FilePrintf(fd, "\t\texcept\t%s\r\n", t->except);
        FilePrintf(fd, "\t\twhere\t%s\r\n", GetNthPackedString(gInterludeWhereNames, t->where));
        switch (t->where) {
        case kIlWhereEntry:
            FilePrintf(fd, "\t\toffset\t%.2f\r\n", t->pt.x);
            FilePrintf(fd, "\t\tspacing\t%.2f\r\n", t->pt.y);
            FilePrintf(fd, "\t\tyaw\t%.2f\r\n", t->yaw);
            break;
        case kIlWhereWorldPt:
            FilePrintf(fd, "\t\tpt\t%.2f, %.2f\r\n", t->pt.x, t->pt.y);
            FilePrintf(fd, "\t\tyaw\t%.2f\r\n", t->yaw);
            FilePrintf(fd, "\t\toffset\t%.2f, %.2f\r\n", t->offset.x, t->offset.y);
            break;
        case kIlWhereStart:
            FilePrintf(fd, "\t\tyaw\t%.2f\r\n", t->yaw);
            FilePrintf(fd, "\t\toffset\t%.2f, %.2f\r\n", t->pt.x, t->pt.y);
            break;
        default:
            GamePanic("interlude: unhandled teleport where type %d in export", t->where);
            break;
        }
        break;
    }
    case kIlEventThink: {
        const ThinkEvent* t = (const ThinkEvent*)event;
        FilePrintf(fd, "\t\ttype\tthink\r\n");
        FilePrintf(fd, "\t\twho\t%s\r\n", t->who);
        FilePrintf(fd, "\t\texcept\t%s\r\n", t->except);
        FilePrintf(fd, "\t\thow\t%s\r\n", GetNthPackedString(gInterludeHowNames, t->kind));
        FilePrintf(fd, "\t\tspeed\t%.2f\r\n", t->speed);
        FilePrintf(fd, "\t\tlat\t%.2f\r\n", t->x);
        FilePrintf(fd, "\t\tlon\t%.2f\r\n", t->z);
        FilePrintf(fd, "\t\tparam\t%d\r\n", t->param);
        if (t->kind == kIlHowTarget) {
            FilePrintf(fd, "\t\tpt\t%.2f, %.2f\r\n", t->x, t->z);
        }
        break;
    }
    case kIlEventWait: {
        const WaitEvent* wait_event = (const WaitEvent*)event;
        FilePrintf(fd, "\t\ttype\twait\r\n");
        FilePrintf(fd, "\t\twhat\t%s\r\n", GetNthPackedString(gInterludeWhatNames, wait_event->kind));
        FilePrintf(fd, "\t\twho\t%s\r\n", wait_event->who);
        FilePrintf(fd, "\t\texcept\t%s\r\n", wait_event->except);
        switch (wait_event->kind) {
        case kIlWhatCrossPt:
            FilePrintf(fd, "\t\tpt\t%.2f, %.2f, %.2f\r\n", wait_event->pt.x, wait_event->pt.y, wait_event->pt.z);
            break;
        default:
            GamePanic("interlude: unhandled wait type %d in export", wait_event->kind);
            break;
        }
        break;
    }
    case kIlEventText: {
        const TextEvent* t = (const TextEvent*)event;
        FilePrintf(fd, "\t\ttype\ttext\r\n");
        FilePrintf(fd, "\t\tmsg\t%s\r\n", t->text);
        FilePrintf(fd, "\t\ttitle\t%s\r\n", t->title);
        break;
    }
    default:
        GamePanic("interlude: unhandled event type %d in export", event->type);
        break;
    }
    FilePrintf(fd, "\tend\r\n");
}

void SaveInterludeToFile(const char* name) {
    int fd = FileCreate(name);
    if (fd != -1) {
        const char* table;
        if (gInterludeNameOverride) {
            table = (const char*)gInterludeNameOverride;
        } else if (GetInterludeEventNode()->Has("interlude_name")) {
            table = GetInterludeEventNode()->GetValue("interlude_name");
        } else {
            table = GetEventTypeName(GetPhysicsRaceOpts()->type);
        }
        FilePrintf(fd, "table %s\r\n", table);
        FilePrintf(fd, "\tduration\t%.2f\r\n", gInterludeDuration);
        for (int i = 0; i < gInterludeEventCount; i++) {
            WriteInterludeEvent(&gInterludeActionList[i], fd);
        }
        FilePrintf(fd, "end\r\nend\r\n");
        FileClose(&fd);
        sprintf(gInterludeStatusLine, "Saved interlude to %s", name);
    } else {
        sprintf(gInterludeStatusLine, "Error: couldn't save interlude to %s!", name);
    }
}

void DrawInterludeEventDetails(const InterludeEvent* event, int x, int y, int h) {
    char buf[256];
    if (gInterludeEventCount == 0 || gSelectedInterludeEvent >= gInterludeEventCount) {
        return;
    }
    switch (event->type) {
    case kIlEventDebug:
        sprintf(buf, "Msg: %s", ((const DebugEvent*)event)->msg);
        DrawInterludeText(x, y, buf, -1);
        break;
    case kIlEventCamera:
        break;
    case kIlEventEffect:
        sprintf(buf, "Effect type: Fade");
        DrawInterludeText(x, y, buf, -1);
        break;
    case kIlEventSound:
        sprintf(buf, "Sound type: %s", GetNthPackedString(gInterludeSoundTypeNames, ((const SoundEvent*)event)->soundType));
        DrawInterludeText(x, y, buf, -1);
        break;
    case kIlEventTeleport: {
        const TeleportEvent* t = (const TeleportEvent*)event;
        sprintf(buf, "Teleport type: %s", GetNthPackedString(gInterludeWhereNames, t->where));
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Who: %s", t->who);
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Except: %s", t->except);
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Speed: %.2f", t->speed / 0.44444445f);
        DrawInterludeText(x, y, buf, -1);
        break;
    }
    case kIlEventThink: {
        const ThinkEvent* t = (const ThinkEvent*)event;
        sprintf(buf, "Think type: %s", GetNthPackedString(gInterludeHowNames, t->kind));
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Who: %s", t->who);
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Except: %s", t->except);
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Speed: %.2f", t->speed / 0.44444445f);
        DrawInterludeText(x, y, buf, -1);
        break;
    }
    case kIlEventWait: {
        const WaitEvent* wait_event = (const WaitEvent*)event;
        sprintf(buf, "Wait type: %s", GetNthPackedString(gInterludeWhatNames, wait_event->kind));
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Who: %s", wait_event->who);
        DrawInterludeText(x, y, buf, -1);
        y += h;
        sprintf(buf, "Except: %s", wait_event->except);
        DrawInterludeText(x, y, buf, -1);
        break;
    }
    case kIlEventText: {
        const ShowEvent* t = (const ShowEvent*)event;
        char line[50] = {0};
        strncpy(line, t->title, 0x31);
        sprintf(buf, "Title: %s", line);
        DrawInterludeText(x, y, buf, -1);
        y += h;
        strncpy(line, t->text, 0x31);
        sprintf(buf, "Text: %s", line);
        DrawInterludeText(x, y, buf, -1);
        break;
    }
    default:
        GamePanic("Unhandled event type %d in display_action()", event->type);
        break;
    }
}

void DrawInterludeEventInfo(void) {
    char buf[256];
    if (gInterludeEventCount != 0) {
        int h = GetUITextHeight();
        InterludeEvent* event = &gInterludeActionList[gSelectedInterludeEvent];
        sprintf(buf, "type: %s", GetNthPackedString(gInterludeEventTypeNames, event->type));
        DrawInterludeText(400, 180, buf, -1);
        int y = 180 + h;
        sprintf(buf, "t: %.2f", event->time);
        DrawInterludeText(400, y, buf, -1);
        DrawInterludeEventDetails(&gInterludeActionList[gSelectedInterludeEvent], 400, y + h, h);
    }
}

// Editor overlay draw: the status box (time, events, camera position/rotation/fov, a time line of the
// events), the current menu, the input line or the key help, the event list, and markers in the world for
// the selected event.
// PROVISIONAL: helper name/signature and the by-value row/step boundary are inferred
// from matching output; the original source ownership remains unproven.
static inline void DrawNextMarker(int y,int step) {y += step;DrawInterludeText(10,y-10,"  v",-1);}
void DrawInterludeEditor(void) {
    int h = GetUITextHeight();
    int bottom = (434 / h) * h;
    int lineH = h + 6;
    ValVec3 rot;
    RotToAxisAngle(&gFreeCamPose.basis, &rot);
    BeginUIText();
    if (gInterludeEditorHidden) {
        DrawUIRect(5, 5, 135, h + 15, kHalfBlack);
        DrawUIText(10, 10, "HIDDEN ('H')", -1);
        EndUITextDraw();
        return;
    }
    u32 bg = kHalfBlack;
    DrawUIRect(5, 5, 265, 110, bg);
    DrawUIText(10, 10, "INTERLUDE", 0xFFFFFF00);
    DrawUIText(110, 10, IsInterludePlaying() ? "[ACTIVE]" : "[INACTIVE]", -1);
    f32 t = GetInterludeTime();
    char buf[0x100];
    sprintf(buf, "T: %1.1f (%1.1f)", t, gInterludeTimeOffset);
    DrawUIText(10, 25, buf, -1);
    sprintf(buf, "E: %d/%d", gInterludeEventIndex, gInterludeEventCount);
    DrawUIText(110, 25, buf, -1);
    sprintf(buf, "C: %5.1f, %5.1f, %5.1f", gFreeCamPose.origin.x, gFreeCamPose.origin.y, gFreeCamPose.origin.z);
    DrawUIText(10, 50, buf, -1);
    sprintf(buf, "R: %5.2f, %5.2f, %5.2f", rot.x, rot.y, rot.z);
    DrawUIText(10, 65, buf, 0xFFC0C0C0);
    sprintf(buf, "F: %3.0f", gCameraFov / 0.017453292f);
    DrawUIText(200, 65, buf, 0xFFFFFF00);
    if (gInterludeEventCount) {
        DrawUIRect(10, 90, 260, 105, 0x40000000);
        f32 dur = gInterludeDuration > 0.01f ? gInterludeDuration : 0.01f;
        f32 scale = 250.0f / dur;
        for (int i = 0; i < gInterludeEventCount; i++) {
            InterludeEvent* ev = gInterludeActionList;
            int color = FloatsNearlyEqual(ev[i].time, ev[gSelectedInterludeEvent].time) ? -1 : 0xFF000000;
            f32 timev = ev[i].time;
            int x = (int)(0.5f + timev * scale) + 10;
            x = x <= 260 ? x : 260;
            DrawUIRect(x, 90, x + 1, 105, color);
        }
        int x = (int)(0.5f + t * scale) + 10 > 260 ? 260 : (int)(0.5f + t * scale) + 10;
        DrawUIRect(x, 90, x + 1, 105, 0xFFFFFF00);
    }
    int y;
    // PROVISIONAL: original panel-coordinate enum/local declaration unproven.
    enum MenuPanelTop { kMenuPanelTop = 8 };
    MenuPanelTop panelTop = kMenuPanelTop;
    Menu* m = &gInterludeMenus[gInterludeMenuIndex];
    // PROVISIONAL: original panel-bottom geometry spelling/ownership unproven.
    // Bottom is the top plus all menu rows and the two-pixel bottom margin.
    DrawInterludeRect(398, panelTop, 600, panelTop + lineH * (m->count + 1) + 2, bg);
    DrawInterludeRect(398, 8, 600, h + 10, 0x32000000);
    DrawInterludeText(400, 10, m->title, -1);
    y = lineH + 10;
    for (int i = 0; i < m->count; i++) {
        DebugMenuEntry* it = &m->items[i];
        char line[0x100];
        if (it->check) {
            sprintf(line, "[%s] %s", *it->check ? "X" : "  ", it->label);
        } else {
            strcpy(line, it->label);
        }
        DrawInterludeText(400, y, line, gInterludeMenuItemIndex == i ? 0xFFFFFF00 : -1);
        y += lineH;
    }
    if (gInterludeTextInputOn) {
        DrawInterludeRect(200, 200, 400, h + 212, bg);
        sprintf(buf, "%s_", gInterludeInputLine);
        DrawInterludeText(206, 206, buf, -1);
        if (gInterludeShowValidEntries) {
            DrawInterludeText(270, 5, "VALID ENTRIES", -1);
            int yy = h + 5;
            DrawInterludeText(270, yy, "(and combos of):", -1);
            yy += h;
            DrawInterludeText(270, yy, "all", -1);
            yy += h;
            DrawInterludeText(270, yy, "even", -1);
            yy += h;
            DrawInterludeText(270, yy, "odd", -1);
            yy += h;
            DrawInterludeText(270, yy, "first", -1);
            yy += h;
            DrawInterludeText(270, yy, "last", -1);
            DrawInterludeText(270, yy + h, "## (Car index in lineup)", -1);
        }
    } else {
        sprintf(buf, "%c - Un/Pause", 'p');
        DrawInterludeText(270, 5, buf, -1);
        int yy = h + 5;
        sprintf(buf, "%c - Restart", 'r');
        DrawInterludeText(270, yy, buf, -1);
        yy += h;
        sprintf(buf, "%c - Change Cam", 'c');
        DrawInterludeText(270, yy, buf, -1);
        yy += h;
        sprintf(buf, "%c - +0.1 Secs", 'i');
        DrawInterludeText(270, yy, buf, -1);
        yy += h;
        sprintf(buf, "%c - Save", 'l');
        DrawInterludeText(270, yy, buf, -1);
        yy += h;
        sprintf(buf, "%c - Hide", 'h');
        DrawInterludeText(270, yy, buf, -1);
    }
    if (gInterludeEventListOpen) {
        // PROVISIONAL: original shared doubled-line value/row ownership unproven.
        int rowStart = h * 2;
        int yy;
        DrawInterludeRect(10, 125, 260, rowStart * 2 + h * 10 + 125, bg);
        DrawInterludeText(10, 125, "[ and ] Scroll", 0xE6969696);
        yy = rowStart + 125;
        int first = gInterludeListPage * 10;
        /* PROVISIONAL (game/buildquery.h, FACTS 2026-11-17 02:20 and 13:40): retail scheduled the loop setup apart
           from the statements before it, as in achview's tally run (its `li r25,0` for i comes after the name table
           load). 99.28 -> 99.45 with the query. What the original tested here is unknown. */
        BuildKind build = BuildMode();
        if (build == kBuildRetail) {
            for (int i = 0; i < 10 && first + i < gInterludeEventCount; i++) {
                int k = first + i;
                sprintf(buf, "%5.2f   %4d   %s", gInterludeActionList[k].time, gInterludeActionList[k].order, GetNthPackedString(gInterludeEventTypeNames, gInterludeActionList[k].type));
                DrawInterludeText(10, yy, buf, k == gSelectedInterludeEvent ? 0xFFFFFF00 : -1);
                yy += h;
            }
        }
        if (first < gInterludeEventCount - 10) {
            DrawInterludeText(10, yy, "  v", -1);
            DrawNextMarker(yy,h);
        }
        DrawInterludeEventInfo();
    }
    EndUITextDraw();
    if (gInterludePicking) {
        fn_801C9830();
    }
    if (gInterludeEventCount > 0 && gSelectedInterludeEvent < gInterludeEventCount) {
        SetRenderCamera(GetViewCamera(0));
        SetupViewProjection(0);
        InterludeEvent ev = gInterludeActionList[gSelectedInterludeEvent];
        switch (ev.type) {
        case kIlEventWait:
            DrawDebugSphere(&((WaitEvent*)&ev)->pt, 2.0f, 0xFFFFFF00);
            break;
        case kIlEventTeleport: {
            TeleportEvent* tp = (TeleportEvent*)&ev;
            if (tp->where == kIlWhereWorldPt) {
                s16 hint;
                ResetGroundHint(&hint);
                ValV3 p(tp->pt.x, 0.0f, tp->pt.y);
                p.y = GetGroundHeightWithHint(&hint, p.x, p.z);
                DrawDebugSphere(&p, 2.0f, 0xFF0000FF);
            }
            break;
        }
        case kIlEventThink: {
            ThinkEvent* th = (ThinkEvent*)&ev;
            if (th->kind == kIlHowTarget) {
                s16 hint;
                ResetGroundHint(&hint);
                ValV3 p(th->x, 0.0f, th->z);
                p.y = GetGroundHeightWithHint(&hint, p.x, p.z);
                DrawDebugSphere(&p, 2.0f, 0xFF00FF00);
            }
            break;
        }
        }
    }
    DrawInterludeMessage(10, bottom);
}

// Dead-stripped from the game: only its message is left in the string pool (after the overlay's).
// The body is reconstructed from the message.
void InterludeSkipToEnd(void) {
    if (!gInterludeActive) {
        DebugPrint("InterludeSkipToEnd: interlude not active!");
        return;
    }
    gInterludeTimeOffset = gInterludeDuration;
}

int HandleInterludeKey(int key) {
    if (gInterludeTextInputOn) {
        return HandleInterludeEditorKey(key);
    }
    if (key == 'h') {
        gInterludeEditorHidden = !gInterludeEditorHidden;
    }
    if (gInterludeEditorHidden) {
        return 0;
    }
    switch (key) {
    case 'c':
        gInterludeCameraOff = !gInterludeCameraOff;
        break;
    case 'r':
        StartPhysicsMode(0x4200, 0);
        gInterludePausePending = 1;
        break;
    case 'l':
        SaveInterludeToFile("intrlude.txt");
        break;
    case 'i':
        StepInterludeTenthSecond();
        break;
    case kKeyUp:
        MoveInterludeMenuCursor(-1);
        break;
    case kKeyDown:
        MoveInterludeMenuCursor(1);
        break;
    case '[':
        if (gInterludeEventListOpen) {
            if (gSelectedInterludeEvent > 0) {
                gSelectedInterludeEvent--;
            }
            UpdateInterludeListPage();
        }
        break;
    case ']':
        if (gInterludeEventListOpen) {
            if (gSelectedInterludeEvent < gInterludeEventCount - 1) {
                gSelectedInterludeEvent++;
            }
            UpdateInterludeListPage();
        }
        break;
    case kKeyEnter:
        RunInterludeMenuItem();
        break;
    }
    return 0;
}

}  // extern "C"

bool gInterludeEditorHidden;     // hidden
u8 gInterludePausePending;
u8 gInterludeActive;     // active
u8 gInterludeDone;
f32 gInterludeTimeOffset;    // start offset
u8 gInterludeFading;
u8 gInterludeSongNonOverlapping;
s32 gInterludeFadeFrame;  // fade frame
s32 gInterludeEventCount;    // events
s32 gInterludeEventIndex;
InterludeEvent* gInterludeActionList; // the event list
u8 gInterludeResetting;
s32 gInterludeResetFrames;
s32 gInterludeCarCount;    // cars
s32 gInterludeLeaderIndex;
bool gInterludeCameraOff;
u8 gGlobalEventTimeOn;     // global event time on
f32 gInterludeGlobalEventTime;    // global event time
s32 gInterludeNameOverride;
s8 lbl_8055E818;
s8 lbl_8055E819;
s32 gInterludeMenuIndex;    // current menu
s32 gInterludeMenuItemIndex;    // current item
s32 gInterludeEditorKeySlot;    // editor key slot
s32 gSelectedInterludeEvent;    // selected event
s32 gInterludeListPage;    // first listed event
f32 gInterludeCamTransitionTime;  // editor camera transition time
f32 gInterludeCameraFov;
u8 gInterludeTextInputOn;     // editing
u8 gInterludeEventListOpen;     // listing
u8 gInterludePicking;
u8 gInterludeAwaitingFacePoint;
u8 gInterludeShowValidEntries;
u8 lbl_8055E83D;
bool gInterludeSoundOverlap;
bool gInterludeSoundImmediate;
bool gInterludeSoundMusic;
bool gInterludeSoundRandom;
s32 gInterludeSoundSample;
s32 gInterludeTeleportWhere;
f32 gInterludeTeleportSpeed;
s32 gInterludeWaitKind;
s32 gInterludeThinkKind;
f32 gInterludeThinkSpeed;
f32 gInterludeThinkX;
f32 gInterludeThinkZ;
s32 gInterludeThinkParam;
void (*gInterludePickCallback)(void);
Menu* gInterludeMenus;
s32 gInterludePrevMenuIndex;
