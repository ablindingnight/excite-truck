// Interludes: short scripted scenes played inside a race's physics, a timed list of events (camera moves, fades,
// sounds, car teleports, AI driving orders called "think", waits, on-screen text), and the editor that made them. In
// the US game every race (Excite Race, Challenge, Versus, Tutorial) loads one, and none ever plays.
// 1. Race setup (phystask.cpp): ClearInterludeState builds the editor's 33 menus; InitInterlude makes 64 event slots
//    and loads intrlude.val (the same 446-byte file in each country's .trk set, raceload.cpp; panics if it or the
//    table is missing). Table: the race event's interlude_name (no event has one), else its type's name, else
//    "default", the only one there: 2.5 s, a still camera and a text ("This is the default interlude!", "Whoops...").
// 2. Each physics reset, ResetInterlude rewinds; it plays only when the physics mode (StartPhysicsMode) has flag
//    0x4000, which only the editor's 'r' (restart) key asks for. So debug_event (each unpaused tick) returns at once,
//    IsInterludePlaying stays 0 (race rules, AI, place tags, controller rumble, tutorial help run as normal), the
//    camera, fade and AI-order hooks do nothing, the text overlay is never chosen, and CleanupRaceSession frees it.
// Unused: playback (no flag 0x4000): times in s from its start, a wait or fade holds the clock; the 2 button or Enter
//    (gameloop.cpp UpdateGameInput) or its end fades out and restarts in physics mode 2 (Pack-off-track); sound
//    calls do nothing (menumus.cpp, spubank.cpp). The editor: screen mode 14, never entered (gameloop.cpp), worked by
//    PC keys (HandleInterludeKey) and the free camera (blimpcam.cpp); nothing sets its cursor; 'l' saves intrlude.txt.
// Talks to: phystask, physics (modes, fade), cammgr (camera), overlay (text), carbody (AI orders), placecar.
#include "game/round.h"
#include "game/menumus.h"
#include "game/camproj.h"
#include "game/mrender.h"
#include "game/dashhelper.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"

struct ILPos;
class CenterLine;
#include "game/valmatrix_mul.h"
#include "game/matrixutil.h"
#include "game/mat3_inl.h"
#include "game/heading.h"
#include <stdlib.h>

#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/placecar.h"
#include "game/catchup.h"
#include "game/eventtype.h"
#include "game/league.h"
#include "game/deity.h"
#include "game/interlude.h"
#include "game/race.h"
#include "game/aiwidth.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/raceopts.h"
#include "game/cartypes.h"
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
#include "game/carbody.h"
#include "game/camview.h"
#include "game/listener.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/respawn.h"
#include "game/idealline.h"
#include "game/mathutil.h"
#include "game/rotvec.h"
#include "game/plainvec.h"
#include "game/v2.h"
#include "game/nearzero.h"
#include "game/floatops.h"
#include "game/units.h"
#include "game/clamp01.h"
#include "game/ease.h"
#include "game/quat.h"
#include <math.h>
#include "game/keycode.h"
#include "game/getenum.h"
#include "game/spubank.h"
#include "game/terchunk.h"
#include "game/trailer.h"


// A ground-plane (x, z) vector.
struct IV2 : V2 {
    // Unused by shipped actions. Leaves the planar coordinates unset for the caller to fill.
    IV2(void) {}
    // Stores x and y in order. The inactive interlude code uses this pair for world X and Z.
    IV2(f32 x_, f32 y_) {
        x = x_;
        y = y_;
    }
    // Unused teleport editor path. Copies the V2 base when the subtraction result needs a return copy.
    IV2(const IV2& o) : V2(o) {}
};

// Unused teleport paths. Drops height and uses world Z as the second coordinate.
static inline IV2 XZ(const ValVec3& v) { return IV2(v.x, v.z); }

// Returns the componentwise difference a minus b as an IV2.
static inline IV2 operator-(const IV2& a, const IV2& b) {
    IV2 r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    return r;
}

// Unused: only the interlude editor's teleport setup calls it. Subtracts b from a in place, by component.
static inline IV2& operator-=(IV2& a, const IV2& b) {
    a.x -= b.x;
    a.y -= b.y;
    return a;
}


struct CamEvent;

// One timed event: 0x30C bytes, kept sorted by (time, order). Every race loads the US file's two events into these;
// "Unused:" on the event fields below means nothing acts on them (no playback).
struct InterludeEvent {
    f32 time;   // offset 0x0: < -1 = deleted
    s32 order;  // offset 0x4: tie-break between events at the same time
    // 0 debug, 1 camera, 2 effect, 3 sound, 4 teleport, 5 think, 6 wait, 7 text.
    s32 type;   // offset 0x8
    // The type's data, read by casting the event.
    u8 body[0x300];

    // Unused editor save path. Views a camera action as read-only camera data without checking the tag.
    const CamEvent* AsCamera() const { return (const CamEvent*)this; }
    // Views a camera action as writable data during loading and in the unused playback and editing paths.
    CamEvent* AsCamera() { return (CamEvent*)this; }
};

struct SoundEvent {
    // time, order and type as in InterludeEvent, which this overlays.
    f32 time;
    s32 order;
    s32 type;
    s32 sample;   // offset 0xC: -1 = random; for music, -1 stops the song
    s32 soundType;  // offset 0x10: speech, music
    // Unused: music: "overlap" (default yes); no marks the song non-overlapping. No shipped interlude has a sound.
    u8 overlap;     // offset 0x14
    u8 imm;         // offset 0x15: immediate
};

struct TextEvent {
    // Unused: time, order and type as in InterludeEvent.
    f32 time;
    s32 order;
    s32 type;
    // Unused: "title": drawn centred on a background for 10 s of physics time.
    char title[0x100];  // offset 0xC
    // Unused: "msg": drawn at the bottom for the same time.
    char text[0x200];   // offset 0x10C
};

struct WaitEvent {
    // Header as in InterludeEvent. No shipped interlude has a wait (only camera and text events).
    f32 time;
    s32 order;
    s32 type;
    // Unused: "what": only 0, cross_pt.
    s32 kind;           // offset 0xC
    // Unused: one bit per race car: who minus except.
    u32 mask;           // offset 0x10
    // Unused: "who" (default all) and "except" (default nobody).
    char who[0x100];    // offset 0x14
    char except[0x100]; // offset 0x114
    // Unused: cross_pt: the wait ends once a car in mask moves away from this point.
    ValVec3 pt;           // offset 0x214
};

struct ThinkEvent {
    // Header as in InterludeEvent. No shipped interlude has a think (only camera and text events).
    f32 time;
    s32 order;
    s32 type;
    // Unused: one bit per race car: who minus except.
    u32 mask;           // offset 0xC
    // Unused: "who" (default all) and "except" (default nobody).
    char who[0x100];    // offset 0x10
    char except[0x100]; // offset 0x110
    // Unused: "how": 0 park, 1 line, 2 target, 3 follow, 4 line_follow, 5 donut.
    s32 kind;           // offset 0x210
    // Unused: "param" (default 0), handed on with the order.
    s32 param;          // offset 0x214
    // Unused: "speed" (m/s, as car speeds), handed on with the order; the editor takes and shows it in mph.
    f32 speed;          // offset 0x218
    // Unused: "lat" and "lon", or the "pt" point for a target.
    f32 x;              // offset 0x21C
    f32 z;              // offset 0x220
};

struct TeleportEvent {
    // Header as in InterludeEvent. No shipped interlude has a teleport (only camera and text events).
    f32 time;
    s32 order;
    s32 type;
    // Unused: one bit per race car: who minus except.
    u32 mask;           // offset 0xC
    // Unused: "who" (default all) and "except" (default nobody).
    char who[0x100];    // offset 0x10
    char except[0x100]; // offset 0x110
    // Unused: "where": 0 world_pt, 1 entry (pt is then "offset" and "spacing" along the line), 2 start.
    s32 where;          // offset 0x210
    // Unused: "speed" (m/s; the editor takes and shows mph) given to each placed car along its heading.
    f32 speed;          // offset 0x214
    IV2 pt;           // offset 0x218: world point (x, z)
    // Unused: "yaw", the heading of the placed cars.
    f32 yaw;            // offset 0x220
    IV2 offset;       // offset 0x224: second car, from pt
};

struct DebugEvent {
    // Header as in InterludeEvent. No shipped interlude has a debug event (only camera and text).
    f32 time;
    s32 order;
    s32 type;
    // Unused: "msg", at most 23 bytes; read only by silent debug prints and the unused interlude editor.
    char msg[0x100];  // offset 0xC
};

struct ShowEvent {
    // Read-only view of a text event, used by the unused editor; header as in InterludeEvent.
    f32 time;
    s32 order;
    s32 type;
    char title[0x100];  // offset 0xC
    char text[0x200];   // offset 0x10C
};

struct CamEvent {
    // Unused: header as in InterludeEvent; the move runs from here to end.
    f32 time;
    s32 order;
    s32 type;
    // Unused: "origin" and "dir": the start pose, in the camType frame when it follows a car, else in the world.
    ValVec3 pos;  // offset 0xC
    MatRows rot;     // offset 0x18
    ValVec3 v;       // offset 0x3C: per second, in the start frame
    ValVec3 av;      // offset 0x48: per second (axis * angle)
    // Unused: radians; "fov" in degrees, default 90.
    f32 fov;       // offset 0x54
    // Unused: time + "duration" (default 9999 s).
    f32 end;       // offset 0x58
    // Unused: "accel" (default yes): ease the time along the move.
    u8 accel;      // offset 0x5C
    s32 target;    // offset 0x60: car the camera follows, -1 = none
    s32 camType;   // offset 0x64: world, start, car
    s32 interpType;  // offset 0x68: linear, hermite
    // Unused: "interp_time": seconds to blend from the previous pose, 0 to cut.
    f32 interpTime;  // offset 0x6C
};

// The camera move being played (the player state starts with it).
struct CamPlay {
    // Unused: the move in interlude time; the pose stops advancing at end.
    f32 start;       // offset 0x0
    f32 end;         // offset 0x4
    // Unused: start pose; v and av move and turn it per second, in its own frame.
    ValVec3 pos;    // offset 0x8
    MatRows rot;       // offset 0x14
    ValVec3 v;         // offset 0x38
    ValVec3 av;        // offset 0x44
    // Unused: radians; blended from PlayerState::prevFov during interpTime.
    f32 fov;         // offset 0x50
    // Unused: 1: ease the time along the move.
    u8 accel;        // offset 0x54
    // Unused: car the camera follows, -1 none.
    s32 target;      // offset 0x58
    // Unused: the frame of the pose when following: 0 world, 1 the car's start place, 2 the car.
    s32 camType;     // offset 0x5C
    // Unused: 0 linear, 1 hermite (eased).
    s32 interpType;  // offset 0x60
    // Unused: seconds of blend from the previous pose.
    f32 interpTime;  // offset 0x64
};

// The on-screen message an event shows.
struct Message {
    // Unused: a text event's "msg", drawn at the bottom (title and text hold the event's msg and title, swapped).
    const char* title;  // offset 0x0
    // Unused: a text event's "title", drawn centred on a background.
    const char* text;   // offset 0x4
    f32 time;           // offset 0x8: < 0 = none
};

struct DebugMenuEntry {
    // Menus are built for every race (ClearInterludeState), but only the interlude editor (screen mode 14, never
    // entered) shows them.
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



extern s32 gInterludeMenuIndex;    // current menu
extern s32 gInterludeMenuItemIndex;    // current item
extern s32 gInterludeEditorKeySlot;    // editor key slot
extern s32 gSelectedInterludeEvent;    // selected event
extern s32 gInterludeListPage;    // page of the event list (10 events a page)
extern f32 gInterludeCamTransitionTime;  // editor camera transition time
extern f32 gInterludeCameraFov;
extern u8 gInterludeTextInputOn;     // editing
extern u8 gInterludeEventListOpen;     // listing
extern u8 gInterludePicking;
extern u8 gInterludeAwaitingFacePoint;
extern u8 gInterludeShowValidEntries;
extern u8 gInterludeHasTeleportFacePoint;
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

// One car's standing AI order, set by think events: 0 = park (no steering, holds "speed": speed 0, as in the cleared
// order, is full brake), 1 = follow the line, 2 = drive to a point, 3 = follow a car, 4 = follow a car along the
// line, 5 = drive a donut.
struct AIOrder {
    s32 kind;   // offset 0x0
    s32 param;  // offset 0x4: follow the car this many places earlier in the lineup (at least 1, wrapping)
    // Unused: target speed. No shipped interlude has a think event, so orders stay empty.
    f32 speed;  // offset 0x8
    // Unused: target point x (kind 2); "lat": kinds 1 and 4 add it along the line's direction (likely original bug:
    // not across it), kind 3 along the car's own side axis; donut: the steering input.
    f32 x;      // offset 0xC
    // Unused: target z (kind 2); "lon": the look-ahead on the line (kinds 1 and 4, at least 5), the gap (3 and 4).
    f32 z;      // offset 0x10
};

// Unused: interlude playback state; ResetInterlude clears it, but no interlude plays. This and the playback and
// editor globals below are this file's .bss, in address order.
struct PlayerState {
    // Unused: the camera move playing now (playback state).
    CamPlay play;  // offset 0x0
    // Unused: the pose a blend starts from, saved on frames without one.
    ValMatrix prev;  // offset 0x68
    // Unused: the fov a blend starts from, saved on frames without one.
    f32 prevFov;   // offset 0x98
};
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
const char* gInterludeNameOverride;

PlayerState gInterludePlayer;
Message gInterludeMessage;
AIOrder gInterludeCarOrders[kRaceCarSlots];       // each car's standing order
// Each view's followed-car velocity, for the sound listener. The game guards this static as an object with a
// constructor.
struct CarHeadings {
    ValVec3 heading[4];
    // Unused interlude camera. Leaves the static vectors untouched until car velocity is stored for the listener.
    CarHeadings(void) {}
};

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


int CompareInterludeEvents(const void* pa, const void* pb);
f32 TruncateToHundredths(f32 t);
u32 ParseWhoName(const char* who);
void LoadInterlude(const char* name);
void BuildInterludeEditorMenus(void);
void SetInterludeTextInput(int on);
void WriteInterludeEvent(const InterludeEvent* event, int fd);
const char* GetNthPackedString(const char* strings, int n);
void DrawInterludeText(int x, int y, const char* text, int color);
void DrawInterludeEventDetails(const InterludeEvent* event, int x, int y, int h);

// TruncateToHundredths uses this twice for 10 squared. The loop multiplies by x
// n times and returns one for nonpositive n.
f32 PowInt(int n, f32 x) {
    f32 r = 1.0f;
    for (int i = 0; i < n; i++) {
        r *= x;
    }
    return r;
}

// Unused: would blend an interlude camera transition, placing the view partway from the previous camera to
// the new camera's current position and turning it toward the new camera's orientation. Interludes never
// play, and the one camera in each course's interlude file has no transition anyway.
void BlendInterludeCameras(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    Quat qa;
    Quat qb;
    Quat q;
    ValVec3 pos;
    MtxToQuat(a->rot, &qa);
    MtxToQuat(b->rot, &qb);
    QuatSlerp(&q, &qa, &qb, t);
    WriteQuaternionMatrix(out->rot, &q);
    pos.Set(Lerp(a->pos.x, b->pos.x, t), Lerp(a->pos.y, b->pos.y, t), Lerp(a->pos.z, b->pos.z, t));
    out->pos = pos;
}

// Cuts t to hundredths, toward zero (1.239 gives 1.23). PowInt(2, 10.0f) is 10 squared.
f32 TruncateToHundredths(f32 t) {
    f32 d = PowInt(2, 10.0f);
    return (int)(t * PowInt(2, 10.0f)) / d;
}

// Treats event times as equal when their absolute difference is at most FLT_EPSILON.
int FloatsNearlyEqual(f32 a, f32 b) { return NearZero(a - b); }

// Unused editor save path. Converts the camera field of view from radians to degrees for the text file.
f32 RadiansToDegrees(f32 x) { return 180.0f * x / M_PI; }

// Unused wait, teleport and think actions test the mask for the car's zero-based index.
int IsInterludeCarInMask(u32 mask, int car) { return (mask & (1 << car)) != 0; }

f32 gInterludeDuration = 30.0f;  // interlude duration

// Maps names and numeric indices to a car mask. "player" uses player 0's car and "eve_leader" uses index 0. The US
// file has no "who", so only the camera's default "nobody" comes here. Unused: likely original bug: a negative n
// shifts by car count - n, past the last car (count + n would count back from the end).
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

// The car mask for a space-separated list of who names: ParseWhoName of each word, ORed (split in a 256-byte copy).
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

// Returns the camera target for LoadInterlude only when the mask names exactly one car in range, otherwise -1.
int GetSingleCarFromMask(u32 mask) {
    for (int i = 0; i < gInterludeCarCount; i++) {
        if (mask == (1 << i)) {
            return i;
        }
    }
    return -1;
}

// The debug teleport adds the entry offset to the first type-zero
// point's distance, or zero if missing, then turns the car.
void PlaceInterludeCar(CarPlace* placement, f32 line_offset, f32 yaw) {
    IdealFollower* centerline = GetUtilCenterline();
    IdealPoint* start_point;
    for (start_point = centerline->line->start; start_point && start_point->type; start_point = start_point->next) {
    }
    f32 y = start_point ? start_point->dist : 0.0f;
    PlaceCarOnLine(placement, centerline, 0.0f, y + line_offset);
    TurnEuler(&placement->place.rot, RVec3(0.0f, yaw, 0.0f));
}

// debug_event supplies (sin yaw, cos yaw) as the horizontal direction for ground placement.
void PlaceCarWithYaw(CarPlace* placement, const V2* pos, f32 yaw) {
    V2 dir;
    f32 c = cos(yaw);
    dir.x = sin(yaw);
    dir.y = c;
    PlaceCarOnGround(placement, pos, &dir);
}

// Returns physics time plus the offset. Its callers require active interlude playback or the unused editor.
f32 GetInterludeTime(void) {
    f32 t = gPhysicsTime;
    return gInterludeTimeOffset + t;
}

// qsort order for gInterludeActionList: by time, nearly equal times by order, deleted events (time below -1) last.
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

// Zeros the slot, marks its time as -999 and sorts the full event list before decrementing the count.
void RemoveInterludeEvent(int event_index) {
    memset(&gInterludeActionList[event_index], 0, sizeof(InterludeEvent));
    gInterludeActionList[event_index].time = -999.0f;
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    gInterludeEventCount--;
}

// Appends an event at the interlude time (to hundredths), or gInterludeGlobalEventTime when gGlobalEventTimeOn, ordered
// after those already at that time; the editor's Add...Event functions fill it in and re-sort.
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

// The race's event node, for its "interlude_name" key (no US event has one), in the loader and the editor's save.
ValueNode* GetInterludeEventNode(void) { return GetEvent(GetPhysicsRaceOpts()->event)->node; }

// At race setup, looks for an interlude named for the event type. Every course has just the default
// scene, so the game loads its 2.5-second duration, fixed camera and text message. The scene never plays.
// Unused: an override name, or else a name set by the event itself, would take the event type's place.
// Neither is ever supplied. Only the unused editor could start playback.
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
    // Choose the override, event table name or event type in that order, then fall back to "default"
    ValueTable* value_table = LoadValueTable(name);
    const char* table = gInterludeNameOverride ? gInterludeNameOverride
                        : GetInterludeEventNode()->Has("interlude_name")
                            ? GetInterludeEventNode()->GetValue("interlude_name")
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
        // Default to the last action time and restart the order at one when the time changes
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
            CamEvent* camera_event = event->AsCamera();
            f32 fov = node->GetFloat("fov", 90.0f);
            camera_event->fov = DegToRad(fov);
            const ValVec3& o = node->GetVec3("origin");
            camera_event->pos.x = o.x;
            camera_event->pos.y = o.y;
            camera_event->pos.z = o.z;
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
        case kIlEventEffect: // no fields to read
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
                // The temporary points are the result, the by-value default passed to GetPointOr and the
                // default built in place.
                SetV2(t->pt, node->GetPoint("pt"));
                t->yaw = node->GetFloat("yaw");
                SetV2(t->offset, node->GetPointOr("offset", ValPoint(V2C(0.0f, 0.0f))));
                break;
            }
            case kIlWhereStart: {
                t->yaw = node->GetFloat("yaw", 0.0f);
                SetV2(t->pt, node->GetPointOr("offset", ValPoint(V2C(0.0f, 0.0f))));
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
                V2C p = node->GetPoint("pt");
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
                wait_event->pt = node->GetVec3("pt");  // a plain temporary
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

void InitInterludeMenus(void);

// Empties the interlude state (such as its flags, event and car counts, time offset and message) and builds the editor
// menus; InitializeRacePhysics calls it.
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
    InitInterludeMenus();
}

// Counts consecutive car records from zero, allocates 64 event slots and calls LoadInterlude for intrlude.val.
void InitInterlude(void) {
    for (gInterludeCarCount = 0; GetRaceCarRec(gInterludeCarCount); gInterludeCarCount++) {
    }
    gInterludeActionList = new ("action_list") InterludeEvent[64];
    LoadInterlude("intrlude.val");
}

void EndInterludeEditorMenus(void);

// CleanupRaceSession ends the editor menus and frees the interlude action list here.
void FreeInterludeActionList(void) {
    EndInterludeEditorMenus();
    if (gInterludeActionList) {
        delete[] gInterludeActionList;
        gInterludeActionList = 0;
    }
}

// Rewinds the interlude (ResetRacePhysics calls it): event 0, player state and message reset; with events (the US file
// has 2), stops a non-overlapping song (empty stubs) and is active only if GetPhysicsFlags() has 0x4000 (never).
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
    player_state->play.fov = DegToRad(90.0f);
    player_state->prev.Identity();
    player_state->prevFov = DegToRad(90.0f);
    gInterludeMessage.time = -999.0f;
    gInterludeMessage.title = 0;
    if (gInterludeEventCount == 0) {
        gInterludeActive = 0;
    } else {
        if (gInterludeSongNonOverlapping) {
            OnInterludeSongCut();
            StopInterludeSong();
            gInterludeSongNonOverlapping = 0;
        }
        if ((gInterludeActive = (GetPhysicsFlags() >> 14) & 1) != 0) {
            memset(gInterludeCarOrders, 0, sizeof(gInterludeCarOrders));
            GetRaceCarRec(GetPlayerCarIndex(0));
        }
    }
}

// The interlude player, each unpaused physics tick: runs every event whose time has come, in order. A wait (cars to
// cross a point) or a fade still running holds the queue and the clock; past the duration it fades and restarts.
void debug_event(void) {
    // Apply pending pause, finish past duration, and track fade and terrain-reset state.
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
            // Physics mode 2 (Pack-off-track); 0x8000: fades out with the race still running (not paused), then
            // restarts; 0x100 is dropped once physics is set up.
            StartPhysicsMode(0x8102, 0);
        }
        return;
    }
    gInterludeDone = 0;
    SetPhysicsSpeedMode(kPhysicsRealTime);
    if (gInterludeFading) {
        gInterludeFading = GetWorldFadeAlpha() != 0;
    }
    CarPlace place;
    int blocked = 0;
    if (gInterludeResetting && gInterludeResetFrames > 4 && !CountLoadingTerChunks()) {
        DebugPrint("interlude: reset completed");
        gInterludeResetting = 0;
    }
    if (gInterludeResetting) {
        gInterludeTimeOffset = -gPhysicsTime;
    }
    // Dispatch of events due by time t
    while (!blocked && gInterludeEventIndex < gInterludeEventCount) {
        InterludeEvent* event = &gInterludeActionList[gInterludeEventIndex];
        if (!(t >= event->time)) {
            break;
        }
        gInterludeEventIndex++;
        switch (event->type) {
        // Wait until a masked car crosses the target point, or print a debug message.
        case kIlEventWait: {
            WaitEvent* wait_event = (WaitEvent*)event;
            switch (wait_event->kind) {
            case kIlWhatCrossPt:
                blocked = 1;
                for (int i = 0; i < gInterludeCarCount; i++) {
                    if (IsInterludeCarInMask(wait_event->mask, i)) {
                        CarBody* car = GetRaceCarRec(i);
                        if (car) {
                            ValVec3 d;
                            SubtractVec3(&d, car->world.pos, wait_event->pt);
                            if (PSVECDotProduct(&d, &car->vel) > 0.1f) {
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
        // Configure camera playback, run blocking fade-out effect, or play speech/music.
        case kIlEventCamera: {
            CamEvent* camera_event = event->AsCamera();
            CamPlay* camera_play = &gInterludePlayer.play;
            camera_play->start = camera_event->time;
            camera_play->end = camera_event->end;
            camera_play->pos.x = camera_event->pos.x;
            camera_play->pos.y = camera_event->pos.y;
            camera_play->pos.z = camera_event->pos.z;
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
        // Fade wait across physics messages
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
                    OnInterludeSongCut();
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
        // Teleport masked real cars to entry, world, or start-relative poses with velocity.
        case kIlEventTeleport: {
            TeleportEvent* tp = (TeleportEvent*)event;
            int k = 0;
            int i;
            for (i = 0; i < gInterludeCarCount; i++) {
                if (!IsInterludeCarInMask(tp->mask, i) || !CarTypeIsReal(GetRaceCarRec(i)->def.type, 0)) {
                    continue;
                }
                CarBody* car = GetRaceCarRec(i);
                if (!car) {
                    break;
                }
                place.surface_flags = -1;  // reset the surface-state flags
                place.place.Identity();
                switch (tp->where) {
                case kIlWhereEntry:
                    PlaceInterludeCar(&place, tp->pt.x + k * tp->pt.y, tp->yaw);
                    break;
                case kIlWhereWorldPt: {
                    IV2 pt;
                    pt.x = tp->pt.x + tp->offset.x * k;
                    pt.y = tp->pt.y + tp->offset.y * k;
                    PlaceCarWithYaw(&place, &pt, tp->yaw);
                    break;
                }
                case kIlWhereStart: {
                    // Copies the point as two words. IV2's copy constructor would move floats.
                    ValPoint off = tp->pt;
                    if (GetPhysicsRaceOpts()->type & kEventRaceFlag) {
                        Respawn pose = car->block;
                        InitCarStart(&pose, i, car->def.type);
                        place = pose;
                    // Unused: likely original bug: repeats the test above (retail too, 0x801C539C), so never runs.
                    } else if (GetPhysicsRaceOpts()->type & kEventRaceFlag) {
                        f32 spacing = 0.61f + (GetLeague(-1)->carLen + GetAiCarHalfLength());
                        PlaceCarAtLineOffset(&place, GetDeityCar(i)->Ideal(), 0.0f, off.y + -spacing * k);
                    } else {
                        ValMatrix f;
                        f = car->block.place;
                        TurnEuler(&f.rot, RVec3(0.0f, tp->yaw, 0.0f));
                        f32 ox = off.x;
                        f32 oy = off.y;
                        f.pos.AddScaled(f.rot.x, ox);
                        f.pos.x += f.rot.z.x * oy;
                        f.pos.y += f.rot.z.y * oy;
                        f.pos.z += f.rot.z.z * oy;
                        f32 yaw = Heading(f);
                        IV2 pt = XZ(f.pos);
                        PlaceCarWithYaw(&place, &pt, yaw);
                    }
                    break;
                }
                default:
                    GamePanic("interlude: unhandled teleport where %d", tp->where);
                    break;
                }
                // Teleport velocity and trailer reset
                f32 spd = tp->speed;
                ScaleVector(&place.vel, place.place.rot.z, spd);
                car->SetState(&place);
                if (CarTypeIsReal(car->def.type, 0) && (GetPhysicsRaceOpts()->type & 0x1400)) {
                    ResetTrailer(i);
                }
                k++;
            }
            break;
        }
        // Assign AI driving orders to masked cars or display interlude overlay text.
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
        // Rewind time offset and keep event index parked while a blocking event waits.
        if (blocked) {
            gInterludeTimeOffset -= t - event->time;
            gInterludeEventIndex--;
            return;
        }
    }
}

// Drives every race car, the player's too, by its standing order while an interlude runs (never in the US game).
// Unused: follow orders drive by the catch-up solver; the speed they also work out is never used.
void UpdateInterludeAiOrders(void) {
    f32 orderSpeed;
    if (gInterludeActive) {
        AIOrder* order = gInterludeCarOrders;
        for (int i = 0; i < kRaceCarSlots; i++, order++) {
            CarBody* car = GetRaceCarRec(i);
            if (!car) {
                return;
            }
            f32 speed = order->speed;
            car->SetHandbrake(0.0f);
            car->SetClutchEngagement(1.0f);
            car->RequestAutoShift();
            car->SetSteerInput(0.0f);
            CenterLine* line = GetDeityCar(i)->Ideal();
            IV2 pos;
            pos.x = car->mtx.pos.x;
            pos.y = car->mtx.pos.z;
            line->Update(&pos);
            // Compute steering target per standing order (world point, ideal line lookahead, or offset from lead car).
            if (order->kind != kIlHowDonut && order->kind != kIlHowPark) {
                int ahead = 1;
                IV2 tgt(0.0f, 0.0f);
                if (order->param > 1) {
                    ahead = order->param;
                }
                CarBody* lead = GetRaceCarRec((i + gInterludeCarCount - ahead) % gInterludeCarCount);
                if (order->kind == kIlHowTarget) {
                    tgt.x = order->x;
                    tgt.y = order->z;
                } else if (order->kind == kIlHowLine || order->kind == kIlHowLineFollow) {
                    f32 d = order->z;
                    if (5.0f > d) {
                        d = 5.0f;
                    }
                    IV2 dir;
                    line->SampleAhead(d, &tgt, &dir, 0, 0);
                    f32 k = order->x;
                    tgt.x += dir.x * k;
                    tgt.y += dir.y * k;
                } else {
                    tgt.x = lead->mtx.pos.x;
                    tgt.y = lead->mtx.pos.z;
                    IV2 side(car->mtx.rot.x.x, car->mtx.rot.x.z);
                    f32 k = order->x;
                    tgt.x += side.x * k;
                    tgt.y += side.y * k;
                }
                tgt.x -= pos.x;
                tgt.y -= pos.y;
                ValVec3 to;
                FromGround(&to, &tgt);
                f32 side = PSVECDotProduct(&to, &car->mtx.rot.x);
                car->SetSteerInput(Clamp(0.1f * side + 0.9f * -car->avel.y, -1.0f, 1.0f));
                // Follow orders regulate throttle and brake using the catchup acceleration solver.
                if (order->kind == kIlHowFollow || order->kind == kIlHowLineFollow) {
                    ValVec3 rel;
                    SubtractVec3(&rel, lead->mtx.pos, car->mtx.pos);
                    f32 gap = PSVECDotProduct(&rel, &car->mtx.rot.z) - order->z;
                    f32 carSpeed = car->speed;
                    f32 a = 0.5f + (order->speed - carSpeed);
                    Motion m;
                    m.p2 = 0.0f;
                    f32 leadSpeed = lead->speed;
                    m.v2 = leadSpeed;
                    m.a2 = 0.0f;
                    m.p1 = -gap;
                    m.v1 = car->speed;
                    m.a1 = a;
                    f32 r = CalculateCatchupAcceleration(&m);
                    car->SetThrottle(Clamp(10.0f * r, 0.0f, 1.0f));
                    car->SetBrake(Clamp(-r, 0.0f, 1.0f));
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
            // Apply full-throttle spin for donut orders or simple proportional speed hold for non-follow orders.
            if (order->kind == kIlHowDonut) {
                car->SetThrottle(1.0f);
                car->SetBrake(0.0f);
                car->SetSteerInput(Clamp(order->x, -1.0f, 1.0f));
            } else if (order->kind != kIlHowFollow && order->kind != kIlHowLineFollow) {
                f32 cur = car->speed;
                if (!(FAbs(speed) <= FLT_EPSILON)) {
                    car->SetThrottle(Clamp(0.5f * (speed - cur), 0.0f, 1.0f));
                    car->SetBrake(Clamp(0.5f * (cur - speed), 0.0f, 1.0f));
                } else {
                    car->SetThrottle(0.0f);
                    car->SetBrake(1.0f);
                }
            }
            car->SetHandbrake(0.0f);
            car->SetClutchEngagement(1.0f);
            car->RequestAutoShift();
        }
    }
}

// Returns the active flag. It stays clear in normal play because no reachable mode supplies physics flag 0x4000.
int IsInterludePlaying(void) { return gInterludeActive; }


// out = in times the rows of m (in.x * m->x + in.y * m->y + in.z * m->z), safe when out is in; AddRotated uses it.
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


// acc += m * in.
static inline void AddRotated(ValVec3* acc, const ValVec3* in, Mat3* m) {
    ValVec3 d;
    MulVec(&d, in, m);
    AddVec3(acc, *acc, d);
}

// Each view's camera hook (cammgr.cpp); view 0's call counts gInterludeResetFrames. In the US game it then returns 0
// and the normal camera runs. Unused: while one plays and 'c' has not turned it off, it puts the free camera at the
// move's start pose, shows the move at the current time (following a car: in the world, that car's start place or
// the car), blended in over interp_time, moves the sound listener and returns 1.
int ApplyInterludeCamera(CamView* view, int idx) {
    if (idx == 0) {
        gInterludeResetFrames++;
    }
    if (IsInterludePlaying() && !gInterludeCameraOff) {
        gFreeCamPose.pos = gInterludePlayer.play.pos;
        gFreeCamPose.rot = gInterludePlayer.play.rot;
        gCameraFov = gInterludePlayer.play.fov;
    }
    if (!IsInterludePlaying() || gInterludeCameraOff) {
        return 0;
    }
    static ValMatrix lastPoses[4];    // each view's last camera pose
    static CarHeadings cars;          // each view's followed-car velocity
    memset(view, 0, sizeof(CamView));
    int car = GetPlayerCarIndex(idx);
    if (gInterludePlayer.play.target >= 0) {
        car = gInterludePlayer.play.target;
    }
    CarBody* camera_car = GetRaceCarRec(car);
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
    view->pose.pos.x = gInterludePlayer.play.pos.x;
    view->pose.pos.y = gInterludePlayer.play.pos.y;
    view->pose.pos.z = gInterludePlayer.play.pos.z;
    view->pose.rot = gInterludePlayer.play.rot;
    ValVec3 move;
    ScaleVector(&move, gInterludePlayer.play.v, dt);
    AddRotated(&view->pose.pos, &move, &view->pose.rot);
    ValVec3 turn;
    ScaleVector(&turn, gInterludePlayer.play.av, dt);
    Mat3 r;
    SetRotVec(&r, turn);
    Mat3Mul(&view->pose.rot, &r, &view->pose.rot);
    if (gInterludePlayer.play.target >= 0) {
        ValMatrix rel;
        rel = view->pose;
        ValMatrix f;
        switch (gInterludePlayer.play.camType) {
        case kIlCamWorld:
            f.Identity();
            break;
        case kIlCamStart:
            f = camera_car->block.place;
            break;
        case kIlCamCar:
            f = camera_car->world;
            break;
        default:
            GamePanic("intrlude: unknown camtype %d", gInterludePlayer.play.camType);
            break;
        }
        // The start camera combines rotations before rotating the offset.
        if (gInterludePlayer.play.camType != kIlCamStart) {
            MulRigidMtx(&view->pose, rel, &f);
        } else {
            view->pose.pos = f.pos;
            Mat3Mul(&view->pose.rot, &rel.rot, &f.rot);
            AddRotated(&view->pose.pos, &rel.pos, &view->pose.rot);
        }
    }
    // The blend can ease time twice, once for the move and again for Hermite interpolation
    if (!(FAbs(gInterludePlayer.play.interpTime) <= FLT_EPSILON) && dt < gInterludePlayer.play.interpTime) {
        f32 u = dt / gInterludePlayer.play.interpTime;
        if (gInterludePlayer.play.interpType == kInterpHermite) {
            u = Ease(u);
        }
        BlendInterludeCameras(&view->pose, &gInterludePlayer.prev, &view->pose, u);
        // Unused: likely original bug: writes the blend back into the move's fov each frame, so it compounds and a
        // blended move ends near the old fov.
        gInterludePlayer.play.fov =
            Lerp(gInterludePlayer.prevFov, gInterludePlayer.play.fov, u);
    } else {
        gInterludePlayer.prev = view->pose;
        f32 fovv = gInterludePlayer.play.fov;
        gInterludePlayer.prevFov = fovv;
    }
    view->fov = gInterludePlayer.play.fov;
    lastPoses[idx] = view->pose;
    cars.heading[idx] = camera_car->vel;
    view->car = car;
    view->modeA = 0xB;
    view->modeB = 0xB;
    view->carId = camera_car->hint[0];
    Listener listener;
    listener.id = car;
    listener.mtx = &lastPoses[idx];
    listener.vel = &cars.heading[idx];
    SetSoundListener(listener, 0);
    return 1;
}

char gInterludeStatusLine[0x130];      // status line
char gInterludeInputLine[0x100];      // input line
ValMatrix gInterludeCameraStart;
ValMatrix gInterludeCameraEnd;
ValVec3 gInterludeSavedCursor;
ValVec3 gInterludeLastTeleportPoint;
ValVec3 gInterludeCursor;            // the editor's pick point: nothing writes it, so it stays at (0, 0, 0)
ValVec3 lbl_80438274;  // never used
char gInterludeWaitWho[0x100];      // wait: who
char gInterludeWaitExcept[0x100];      // wait: except
ValVec3 gInterludeTeleportPoint;
ValVec3 gInterludeTeleportFacePoint;
ValVec3 gInterludeTeleportOffset;
char gInterludeThinkWho[0x100];      // think: who
char gInterludeThinkExcept[0x100];      // think: except

// While an interlude plays, keeps the fade (255 = fully faded out) at least 255 * (1 - t) for interlude time t under 1,
// so it opens faded out; PhysicsGetStatePacked applies it to the state packet's fade.
void ApplyInterludeFade(s32* alpha) {
    if (gInterludeActive) {
        f32 t = GetInterludeTime();
        if (t < 1.0f) {
            int a = *alpha;
            int x = Round(255.0f * (1.0f - t));
            if (x > a) {
                a = x;
            }
            *alpha = a >= 255 ? 255 : a;
        }
    }
}

// Draws the interlude message's text and title, each when not empty, while gPhysicsTime is from its time to 10 after
// it; outside that it clears the message. InterludeOverlay::Draw calls it (never chosen: no flag 0x4000).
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
                DrawBottomCenteredText(message_text);
            }
        }
    }
}

// Index of the first race car near point (squared distance under 2.25), or -1; AppendPickedCarIndex uses it.
int FindCarNearPoint(const ValVec3* point) {
    int found = -1;
    for (int i = 0; i < gInterludeCarCount; i++) {
        if (PSVECSquareDistance(&GetRaceCarRec(i)->mtx.pos, point) < 2.25f) {
            found = i;
            break;
        }
    }
    return found;
}

// Unused editor placeholder for menu and picking callbacks. Menu navigation happens outside the callback.
void interlude_no_action(void) {}

// Unused editor action. Clears the input line and enables text entry for messages and numeric settings.
void StartInterludeTextMessage(void) { SetInterludeTextInput(1); }

// Unused editor callback. Appends the first car index closer than 1.5 to the cursor, or -1, to the input line.
void AppendPickedCarIndex(void) {
    sprintf(gInterludeInputLine, "%s %d", gInterludeInputLine, FindCarNearPoint(&gInterludeCursor));
}

// Unused editor action. Saves the free camera (gFreeCamPose, flown by blimpcam.cpp UpdateDebugCamera) and field
// of view for the start of a move.
void SetInterludeCameraHere(void) {
    gInterludeCameraStart = gFreeCamPose;
    gInterludeCameraFov = gCameraFov;
}

// Unused editor action. Saves the free camera destination and starts text entry for the move duration.
void SetInterludeDestination(void) {
    gInterludeCameraEnd = gFreeCamPose;
    SetInterludeTextInput(1);
}

// Add camera: a move from the pose saved by "Set camera here" to the destination one over the transition time,
// stored as linear and angular velocities in the start pose's frame.
void AddInterludeCameraEvent(void) {
    gInterludeCamTransitionTime = atof(gInterludeInputLine);
    CamEvent* camera_event = (CamEvent*)AddInterludeEvent();
    camera_event->type = 1;
    camera_event->fov = gInterludeCameraFov;
    camera_event->pos.x = gInterludeCameraStart.pos.x;
    camera_event->pos.y = gInterludeCameraStart.pos.y;
    camera_event->pos.z = gInterludeCameraStart.pos.z;
    camera_event->rot = gInterludeCameraStart.rot;
    camera_event->end = camera_event->time + gInterludeCamTransitionTime;
    camera_event->accel = 1;
    if (gInterludeCamTransitionTime > 0.01f) {
        ValMatrix rel;  // the destination pose in the current camera's frame
        CalculateRelativeTransform(&rel, gInterludeCameraEnd, &gInterludeCameraStart);
        MtxToRotVec(rel.rot, &camera_event->av);
        ScaleVector(&camera_event->av, camera_event->av, 1.0f / gInterludeCamTransitionTime);
        ScaleVector(&camera_event->v, rel.pos, 1.0f / gInterludeCamTransitionTime);
    } else {
        camera_event->av.x = 0.0f;
        camera_event->av.y = 0.0f;
        camera_event->av.z = 0.0f;
        camera_event->v.x = 0.0f;
        camera_event->v.y = 0.0f;
        camera_event->v.z = 0.0f;
    }
    sprintf(gInterludeStatusLine, "Camera added at %.2f seconds", camera_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    SetInterludeTextInput(0);
}

// Unused camera editor cancel action. Disables text entry and restores the key slot to 0xFF.
void CancelInterludeEditorMenu(void) { SetInterludeTextInput(0); }

// Adds a type 2 fadeout, writes its time to the status line and sorts the event list.
void AddInterludeFadeEvent(void) {
    InterludeEvent* fade_event = AddInterludeEvent();
    fade_event->type = 2;
    sprintf(gInterludeStatusLine, "Fadeout added at %.2f seconds", fade_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
}

// Adds the editor's input line as a text event, sorts the event list and exits text entry.
void AddInterludeTextEvent(void) {
    TextEvent* text_event = (TextEvent*)AddInterludeEvent();
    text_event->type = 7;
    strncpy(text_event->text, gInterludeInputLine, 0x1FF);
    sprintf(gInterludeStatusLine, "Text message added at %.2f seconds", text_event->time);
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    SetInterludeTextInput(0);
}

// Unused editor action. Ends text input on menu cancellation or after setting the global event time.
void CancelInterludeMenu(void) { SetInterludeTextInput(0); }

// Unused editor action. Enables the event list and bracket-key selection without changing the selected index.
void OpenInterludeEventList(void) { gInterludeEventListOpen = 1; }

// Unused editor action. Hides the event list and disables bracket-key selection, keeping the page.
void CloseInterludeEventList(void) { gInterludeEventListOpen = 0; }

// The editor removes the selected event from a nonempty list and moves an
// out-of-range selection back to the last index, or -1 if none remain.
void DeleteSelInterludeEvent(void) {
    if (gInterludeEventCount > 0) {
        RemoveInterludeEvent(gSelectedInterludeEvent);
        if (gSelectedInterludeEvent > gInterludeEventCount - 1) {
            gSelectedInterludeEvent = gInterludeEventCount - 1;
        }
    }
}

// Editor "Move up": when the event before the selected one has the same time, swaps their order and re-sorts; the
// selection index stays, so it then marks the other event.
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

// Editor "Move down": when the event after the selected one has the same time, swaps their order and re-sorts; the
// selection index stays, so it then marks the other event.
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

// Unused editor action. Starts text entry with the selected event time formatted to two decimal places.
void BeginInterludeTimeEdit(void) {
    SetInterludeTextInput(1);
    sprintf(gInterludeInputLine, "%.2f", gInterludeActionList[gSelectedInterludeEvent].time);
}

// The editor's "Set time" item: moves the selected event to the typed time (a camera event's end moves with it),
// after the events already there, re-sorts the list and closes the input line.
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
        CamEvent* camera_event = events[index].AsCamera();
        if (events[index].type == kIlEventCamera) {
            camera_event->end = t + (camera_event->end - events[index].time);
        }
        gInterludeActionList[gSelectedInterludeEvent].time = TruncateToHundredths(t);
        gInterludeActionList[gSelectedInterludeEvent].order = order + 1;
        qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
    }
    SetInterludeTextInput(0);
}

// Editor "Add time": adds the typed amount to the selected event and every later one in the list and re-sorts, or
// reports "Invalid time change!!!" if the selected one would go below 0. A camera event's end is not moved.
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

// Unused sound editor action. Flips the overlap setting copied to the next sound event.
void ToggleInterludeSoundOverlap(void) { gInterludeSoundOverlap = !gInterludeSoundOverlap; }

// Unused sound editor action. Inverts the immediate setting copied into the event's imm field.
void ToggleInterludeSoundImmediate(void) { gInterludeSoundImmediate = !gInterludeSoundImmediate; }

// Unused sound editor action. Toggles the music choice used to set soundType when adding an event.
void ToggleInterludeSoundMusic(void) { gInterludeSoundMusic = !gInterludeSoundMusic; }

// Unused sound editor action. Toggles between sample -1 and the selected sample for new events.
void ToggleInterludeSoundRandom(void) { gInterludeSoundRandom = !gInterludeSoundRandom; }

// Unused editor command. Reads the sample number, disables random selection and ends text input.
void SetInterludeSample(void) {
    gInterludeSoundSample = atoi(gInterludeInputLine);
    gInterludeSoundRandom = 0;
    SetInterludeTextInput(0);
}

// The editor's "Set Sound" item: adds a sound event with the Immediate, Overlap and Music toggles and
// gInterludeSoundSample (-1 under Random), reports it on the status line and re-sorts the list.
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

// Enables valid entries, text input and picking, then installs AppendPickedCarIndex as the pick callback.
void StartInterludeCarPick(void) {
    gInterludeShowValidEntries = 1;
    SetInterludeTextInput(1);
    gInterludePicking = 1;
    gInterludePickCallback = AppendPickedCarIndex;
}

// Unused editor action. Starts picking cars and selects their starting positions for teleport.
void SelectTeleportToStart(void) {
    StartInterludeCarPick();
    gInterludeTeleportWhere = 2;
}

// Unused editor command. Sets the picking flag, an empty callback and teleport destination mode 0.
void SelectTeleportToPoint(void) {
    gInterludePicking = 1;
    gInterludePickCallback = interlude_no_action;
    gInterludeTeleportWhere = 0;
}

// Unused teleport picking callback. Copies the cursor to a saved vector that nothing reads.
void SaveInterludeCursor(void) { gInterludeSavedCursor = gInterludeCursor; }

// Copies the cursor to both teleport point fields, marks the face point pending and installs SaveInterludeCursor.
void SetInterludeTeleportPoint(void) {
    gInterludeTeleportPoint = gInterludeCursor;
    gInterludeAwaitingFacePoint = 1;
    gInterludeLastTeleportPoint = gInterludeCursor;
    gInterludePickCallback = SaveInterludeCursor;
}

// Takes the cursor as the face point, ends the wait, installs interlude_no_action and marks the point present.
void SetInterludeTeleportFacePoint(void) {
    gInterludeTeleportFacePoint = gInterludeCursor;
    gInterludeAwaitingFacePoint = 0;
    gInterludePickCallback = interlude_no_action;
    gInterludeHasTeleportFacePoint = 1;
}

// RunInterludeMenuItem saves the cursor as the teleport offset, clears the face point
// flag and starts the second car pick.
void StartInterludeSecondCarPick(void) {
    gInterludeTeleportOffset = gInterludeCursor;
    gInterludePicking = 0;
    gInterludePickCallback = interlude_no_action;
    gInterludeHasTeleportFacePoint = 0;
    StartInterludeCarPick();
}

// Unused editor action. Sets the teleport offset to (0, 0, input value) and clears the input line.
void SetTeleportOffset(void) {
    gInterludeTeleportOffset.Set(0.0f, 0.0f, atof(gInterludeInputLine));
    strcpy(gInterludeInputLine, "");
}

// RunInterludeMenuItem saves the teleport targets in gInterludeWaitWho and clears
// the input line. An empty line selects nobody.
void SetTeleportWho(void) {
    strcpy(gInterludeWaitWho, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitWho[0]) {
        strcpy(gInterludeWaitWho, "nobody");
    }
}

// The teleport menu saves the exclusion list, using a default for
// blank input, then stops picking.
void SetInterludeWaitExcept(void) {
    strcpy(gInterludeWaitExcept, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitExcept[0]) {
        strcpy(gInterludeWaitExcept, "nobody");
    }
    gInterludePickCallback = interlude_no_action;
    gInterludePicking = 0;
}

// Cancels an editor entry in progress (many menus' "Cancel" items, and after a teleport or think is added): stops
// picking, empties the shared who/except strings gInterludeWaitWho/gInterludeWaitExcept and closes the input line.
void ResetInterludeEntry(void) {
    gInterludeHasTeleportFacePoint = 0;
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
    f32 la = Len2(a.x, a.y);
    if (!(FAbs(la - 1.0f) <= FLT_EPSILON)) {
        na = a;
        f32 inv = 1.0f / (f32)sqrt(la);
        ScaleVector2f(&na, &na, inv);
        pa = &na;
    }
    f32 lb = Len2(b.x, b.y);
    if (!(FAbs(lb - 1.0f) <= FLT_EPSILON)) {
        nb = b;
        f32 inv = 1.0f / (f32)sqrt(lb);
        ScaleVector2f(&nb, &nb, inv);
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
    sprintf(gInterludeStatusLine, "Added teleport to (%.2f, %.2f) at %.2f", gInterludeTeleportPoint.x,
            gInterludeTeleportPoint.z, teleport_event->time);
    ResetInterludeEntry();
    qsort(gInterludeActionList, gInterludeEventCount, sizeof(InterludeEvent), CompareInterludeEvents);
}

// Unused editor action. Selects the Cross Point wait and starts picking cars.
void SelectWaitCrossPoint(void) {
    gInterludeWaitKind = 0;
    StartInterludeCarPick();
}

// RunInterludeMenuItem saves the wait targets in gInterludeWaitWho and clears
// the input line. An empty line selects all.
void SetInterludeWaitWho(void) {
    strcpy(gInterludeWaitWho, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeWaitWho[0]) {
        strcpy(gInterludeWaitWho, "all");
    }
}

// The wait entry's "Continue" at EXCEPT FOR WHOM?: takes the typed except list ("nobody" when empty), closes the input
// line and starts picking the wait point.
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

// Editor "Set wait point": adds a wait event of gInterludeWaitKind for the who-minus-except cars at the editor cursor,
// reports it on the status line and re-sorts the list.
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

// Unused editor action. Selects Park for AI Think and starts picking cars.
void SelectThinkPark(void) {
    gInterludeThinkKind = 0;
    StartInterludeCarPick();
}

// Unused editor command. Sets the picking flag and an empty callback for AI move kind 2. Continue saves X and Z.
void SetInterludeThinkMoveToPoint(void) {
    gInterludePicking = 1;
    gInterludePickCallback = interlude_no_action;
    gInterludeThinkKind = 2;
}

// Sets up the editor's follow action with X zero and Z five, enabling text
// entry and car picking for think kind 3.
void SetInterludeThinkFollow(void) {
    gInterludeThinkKind = 3;
    gInterludeThinkZ = 5.0f;
    gInterludeThinkX = 0.0f;
    gInterludePicking = 1;
    gInterludePickCallback = AppendPickedCarIndex;
    SetInterludeTextInput(1);
}

// Sets up the editor's follow-line action with X zero and Z five, enabling
// text entry and car picking for think kind 4.
void SelectThinkFollowLine(void) {
    gInterludeThinkKind = 4;
    gInterludeThinkZ = 5.0f;
    gInterludeThinkX = 0.0f;
    gInterludePicking = 1;
    gInterludePickCallback = AppendPickedCarIndex;
    SetInterludeTextInput(1);
}

// Unused editor action. Parses the AI Think parameter as an integer and clears the input line.
void SetInterludeThinkParam(void) {
    gInterludeThinkParam = atoi(gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
}

// Unused editor action. Selects Use Line for AI Think and starts picking cars.
void SetInterludeThinkUseLine(void) {
    gInterludeThinkKind = 1;
    StartInterludeCarPick();
}

// Unused editor command. Saves the cursor's X and Z for the AI move and sets up car selection.
void SetThinkMovePoint(void) {
    gInterludeThinkX = gInterludeCursor.x;
    gInterludeThinkZ = gInterludeCursor.z;
    StartInterludeCarPick();
}

// RunInterludeMenuItem saves the think targets in gInterludeThinkWho and clears
// the input line. An empty line selects all.
void SetInterludeThinkWho(void) {
    strcpy(gInterludeThinkWho, gInterludeInputLine);
    strcpy(gInterludeInputLine, "");
    if (!gInterludeThinkWho[0]) {
        strcpy(gInterludeThinkWho, "all");
    }
}

// The think entry's "Continue" at EXCEPT?: takes the typed except list ("nobody" when empty) and stops picking; the
// input line stays open for the speed.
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

// Clears the think target and exception strings, zeros the parameter and calls ResetInterludeEntry.
void CancelInterludeThink(void) {
    strcpy(gInterludeThinkWho, "");
    strcpy(gInterludeThinkExcept, "");
    gInterludeThinkParam = 0;
    ResetInterludeEntry();
}

// The think entry's "Continue" at SPEED: adds a think event with the typed speed (Mph) for the who-minus-except cars
// and gInterludeThinkKind, X, Z and Param; reports it, re-sorts and clears the entry (CancelInterludeThink).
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

// Parses the input as the duration, displays it to two decimal places and ends text input.
void SetInterludeDuration(void) {
    f32 duration = atof(gInterludeInputLine);
    gInterludeDuration = duration;
    sprintf(gInterludeStatusLine, "Set interlude duration to %.2f", duration);
    SetInterludeTextInput(0);
}

// Editor "Yes, Reload": reloads from "qintrlud.qrs/qintrlud.val" when ValueFileLoadHumanReadable("intrlude.txt", ...)
// succeeds; that call always returns 0 in this game, so the status line gets "Error trying to reload!!!".
void ReloadInterlude(void) {
    char path[256];
    const char* qrs = "qintrlud.qrs";
    const char* val = "qintrlud.val";
    if (ValueFileLoadHumanReadable("intrlude.txt", val, qrs)) {
        sprintf(path, "%s/%s", qrs, val);
        MemAllowWhenDisabled();
        LoadResourceSetNow(qrs);
        LoadInterlude(path);
        ResourceSetForget(qrs);
        MemForbidWhenDisabled();
        sprintf(gInterludeStatusLine, "Interlude Reloaded!!");
    } else {
        sprintf(gInterludeStatusLine, "Error trying to reload!!!");
    }
}

// Unused editor action. Disables the global event time override and reports it on the status line.
void DisableGlobalEventTime(void) {
    gGlobalEventTimeOn = 0;
    sprintf(gInterludeStatusLine, "Global event time disabled");
}

// Truncates the entered time to hundredths, enables it for new events, updates the status and ends text input.
void SetGlobalEventTime(void) {
    gInterludeGlobalEventTime = TruncateToHundredths(atof(gInterludeInputLine));
    gGlobalEventTimeOn = 1;
    sprintf(gInterludeStatusLine, "All new events will be set at %.2f", gInterludeGlobalEventTime);
    CancelInterludeMenu();
}

// Fills a debug menu entry with the label, callback, next menu number and check pointer.
static inline void SetItem(DebugMenuEntry* it, const char* label, void (*fn)(void), s32 next, bool* check) {
    it->label = label;
    it->fn = fn;
    it->next = next;
    it->check = check;
}

// Builds the editor menus (33 of them; item "next" = menu to open, 0x22 = back).
void BuildInterludeEditorMenus(void) {
    Menu* m;
    int i;  // the running item index
    // Allocate the 33-menu table and populate the root interlude editor menu (0).
    gInterludeMenus = new ("menu") Menu[33];
    memset(gInterludeMenus, 0, 33 * sizeof(Menu));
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
    // Global time, reload, duration, text message, and fade-effect submenus (9, 10, 8, 12, 1, 3).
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
    // Camera destination/transition (2, 32) and sound/sample configuration submenus (4, 31).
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
    // Car teleport configuration wizard submenus (5, 13-19).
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
    // AI driving-order ("think") configuration wizard submenus (6, 23, 27, 24-26).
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
    // Wait-until-cross-point configuration wizard submenus (7, 20-22).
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
    // Event list management, deletion confirmation, and time-editing submenus (11, 28-30).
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

// The keys the editor wants, as PC DirectInput scan codes (0xC8 Up, 0x1C Enter, 0x2E C...): its command keys up to
// the first 0xFF, then A to Z, digits and typing keys. Only this file uses the list; no keyboard code reads it.
// DUMP_DATA gInterludeEditorKeys u8 count=55
u8 gInterludeEditorKeys[] = {
#include "dumpdata/gInterludeEditorKeys.inc"
};

// Frees the 33 item arrays and then the menu array for EndInterludeEditorMenus.
void FreeInterludeMenus(void) {
    for (int i = 0; i < 0x21; i++) {
        delete[] gInterludeMenus[i].items;
        gInterludeMenus[i].items = 0;
    }
    delete[] gInterludeMenus;
    gInterludeMenus = 0;
}

// Unused editor drawing helper. Passes the position, text and color straight to DrawUIText.
void DrawInterludeText(int x, int y, const char* text, int color) { DrawUIText(x, y, text, color); }

// Unused editor drawing helper. Sends the menu, text entry and event list rectangles to DrawUIRect.
void DrawInterludeRect(int x0, int y0, int x1, int y1, u32 color) { DrawUIRect(x0, y0, x1, y1, color); }

// Unused editor draw call. Draws the status line at the supplied coordinates with color -1 in a UI text pass.
void DrawInterludeMessage(int x, int y) {
    BeginUIText();
    DrawInterludeText(x, y, gInterludeStatusLine, -1);
    EndUITextDraw();
}

// The editor's 'i' key: resumes the physics, updates it until gPhysicsTime is 0.1 on (or falls below where it began),
// then pauses it again.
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

// Typing on: clears the input line and puts A (0x1E) in the key list's 0xFF slot, opening the typing keys after it.
// Off: puts 0xFF back and leaves the line intact.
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
// Enter in the interlude editor: clears the status line, runs the current menu item, then goes to its next menu (the
// cursor to the first item when that is another menu); next 0x22 would return to the previous menu, but no item has it.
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

// Both interlude key handlers wrap Up and Down around the ends
// of the current menu.
void MoveInterludeMenuCursor(int step) {
    int i = gInterludeMenuItemIndex + step;
    gInterludeMenuItemIndex = i;
    if (i < 0) {
        gInterludeMenuItemIndex = gInterludeMenus[gInterludeMenuIndex].count - 1;
    } else if (i >= gInterludeMenus[gInterludeMenuIndex].count) {
        gInterludeMenuItemIndex = 0;
    }
}

// Unused editor action. Selects the ten-entry page containing the event after either bracket key.
void UpdateInterludeListPage(void) { gInterludeListPage = gSelectedInterludeEvent / 10; }

// A key while the input line is on: Enter, Up and Down work the menu, Backspace or Delete drops the last character,
// and 'A' to 'z', digits, ':', '.', ' ' and '-' are typed (up to 0xFF characters). Returns 1.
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

// Unused editor hook after the text pass. It draws no picking marker.
void DrawInterludePicking(void) {}

// Builds the editor menus, takes the first 0xFF entry of gInterludeEditorKeys as the slot SetInterludeTextInput writes,
// and turns text input off; ClearInterludeState calls it.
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

// Frees the item arrays of all 33 editor menus and then the menu array when the action list is released.
void EndInterludeEditorMenus(void) { FreeInterludeMenus(); }

// The editor's save and draw code look up names by zero-based index in a
// block of consecutive null-terminated strings.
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
    // Serialize camera, effect, and sound event fields in interlude .val table syntax.
    switch (event->type) {
    case kIlEventDebug: {
        const DebugEvent* d = (const DebugEvent*)event;
        FilePrintf(fd, "\t\ttype\tdebug\r\n");
        FilePrintf(fd, "\t\tmsg\t%s\r\n", d->msg);
        break;
    }
    case kIlEventCamera: {
        const CamEvent* camera_event = event->AsCamera();
        FilePrintf(fd, "\t\ttype\tcamera\r\n");
        FilePrintf(fd, "\t\tfov\t%.2f\r\n", RadiansToDegrees(camera_event->fov));
        FilePrintf(fd, "\t\torigin\t%.2f, %.2f, %.2f\r\n", camera_event->pos.x, camera_event->pos.y,
                   camera_event->pos.z);
        ValVec3 dir;
        MtxToRotVec(camera_event->rot, &dir);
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
    // Serialize vehicle movement, AI think orders, wait triggers, and overlay text events.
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

// Writes the interlude to the file name as a table (named by gInterludeNameOverride, else the race event's
// interlude_name, else the race type's name): the duration, then each event. Reports on the status line.
void SaveInterludeToFile(const char* name) {
    int fd = FileCreate(name);
    if (fd != -1) {
        const char* table;
        if (gInterludeNameOverride) {
            table = gInterludeNameOverride;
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

// Draws the selected event's own lines from (x, y), h apart, below DrawInterludeEventInfo's type and time: the
// message, effect, sound type, teleport or think target and speed in mph, wait target, or a text event's title and
// text (cut to 49 characters). An unknown event type panics.
void DrawInterludeEventDetails(const InterludeEvent* event, int x, int y, int h) {
    char buf[256];
    if (gInterludeEventCount == 0 || gSelectedInterludeEvent >= gInterludeEventCount) {
        return;
    }
    // Format and draw debug inspector lines for the selected interlude event type.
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
        sprintf(buf, "Sound type: %s",
                GetNthPackedString(gInterludeSoundTypeNames, ((const SoundEvent*)event)->soundType));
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
        sprintf(buf, "Speed: %.2f", t->speed / Mph(1.0f));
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
        sprintf(buf, "Speed: %.2f", t->speed / Mph(1.0f));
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
        // Truncate title and body strings to 49 characters for the two-line text preview.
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

// Draws the selected event's type and time at (400, 180), then its DrawInterludeEventDetails lines; DrawInterludeEditor
// calls it while the event list is open.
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

// Editor overlay draw (only a HIDDEN box once 'h' hid it): the status box (time, events, camera position/rotation/fov,
// a time line of the events), the current menu, the input line or the key help, the event list, markers in the
// world for the selected event, and the status line.
void DrawInterludeEditor(void) {
    int h = GetUITextHeight();
    int bottom = (434 / h) * h;
    int lineH = h + 6;
    ValVec3 rot;
    MtxToRotVec(gFreeCamPose.rot, &rot);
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
    sprintf(buf, "C: %5.1f, %5.1f, %5.1f", gFreeCamPose.pos.x, gFreeCamPose.pos.y, gFreeCamPose.pos.z);
    DrawUIText(10, 50, buf, -1);
    sprintf(buf, "R: %5.2f, %5.2f, %5.2f", rot.x, rot.y, rot.z);
    DrawUIText(10, 65, buf, 0xFFC0C0C0);
    sprintf(buf, "F: %3.0f", gCameraFov / DegToRad(1.0f));
    DrawUIText(200, 65, buf, 0xFFFFFF00);
    // Highlight all events at the selected time on the timeline, then draw the playhead over them
    if (gInterludeEventCount) {
        DrawUIRect(10, 90, 260, 105, 0x40000000);
        f32 dur = MaxF(gInterludeDuration, 0.01f);
        f32 scale = 250.0f / dur;
        for (int i = 0; i < gInterludeEventCount; i++) {
            const InterludeEvent& selected = gInterludeActionList[gSelectedInterludeEvent];
            const InterludeEvent& event = gInterludeActionList[i];
            int color = FloatsNearlyEqual(event.time, selected.time) ? -1 : 0xFF000000;
            int x = (int)(0.5f + event.time * scale) + 10;
            x = x <= 260 ? x : 260;
            DrawUIRect(x, 90, x + 1, 105, color);
        }
        int x = (int)(0.5f + t * scale) + 10 > 260 ? 260 : (int)(0.5f + t * scale) + 10;
        DrawUIRect(x, 90, x + 1, 105, 0xFFFFFF00);
    }
    int y = 10;
    Menu* m = &gInterludeMenus[gInterludeMenuIndex];
    DrawInterludeRect(398, y - 2, 600, y + lineH * (m->count + 1), bg);
    DrawInterludeRect(398, y - 2, 600, y + h, 0x32000000);
    DrawInterludeText(400, y, m->title, -1);
    y += lineH;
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
        // Draw the scrollable event-list panel for the interlude editor.
        int rowStart = h * 2;
        int yy;
        DrawInterludeRect(10, 125, 260, rowStart * 2 + h * 10 + 125, bg);
        DrawInterludeText(10, 125, "[ and ] Scroll", 0xE6969696);
        yy = rowStart + 125;
        int first = gInterludeListPage * 10;
        for (int i = 0; i < 10 && first + i < gInterludeEventCount; i++) {
            int k = first + i;
            sprintf(buf, "%5.2f   %4d   %s", gInterludeActionList[k].time, gInterludeActionList[k].order,
                    GetNthPackedString(gInterludeEventTypeNames, gInterludeActionList[k].type));
            DrawInterludeText(10, yy, buf, k == gSelectedInterludeEvent ? 0xFFFFFF00 : -1);
            yy += h;
        }
        if (first < gInterludeEventCount - 10) {
            DrawInterludeText(10, yy, "  v", -1);
            yy += h - 10;
            DrawInterludeText(10, yy, "  v", -1);
        }
        DrawInterludeEventInfo();
    }
    EndUITextDraw();
    if (gInterludePicking) {
        DrawInterludePicking();
    }
    // Wait markers keep their stored height, while world teleports and AI targets use ground height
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

// Dead-stripped from the game: only its message is left in the string pool.
// The body is reconstructed from the message.
void InterludeSkipToEnd(void) {
    if (!gInterludeActive) {
        DebugPrint("InterludeSkipToEnd: interlude not active!");
        return;
    }
    gInterludeTimeOffset = gInterludeDuration;
}

// Screen mode 14's key hook: PC keys (lower-case letters, '[' ']', Enter, arrows; pads send only X, T, C, S, Escape
// and arrows, gameloop.cpp HandleGameKey). Typing: HandleInterludeEditorKey, which returns 1. Else 'h' hides or shows
// the editor; while shown, Up, Down and Enter work its menu, '[' ']' the event list, 'c' the camera on/off, 'r'
// restarts with the interlude, paused (physics mode 0, flag 0x4000), 'l' saves, 'i' steps 0.1 s; returns 0 ('p' acts).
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
        // Physics mode 0 (Long Intro); 0x4000: play the interlude; 0x200: keep the race results through the reset.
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

s32 gInterludeMenuIndex;    // current menu
s32 gInterludeMenuItemIndex;    // current item
s32 gInterludeEditorKeySlot;    // editor key slot
s32 gSelectedInterludeEvent;    // selected event
s32 gInterludeListPage;    // page of the event list (10 events a page)
f32 gInterludeCamTransitionTime;  // editor camera transition time
f32 gInterludeCameraFov;
u8 gInterludeTextInputOn;     // editing
u8 gInterludeEventListOpen;     // listing
u8 gInterludePicking;
u8 gInterludeAwaitingFacePoint;
u8 gInterludeShowValidEntries;
u8 gInterludeHasTeleportFacePoint;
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
