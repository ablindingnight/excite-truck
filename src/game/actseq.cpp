// Action sequences (0x801D4734-0x801D8FF8): scripted track events from actseq.val (and the event's own
// action_sequence_file). A sequence holds up to 64 events (obstacles, camera shakes, track effects,
// sounds, text, ring masters, world morphs, physics paths, surface changes, embedded effects,
// triggers, lightning), is started forwards or backwards by a trigger, runs until every event is
// done and then resets or stays finished; laps outside its active range park it. A rumble sound
// and an on-screen text line are shared. Names are guesses apart from the strings.
// Main type: ActionSequence, with one *_ASE class per event kind.
// Talks to: phystask (runs inside the physics tick), mgroup (morphs), crushmaster, sound, valtable.
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/mem.h"
#include "game/surftype.h"
#include "game/ground.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/deity.h"
#include "game/sound.h"
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/nearzero.h"

void* operator new(size_t size, const char* tag);

extern "C" {
u8* GetRaceCarRec(int car);
int GetRacerCount(void);  // racer count
}


extern "C" DeityCar* GetDeityCarByIndex(int car);

// Unit-local vector with constructors (port ODR: the SDK and other units define a different Vec).
// A ValVec3 with constructors: the dir2 default copies dir1 as its base vector (aids cleanup 2026-11-30).
extern "C" Sound3D* Create3DSound(const char* name, int cls, ValV3* vel, ValV3* pos);

template <typename T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    ~FixedArr(void) {}
    void Push(T v) {
        T* p = &this->data[this->count++];
        *p = v;
    }
    void Remove(T v) {
        int i = this->Find(v);
        if (i == -1) {
            return;
        }
        if (i >= 0 && i < this->count) {
            int last = this->count - 1;
            if (i != last) {
                this->data[i] = this->data[last];
            }
            this->count--;
        }
    }
    void RemoveAt(int i) {
        if (i >= 0 && i < this->count) {
            if (i != this->count - 1) {
                this->data[i] = this->data[this->count - 1];
            }
            this->count--;
        }
    }
    T storage[N];
};

// Copies at most n - 1 characters and always terminates.

class Body;
class SurfBody;

// Told when surface-changing bodies appear or disappear.
class ISurfaceListener {
public:
    virtual void Added(SurfBody* b) = 0;
    virtual void Removed(SurfBody* b) = 0;
    virtual void Changed(void) = 0;
};

// Told when pickup bodies appear, disappear or are hit.
class IPickupListener {
public:
    virtual void Added(Body* b) = 0;
    virtual void Removed(Body* b) = 0;
    virtual void Changed(void) = 0;
    virtual void Hit(Body* b, const ValV3* pos) = 0;
};

class ActionSequenceEvent {
public:
    virtual ~ActionSequenceEvent(void) {}
    virtual int Load(ValueNode* t) = 0;            // 0x0C
    virtual void Unload(void) {}                   // 0x10
    virtual const char* Name(void) = 0;            // 0x14
    virtual int State(void) = 0;                   // 0x18
    virtual int IsTrigger(void) { return 0; }      // 0x1C
    virtual int Handles(const int* ids, int n) { return 0; }  // 0x20
    virtual int Begin(int reverse) = 0;            // 0x24
    virtual void Reset(void) {}                    // 0x28
    virtual void Update(void) = 0;                 // 0x2C
    virtual void Rearm(void) = 0;                  // 0x30
    virtual void Stop(void) = 0;                   // 0x34
};

extern "C" ActionSequenceEvent* CreateActionSequenceEvent(ValueNode* node);  // event factory

class ActionSequence {
public:
    ActionSequence(void);
    virtual ~ActionSequence(void);
    int Load(ValueNode* node);
    void Unload(void);
    void Reset(void);
    int Handles(const int* ids, int n);
    void Start(int forward_direction);
    void StartForward(void) { Start(1); }
    void StartReverse(void) { Start(0); }
    void Update(void);
    void Stop(void);

    s32 state;            // offset 0x4: 0 unloaded, 1 ready, 2 running, 3 done, 4 off lap
    char name[0x14];      // offset 0x8
    f32 resetTime;        // offset 0x1C
    u8 autoReset;         // offset 0x20
    u8 triggerResets;     // offset 0x21
    u8 hasRumble;         // offset 0x22
    s32 firstLap;         // offset 0x24
    s32 lastLap;          // offset 0x28
    u8 forward;           // offset 0x2C
    FixedArr<ActionSequenceEvent*, 64> events;  // offset 0x30
};

// Unit-local (port ODR: other units define a different Rumble).
namespace {
struct Rumble {
    Sound3D* snd;  // offset 0x0
    f32 time;      // offset 0x4
    ValV3 vel;       // offset 0x8
    ValV3 pos;       // offset 0x14
};
}  // namespace

struct ASText {
    ASText(void) {
        start = -999.0f;
        duration = 0.0f;
    }
    f32 start;       // offset 0x0
    f32 duration;    // offset 0x4
    char text[0x40];   // offset 0x8
    char title[0x40];  // offset 0x48
};

extern f32 gPhysicsTime;  // race time

Rumble gRumbleSound;
ASText gActionText;
FixedArr<ActionSequence*, 64> gActionSequences;
u8 gActionSequencesStarted;  // started

extern "C" {
void LoadActionSequences(const char* file);
void UpdateActionSequences(void);
void UpdateRumbleSound(void);
void StopActionSequences(void);
void ClearActionSequences(void);
void ResetActionSequences(void);
ActionSequence* FindActionSequenceByName(const char* name);
void StartActionSequence(ActionSequence* s, int forward);
int HasActionSequenceRumble(ActionSequence* s);
void AddRumbleSoundTime(ActionSequence* s, const ValV3* pos);

void InitializeRumbleSound(void) {
    gActionSequencesStarted = 1;
    gRumbleSound.snd = Create3DSound("rumble.sfx", 5, &gRumbleSound.vel, &gRumbleSound.pos);
    if (gRumbleSound.snd) {
        gRumbleSound.snd->radius = 100.0f;
    }
    LoadActionSequences("actseq.val");
    ValueNode* node = GetEvent(GetPhysicsRaceOpts()->event)->node;
    if (node->Has("action_sequence_file")) {
        LoadActionSequences(node->GetValue("action_sequence_file"));
    }
}

void ActSeqResetAll(void) { ResetActionSequences(); }

void UpdateActionSequencesAndRumble(void) {
    UpdateActionSequences();
    UpdateRumbleSound();
}

void StopActionSequencesAndRumble(void) {
    gRumbleSound.pos.x = 0.0f;
    gRumbleSound.pos.y = 0.0f;
    gRumbleSound.pos.z = 0.0f;
    gRumbleSound.time = 0.0f;
    StopActionSequences();
}

void ShutdownActionSequences(void) {
    gActionSequencesStarted = 0;
    delete gRumbleSound.snd;
    ClearActionSequences();
}

ActionSequence* LoadActionSequence(const char* name) { return FindActionSequenceByName(name); }

void StartActionSequenceWithRumble(ActionSequence* s, int forward, int rumble, const ValV3* pos) {
    StartActionSequence(s, forward);
    if (rumble && HasActionSequenceRumble(s)) {
        AddRumbleSoundTime(s, pos);
    }
}

}  // extern "C"

extern "C" {
void DrawFormattedString(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
f32 GetActionSequenceResetTime(ActionSequence* s);
u8 GetActSeqTriggerResets(ActionSequence* s);
int IsActionSequenceRunning(ActionSequence* s);
int IsActionSequenceReady(ActionSequence* s);
int IsActionSequenceOutsideActiveLaps(ActionSequence* s);
int FindActionSequenceHandle(ActionSequence* s, const int* ids, int n);

f32 ActSeqGetResetTime(ActionSequence* s) { return GetActionSequenceResetTime(s); }

u8 ActSeqTriggerResets(ActionSequence* s) { return GetActSeqTriggerResets(s); }

int ActSeqIsRunning(ActionSequence* s) { return IsActionSequenceRunning(s); }

int ActSeqCanStart(ActionSequence* s) { return IsActionSequenceReady(s); }

int ActSeqOutsideActiveLaps(ActionSequence* s) { return IsActionSequenceOutsideActiveLaps(s); }

int ActSeqFindHandle(ActionSequence* s, const int* ids, int n) { return FindActionSequenceHandle(s, ids, n); }

}  // extern "C"


/* Helper name unproven */
inline void DrawTitle(u32 color, const char* text) { DrawFormattedString(color, 12, "%s", 1.2f, 0.0f, 130.0f, text); }
/* Helper name unproven */
inline void DrawLine(u32 color, f32 y, const char* text) { DrawFormattedString(color, 12, "%s", 1.0f, 0.0f, y, text); }

extern "C" void DrawActionText(void) {
    f32 dur = gActionText.duration;
    f32 start = gActionText.start;
    f32 now = gPhysicsTime;
    if (now < start + dur) {
        f32 alpha = 1.0f;
        if (dur > 0.5f) {
            f32 elapsed = now - start;
            if (elapsed < 0.25f) {
                alpha = Lerp(0.0f, 1.0f, MaxF(MinF(1.0f, elapsed / ((start + 0.25f) - start)), 0.0f));
            } else {
                f32 out = (start + dur) - 0.25f;
                if (now > out) {
                    alpha = Lerp(1.0f, 0.0f, MaxF(MinF(1.0f, (now - out) / ((start + dur) - out)), 0.0f));
                }
            }
        }
        char* line;
        u32 color = AlphaRGB(alpha, 0xFFFFFF) & ~0xFF;
        DrawTitle(color, gActionText.title);
        char buf[0x40];
        SafeStrCopy(buf, gActionText.text, 0x40);
        f32 y = 100.0f;
        line = buf;
        while (line && *line) {
            char* line_end = strchr(line, '^');
            if (line_end) {
                *line_end = 0;
            }
            DrawLine(color, y, line);
            line = line_end ? line_end + 1 : NULL;
            y -= 15.0f;
        }
    }
}

ActionSequence::ActionSequence(void) : state(0) {}

ActionSequence::~ActionSequence(void) {
    if (state) {
        int i = events.count;
        state = 0;
        while (i-- > 0) {
            ActionSequenceEvent* event = events.data[i];
            events.RemoveAt(i);
            delete event;
        }
    }
    SafeStrCopy(name, "UNLOADED_SEQUENCE", 0x14);
}

int ActionSequence::Load(ValueNode* node) {
    if (!node->Has("name")) {
        DebugPrint("ActionSequence: required value \"name\" is not present in the table");
        return 0;
    }
    SafeStrCopy(name, node->GetValue("name"), 0x14);
    ValueNode* child;
    for (int i = 0; (child = node->GetChildAt(i)) != 0; i++) {
        if (strcasecmp(child->GetName(), "event") == 0) {
            ActionSequenceEvent* event = CreateActionSequenceEvent(child);
            if (event) {
                events.Push(event);
            }
        } else {
            DebugPrint("ActionSequence::Load: sequence \"%s\" has unknown sub-table \"%s\"", name, child->GetName());
        }
    }
    autoReset = node->GetBool("auto_reset", 0);
    resetTime = node->GetFloat("reset_time", 10.0f);
    triggerResets = node->GetBool("trigger_resets", 1);
    hasRumble = node->GetBool("has_rumble", 1);
    firstLap = node->GetInt("first_active_lap", -1);
    lastLap = node->GetInt("last_active_lap", -1);
    state = 1;
    return 1;
}

void ActionSequence::Unload(void) {
    for (int i = 0; i < events.count; i++) {
        events.data[i]->Unload();
    }
}

void ActionSequence::Reset(void) {
    for (int i = 0; i < events.count; i++) {
        events.data[i]->Reset();
    }
}

int ActionSequence::Handles(const int* ids, int n) {
    for (int i = 0; i < events.count; i++) {
        if (events.data[i]->Handles(ids, n)) {
            return 1;
        }
    }
    return 0;
}

extern "C" void ActSeqStartForward(ActionSequence* s) { s->StartForward(); }

extern "C" void ActSeqStartReverse(ActionSequence* s) { s->StartReverse(); }

void ActionSequence::Update(void) {
    if (state == 2) {
        int busy = 0;
        for (int i = 0; i < events.count; i++) {
            ActionSequenceEvent* event = events.data[i];
            if (event->State() == 2) {
                busy = 1;
                event->Update();
                event->State();
            }
        }
        if (!busy) {
            if (autoReset) {
                for (int i = 0; i < events.count; i++) {
                    events.data[i]->Rearm();
                }
                state = 1;
            } else {
                state = 3;
            }
        }
    } else {
        int lap = -1;
        for (int i = 0; i < GetRacerCount(); i++) {
            if (*(s32*)(GetRaceCarRec(i) + 0x1F0) == 0x50) {
                int car_lap = GetDeityCarByIndex(i)->State()->lap;
                if (car_lap > lap) {
                    lap = car_lap;
                }
            }
        }
        if (lap >= 0) {
            if (state == 1) {
                if ((firstLap >= 0 && lap < firstLap) || (lastLap >= 0 && lap > lastLap)) {
                    state = 4;
                }
            } else if (state == 4) {
                if ((firstLap < 0 || lap >= firstLap) && (lastLap < 0 || lap <= lastLap)) {
                    state = 1;
                }
            }
        }
    }
}

void ActionSequence::Stop(void) {
    if (state) {
        for (int i = 0; i < events.count; i++) {
            events.data[i]->Stop();
        }
        state = 1;
    }
}

void ActionSequence::Start(int forward_direction) {
    if (state == 1) {
        forward = forward_direction;
        int reverse = forward == 0;
        int started = 0;
        for (int i = 0; i < events.count; i++) {
            ActionSequenceEvent* event = events.data[i];
            if (!event->IsTrigger() && event->Begin(reverse)) {
                started = 1;
            }
        }
        if (started) {
            for (int i = 0; i < events.count; i++) {
                ActionSequenceEvent* event = events.data[i];
                if (event->IsTrigger()) {
                    event->Begin(reverse);
                }
            }
        }
        state = 2;
    }
}

extern "C" {

void AddRumbleSoundTime(ActionSequence* s, const ValV3* pos) {
    gRumbleSound.pos = *pos;
    gRumbleSound.time += 3.0f;
}

void UpdateRumbleSound(void) {
    Sound3D* sound = gRumbleSound.snd;
    if (!sound) {
        return;
    }
    if (gRumbleSound.time > 0.0f) {
        gRumbleSound.time -= 0.016683351f;
        gRumbleSound.snd->SetVolume(MinF(1.0f, gRumbleSound.time));
        gRumbleSound.snd->PlayLoop();
    } else {
        sound->Stop();
    }
}

void LoadActionSequences(const char* file) {
    ValueTable* table = TryLoadValueTable(file);
    if (!table) {
        DebugPrint("ActionSequence: can't load value file %s", file);
        return;
    }
    ValueNode* node;
    for (int i = 0; (node = table->GetChild(i)) != 0; i++) {
        if (strcasecmp(node->GetName(), "action_sequence") == 0) {
            ActionSequence* sequence = new ("ActionSequence") ActionSequence;
            if (sequence->Load(node)) {
                gActionSequences.Push(sequence);
            } else {
                delete sequence;
            }
        }
    }
    FreeValueTable(table);
}

void UpdateActionSequences(void) {
    for (int i = 0; i < gActionSequences.count; i++) {
        gActionSequences.data[i]->Update();
    }
}

void StopActionSequences(void) {
    for (int i = 0; i < gActionSequences.count; i++) {
        gActionSequences.data[i]->Stop();
    }
}

void ClearActionSequences(void) {
    int i = gActionSequences.count;
    while (i-- > 0) {
        ActionSequence* sequence = gActionSequences.data[i];
        sequence->Unload();
        gActionSequences.RemoveAt(i);
        delete sequence;
    }
}

void ResetActionSequences(void) {
    for (int i = 0; i < gActionSequences.count; i++) {
        gActionSequences.data[i]->Reset();
    }
}

ActionSequence* FindActionSequenceByName(const char* name) {
    ActionSequence** sequence_slot = gActionSequences.data;
    int n = gActionSequences.count;
    for (int i = 0; i < n; sequence_slot++, i++) {
        ActionSequence* sequence = *sequence_slot;
        if (strcmp(sequence->name, name) == 0) {
            return sequence;
        }
    }
    return NULL;
}


f32 GetActionSequenceResetTime(ActionSequence* s) {
    if (!s) {
        return 10.0f;
    }
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences.data[i] == s) {
            return s->resetTime;
        }
    }
    return 10.0f;
}

u8 GetActSeqTriggerResets(ActionSequence* s) {
    if (!s) {
        return 0;
    }
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences.data[i] == s) {
            return s->triggerResets;
        }
    }
    return 0;
}

void StartActionSequence(ActionSequence* s, int forward) {
    if (!s) {
        return;
    }
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences.data[i] == s) {
            if (forward) {
                ActSeqStartForward(s);
            } else {
                ActSeqStartReverse(s);
            }
            return;
        }
    }
}

int CheckActionSequenceState(ActionSequence* s, int state) {
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences.data[i] == s) {
            return state == s->state;
        }
    }
    return 0;
}

int IsActionSequenceRunning(ActionSequence* s) { return CheckActionSequenceState(s, 2); }

int IsActionSequenceReady(ActionSequence* s) { return CheckActionSequenceState(s, 1); }

int IsActionSequenceOutsideActiveLaps(ActionSequence* s) { return CheckActionSequenceState(s, 4); }

int FindActionSequenceHandle(ActionSequence* s, const int* ids, int n) {
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences.data[i] == s) {
            return s->Handles(ids, n);
        }
    }
    return 0;
}

int HasActionSequenceRumble(ActionSequence* s) {
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences.data[i] == s) {
            return s->hasRumble;
        }
    }
    return 0;
}

}  // extern "C"


extern s32 gPhysicsFrame;  // frame counter
extern f32 __float_epsilon[];  // FLT_EPSILON


// A thrown or knocked object on the track.
#include "game/body.h"
#include "game/clamp01.h"

extern "C" {
void AddRaceListener(IPickupListener* l);
void RemoveRaceListener(IPickupListener* l);
}

// A collision message: where, how fast, the surface and the effect to play.
struct HitMsg {
    ValV3 pos;     // offset 0x0
    ValV3 vel;     // offset 0xC
    s16 surf;    // offset 0x18
    s32 effect;  // offset 0x1C
};

struct ObstacleEffect {
    s32 id;     // offset 0x0
    f32 minV2;  // offset 0x4: squared speed needed
};

namespace {

class Obstacle_ASE : public ActionSequenceEvent, public IPickupListener {
public:
    Obstacle_ASE(void);
    virtual ~Obstacle_ASE(void);
    virtual int Load(ValueNode* node);
    virtual const char* Name(void) { return "Obstacle_ASE"; }
    virtual int State(void) { return state; }
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }
    virtual void Rearm(void) { Stop(); }
    virtual void Added(Body* body);
    virtual void Removed(Body* body);
    virtual void Changed(void) {}
    virtual int Begin(int reverse);
    virtual void Update(void);
    virtual void Hit(Body* body, const ValV3* pos);

    int Matches(Body* body) {
        ValueNode* node = body->Desc();
        if (groupId >= 0 && node) {
            int group_id = node->GetInt("group_id", -1);
            if (group_id == groupId) {
                return 1;
            }
        }
        return 0;
    }

    s32 state;                             // offset 0x8
    s32 groupId;                           // offset 0xC
    FixedArr<ObstacleEffect, 4> effects;   // offset 0x10
    ValV3 dir1;                              // offset 0x3C
    ValV3 dir2;                              // offset 0x48
    ValV3 throwPt;                           // offset 0x54
    f32 speed1;                            // offset 0x60
    f32 speed2;                            // offset 0x64
    s32 resetTimeout;                      // offset 0x68
    s32 startFrame;                        // offset 0x6C
    FixedArr<Body*, 64> bodies;            // offset 0x70
};

inline void Obstacle_ASE::Removed(Body* body) { bodies.Remove(body); }

inline void Obstacle_ASE::Added(Body* body) {
    if (Matches(body)) {
        bodies.Push(body);
    }
}

}  // namespace

extern "C" {
void* ParseBoundPoints(ValueNode* node);  // load a bound volume
int IsCarInBound(u8* car, void* bound);  // car inside bound
void SetCameraShake(u8* car, f32 amount);  // shake the camera
}

extern "C" {
int ActivateRingSetByName(const char* name);  // switch a ring set on
void FindAndDisableRingSet(const char* name);  // switch a ring set off
}

extern "C" Sound3D* CreateSound2D(const char* name, int flags);  // 2D sound

extern "C" {
void* FindMorphGroupByName(const char* name);     // find morph group
void SetMorphGroupPosition(void* group, f32 t);    // set morph group position
int CheckRegionExists(void* group, int index);  // morph group contains index
void SetWorldMorphWeight(int index, f32 t);      // set world morph position
}

namespace {

// Moves a world morph (by index, or a named morph group) from position_1 to position_2 over "length".
class WorldMorph_ASE : public ActionSequenceEvent {
public:
    WorldMorph_ASE(void) { state = 0; }
    virtual ~WorldMorph_ASE(void) { state = 0; }
    virtual int Handles(const int* ids, int n) {
        for (int i = 0; i < n; i++) {
            if (group) {
                if (CheckRegionExists(group, ids[i])) {
                    return 1;
                }
            } else if (index == ids[i]) {
                return 1;
            }
        }
        return 0;
    }
    virtual int Load(ValueNode* node) {
        group = 0;
        index = -1;
        if (node->Has("mgroup_name")) {
            const char* n = node->GetValue("mgroup_name");
            group = FindMorphGroupByName(n);
            if (!group) {
                DebugPrint("WorldMorphActionSequenceEvent: MorphGroup \"%s\" does not exist!", n);
                return 0;
            }
        } else {
            if (!node->Has("morph_index")) {
                DebugPrint("WorldMorphActionSequenceEvent: value morph_index was not found in the source table!");
                return 0;
            }
            index = node->GetIntValue("morph_index");
            if (index < 0) {
                DebugPrint("WorldMorphActionSequenceEvent: morph index should be non-negative, is %d", index);
                return 0;
            }
            if (index >= 75) {
                DebugPrint("WorldMorphActionSequenceEvent: morph index %d exceeds the maximum of %d", index, 75);
                return 0;
            }
        }
        f32 len = node->GetFloat("length", -1.0f);
        if (len < 0.0f) {
            return 0;
        }
        length = (int)(59.94f * len);
        delay = (int)(59.94f * node->GetFloat("delay", 0.0f));
        pos1 = node->GetFloat("start_t", node->GetFloat("position_1", 0.0f));
        pos2 = node->GetFloat("end_t", node->GetFloat("position_2", 1.0f));
        state = 1;
        Stop();
        return 1;
    }
    virtual const char* Name(void) { return "WorldMorph_ASE"; }
    virtual int State(void) { return state; }
    virtual int Begin(int dir) {
        if (state == 1) {
            startFrame = gPhysicsFrame;
            switch (dir) {
            case 0:
                from = pos1;
                to = pos2;
                break;
            case 1:
                from = pos2;
                to = pos1;
                break;
            default:
                GamePanic("bad ActionSequenceEvent::Direction '%d' in Begin!", dir);
                break;
            }
            state = 2;
            return 1;
        }
        return 0;
    }
    virtual void Update(void) {
        if (state == 2) {
            int t = gPhysicsFrame - startFrame - delay;
            if (t >= 0) {
                Set(LerpRange(0.0f, length, from, to, t));
            }
            if (t >= length) {
                state = 3;
            }
        }
    }
    virtual void Rearm(void) {
        if (state) {
            state = 1;
        }
    }
    virtual void Stop(void) {
        if (state) {
            if (delay == 0) {
                Set(pos1);
            }
            state = 1;
        }
    }

    void Set(f32 t) {
        if (group) {
            SetMorphGroupPosition(group, t);
        } else {
            SetWorldMorphWeight(index, t);
        }
    }

    void* group;     // offset 0x4
    s32 index;       // offset 0x8
    s32 length;      // offset 0xC
    s32 delay;       // offset 0x10
    f32 pos1;        // offset 0x14
    f32 pos2;        // offset 0x18
    s32 startFrame;  // offset 0x1C
    f32 from;        // offset 0x20
    f32 to;          // offset 0x24
    s32 state;       // offset 0x28
};

}  // namespace

#include "game/pathmover.h"

#include "game/gamemode.h"
#include "game/round.h"

extern "C" {
PathMover* CreatePathGroup(const char* object, const char* path);
GameMode* GetGameMode(void);
}

namespace {

// Runs an object along a path; cars inside the kill bound at the start are respawned.
class PhysPath_ASE : public ActionSequenceEvent {
public:
    PhysPath_ASE(void) { state = 0; }
    virtual ~PhysPath_ASE(void) {
        state = 0;
        if (mover) {
            delete mover;
        }
        if (killBound) {
            MemFreeType1(killBound);
        }
    }
    virtual int Load(ValueNode* node) {
        if (!node->Has("path")) {
            DebugPrint("PhysPathActionSequenceEvent: no \"path\" was found in the table!");
            return 0;
        }
        SafeStrCopy(path, node->GetValue("path"), 0x14);
        SafeStrCopy(object, node->GetString("object", "*"), 0x14);
        ValueNode* kill_bound_node = node->FindChild("kill_bound");
        killBound = !kill_bound_node ? 0 : ParseBoundPoints(kill_bound_node);
        delay = (int)(59.94f * node->GetFloat("delay", 0.0f));
        dir = 0;
        mover = 0;
        state = 1;
        DebugPrint("PhysPathActionSequenceEvent: initialized with object \"%s\", path \"%s\"", object, path);
        return 1;
    }
    virtual const char* Name(void) { return "PhysPath_ASE"; }
    virtual int State(void) { return state; }
    virtual int Begin(int direction) {
        if (state == 1) {
            startFrame = gPhysicsFrame;
            dir = direction;
            state = 2;
            if (killBound) {
                int car_place;
                int car;
                int i;
                int inside;
                for (i = 0; i < GetPhysPlayerCount(); i++) {
                    car = GetPlayerCarIndex(i);
                    inside = IsCarInBound(GetRaceCarRec(car), killBound);
                    if (inside) {
                        car_place = GetDeityCarByIndex(car)->State()->place;
                        GetGameMode()->RespawnCarNearPlace(car, car_place);  // respawn the car at checkpoint cp
                    }
                    DebugPrint("Car %d was %s the kill bound.", car, inside ? "inside" : "outside");
                }
            }
            return 1;
        }
        return 0;
    }
    virtual void Reset(void) {
        if (state) {
            mover = CreatePathGroup(object, path);
        }
    }
    virtual void Update(void) {
        int elapsed = gPhysicsFrame - (startFrame + delay);
        if (state == 2 && elapsed >= 0) {
            if (mover) {
                mover->Start(dir == 0 ? 1.0f : -1.0f);
            }
            state = 3;
        }
    }
    virtual void Rearm(void) {
        if (state) {
            state = 1;
        }
    }
    virtual void Stop(void) {
        if (state) {
            if (mover) {
                mover->Reset();
            }
            state = 1;
        }
    }

    char object[0x14];  // offset 0x4
    char path[0x14];    // offset 0x18
    PathMover* mover;   // offset 0x2C
    s32 delay;          // offset 0x30
    s32 startFrame;     // offset 0x34
    s32 dir;            // offset 0x38
    void* killBound;    // offset 0x3C
    s32 state;          // offset 0x40
};

}  // namespace

namespace {

// Shakes every car's camera (inside the bound, if any) for "length" seconds after "delay".
class CameraShake_ASE : public ActionSequenceEvent {
public:
    CameraShake_ASE(void);
    virtual ~CameraShake_ASE(void);
    virtual int Load(ValueNode* node);
    virtual const char* Name(void);
    virtual int State(void);
    virtual int IsTrigger(void) { return !runSolo; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    s32 state;       // offset 0x4
    s32 delay;       // offset 0x8
    s32 length;      // offset 0xC
    f32 amount;      // offset 0x10
    void* bound;     // offset 0x14
    u8 runSolo;      // offset 0x18
    s32 startFrame;  // offset 0x1C
};

}  // namespace

namespace {

// Sends a track effect message (position, velocity, effect id) once "delay" has passed.
class TrackEffect_ASE : public ActionSequenceEvent {
public:
    TrackEffect_ASE(void);
    virtual ~TrackEffect_ASE(void);
    virtual int Load(ValueNode* node);
    virtual const char* Name(void);
    virtual int State(void);
    virtual int IsTrigger(void) { return !runSolo; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    s32 state;       // offset 0x4
    s32 length;      // offset 0x8
    s32 delay;       // offset 0xC
    s32 startFrame;  // offset 0x10
    ValV3 loc;         // offset 0x14
    ValV3 v;           // offset 0x20
    s32 effectId;    // offset 0x2C
    u8 runSolo;      // offset 0x30
};

}  // namespace

extern "C" int FindParticleIdByName(const char* name);  // embedded effect id

namespace {

// Fires an embedded track effect once "delay" has passed.
class EmbeddedTrackEffect_ASE : public ActionSequenceEvent {
public:
    EmbeddedTrackEffect_ASE(void) { state = 0; }
    virtual ~EmbeddedTrackEffect_ASE(void) { state = 0; }
    virtual int Load(ValueNode* node) {
        f32 len = node->GetFloat("length", 0.0f);
        f32 dly = node->GetFloat("delay", 0.0f);
        length = (int)(59.94f * len);
        delay = (int)(59.94f * dly);
        effect = FindParticleIdByName(node->GetValue("effect"));
        if (effect < 0) {
            return 0;
        }
        state = 1;
        return 1;
    }
    virtual const char* Name(void) { return "EmbeddedTrackEffect_ASE"; }
    virtual int State(void) { return state; }
    virtual int Begin(int reverse) {
        if (state == 1) {
            startFrame = gPhysicsFrame;
            state = 2;
            return 1;
        }
        return 0;
    }
    virtual void Update(void) {
        int elapsed = gPhysicsFrame - (startFrame + delay);
        if (state == 2 && elapsed > 0) {
            s32 effect_id = effect;
            AppendPhysMsg(11, &effect_id, 4);
            if (elapsed >= length) {
                state = 3;
            }
        }
    }
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }

    s32 state;       // offset 0x4
    s32 length;      // offset 0x8
    s32 delay;       // offset 0xC
    s32 startFrame;  // offset 0x10
    s32 effect;      // offset 0x14
};

}  // namespace

namespace {

// Plays a sound (2D, or 3D at "loc" moving at "v") once "delay" has passed, looped for "length".
class SoundEffect_ASE : public ActionSequenceEvent {
public:
    SoundEffect_ASE(void);
    virtual ~SoundEffect_ASE(void);
    virtual int Load(ValueNode* node);
    virtual void Unload(void);
    virtual const char* Name(void);
    virtual int State(void);
    virtual int IsTrigger(void) { return !runSolo; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    virtual void Rearm(void) {
        if (state) {
            state = 1;
        }
    }
    virtual void Stop(void);

    s32 state;        // offset 0x4
    s32 length;       // offset 0x8
    s32 delay;        // offset 0xC
    s32 startFrame;   // offset 0x10
    u8 runSolo;       // offset 0x14
    u8 looped;        // offset 0x15
    u8 forceMaxVol;   // offset 0x16
    ValV3 loc;          // offset 0x18
    ValV3 v;            // offset 0x24
    Sound3D* snd;     // offset 0x30
};

}  // namespace

namespace {

// Shows a title and a text line for "length" seconds.
class Text_ASE : public ActionSequenceEvent {
public:
    Text_ASE(void);
    virtual ~Text_ASE(void);
    virtual int Load(ValueNode* node);
    virtual const char* Name(void);
    virtual int State(void);
    virtual int IsTrigger(void) { return 0; }
    virtual int Begin(int reverse);
    virtual void Update(void) {}
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    s32 state;          // offset 0x4
    f32 length;         // offset 0x8
    char title[0x40];   // offset 0xC
    char text[0x40];    // offset 0x4C
};

}  // namespace

// A body whose surface can be changed (a driveable track object).
class SurfBody {
public:
    virtual ValueNode* Desc(void);    // 0x08
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void SetSurface(int s);   // 0x1C
    virtual int Surface(void);        // 0x20
    virtual int Mode(void);           // 0x24
    virtual void SetMode(int m);      // 0x28
};

extern "C" {
void AddCarListener(ISurfaceListener* l);
void RemoveCarListener(ISurfaceListener* l);
void ForceLightning(void);  // lightning flash
}

struct SurfEntry {
    SurfBody* obj;  // offset 0x0
    s32 surf;       // offset 0x4
    s32 mode;       // offset 0x8
};

// PROVISIONAL: actual insertion context and saved-state address input ownership/API are inferred.
static inline void AppendSurfaceEntry(FixedArr<SurfEntry, 32>& entries, SurfBody* body, const SurfEntry* const& state) {
    SurfEntry* p = &entries.data[entries.count++];
    p->obj = body;
    p->surf = state->surf;
    p->mode = state->mode;
}

namespace {

// Changes the surface of every body in a group after "delay" seconds, and back after "length".
class SurfaceChange_ASE : public ActionSequenceEvent, public ISurfaceListener {
public:
    virtual int Load(ValueNode* node) {
        delay = node->GetFloat("delay", 0.0f);
        length = node->GetFloat("length");
        groupId = node->GetIntValue("group_id");
        surftype = GetSurfaceTypeId(node->GetValue("surftype"));
        AddCarListener(this);
        state = 1;
        start = 0.0f;
        return 1;
    }
    virtual void Unload(void) { RemoveCarListener(this); }
    virtual const char* Name(void) { return "SurfaceChange_ASE"; }
    virtual int State(void) { return state; }
    virtual int IsTrigger(void) { return 0; }
    virtual int Begin(int reverse) {
        state = 2;
        phase = 0;
        start = gPhysicsTime;
        return 0;
    }
    virtual void Update(void) {
        if (state == 2) {
            f32 now = gPhysicsTime;
            if (!phase) {
                if (now - start > delay) {
                    for (int i = 0; i < entries.count; i++) {
                        SurfEntry* entry = entries.At(i);
                        entry->obj->SetSurface(surftype);
                        entry->obj->SetMode(entry->mode);
                    }
                    phase = 1;
                }
            } else if (now - start - delay > length) {
                for (int i = 0; i < entries.count; i++) {
                    SurfEntry* entry = entries.At(i);
                    entry->obj->SetSurface(entry->surf);
                    entry->obj->SetMode(-1);
                }
                state = 1;
            }
        }
    }
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void) {
        state = 1;
        for (int i = 0; i < entries.count; i++) {
            entries.data[i].obj->SetMode(-1);
        }
    }
    virtual void Added(SurfBody* body);
    virtual void Removed(SurfBody* body);
    virtual void Changed(void) {}

    s32 groupId;                      // offset 0x8
    f32 delay;                        // offset 0xC
    f32 start;                        // offset 0x10
    f32 length;                       // offset 0x14
    s32 state;                        // offset 0x18
    s32 surftype;                     // offset 0x1C
    s32 phase;                        // offset 0x20
    FixedArr<SurfEntry, 32> entries;  // offset 0x24
};

inline void SurfaceChange_ASE::Removed(SurfBody* body) {
    for (int i = 0; i < entries.Count(); i++) {
        if (entries.data[i].obj == body) {
            entries.RemoveAt(i);
        }
    }
}
// PROVISIONAL: descriptor-result and saved-state input ownership are inferred.
inline void SurfaceChange_ASE::Added(SurfBody* body) {
    ValueNode* node = body->Desc();
    if (!node) { return; }
    s32 group = node->GetInt("group_id", -1);
    if (group == groupId) {
        // Only surf/mode are saved-state inputs; insertion supplies the body.
        SurfEntry entry;
        entry.surf = body->Surface();
        entry.mode = body->Mode();
        AppendSurfaceEntry(entries, body, &entry);
        body->SetMode(-1);
    }
}

}  // namespace

namespace {

// Switches a named ring set on after "delay" seconds, and off again after "length" (if not negative).
class RingMaster_ASE : public ActionSequenceEvent {
public:
    RingMaster_ASE(void);
    virtual ~RingMaster_ASE(void);
    virtual int Load(ValueNode* node);
    virtual void Unload(void);
    virtual const char* Name(void);
    virtual int State(void);
    virtual int IsTrigger(void) { return length < 0.0f; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    void Activate(void);

    s32 state;        // offset 0x4
    char name[0x20];  // offset 0x8
    f32 delay;        // offset 0x28
    f32 start;        // offset 0x2C
    f32 length;       // offset 0x30
    u8 active;        // offset 0x34
    Sound3D* snd;     // offset 0x38
};

}  // namespace

namespace {

// An event that waits "delay" seconds and then runs for "length" seconds, with hooks for each stage.
class TimedEvent_ASE : public ActionSequenceEvent {
public:
    TimedEvent_ASE(void) { state = 0; }
    virtual int Load(ValueNode* node) {
        state = 1;
        start = 0.0f;
        delay = node->GetFloat("delay", 0.0f);
        length = node->GetFloat("length", 5.0f);
        return 1;
    }
    virtual int State(void) { return state; }
    virtual int Begin(int reverse) {
        if (state == 1) {
            state = 2;
            start = gPhysicsTime;
            OnStart();
            return 1;
        }
        return 0;
    }
    virtual void Update(void) {
        if (state == 2) {
            f32 start_delay = delay;
            f32 t = gPhysicsTime - start;
            if (t < start_delay) {
                OnWait();
            } else if (t < start_delay + length) {
                OnUpdate(t - start_delay);
            } else {
                OnEnd();
                state = 3;
            }
        }
    }
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }
    virtual void OnStart(void) {}
    virtual void OnWait(void) {}
    virtual void OnUpdate(f32 t) {}
    virtual void OnEnd(void) {}

    s32 state;   // offset 0x4
    f32 delay;   // offset 0x8
    f32 length;  // offset 0xC
    f32 start;   // offset 0x10
};

}  // namespace


namespace {

// Flashes lightning every "interval" seconds while running.
class Lightning_ASE : public TimedEvent_ASE {
public:
    virtual int Load(ValueNode* node) {
        interval = node->GetFloat("interval", 999.0f);
        return TimedEvent_ASE::Load(node);
    }
    virtual void OnStart(void) { last = -1; }
    virtual void OnWait(void) {}
    virtual void OnUpdate(f32 t) {
        int n = Round(t / interval);
        if (n != last) {
            ForceLightning();
            last = n;
        }
    }
    virtual void OnEnd(void) {}
    virtual const char* Name(void) { return "LightningASE"; }

    f32 interval;  // offset 0x14
    s32 last;      // offset 0x18
};

}  // namespace

namespace {

// Starts another action sequence (by name) after "delay" seconds.
class Trigger_ASE : public ActionSequenceEvent {
public:
    Trigger_ASE(void) { state = 0; }
    virtual ~Trigger_ASE(void) { state = 0; }
    virtual int Load(ValueNode* node) {
        SafeStrCopy(seq, node->GetString("actseq", ""), 0x14);
        if (!seq[0]) {
            DebugPrint("TriggerActionSequenceEvent: no actseq value found");
            return 0;
        }
        delay = node->GetFloat("delay", 0.0f);
        start = 0.0f;
        state = 1;
        return 1;
    }
    virtual const char* Name(void) { return "Trigger_ASE"; }
    virtual int State(void) { return state; }
    virtual int Begin(int reverse) {
        if (state == 1) {
            state = 2;
            start = gPhysicsTime;
            return 1;
        }
        return 0;
    }
    virtual void Update(void) {
        if (state == 2 && gPhysicsTime - start >= delay) {
            ActionSequence* sequence = LoadActionSequence(seq);
            if (!sequence) {
                DebugPrint("TriggerActionSequenceEvent: no action sequence found with name %s", seq);
            } else {
                ValV3 zero(0.0f, 0.0f, 0.0f);
                StartActionSequenceWithRumble(sequence, 1, 0, &zero);
            }
            state = 3;
        }
    }
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }

    s32 state;        // offset 0x4
    char seq[0x14];   // offset 0x8
    f32 delay;        // offset 0x1C
    f32 start;        // offset 0x20
};

}  // namespace

Obstacle_ASE::Obstacle_ASE(void) : state(0) {}

Obstacle_ASE::~Obstacle_ASE(void) {
    if (state) {
        state = 0;
        RemoveRaceListener(this);
        groupId = -1;
    }
}

int Obstacle_ASE::Load(ValueNode* node) {
    int ok = 0;
    ObstacleEffect* effect;
    int i;
    groupId = node->GetInt("group_id", -1);
    if (groupId >= 0) {
        for (i = 0; i < 4; i++) {
            char key[0x14];
            SafeSprintf(key, 0x14, "effect_id_%d", i);
            if (node->Has(key)) {
                effect = &effects.data[effects.count++];
                effect->id = node->GetIntValue(key);
                SafeSprintf(key, 0x14, "effect_min_v_%d", i);
                f32 min_speed = node->GetFloat(key, 0.0f);
                effect->minV2 = min_speed * min_speed;
            }
        }
        speed1 = node->GetFloat("speed1", 0.0f);
        speed2 = node->GetFloat("speed2", speed1);
        dir1.Set((node)->GetVec3Or("dir1", ValV3(0.0f, 0.0f, 0.0f)));
        dir2.Set((node)->GetVec3Or("dir2", dir1));
        throwPt.Set((node)->GetVec3Or("throw_pt", ValV3(0.0f, 0.0f, 0.0f)));
        resetTimeout = (int)(59.94f * node->GetFloat("reset_timeout", -1.0f));
        AddRaceListener(this);
        state = 1;
        ok = 1;
    } else {
        DebugPrint("ObstacleActionSequenceEvent: required value \"group_id\" was negative or not present");
    }
    return ok;
}


int Obstacle_ASE::Begin(int reverse) {
    if (state == 1) {
        for (int i = 0; i < bodies.count; i++) {
            f32 speed_fraction = GetRandomFloatInRange(4, 0.0f, 1.0f);
            f32 direction_fraction = GetRandomFloatInRange(4, 0.0f, 1.0f);
            ValV3 dir;
            dir.Set(Lerp(dir1.x, dir2.x, direction_fraction), Lerp(dir1.y, dir2.y, direction_fraction), Lerp(dir1.z, dir2.z, direction_fraction));
            f32 speed = Lerp(speed1, speed2, speed_fraction);
            ValV3 vel(0.0f, 0.0f, 0.0f);
            if (FAbs(PSVECDotProduct(&dir, &dir)) <= __float_epsilon[0] ||
                FAbs(speed) <= __float_epsilon[0]) {
                bodies.data[i]->SetActive(1);
            } else {
                PSVECNormalize(&dir, &dir);
                vel.x = dir.x * speed;
                vel.y = dir.y * speed;
                vel.z = dir.z * speed;
                bodies.data[i]->Throw((const f32*)&vel, (const f32*)&throwPt);
            }
        }
        if (resetTimeout > 0) {
            state = 2;
            startFrame = gPhysicsFrame;
        } else {
            state = 3;
        }
        return 1;
    }
    return 0;
}

void Obstacle_ASE::Update(void) {
    if (state == 2 && gPhysicsFrame - startFrame >= resetTimeout) {
        for (int i = 0; i < bodies.count; i++) {
            bodies.data[i]->Respawn();
        }
        state = 3;
    }
}

void Obstacle_ASE::Hit(Body* body, const ValV3* pos) {
    if (effects.count > 0 && Matches(body)) {
        HitMsg message;
        message.pos = *pos;
        message.vel = *(ValV3*)body->Vel();
        message.surf = body->Surface();
        f32 speed_sq = PSVECDotProduct(&message.vel, &message.vel);
        for (int i = 0; i < effects.count; i++) {
            ObstacleEffect* e = &effects.data[i];
            if (speed_sq < e->minV2) {
                return;
            }
            message.effect = e->id;
            AppendPhysMsg(10, &message, 0x20);
        }
    }
}



CameraShake_ASE::CameraShake_ASE(void) : state(0) { bound = 0; }

CameraShake_ASE::~CameraShake_ASE(void) {
    state = 0;
    if (bound) {
        MemFreeType1(bound);
    }
}

int CameraShake_ASE::Load(ValueNode* node) {
    if (!node->Has("length")) {
        DebugPrint("CameraShakeActionSequenceEvent: required value \"length\" is missing");
        return 0;
    }
    f32 len = node->GetFloat("length");
    if (len < 0.0f) {
        DebugPrint("CameraShakeActionSequenceEvent: value \"length\" should be non-negative, is %f", len);
        return 0;
    }
    length = (int)(59.94f * len);
    delay = (int)(59.94f * node->GetFloat("delay", 0.0f));
    if (!node->Has("amount")) {
        DebugPrint("CameraShakeActionSequenceEvent: required value \"amount\" is missing");
        return 0;
    }
    amount = node->GetFloat("amount", 0.5f);
    if (amount < 0.0f) {
        DebugPrint("CameraShakeActionSequenceEvent: value \"amount\" should be non-negative, is %f", amount);
        return 0;
    }
    bound = 0;
    ValueNode* bound_node = node->FindChild("bound");
    if (bound_node) {
        bound = ParseBoundPoints(bound_node);
    }
    runSolo = node->GetBool("run_solo", 0);
    state = 1;
    return 1;
}

const char* CameraShake_ASE::Name(void) { return "CameraShake_ASE"; }

int CameraShake_ASE::State(void) { return state; }

int CameraShake_ASE::Begin(int reverse) {
    if (state == 1) {
        startFrame = gPhysicsFrame;
        state = 2;
        return 1;
    }
    return 0;
}

void CameraShake_ASE::Update(void) {
    if (state == 2) {
        if (gPhysicsFrame - startFrame >= delay) {
            u8* car;
            for (int i = 0; (car = GetRaceCarRec(i)) != 0; i++) {
                if (!bound || IsCarInBound(car, bound)) {
                    SetCameraShake(car, amount);
                }
            }
        }
        if (gPhysicsFrame - startFrame >= delay + length) {
            state = 3;
        }
    }
}

void CameraShake_ASE::Stop(void) {
    if (state) {
        state = 1;
    }
}


TrackEffect_ASE::TrackEffect_ASE(void) : state(0) {}

TrackEffect_ASE::~TrackEffect_ASE(void) { state = 0; }

int TrackEffect_ASE::Load(ValueNode* node) {
    f32 len = node->GetFloat("length", 0.0f);
    f32 dly = node->GetFloat("delay", 0.0f);
    length = (int)(59.94f * len);
    delay = (int)(59.94f * dly);
    loc.Set(node->GetVec3("loc"));
    v.Set(node->GetVec3("v"));
    effectId = node->GetIntValue("effect_id");
    runSolo = node->GetBool("run_solo", 0);
    state = 1;
    return 1;
}

const char* TrackEffect_ASE::Name(void) { return "TrackEffect_ASE"; }

int TrackEffect_ASE::State(void) { return state; }

int TrackEffect_ASE::Begin(int reverse) {
    if (state == 1) {
        startFrame = gPhysicsFrame;
        state = 2;
        return 1;
    }
    return 0;
}

void TrackEffect_ASE::Update(void) {
    int elapsed = gPhysicsFrame - (startFrame + delay);
    if (state == 2 && elapsed > 0) {
        HitMsg message;
        message.pos = loc;
        message.vel = v;
        ResetGroundHint(&message.surf);
        message.effect = effectId;
        AppendPhysMsg(10, &message, 0x20);
        if (elapsed >= length) {
            state = 3;
        }
    }
}

void TrackEffect_ASE::Stop(void) {
    if (state) {
        state = 1;
    }
}



SoundEffect_ASE::SoundEffect_ASE(void) : state(0) {}

SoundEffect_ASE::~SoundEffect_ASE(void) { state = 0; }

int SoundEffect_ASE::Load(ValueNode* node) {
    f32 len = node->GetFloat("length", 0.0f);
    f32 dly = node->GetFloat("delay", 0.0f);
    length = (int)(59.94f * len);
    delay = (int)(59.94f * dly);
    loc.Set(node->GetVec3("loc"));
    runSolo = node->GetBool("run_solo", 0);
    looped = node->GetBool("looped", 1);
    forceMaxVol = node->GetBool("force_max_vol", 1);
    const char* name = node->GetString("sfx_name", 0);
    if (!name) {
        DebugPrint("SoundEffect_ASE: missing required field \"sfx_name\"!");
        return 0;
    }
    v.Set((node)->GetVec3Or("v", ValV3(0.0f, 0.0f, 0.0f)));
    if (node->GetBool("is_3d", 0)) {
        Sound3D* sound = Create3DSound(name, 5, &v, &loc);
        snd = sound;
        if (sound) {
            sound->radius = node->GetFloat("near_distance", 50.0f);
        }
    } else {
        snd = CreateSound2D(name, 1);
    }
    if (!snd) {
        DebugPrint("SoundEffect_ASE: couldn't find sfx file %s", name);
        return 0;
    }
    state = 1;
    return 1;
}

void SoundEffect_ASE::Unload(void) {
    if (snd) {
        delete snd;
    }
    snd = 0;
}

const char* SoundEffect_ASE::Name(void) { return "SoundEffect_ASE"; }

int SoundEffect_ASE::State(void) { return state; }

int SoundEffect_ASE::Begin(int reverse) {
    if (state == 1) {
        startFrame = gPhysicsFrame;
        state = 2;
        return 1;
    }
    return 0;
}

void SoundEffect_ASE::Update(void) {
    int elapsed = gPhysicsFrame - (startFrame + delay);
    if (state == 2 && elapsed > 0) {
        if (forceMaxVol) {
            snd->SetVolume(1.0f);
        }
        if (looped) {
            snd->PlayLoop();
            if (elapsed >= length) {
                state = 3;
                snd->Stop();
            }
        } else {
            snd->Play();
            state = 3;
        }
    }
}

void SoundEffect_ASE::Stop(void) {
    if (snd && snd->playing) {
        snd->Stop();
    }
    if (state) {
        state = 1;
    }
}


Text_ASE::Text_ASE(void) : state(0) {}

Text_ASE::~Text_ASE(void) { state = 0; }

int Text_ASE::Load(ValueNode* node) {
    length = node->GetFloat("length", 5.0f);
    SafeStrCopy(title, node->GetString("title", ""), 0x40);
    SafeStrCopy(text, node->GetString("text", ""), 0x40);
    state = 1;
    return 1;
}

const char* Text_ASE::Name(void) { return "Text_ASE"; }

int Text_ASE::State(void) { return state; }

int Text_ASE::Begin(int reverse) {
    if (state == 1) {
        gActionText.duration = length;
        const f32 start = gPhysicsTime;
        gActionText.start = start;
        SafeStrCopy(gActionText.title, title, 0x40);
        SafeStrCopy(gActionText.text, text, 0x40);
        state = 3;
        return 1;
    }
    return 0;
}

void Text_ASE::Stop(void) {
    if (state) {
        state = 1;
    }
}



void RingMaster_ASE::Activate(void) {
    if (!active) {
        if (ActivateRingSetByName(name)) {
            snd->Play();
        }
        active = 1;
    }
}

RingMaster_ASE::RingMaster_ASE(void) : state(0) {}

RingMaster_ASE::~RingMaster_ASE(void) { state = 0; }

int RingMaster_ASE::Load(ValueNode* node) {
    if (!node->Has("name")) {
        DebugPrint("RingMasterActionSequenceEvent: required value \"name\" is missing");
        return 0;
    }
    SafeStrCopy(name, node->GetValue("name"), 0x1E);
    delay = node->GetFloat("delay", 0.0f);
    length = node->GetFloat("length", -1.0f);
    state = 1;
    start = 0.0f;
    active = 0;
    snd = CreateSound2D("ringon.sfx", 1);
    return 1;
}

void RingMaster_ASE::Unload(void) {
    if (snd) {
        delete snd;
    }
    snd = 0;
}

const char* RingMaster_ASE::Name(void) { return "RingMaster_ASE"; }

int RingMaster_ASE::State(void) { return state; }

int RingMaster_ASE::Begin(int reverse) {
    if (state == 1) {
        state = 2;
        start = gPhysicsTime;
        return 1;
    }
    return 0;
}

void RingMaster_ASE::Update(void) {
    if (state == 2) {
        if (length < 0.0f) {
            Activate();
            state = 3;
        } else {
            f32 now = gPhysicsTime;
            f32 on = start + delay;
            if (length + on < now) {
                FindAndDisableRingSet(name);
                state = 3;
            } else if (on < now) {
                Activate();
            }
        }
    }
}

void RingMaster_ASE::Stop(void) {
    FindAndDisableRingSet(name);
    state = 1;
    if (snd && snd->playing) {
        snd->Stop();
    }
    active = 0;
}

extern "C" ActionSequenceEvent* CreateActionSequenceEvent(ValueNode* node) {
    const char* type = node->GetValue("type");
    ActionSequenceEvent* event = 0;
    if (strcasecmp(type, "obstacle") == 0) {
        event = new ("Obstacle_ASE") Obstacle_ASE;
    } else if (strcasecmp(type, "world_morph") == 0) {
        event = new ("WorldMorph_ASE") WorldMorph_ASE;
    } else if (strcasecmp(type, "phys_path") == 0) {
        event = new ("PhysPath_ASE") PhysPath_ASE;
    } else if (strcasecmp(type, "camera_shake") == 0) {
        event = new ("CameraShake_ASE") CameraShake_ASE;
    } else if (strcasecmp(type, "track_effect") == 0) {
        event = new ("TrackEffect_ASE") TrackEffect_ASE;
    } else if (strcasecmp(type, "sound_effect") == 0) {
        event = new ("SoundEffect_ASE") SoundEffect_ASE;
    } else if (strcasecmp(type, "text") == 0) {
        event = new ("Text_ASE") Text_ASE;
    } else if (strcasecmp(type, "surfchange") == 0) {
        event = new ("SurfChange_ASE") SurfaceChange_ASE;
    } else if (strcasecmp(type, "embedded_effect") == 0) {
        event = new ("EmbeddedEffect_ASE") EmbeddedTrackEffect_ASE;
    } else if (strcasecmp(type, "ring_set") == 0) {
        event = new ("RingMaster_ASE") RingMaster_ASE;
    } else if (strcasecmp(type, "trigger") == 0) {
        event = new ("Trigger_ASE") Trigger_ASE;
    } else if (strcasecmp(type, "lightning") == 0) {
        event = new ("Lightning_ASE") Lightning_ASE;
    }
    if (event) {
        if (event->Load(node)) {
            return event;
        }
        delete event;
    }
    return 0;
}

// Debug console command (stripped from the game): restarts every sequence, or starts one by name.
extern "C" void ActionSequenceCommand(const char* name) {
    if (!name) {
        DebugPrint("actseqs resetting");
        ResetActionSequences();
        return;
    }
    ActionSequence* sequence = FindActionSequenceByName(name);
    if (!sequence) {
        DebugPrint("actseq is unknown; known sequences listed below");
        for (int i = 0; i < gActionSequences.count; i++) {
            DebugPrint(gActionSequences.data[i]->name);  // no "%s": retail .sdata has no third "%s" (this function is stripped)
        }
    } else {
        DebugPrint("starting actseq %s", name);
        StartActionSequence(sequence, 1);
    }
}
