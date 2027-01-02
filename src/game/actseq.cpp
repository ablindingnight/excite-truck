// Action sequences run scripted track events. A "?" bubble or another sequence can start a ready sequence.
// The game loads the race event's action file if specified. No course supplies the common actseq.val.
// A sequence holds up to 64 events. They can change terrain, move objects along paths, shake the camera,
// play sounds, show track or embedded effects, activate rings, trigger another sequence or call lightning.
// On the first update that finds no events still running, the sequence becomes ready again if set to repeat.
// Otherwise it stays finished. Only ready sequences go on hold when the highest current player lap is outside
// the allowed range. They become ready when that lap is in range. Sequences share one rumble sound.
// Unused: sequences could run backwards, but every start asks for forward play. Scripts could also throw
// obstacles, change surfaces or show a shared title and message. No shipped script requests those events.
// Main type: ActionSequence, with one *_ASE class per event kind.
// Talks to: phystask, betarace, mgroup, ring, sound, valtable.
#include "game/actseq.h"
#include "game/arenabnd.h"
#include "game/ring.h"
#include "game/bound.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/pathman.h"
#include "game/mgroup.h"
#include "game/cartypes.h"
#include "game/cammgr.h"
#include "game/carbody.h"
#include "game/partemit.h"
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
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/nearzero.h"
#include "game/dashhelper.h"
#include "game/weather.h"
#include "game/vec3_inl.h"





// Unit-local vector with constructors (port ODR: the SDK and other units define a different Vec).
// A ValVec3 with constructors: the dir2 default copies dir1 as its base vector (aids cleanup 2026-11-30).


class Body;
class SurfBody;

// Told when surface-changing bodies appear or disappear.
#include "game/carlisten.h"
// A thrown or knocked object on the track.
#include "game/body.h"
#include "game/clamp01.h"
#include "game/pathmover.h"
#include "game/gamemode.h"
#include "game/round.h"
#include "game/physmsg.h"

// Told when pickup bodies appear, disappear or are hit.


class ActionSequenceEvent {
public:
    // Virtual cleanup runs for failed factory loads as well as events removed from a sequence. The base body is empty.
    virtual ~ActionSequenceEvent(void) {}
    virtual int Load(ValueNode* t) = 0;            // 0x0C
    // Empty before deletion. Sound and ring events override it, as does the surface change event absent from US data.
    virtual void Unload(void) {}                   // 0x10
    virtual const char* Name(void) = 0;            // 0x14
    virtual int State(void) = 0;                   // 0x18
    // By default an event can start in the first pass and its success can enable the trigger pass.
    virtual int IsTrigger(void) { return 0; }      // 0x1C
    // Declines the ground layer IDs so the search continues. Only world morph events supply a match test.
    virtual int Handles(const int* ids, int n) { return 0; }  // 0x20
    virtual int Begin(int reverse) = 0;            // 0x24
    // Leaves event state alone during the race setup reset. Path events override this to create their movers.
    virtual void Reset(void) {}                    // 0x28
    virtual void Update(void) = 0;                 // 0x2C
    virtual void Rearm(void) = 0;                  // 0x30
    virtual void Stop(void) = 0;                   // 0x34
};

ActionSequenceEvent* CreateActionSequenceEvent(ValueNode* node);  // event factory

class ActionSequence {
public:
    ActionSequence(void);
    virtual ~ActionSequence(void);
    int Load(ValueNode* node);
    void Unload(void);
    void Reset(void);
    int Handles(const int* ids, int n);
    void Start(int forward_direction);
    // Starts a ready sequence with forward set, so both passes supply zero for the events' reverse argument.
    void StartForward(void) { Start(1); }
    // Would pass reverse to each event by starting with forward clear. All game start requests select forward.
    void StartReverse(void) { Start(0); }
    void Update(void);
    void Stop(void);

    s32 state;            // offset 0x4: 0 unloaded, 1 ready, 2 running, 3 done, 4 off lap
    char name[0x14];      // offset 0x8
    // "reset_time" from the table, default 10; betarace pickups take their respawn time from it.
    f32 resetTime;        // offset 0x1C
    // With no event running at the start of a state 2 update, auto_reset rearms events and selects 1 instead of 3.
    u8 autoReset;         // offset 0x20
    // Pickups count down with trigger_resets on or outside the lap window. All US lap-limited sequences leave it on.
    u8 triggerResets;     // offset 0x21
    // "has_rumble" defaults on. A rumble request then adds 3 s even if Start cannot begin the sequence.
    u8 hasRumble;         // offset 0x22
    // "first_active_lap" defaults to -1 (off). A lower valid lead player lap moves only a ready sequence from 1 to 4.
    s32 firstLap;         // offset 0x24
    // "last_active_lap" defaults to -1 (off). Above it the highest player lap moves a ready sequence to 4.
    s32 lastLap;          // offset 0x28
    // Start passes reverse to Begin for zero. All game callers request forward motion.
    u8 forward;           // offset 0x2C
    // Events from the "event" sub-tables, room for 64; a loaded sequence's destructor deletes them.
    FixedSimpleArray<ActionSequenceEvent*, 64> events;  // offset 0x30
};

// Unit-local (port ODR: other units define a different Rumble).
namespace {
struct Rumble {
    // The shared "rumble.sfx" 3D sound, radius 100: made in InitializeRumbleSound, deleted at shutdown.
    Sound3D* snd;  // offset 0x0
    // Each request adds 3 seconds. With a sound, Update counts down and fades it over the last second.
    f32 time;      // offset 0x4
    // Velocity given to the 3D sound by address; nothing writes it, so it stays zero.
    ValV3 vel;       // offset 0x8
    // Where the sound plays: each rumble start copies a position in, StopActionSequencesAndRumble zeroes it.
    ValVec3 pos;     // offset 0x14
};
}  // namespace

struct ASText {
    // Starts action text at -999.0f with zero duration, outside the draw window at physics time zero.
    ASText(void) {
        start = -999.0f;
        duration = 0.0f;
    }
    void Draw(void);
    // Unused in US data. No text event replaces the initial -999 with the physics time of Begin.
    f32 start;       // offset 0x0
    // Unused in US data. No text event sets the duration in seconds. Above 0.5 the ends fade for 0.25 each.
    f32 duration;    // offset 0x4
    // Unused in US data. No text event supplies the lines below the title, separated by ^.
    char text[0x40];   // offset 0x8
    char title[0x40];  // offset 0x48
};


Rumble gRumbleSound;
ASText gActionText;
FixedSimpleArray<ActionSequence*, 64> gActionSequences;
u8 gActionSequencesStarted;  // started

void LoadActionSequences(const char* file);
void UpdateActionSequences(void);
void UpdateRumbleSound(void);
void StopActionSequences(void);
void ClearActionSequences(void);
void ResetActionSequences(void);
ActionSequence* FindActionSequenceByName(const char* name);
void StartActionSequence(ActionSequence* s, int forward);
int HasActionSequenceRumble(ActionSequence* s);
void AddRumbleSoundTime(ActionSequence* s, const ValVec3* pos);

// Sets up the race's action sequences (InitializeRacePhysics calls it): makes the shared rumble.sfx sound, then loads
// actseq.val and the event's action_sequence_file when it names one; ShutdownActionSequences undoes it.
void InitializeRumbleSound(void) {
    gActionSequencesStarted = 1;
    gRumbleSound.snd = Create3DSound("rumble.sfx", kSndClassCrash, &gRumbleSound.vel, &gRumbleSound.pos);
    if (gRumbleSound.snd) {
        gRumbleSound.snd->radius = 100.0f;
    }
    LoadActionSequences("actseq.val");
    ValueNode* node = GetEvent(GetPhysicsRaceOpts()->event)->node;
    if (node->Has("action_sequence_file")) {
        LoadActionSequences(node->GetValue("action_sequence_file"));
    }
}

// Runs each registered sequence's event reset hooks during race setup, including creation of path movers.
void ActSeqResetAll(void) { ResetActionSequences(); }

// Updates action sequences first, then runs the rumble sound update in the same physics tick.
void UpdateActionSequencesAndRumble(void) {
    UpdateActionSequences();
    UpdateRumbleSound();
}

// Clears the rumble position and time, then stops the action sequences.
// UpdateRumbleSound stops the sound when no time remains.
void StopActionSequencesAndRumble(void) {
    gRumbleSound.pos.x = 0.0f;
    gRumbleSound.pos.y = 0.0f;
    gRumbleSound.pos.z = 0.0f;
    gRumbleSound.time = 0.0f;
    StopActionSequences();
}

// Clears the started flag, deletes the rumble sound and unloads and deletes all action sequences.
void ShutdownActionSequences(void) {
    gActionSequencesStarted = 0;
    delete gRumbleSound.snd;
    ClearActionSequences();
}

// Finds a sequence by exact name, null on a miss. Used by pickups, trigger events and action zones (none in US data).
ActionSequence* LoadActionSequence(const char* name) { return FindActionSequenceByName(name); }

// Requests a start, then adds rumble sound time if rumble is requested and the sequence has it.
void StartActionSequenceWithRumble(ActionSequence* s, int forward, int rumble, const ValVec3* pos) {
    StartActionSequence(s, forward);
    if (rumble && HasActionSequenceRumble(s)) {
        AddRumbleSoundTime(s, pos);
    }
}

f32 GetActionSequenceResetTime(ActionSequence* s);
int GetActSeqTriggerResets(ActionSequence* s);
int IsActionSequenceRunning(ActionSequence* s);
int IsActionSequenceReady(ActionSequence* s);
int IsActionSequenceOutsideActiveLaps(ActionSequence* s);
int FindActionSequenceHandle(ActionSequence* s, const int* ids, int n);

// Supplies the pickup respawn interval in seconds, using ten for a missing or unregistered sequence.
f32 ActSeqGetResetTime(ActionSequence* s) { return GetActionSequenceResetTime(s); }

// Reads the registered sequence's trigger_resets flag for the pickup timer. A missing sequence returns false.
int ActSeqTriggerResets(ActionSequence* s) { return GetActSeqTriggerResets(s); }

// Tells ThrowTracker whether the sequence is still running before it checks which throw targets remain active.
int ActSeqIsRunning(ActionSequence* s) { return IsActionSequenceRunning(s); }

// Checks readiness for the pickup timer. Until the sequence is ready, Update keeps at least one frame of respawn time.
int ActSeqCanStart(ActionSequence* s) { return IsActionSequenceReady(s); }

// Tests the lap exclusion only if trigger resets are off. All US sequences with lap limits keep resets on.
int ActSeqOutsideActiveLaps(ActionSequence* s) { return IsActionSequenceOutsideActiveLaps(s); }

// Whether the sequence handles any of these ground layers; only morph events can. A match starts a throw timer.
int ActSeqFindHandle(ActionSequence* s, const int* ids, int n) { return FindActionSequenceHandle(s, ids, n); }

// Shows the title and text that Text_ASE::Begin set, until its length runs out (DrawActionText calls it): the title,
// then the text's lines split at '^' below it, in yellow; when it lasts over 0.5 s it fades in and out over 0.25 s.
inline void ASText::Draw(void) {
    f32 now = gPhysicsTime;
    if (now < start + duration) {
        f32 alpha = 1.0f;
        if (duration > 0.5f) {
            f32 elapsed = now - start;
            if (elapsed < 0.25f) {
                alpha = LerpRange(start, start + 0.25f, 0.0f, 1.0f, now);
            } else {
                f32 out = (start + duration) - 0.25f;
                if (now > out) {
                    alpha = LerpRange(out, start + duration, 1.0f, 0.0f, now);
                }
            }
        }
        u32 color = AlphaRGB(alpha, 0xFFFFFF) & ~0xFF;
        DrawFormattedString(1.2f, color, 12, 0.0f, 130.0f, "%s", title);  // top center
        char buf[0x40];
        SafeStrCopy(buf, text, 0x40);
        f32 y = 100.0f;
        char* line = buf;
        while (line && *line) {
            char* line_end = strchr(line, '^');
            if (line_end) {
                *line_end = 0;
            }
            DrawFormattedString(1.0f, color, 12, 0.0f, y, "%s", line);
            line = line_end ? line_end + 1 : NULL;
            y -= 15.0f;
        }
    }
}

// Asks the current action text to draw its timed title and message.
void DrawActionText(void) {
    gActionText.Draw();
}

// Starts at state zero until Load accepts a named sequence and marks it ready. All US sequence entries have names.
ActionSequence::ActionSequence(void) : state(0) {}

// Deletes a loaded sequence's events (state not 0); the name becomes "UNLOADED_SEQUENCE" either way.
ActionSequence::~ActionSequence(void) {
    if (state) {
        int i = events.count;
        state = 0;
        while (i-- > 0) {
            ActionSequenceEvent* event = events[i];
            events.RemoveAt(i);
            delete event;
        }
    }
    SafeStrCopy(name, "UNLOADED_SEQUENCE", 0x14);
}

// Reads an action_sequence table (fails without "name"): its "event" sub-tables via CreateActionSequenceEvent and
// the reset, rumble and lap options; sets state 1.
int ActionSequence::Load(ValueNode* node) {
    if (!node->Has("name")) {
        DebugPrint("ActionSequence: required value \"name\" is not present in the table");
        return 0;
    }
    SafeStrCopy(name, node->GetValue("name"), 0x14);  // 20 bytes including NUL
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

// Calls Unload on every event in order before the sequence is removed.
void ActionSequence::Unload(void) {
    for (int i = 0; i < events.count; i++) {
        events[i]->Unload();
    }
}

// Calls Reset on each event in order without assigning the sequence state.
void ActionSequence::Reset(void) {
    for (int i = 0; i < events.count; i++) {
        events[i]->Reset();
    }
}

// FindActionSequenceHandle checks whether any event in this sequence
// handles an ID in ids[0..n-1].
int ActionSequence::Handles(const int* ids, int n) {
    for (int i = 0; i < events.count; i++) {
        if (events[i]->Handles(ids, n)) {
            return 1;
        }
    }
    return 0;
}

// Dispatches a registered forward request to StartForward. The sequence itself checks readiness.
void ActSeqStartForward(ActionSequence* s) { s->StartForward(); }

// Forwards the registry's zero-direction branch to StartReverse. No game caller requests that direction.
void ActSeqStartReverse(ActionSequence* s) { s->StartReverse(); }

// Steps running events for UpdateActionSequences. Outside a run, the highest
// player lap can enable or disable the sequence.
void ActionSequence::Update(void) {
    // Update state 2 events. Rearm (autoReset) or finish only if none were running when checked.
    if (state == 2) {
        int busy = 0;
        for (int i = 0; i < events.count; i++) {
            ActionSequenceEvent* event = events[i];
            if (event->State() == 2) {
                busy = 1;
                event->Update();
                event->State();
            }
        }
        if (!busy) {
            if (autoReset) {
                for (int i = 0; i < events.count; i++) {
                    events[i]->Rearm();
                }
                state = 1;
            } else {
                state = 3;
            }
        }
    } else {
        // Otherwise, once a player lap is known: state 1 goes to 4 outside [firstLap, lastLap] and 4 back to 1
        // inside it (a negative bound is no bound).
        int lap = -1;
        for (int i = 0; i < GetRacerCount(); i++) {
            if (GetRaceCarRec(i)->def.type == kCarPlayer) {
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

// StopActionSequences stops every event in a loaded sequence and
// returns it to state 1; does nothing in state 0.
void ActionSequence::Stop(void) {
    if (state) {
        for (int i = 0; i < events.count; i++) {
            events[i]->Stop();
        }
        state = 1;
    }
}

// In state 1: begins the non-trigger events (reversed when forward_direction is 0), then the trigger events if any
// of those began, and sets state 2 either way.
void ActionSequence::Start(int forward_direction) {
    if (state == 1) {
        forward = forward_direction;
        int reverse = forward == 0;
        int started = 0;
        for (int i = 0; i < events.count; i++) {
            ActionSequenceEvent* event = events[i];
            if (!event->IsTrigger() && event->Begin(reverse)) {
                started = 1;
            }
        }
        if (started) {
            for (int i = 0; i < events.count; i++) {
                ActionSequenceEvent* event = events[i];
                if (event->IsTrigger()) {
                    event->Begin(reverse);
                }
            }
        }
        state = 2;
    }
}

// Replaces the shared rumble sound position and adds three seconds to the remaining time.
void AddRumbleSoundTime(ActionSequence* s, const ValVec3* pos) {
    gRumbleSound.pos = *pos;
    gRumbleSound.time += 3.0f;
}

// Counts the rumble sound's time down by one frame (1 / 59.94 s) while it is above 0, setting the volume to the
// smaller of 1 and the time and keeping the sound looping; when the time has run out, stops it. Does nothing without
// a sound.
void UpdateRumbleSound(void) {
    Sound3D* sound = gRumbleSound.snd;
    if (!sound) {
        return;
    }
    if (gRumbleSound.time > 0.0f) {
        gRumbleSound.time -= kFrameTime;
        gRumbleSound.snd->SetVolume(MinF(1.0f, gRumbleSound.time));
        gRumbleSound.snd->PlayLoop();
    } else {
        sound->Stop();
    }
}

// Loads file's "action_sequence" tables into gActionSequences, dropping any that fail (InitializeRumbleSound calls it).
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

// Visits every registered action sequence in order and lets each one check whether to update its events.
void UpdateActionSequences(void) {
    for (int i = 0; i < gActionSequences.count; i++) {
        gActionSequences[i]->Update();
    }
}

// Calls Stop on every action sequence in order and leaves the sequences registered.
void StopActionSequences(void) {
    for (int i = 0; i < gActionSequences.count; i++) {
        gActionSequences[i]->Stop();
    }
}

// Shuts down sequences from the end of the list. Each sequence
// unloads its events before leaving the list and being deleted.
void ClearActionSequences(void) {
    int i = gActionSequences.count;
    while (i-- > 0) {
        ActionSequence* sequence = gActionSequences[i];
        sequence->Unload();
        gActionSequences.RemoveAt(i);
        delete sequence;
    }
}

// Resets the events of every registered action sequence in list order.
void ResetActionSequences(void) {
    for (int i = 0; i < gActionSequences.count; i++) {
        gActionSequences[i]->Reset();
    }
}

// Returns the first loaded sequence whose name is exactly name (strcmp, case counts), or NULL.
ActionSequence* FindActionSequenceByName(const char* name) {
    int n = gActionSequences.count;
    for (int i = 0; i < n; i++) {
        ActionSequence* sequence = gActionSequences.data[i];
        if (strcmp(sequence->name, name) == 0) {
            return sequence;
        }
    }
    return NULL;
}


// Returns s's reset_time, or 10 when s is NULL or not in gActionSequences (betarace's pickups set respawn from it).
f32 GetActionSequenceResetTime(ActionSequence* s) {
    if (!s) {
        return 10.0f;
    }
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences[i] == s) {
            return s->resetTime;
        }
    }
    return 10.0f;
}

// Returns s's trigger_resets, or 0 when s is NULL or not in gActionSequences; ActSeqTriggerResets forwards to it.
int GetActSeqTriggerResets(ActionSequence* s) {
    if (!s) {
        return 0;
    }
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences[i] == s) {
            return s->triggerResets;
        }
    }
    return 0;
}

// Starts s forwards (forward not 0) or in reverse if s is in gActionSequences; Start acts only on one in state 1.
void StartActionSequence(ActionSequence* s, int forward) {
    if (!s) {
        return;
    }
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences[i] == s) {
            if (forward) {
                ActSeqStartForward(s);
            } else {
                ActSeqStartReverse(s);
            }
            return;
        }
    }
}

// Returns whether s is in gActionSequences with matching state;
// backs IsActionSequenceRunning, Ready, and OutsideActiveLaps.
int CheckActionSequenceState(ActionSequence* s, int state) {
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences[i] == s) {
            return state == s->state;
        }
    }
    return 0;
}

// Tests for registered state 2. Start sets it even when no event begins, until Update finds no busy event.
int IsActionSequenceRunning(ActionSequence* s) { return CheckActionSequenceState(s, 2); }

// Checks for registered state 1, the only state accepted by Start. An unregistered pointer fails.
int IsActionSequenceReady(ActionSequence* s) { return CheckActionSequenceState(s, 1); }

// Tests for state 4, which Update sets from the highest player lap. The US pickup path cannot see a true result.
int IsActionSequenceOutsideActiveLaps(ActionSequence* s) { return CheckActionSequenceState(s, 4); }

// ActSeqFindHandle checks whether registered sequence s handles any
// ID in ids[0..n-1]; unregistered sequences return 0.
int FindActionSequenceHandle(ActionSequence* s, const int* ids, int n) {
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences[i] == s) {
            return s->Handles(ids, n);
        }
    }
    return 0;
}

// StartActionSequenceWithRumble gets the sequence's hasRumble flag
// if the sequence is registered, or zero otherwise.
int HasActionSequenceRumble(ActionSequence* s) {
    for (int i = 0; i < gActionSequences.count; i++) {
        if (gActionSequences[i] == s) {
            return s->hasRumble;
        }
    }
    return 0;
}



struct ObstacleEffect {
    // No US obstacle event. Impulse sends this effect_id_N in a spawn message if speed passes the threshold.
    s32 id;     // offset 0x0
    f32 minV2;  // offset 0x4: squared speed needed
};

namespace {

class Obstacle_ASE : public ActionSequenceEvent, public IPickupListener {
public:
    Obstacle_ASE(void);
    virtual ~Obstacle_ASE(void);
    virtual int Load(ValueNode* node);
    // Unused event label Obstacle_ASE. The factory looks for obstacle, which no US action sequence requests.
    virtual const char* Name(void) { return "Obstacle_ASE"; }
    // Would report busy while a timed obstacle reset is pending. US sequences create no obstacle events.
    virtual int State(void) { return state; }
    // Returns a nonzero obstacle event to state 1 so it can begin again. Leaves state zero alone.
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }
    // Would return a loaded obstacle to ready without unregistering its listener. No US sequence uses this event.
    virtual void Rearm(void) { Stop(); }
    virtual void Added(Body* body);
    virtual void Removed(Body* body);
    // Ignores car hits. Effects use the impulse callback instead. No US sequence installs this obstacle listener.
    virtual void Hit(Body* unused_body, int unused_car) {}
    virtual int Begin(int reverse);
    virtual void Update(void);
    virtual void Impulse(Body* body, const RVec3* pos);

    // Accepts a body only when its descriptor names the same nonnegative
    // group. A missing group_id defaults to -1 and cannot match.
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

    // No US obstacle event. 0 unloaded, 1 ready, 2 waiting for respawn only with a positive timeout, 3 done.
    s32 state;                             // offset 0x8
    // No US obstacle event. A negative or missing group_id fails Load. Only matching bodies join.
    s32 groupId;                           // offset 0xC
    // No US obstacle event. Up to four effect IDs in key order. Impulse stops at the first unmet speed threshold.
    FixedSimpleArray<ObstacleEffect, 4> effects;   // offset 0x10
    // No US obstacle event. First direction endpoint, default zero. A near-zero squared direction only wakes the body.
    ValV3 dir1;                              // offset 0x3C
    // No US obstacle event. Second direction endpoint, default dir1. Each body gets its own random blend.
    ValV3 dir2;                              // offset 0x48
    // No US obstacle event. Push takes this point only for a nontrivial speed and direction. Defaults to zero.
    ValV3 throwPt;                           // offset 0x54
    // No US obstacle event. First speed endpoint, default zero. A near-zero speed wakes the body without a push.
    f32 speed1;                            // offset 0x60
    // No US obstacle event. Second speed endpoint, default speed1. Each body draws a separate speed fraction.
    f32 speed2;                            // offset 0x64
    // No US obstacle event. Only a positive reset_timeout converted to frames schedules a group respawn.
    s32 resetTimeout;                      // offset 0x68
    // No US obstacle event. Begin stamps this physics frame only for a positive respawn timeout.
    s32 startFrame;                        // offset 0x6C
    // No US obstacle event. Up to 64 matching bodies. Begin pushes or wakes them. Only a timed reset respawns them.
    FixedSimpleArray<Body*, 64> bodies;            // offset 0x70
};

// Drops a removed body from the launch and respawn list. No US action sequence creates the obstacle listener.
inline void Obstacle_ASE::Removed(Body* body) { bodies.Remove(body); }

// Appends the body to the obstacle list only if its descriptor matches the event's nonnegative group ID.
inline void Obstacle_ASE::Added(Body* body) {
    if (Matches(body)) {
        bodies.Push(body);
    }
}

}  // namespace



namespace {

// Moves a world morph (by index, or a named morph group) from position_1 to position_2 over "length".
class WorldMorph_ASE : public ActionSequenceEvent {
public:
    // Starts unloaded until the morph group and duration pass validation. US morphs all use group names.
    WorldMorph_ASE(void) { state = 0; }
    // Clears the event state on deletion. Only Stop performs the zero-delay reset to the first morph position.
    virtual ~WorldMorph_ASE(void) { state = 0; }
    // ActionSequence::Handles checks whether this world morph affects any
    // ID in ids[0..n-1], via CheckRegionExists when grouped or direct index match.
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
    // Reads a terrain morph for CreateActionSequenceEvent by group name or
    // index and converts the duration and delay to frames.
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
        length = (int)(kFramesPerSecond * len);
        delay = (int)(kFramesPerSecond * node->GetFloat("delay", 0.0f));
        pos1 = node->GetFloat("start_t", node->GetFloat("position_1", 0.0f));
        pos2 = node->GetFloat("end_t", node->GetFloat("position_2", 1.0f));
        state = 1;
        Stop();
        return 1;
    }
    // Unused class label for a world morph, independent of the terrain group named by the event.
    virtual const char* Name(void) { return "WorldMorph_ASE"; }
    // Reports busy through the delay and morph. The tick reaching the end sets state 3 for the next sequence scan.
    virtual int State(void) { return state; }
    // For a ready morph, Begin records the physics frame that starts the delay.
    // ActionSequence::Start passes 1 for reverse, swapping the endpoints.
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
    // Interpolates the morph from the delayed start frame. Reaching the
    // duration sets state 3 after the update for that frame.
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
    // Returns a nonzero morph event to state 1 without changing the morph position.
    virtual void Rearm(void) {
        if (state) {
            state = 1;
        }
    }
    // ActionSequence::Stop and Load reset a loaded morph to state 1,
    // calling Set(pos1) only when delay is zero.
    virtual void Stop(void) {
        if (state) {
            if (delay == 0) {
                Set(pos1);
            }
            state = 1;
        }
    }

    // Set how far the terrain has changed across the named group of regions. All 435 terrain morph events
    // name a group.
    // Unused: a morph without a group would set the amount of change for one numbered region.
    void Set(f32 t) {
        if (group) {
            SetMorphGroupPosition(group, t);
        } else {
            SetWorldMorphWeight(index, t);
        }
    }

    // All US world morphs name a group with mgroup_name. Only the unused single-index path leaves this null.
    MorphGroup* group;  // offset 0x4
    // Unused in US data. All morphs name groups and leave this at -1. A lone morph_index would need 0 through 74.
    s32 index;       // offset 0x8
    // "length" in frames: how long the morph takes once delay has passed.
    s32 length;      // offset 0xC
    // "delay" in frames between Begin and the start of the movement.
    s32 delay;       // offset 0x10
    // "start_t", else "position_1", default 0: the first end of the morph. Stop sets it if delay is 0.
    f32 pos1;        // offset 0x14
    // "end_t", else "position_2", default 1: the second end of the morph.
    f32 pos2;        // offset 0x18
    // Physics frame of Begin; Update measures delay and length from it.
    s32 startFrame;  // offset 0x1C
    // Begin starts at pos1. Only the unused reverse direction would start at pos2.
    f32 from;        // offset 0x20
    // Begin aims for pos2. Only the unused reverse direction would aim for pos1.
    f32 to;          // offset 0x24
    // 0 unloaded, 1 ready, 2 waiting or moving, 3 done. State() returns it.
    s32 state;       // offset 0x28
};

}  // namespace



namespace {

// Begin requests a respawn for each player car inside the optional kill bound. After the delay, Update starts
// the matching path group, if any, forward or backward.
class PhysPath_ASE : public ActionSequenceEvent {
public:
    // Initializes only the path event's state. Load sets the path and clears mover before the race reset creates it.
    PhysPath_ASE(void) { state = 0; }
    // Releases the path mover and the optional kill bound separately
    // when the sequence deletes this event.
    virtual ~PhysPath_ASE(void) {
        state = 0;
        if (mover) {
            delete mover;
        }
        if (killBound) {
            MemFreeType1(killBound);
        }
    }
    // CreateActionSequenceEvent loads a physics path here. A path is required.
    // The kill bound is optional and the delay is stored in frames.
    virtual int Load(ValueNode* node) {
        if (!node->Has("path")) {
            DebugPrint("PhysPathActionSequenceEvent: no \"path\" was found in the table!");
            return 0;
        }
        SafeStrCopy(path, node->GetValue("path"), 0x14);
        SafeStrCopy(object, node->GetString("object", "*"), 0x14);
        ValueNode* kill_bound_node = node->FindChild("kill_bound");
        killBound = !kill_bound_node ? 0 : ParseBoundPoints(kill_bound_node);
        delay = (int)(kFramesPerSecond * node->GetFloat("delay", 0.0f));
        dir = 0;
        mover = 0;
        state = 1;
        DebugPrint("PhysPathActionSequenceEvent: initialized with object \"%s\", path \"%s\"", object, path);
        return 1;
    }
    // Unused type label PhysPath_ASE. The mover takes its object and path names from the loaded event.
    virtual const char* Name(void) { return "PhysPath_ASE"; }
    // Reports busy until the delay expires. The event can finish while the mover is still on its path.
    virtual int State(void) { return state; }
    // Starts a physics-path sequence event for ActionSequence::Start, moving
    // from state 1 to 2 and respawning any player car inside its kill bound.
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
                        // The place passed has no effect in any mode (see carbody.h crash_place).
                        GetGameMode()->RespawnCarNearPlace(car, car_place);  // respawn the car near its race place
                    }
                    DebugPrint("Car %d was %s the kill bound.", car, inside ? "inside" : "outside");
                }
            }
            return 1;
        }
        return 0;
    }
    // If state is nonzero, creates a path group from object and path and stores the result as the mover.
    virtual void Reset(void) {
        if (state) {
            mover = CreatePathGroup(object, path);
        }
    }
    // Once the delay elapses, the path starts at +1 for direction zero
    // or -1 otherwise. The event finishes even when it has no mover.
    virtual void Update(void) {
        int elapsed = gPhysicsFrame - (startFrame + delay);
        if (state == 2 && elapsed >= 0) {
            if (mover) {
                mover->Start(dir == 0 ? 1.0f : -1.0f);
            }
            state = 3;
        }
    }
    // Returns a nonzero path event to state 1 without creating or resetting its mover.
    virtual void Rearm(void) {
        if (state) {
            state = 1;
        }
    }
    // ActionSequence::Stop resets mover when present and returns a
    // loaded event to state 1.
    virtual void Stop(void) {
        if (state) {
            if (mover) {
                mover->Reset();
            }
            state = 1;
        }
    }

    // All US path events use "*" for object. Reset collects any client with the requested path.
    char object[0x14];  // offset 0x4
    // "path" (required): the path that Reset's CreatePathGroup looks for on the clients.
    char path[0x14];    // offset 0x18
    // Path group built by Reset, NULL if no client matched: Update starts it, Stop resets it.
    PathMover* mover;   // offset 0x2C
    // "delay" in frames from Begin until the path starts.
    s32 delay;          // offset 0x30
    // Physics frame of Begin; delay counts from it.
    s32 startFrame;     // offset 0x34
    // All game starts pass direction 0 for speed +1. A nonzero direction would start the mover at -1.
    s32 dir;            // offset 0x38
    // Optional "kill_bound": Begin respawns player cars inside it (the mode's RespawnCarNearPlace; the race place it
    // passes changes no mode's respawn: carbody.h crash_place).
    Bound* killBound;    // offset 0x3C
    // 0 unloaded, 1 ready, 2 delaying, 3 done as soon as the delay expires, even without a mover.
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
    // Every US camera shake uses the trigger pass because run_solo defaults off. Another event must start first.
    virtual int IsTrigger(void) { return !runSolo; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    // Returns a loaded shake to ready on automatic reset. The next Begin records a fresh start frame.
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    // 0 unloaded, 1 ready, 2 running, 3 done. State() returns it.
    s32 state;       // offset 0x4
    // "delay" in frames from Begin until the shaking starts.
    s32 delay;       // offset 0x8
    // "length" in frames; the event ends delay + length frames after Begin.
    s32 length;      // offset 0xC
    // "amount", passed to SetCameraShake for every car that shakes. Required, not negative.
    f32 amount;      // offset 0x10
    // Unused in US data. No camera shake supplies a bound to limit the shake to cars inside it.
    Bound* bound;     // offset 0x14
    // US camera shakes leave run_solo off. Start only begins them if a non-trigger reports success.
    u8 runSolo;      // offset 0x18
    // Physics frame of Begin; delay and length are timed from it.
    s32 startFrame;  // offset 0x1C
};

}  // namespace

namespace {

// Without run_solo, this trigger needs a non-trigger event to start. Each active update after startFrame + delay
// tries to queue the position, velocity and effect id, then finishes if elapsed >= length. Even length 0 gets
// one attempt on the first update past the delay.
class TrackEffect_ASE : public ActionSequenceEvent {
public:
    TrackEffect_ASE(void);
    virtual ~TrackEffect_ASE(void);
    virtual int Load(ValueNode* node);
    virtual const char* Name(void);
    virtual int State(void);
    // US track effects inherit run_solo from the volcano template and can start in the first pass.
    virtual int IsTrigger(void) { return !runSolo; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    // Rearms a loaded track effect by restoring state 1. No spawn message is sent during this reset.
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    // 0 unloaded, 1 ready, 2 running, 3 done. State() returns it.
    s32 state;       // offset 0x4
    // US track effects use 9 seconds converted to frames after delay. Even zero would send one spawn.
    s32 length;      // offset 0x8
    // "delay" in frames; spawns are sent from the first update past it.
    s32 delay;       // offset 0xC
    // Physics frame of Begin; delay counts from it.
    s32 startFrame;  // offset 0x10
    // "loc": position put in each emitter spawn message.
    ValV3 loc;         // offset 0x14
    // "v": velocity put in each emitter spawn message.
    ValV3 v;           // offset 0x20
    // "effect_id", sent as the id of each emitter spawn message.
    s32 effectId;    // offset 0x2C
    // All US track effects inherit run_solo on. They can begin without waiting for another event to start.
    u8 runSolo;      // offset 0x30
};

}  // namespace

  // embedded effect id

namespace {

// Each active update after startFrame + delay tries to queue the embedded effect id for matching emitters.
// The event finishes after that attempt if elapsed >= length, so length 0 still gets one attempt.
class EmbeddedTrackEffect_ASE : public ActionSequenceEvent {
public:
    // Sets only the initial state to zero. The factory deletes the event in this state if the effect lookup fails.
    EmbeddedTrackEffect_ASE(void) { state = 0; }
    // Clears the event state on deletion. The embedded effect is referenced by ID and has no local cleanup.
    virtual ~EmbeddedTrackEffect_ASE(void) { state = 0; }
    // The embedded effect loader converts length and delay from seconds to frames.
    // A valid effect ID puts the event in state 1.
    virtual int Load(ValueNode* node) {
        f32 len = node->GetFloat("length", 0.0f);
        f32 dly = node->GetFloat("delay", 0.0f);
        length = (int)(kFramesPerSecond * len);
        delay = (int)(kFramesPerSecond * dly);
        effect = FindEmbeddedEffectId(node->GetValue("effect"));
        if (effect < 0) {
            return 0;
        }
        state = 1;
        return 1;
    }
    // Unused class label for the embedded event. The effect lookup uses the table's effect value.
    virtual const char* Name(void) { return "EmbeddedTrackEffect_ASE"; }
    // Reports busy during the delay and emission. The final message goes out before the event switches to state 3.
    virtual int State(void) { return state; }
    // ActionSequence::Start begins a ready embedded effect, recording
    // gPhysicsFrame and entering state 2 while ignoring reverse.
    virtual int Begin(int reverse) {
        if (state == 1) {
            startFrame = gPhysicsFrame;
            state = 2;
            return 1;
        }
        return 0;
    }
    // Sends the effect ID on each update after the delay frame.
    // The last update sends it before marking the event complete.
    virtual void Update(void) {
        int elapsed = gPhysicsFrame - (startFrame + delay);
        if (state == 2 && elapsed > 0) {
            s32 effect_id = effect;
            AppendPhysMsg(kPhysMsgEmitterFx, &effect_id, 4);
            if (elapsed >= length) {
                state = 3;
            }
        }
    }
    // When an auto-reset sequence goes idle, returns the loaded effect to ready without changing its ID.
    virtual void Rearm(void) { Stop(); }
    // Returns a nonzero embedded effect to state 1 so Update stops queuing emitter messages.
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }

    // 0 unloaded, 1 ready, 2 running, 3 done. State() returns it.
    s32 state;       // offset 0x4
    // Length in frames after delay. The first update past delay sends even at length zero, then checks for completion.
    s32 length;      // offset 0x8
    // "delay" in frames; the effect messages are sent from the first update past it.
    s32 delay;       // offset 0xC
    // Physics frame of Begin; delay counts from it.
    s32 startFrame;  // offset 0x10
    // FindEmbeddedEffectId of "effect", sent in the emitter effect message. Negative fails the load.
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
    // US sound events leave run_solo off and wait for another event to start before joining the trigger pass.
    virtual int IsTrigger(void) { return !runSolo; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    // Returns a nonzero sound event to state 1 without stopping playback.
    virtual void Rearm(void) {
        if (state) {
            state = 1;
        }
    }
    virtual void Stop(void);

    // 0 unloaded, 1 ready, 2 running, 3 done. State() returns it.
    s32 state;        // offset 0x4
    // "length" in frames after the delay; only a looped sound uses it.
    s32 length;       // offset 0x8
    // Delay in frames. Playback waits until the first update strictly past this delay.
    s32 delay;        // offset 0xC
    // Physics frame of Begin; delay counts from it.
    s32 startFrame;   // offset 0x10
    // US sound events leave run_solo off. Start only begins them if a non-trigger reports success.
    u8 runSolo;       // offset 0x14
    // "looped", default 1: loop until length runs out; 0 plays the sound once and finishes.
    u8 looped;        // offset 0x15
    // "force_max_vol" (default 1; US tables write force_max_volume, so it stays 1): volume 1 on each update past delay.
    u8 forceMaxVol;   // offset 0x16
    // "loc": the 3D sound is given this position by address; a 2D sound ignores it.
    ValV3 loc;          // offset 0x18
    // "v", default zero: velocity given by address to the 3D sound.
    ValV3 v;            // offset 0x24
    // Sound made from "sfx_name", 3D when "is_3d" is set, else 2D; Unload deletes it.
    GameSound* snd;   // offset 0x30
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
    // Unused in US sequences. Text would start in the first pass and could enable the trigger pass.
    virtual int IsTrigger(void) { return 0; }
    virtual int Begin(int reverse);
    // Unreached empty tick. Text Begin goes straight to done after copying the message.
    virtual void Update(void) {}
    // Unused text reset. Restores readiness without clearing the shared message or its start time.
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    // No US text event. Load goes from 0 to 1. Begin copies the text and goes straight to 3.
    s32 state;          // offset 0x4
    // No US text event. Begin copies this duration in seconds to the display, default 5.
    f32 length;         // offset 0x8
    char title[0x40];   // offset 0xC
    // No US text event. Begin copies this body text, empty by default. The display splits lines at ^.
    char text[0x40];    // offset 0x4C
};

}  // namespace

struct SurfEntry {
    // No US surfchange event. Added saves the matching body so Update can switch its surface and event ID.
    SurfBody* obj;  // offset 0x0
    // No US surfchange event. Update restores the saved surface after expiry. Stop alone does not restore it.
    s32 surf;       // offset 0x4
    // No US surfchange event. Added saves the ID and clears it to -1. Update restores it only during the change.
    s32 event_id;   // offset 0x8
};

// Adds a body with its saved surface and event id.
static inline void AppendSurfaceEntry(FixedSimpleArray<SurfEntry, 32>& entries, SurfBody* body,
                                      const SurfEntry* const state) {
    SurfEntry* p = &entries.data[entries.count++];
    p->obj = body;
    p->surf = state->surf;
    p->event_id = state->event_id;
}

namespace {

// Changes the surface of every body in a group after "delay" seconds, and back after "length".
class SurfaceChange_ASE : public ActionSequenceEvent, public IHitListener {
public:
    // Reads the timing, group and surface type for a surface change.
    // The event registers as a car listener before entering state 1.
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
    // Unused in US sequences. Removes the surface change listener from the car listener list before deletion.
    virtual void Unload(void) { RemoveCarListener(this); }
    // Unused class label. The factory would select this event by surfchange, absent from US sequences.
    virtual const char* Name(void) { return "SurfaceChange_ASE"; }
    // Unused in US sequences. Reports busy from Begin until the original surfaces are restored or Stop resets state.
    virtual int State(void) { return state; }
    // Unused surface change. Eligible for the first pass, but its Begin returns zero and cannot enable triggers.
    virtual int IsTrigger(void) { return 0; }
    // Sets state 2, clears phase and records the physics time. Returns 0 to the sequence's start test.
    virtual int Begin(int reverse) {
        state = 2;
        phase = 0;
        start = gPhysicsTime;
        return 0;
    }
    // Unused: would change the surface of each object in the selected group and restore its saved event ID
    // once the delay has passed. On a later update past the end of the change, each object would get its
    // original surface back and lose its event ID. No course requests this surface change.
    virtual void Update(void) {
        if (state == 2) {
            f32 now = gPhysicsTime;
            if (!phase) {
                if (now - start > delay) {
                    for (int i = 0; i < entries.count; i++) {
                        SurfEntry* entry = entries.At(i);
                        entry->obj->SetSurface(surftype);
                        entry->obj->SetEventId(entry->event_id);
                    }
                    phase = 1;
                }
            } else if (now - start - delay > length) {
                for (int i = 0; i < entries.count; i++) {
                    SurfEntry* entry = entries.At(i);
                    entry->obj->SetSurface(entry->surf);
                    entry->obj->SetEventId(-1);
                }
                state = 1;
            }
        }
    }
    // Unused in US sequences. Resets the surface event to ready and clears object event IDs through Stop.
    virtual void Rearm(void) { Stop(); }
    // Sets state to 1 and clears each object's event ID to -1. The saved IDs and current surfaces stay unchanged.
    virtual void Stop(void) {
        state = 1;
        for (int i = 0; i < entries.count; i++) {
            entries[i].obj->SetEventId(-1);
        }
    }
    virtual void Added(SurfBody* body);
    virtual void Removed(SurfBody* body);
    // Unused hit callback. Surface changes would follow the event timer, with no response to car impacts.
    virtual void Hit(SurfBody* unused_body, int unused_car, const RVec3* unused_impulse) {}

    // No US surfchange event. Added saves only bodies with a matching group_id.
    s32 groupId;                      // offset 0x8
    // No US surfchange event. Surfaces switch strictly after this delay in seconds, default zero.
    f32 delay;                        // offset 0xC
    // No US surfchange event. Begin records physics time for both thresholds even though it returns 0.
    f32 start;                        // offset 0x10
    // No US surfchange event. Update restores surfaces on a later tick strictly past delay plus length in seconds.
    f32 length;                       // offset 0x14
    // No US surfchange event. Begin sets 2 but returns 0. Expiry restores state 1, as does Stop.
    s32 state;                        // offset 0x18
    // No US surfchange event. Surface ID resolved from surftype and applied to all entries after the delay.
    s32 surftype;                     // offset 0x1C
    // No US surfchange event. Begin sets 0. Switching sets 1 so only a later update can restore the surfaces.
    s32 phase;                        // offset 0x20
    // No US surfchange event. Added and Removed maintain up to 32 bodies with saved surfaces and event IDs.
    FixedSimpleArray<SurfEntry, 32> entries;  // offset 0x24
};

// Removes an entry when its body matches. The scan skips the last entry moved into its place.
inline void SurfaceChange_ASE::Removed(SurfBody* body) {
    for (int i = 0; i < entries.Count(); i++) {
        if (entries[i].obj == body) {
            entries.RemoveAt(i);
        }
    }
}
// Saves the surface properties overridden by this action sequence.
inline void SurfaceChange_ASE::Added(SurfBody* body) {
    ValueNode* node = body->Desc();
    if (!node) { return; }
    s32 group = node->GetInt("group_id", -1);
    if (group == groupId) {
        // Only surf and event_id are saved-state inputs; insertion supplies the body.
        SurfEntry entry;
        entry.surf = body->GetSurface();
        entry.event_id = body->GetEventId();
        AppendSurfaceEntry(entries, body, &entry);
        body->SetEventId(-1);
    }
}

}  // namespace

namespace {

// With negative length, ActionSequence::Start begins this event only if a non-trigger event starts.
// Its first running update ignores delay, tries to enable the named ring set and enters state 3 without
// disabling the set. For nonnegative length, activation needs start + delay < now <= start + delay + length.
// Zero length never enables it. An update past the end disables it. The active flag limits the attempt
// to once until Stop, which always asks to disable the set.
class RingMaster_ASE : public ActionSequenceEvent {
public:
    RingMaster_ASE(void);
    virtual ~RingMaster_ASE(void);
    virtual int Load(ValueNode* node);
    virtual void Unload(void);
    virtual const char* Name(void);
    virtual int State(void);
    // An omitted ring duration defaults to -1 and waits for the trigger pass. Timed rings can start in the first pass.
    virtual int IsTrigger(void) { return length < 0.0f; }
    virtual int Begin(int reverse);
    virtual void Update(void);
    // On auto reset, disables the ring set, stops a playing cue and clears the activation latch.
    virtual void Rearm(void) { Stop(); }
    virtual void Stop(void);

    void Activate(void);

    // 0 unloaded, 1 ready, 2 running, 3 done. State() returns it.
    s32 state;        // offset 0x4
    // Name copied with a 30-byte limit. All case-insensitive matches are switched together.
    char name[0x20];  // offset 0x8
    // Seconds from Begin. Timed sets turn on strictly after the delay. A negative length bypasses it.
    f32 delay;        // offset 0x28
    // Physics time of Begin; the on and off times count from it.
    f32 start;        // offset 0x2C
    // "length" in seconds, default -1. Negative: a trigger that leaves the sets on. 0: they never go on.
    f32 length;       // offset 0x30
    // Latched on the first activation attempt even on a miss. Stop disables matching sets and clears the latch.
    u8 active;        // offset 0x34
    // "ringon.sfx", played when the first try finds a ring set; Unload deletes it.
    GameSound* snd;     // offset 0x38
};

}  // namespace

namespace {

// An event that waits "delay" seconds and then runs for "length" seconds, with hooks for each stage.
class TimedEvent_ASE : public ActionSequenceEvent {
public:
    // Starts the lightning event at state zero. Its base Load later sets the timing and marks it ready.
    TimedEvent_ASE(void) { state = 0; }
    // Readies the event with start time zero. Delay defaults to zero seconds and length to five.
    virtual int Load(ValueNode* node) {
        state = 1;
        start = 0.0f;
        delay = node->GetFloat("delay", 0.0f);
        length = node->GetFloat("length", 5.0f);
        return 1;
    }
    // Reports lightning busy through both the delay and the active interval, then done after OnEnd returns.
    virtual int State(void) { return state; }
    // Only a ready event can start. It records physics time and calls
    // OnStart immediately, before Update handles any delay.
    virtual int Begin(int reverse) {
        if (state == 1) {
            state = 2;
            start = gPhysicsTime;
            OnStart();
            return 1;
        }
        return 0;
    }
    // ActionSequence::Update waits out the delay, then passes the elapsed
    // time since the delay to OnUpdate. At expiry it calls OnEnd.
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
    // Unused for the sole lightning sequence, which disables auto reset. Stop would return a loaded event to ready.
    virtual void Rearm(void) { Stop(); }
    // Returns a nonzero timed event to state 1 without calling OnEnd.
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }
    // Empty base hook after the timer starts. The only timed event overrides it to reset its lightning marker.
    virtual void OnStart(void) {}
    // Unused fallback while the timer waits. Lightning overrides this slot even though its delay also needs no work.
    virtual void OnWait(void) {}
    // Unused active-phase hook. The lightning override receives elapsed time measured from the end of the delay.
    virtual void OnUpdate(f32 t) {}
    // Unused completion hook. The timer sets state 3 after calling the lightning override.
    virtual void OnEnd(void) {}

    // 0 unloaded, 1 ready, 2 waiting or running, 3 done. State() returns it.
    s32 state;   // offset 0x4
    // "delay" in seconds, default 0, before OnUpdate starts.
    f32 delay;   // offset 0x8
    // "length" in seconds, default 5: how long OnUpdate runs after the delay.
    f32 length;  // offset 0xC
    // Physics time of Begin; delay and length are measured from it.
    f32 start;   // offset 0x10
};

}  // namespace


namespace {

// Flashes lightning every "interval" seconds while running.
class Lightning_ASE : public TimedEvent_ASE {
public:
    // Reads the lightning interval with a 999.0f fallback, then returns the timed event loader's result.
    virtual int Load(ValueNode* node) {
        interval = node->GetFloat("interval", 999.0f);
        return TimedEvent_ASE::Load(node);
    }
    // Sets last to -1 so the first active tick requests lightning. The sole US event never reaches a second interval.
    virtual void OnStart(void) { last = -1; }
    // Does nothing during the lightning delay. The timer starts calling OnUpdate at one second in the US sequence.
    virtual void OnWait(void) {}
    // Forces lightning when the rounded number of intervals since the delay changes.
    // OnStart sets the previous value to -1.
    virtual void OnUpdate(f32 t) {
        int n = Round(t / interval);
        if (n != last) {
            ForceLightning();
            last = n;
        }
    }
    // Leaves the lightning request alone at expiry. The timer marks the event done after this empty hook returns.
    virtual void OnEnd(void) {}
    // Unused label LightningASE. The event type is lightning and the China pickup looks up the sequence named light.
    virtual const char* Name(void) { return "LightningASE"; }

    // Flashes on a change of rounded time since delay / interval. The lone US event keeps 999 s for one flash.
    f32 interval;  // offset 0x14
    // Number of the interval last flashed; OnStart sets -1 so the first update flashes.
    s32 last;      // offset 0x18
};

}  // namespace

namespace {

// Starts another action sequence (by name) after "delay" seconds.
class Trigger_ASE : public ActionSequenceEvent {
public:
    // Starts the chained trigger unloaded. All US trigger records supply the target name required to reach ready.
    Trigger_ASE(void) { state = 0; }
    // Clears the trigger state. It holds only a name, so the sequence registry handles target deletion separately.
    virtual ~Trigger_ASE(void) { state = 0; }
    // Requires a nonempty actseq name. A valid trigger starts in state 1
    // with a zero delay unless the node supplies one.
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
    // Unused class label. The chained sequence lookup takes the actseq name copied by Load.
    virtual const char* Name(void) { return "Trigger_ASE"; }
    // Reports busy until the delay expires and the trigger tries its lookup. Even a missing target leaves it done.
    virtual int State(void) { return state; }
    // ActionSequence::Start begins a ready trigger, entering state 2
    // and recording gPhysicsTime while ignoring reverse.
    virtual int Begin(int reverse) {
        if (state == 1) {
            state = 2;
            start = gPhysicsTime;
            return 1;
        }
        return 0;
    }
    // After the delay the trigger starts the named sequence forward with rumble disabled.
    // The trigger finishes even if the sequence is missing.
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
    // On auto reset, returns the trigger to ready. The next Begin replaces the timestamp but keeps the target name.
    virtual void Rearm(void) { Stop(); }
    // Returns a nonzero trigger to state 1, cancelling a pending start without stopping a sequence already launched.
    virtual void Stop(void) {
        if (state) {
            state = 1;
        }
    }

    // 0 unloaded, 1 ready, 2 waiting out the delay, 3 done. State() returns it.
    s32 state;        // offset 0x4
    // Required actseq name. On an exact match Start requests forward motion without rumble if the target is ready.
    char seq[0x14];   // offset 0x8
    // Delay in seconds before lookup, default zero. The event finishes even if no target is found.
    f32 delay;        // offset 0x1C
    // Physics time of Begin; delay is measured from it.
    f32 start;        // offset 0x20
};

}  // namespace

// Unused by US sequences. Starts at zero so failed setup skips listener removal.
Obstacle_ASE::Obstacle_ASE(void) : state(0) {}

// With nonzero state, unregisters the race listener and resets state and group ID.
Obstacle_ASE::~Obstacle_ASE(void) {
    if (state) {
        state = 0;
        RemoveRaceListener(this);
        groupId = -1;
    }
}

// Reads an obstacle event (fails unless group_id is 0 or more): up to four effect ids, the throw settings and
// reset_timeout; joins the race listeners and sets state 1.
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
                effect->minV2 = Sq(min_speed);
            }
        }
        speed1 = node->GetFloat("speed1", 0.0f);
        speed2 = node->GetFloat("speed2", speed1);
        dir1.Set((node)->GetVec3Or("dir1", ValV3(0.0f, 0.0f, 0.0f)));
        dir2.Set((node)->GetVec3Or("dir2", dir1));
        throwPt.Set((node)->GetVec3Or("throw_pt", ValV3(0.0f, 0.0f, 0.0f)));
        resetTimeout = (int)(kFramesPerSecond * node->GetFloat("reset_timeout", -1.0f));
        AddRaceListener(this);
        state = 1;
        ok = 1;
    } else {
        DebugPrint("ObstacleActionSequenceEvent: required value \"group_id\" was negative or not present");
    }
    return ok;
}


// Only in state 1: gives each body a random direction between dir1 and dir2 and a random speed between speed1 and
// speed2 and pushes it at throwPt (a zero direction or speed just wakes the body). The state then becomes 2
// (startFrame noted) when resetTimeout is above 0, else 3. Returns 1 when it began, else 0.
int Obstacle_ASE::Begin(int reverse) {
    if (state == 1) {
        for (int i = 0; i < bodies.count; i++) {
            f32 speed_fraction = GetRandomFloatInRange(4, 0.0f, 1.0f);
            f32 direction_fraction = GetRandomFloatInRange(4, 0.0f, 1.0f);
            ValV3 dir;
            dir.Set(Lerp(dir1.x, dir2.x, direction_fraction), Lerp(dir1.y, dir2.y, direction_fraction),
                    Lerp(dir1.z, dir2.z, direction_fraction));
            f32 speed = Lerp(speed1, speed2, speed_fraction);
            ValV3 vel(0.0f, 0.0f, 0.0f);
            if (FAbs(PSVECDotProduct(&dir, &dir)) <= FLT_EPSILON ||
                FAbs(speed) <= FLT_EPSILON) {
                bodies[i]->SetAwake(1);
            } else {
                PSVECNormalize(&dir, &dir);
                ScaleVector(&vel, dir, speed);
                bodies[i]->Push(&vel, &throwPt);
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

// Only a positive resetTimeout leaves the obstacle in state 2. After
// that many frames, Update respawns every body and enters state 3.
void Obstacle_ASE::Update(void) {
    if (state == 2 && gPhysicsFrame - startFrame >= resetTimeout) {
        for (int i = 0; i < bodies.count; i++) {
            bodies[i]->Respawn();
        }
        state = 3;  // action finished
    }
}

// Unused: no shipped sequence has an obstacle action. In any action state, a reported impact on an obstacle
// in the group would send a particle request (physics message 10) for each effect in order, with the impact
// position and the obstacle's velocity. The first effect requiring more speed would stop the requests.
void Obstacle_ASE::Impulse(Body* body, const RVec3* pos) {
    if (effects.count > 0 && Matches(body)) {
        Spawn message;
        message.pos = *pos;
        message.vel = *body->Velocity();
        message.slot = body->GroundHint();
        f32 speed_sq = PSVECDotProduct(&message.vel, &message.vel);
        for (int i = 0; i < effects.count; i++) {
            ObstacleEffect* e = &effects[i];
            if (speed_sq < e->minV2) {
                return;
            }
            message.id = e->id;
            AppendPhysMsg(kPhysMsgEmitterSpawn, &message, sizeof(message));
        }
    }
}



// Starts unloaded with no shake boundary. US camera shakes supply no bound, so the car loop skips its position test.
CameraShake_ASE::CameraShake_ASE(void) : state(0) { bound = 0; }

// Clears the state and frees the bound points if present.
CameraShake_ASE::~CameraShake_ASE(void) {
    state = 0;
    if (bound) {
        MemFreeType1(bound);
    }
}

// Reads a camera shake event (fails unless length and amount are given and not negative): delay, an optional
// "bound" for the cars to shake and run_solo; sets state 1.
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
    length = (int)(kFramesPerSecond * len);
    delay = (int)(kFramesPerSecond * node->GetFloat("delay", 0.0f));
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

// Unused class label for camera shake. The factory matches camera_shake before loading the duration and amount.
const char* CameraShake_ASE::Name(void) { return "CameraShake_ASE"; }

// Reports busy through the wait and the last shake tick, which applies the shake before switching to done.
int CameraShake_ASE::State(void) { return state; }

// ActionSequence::Start begins a ready camera shake, recording
// gPhysicsFrame and entering state 2 while ignoring reverse.
int CameraShake_ASE::Begin(int reverse) {
    if (state == 1) {
        startFrame = gPhysicsFrame;
        state = 2;
        return 1;
    }
    return 0;
}

// Each tick while running: from delay frames after Begin calls SetCameraShake(car, amount) for each race car inside
// bound (every one when there is no bound), and finishes (state 3) once delay + length frames have passed.
void CameraShake_ASE::Update(void) {
    if (state == 2) {
        if (gPhysicsFrame - startFrame >= delay) {
            CarBody* car;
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

// Returns a nonzero shake event to state 1, preventing further shake requests until it begins again.
void CameraShake_ASE::Stop(void) {
    if (state) {
        state = 1;
    }
}


// Creates an inactive track effect. Loading the effect sets its delay, duration, position and velocity
// and leaves it ready to start.
TrackEffect_ASE::TrackEffect_ASE(void) : state(0) {}

// Clears the track event's state at deletion without retracting any spawn messages already queued.
TrackEffect_ASE::~TrackEffect_ASE(void) { state = 0; }

// Reads a track effect event: length and delay (seconds in the table, kept in frames), loc, v, effect_id and run_solo;
// sets state 1, returns 1.
int TrackEffect_ASE::Load(ValueNode* node) {
    f32 len = node->GetFloat("length", 0.0f);
    f32 dly = node->GetFloat("delay", 0.0f);
    length = (int)(kFramesPerSecond * len);
    delay = (int)(kFramesPerSecond * dly);
    loc.Set(node->GetVec3("loc"));
    v.Set(node->GetVec3("v"));
    effectId = node->GetIntValue("effect_id");
    runSolo = node->GetBool("run_solo", 0);
    state = 1;
    return 1;
}

// Unused type label for a track effect. Spawn messages identify the effect by its numeric ID.
const char* TrackEffect_ASE::Name(void) { return "TrackEffect_ASE"; }

// Reports busy across the delay and repeated spawns. The final spawn precedes the change to state 3.
int TrackEffect_ASE::State(void) { return state; }

// ActionSequence::Start begins a ready track effect, recording
// gPhysicsFrame and entering state 2 while ignoring reverse.
int TrackEffect_ASE::Begin(int reverse) {
    if (state == 1) {
        startFrame = gPhysicsFrame;
        state = 2;
        return 1;
    }
    return 0;
}

// Each tick while running and past delay, sends a physics message 10 (emitter spawn) for effectId at loc with
// velocity v; finishes (state 3) once length frames more have passed.
void TrackEffect_ASE::Update(void) {
    int elapsed = gPhysicsFrame - (startFrame + delay);
    if (state == 2 && elapsed > 0) {
        Spawn message;
        message.pos = loc;
        message.vel = v;
        ResetGroundHint(&message.slot);
        message.id = effectId;
        AppendPhysMsg(kPhysMsgEmitterSpawn, &message, sizeof(message));
        if (elapsed >= length) {
            state = 3;
        }
    }
}

// Returns a nonzero track effect to state 1 so Update stops queuing new spawns.
void TrackEffect_ASE::Stop(void) {
    if (state) {
        state = 1;
    }
}



// Starts unloaded. Every US sound event has a name, but Load marks it ready only after sound creation succeeds.
SoundEffect_ASE::SoundEffect_ASE(void) : state(0) {}

// Resets the state at destruction. Unload separately deletes the sound and clears its pointer.
SoundEffect_ASE::~SoundEffect_ASE(void) { state = 0; }

// Reads a sound event and makes its 3D (is_3d) or 2D sound from sfx_name; fails when the name is missing or no
// sound is made, else sets state 1.
int SoundEffect_ASE::Load(ValueNode* node) {
    f32 len = node->GetFloat("length", 0.0f);
    f32 dly = node->GetFloat("delay", 0.0f);
    length = (int)(kFramesPerSecond * len);
    delay = (int)(kFramesPerSecond * dly);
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
        Sound3D* sound = Create3DSound(name, kSndClassCrash, &v, &loc);
        snd = sound;
        if (sound) {
            sound->radius = node->GetFloat("near_distance", 50.0f);
        }
    } else {
        snd = CreateSound2D(name, kSndClassCountdown);
    }
    if (!snd) {
        DebugPrint("SoundEffect_ASE: couldn't find sfx file %s", name);
        return 0;
    }
    state = 1;
    return 1;
}

// Deletes the sound effect if present and clears its pointer.
void SoundEffect_ASE::Unload(void) {
    if (snd) {
        delete snd;
    }
    snd = 0;
}

// Unused label for the sound event class. The 2D and 3D creation paths both take the clip name from sfx_name.
const char* SoundEffect_ASE::Name(void) { return "SoundEffect_ASE"; }

// Reports busy through the delay, then until a one-shot plays or a looping sound reaches its stop frame.
int SoundEffect_ASE::State(void) { return state; }

// ActionSequence::Start begins a ready sound effect, recording
// gPhysicsFrame and entering state 2 while ignoring reverse.
int SoundEffect_ASE::Begin(int reverse) {
    if (state == 1) {
        startFrame = gPhysicsFrame;
        state = 2;
        return 1;
    }
    return 0;
}

// Each tick while running and past delay: with looped, keeps snd looping and stops it (state 3) once length frames
// more have passed; without, plays it once (state 3). forceMaxVol first sets its volume to 1.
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

// ActionSequence::Stop halts a playing sound and returns a loaded
// sound event to state 1.
void SoundEffect_ASE::Stop(void) {
    if (snd && snd->playing) {
        snd->Stop();
    }
    if (state) {
        state = 1;
    }
}


// Unused in US sequences. Starts text at state zero before Load copies the title and message.
Text_ASE::Text_ASE(void) : state(0) {}

// Unused text destructor. Clears the event state without changing the message copied into gActionText.
Text_ASE::~Text_ASE(void) { state = 0; }

// Readies the text event. Length defaults to five seconds and title and text to empty strings.
int Text_ASE::Load(ValueNode* node) {
    length = node->GetFloat("length", 5.0f);
    SafeStrCopy(title, node->GetString("title", ""), 0x40);  // 64 bytes including NUL
    SafeStrCopy(text, node->GetString("text", ""), 0x40);
    state = 1;
    return 1;
}

// Unused class label Text_ASE. Neither title nor message comes from this string.
const char* Text_ASE::Name(void) { return "Text_ASE"; }

// Unused in US sequences. Text reports done immediately after handing off the message and never reports busy.
int Text_ASE::State(void) { return state; }

// When ready (state 1), puts title and text in gActionText for length (DrawActionText shows them) and finishes at once.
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

// Returns a nonzero text event to state 1 without clearing the shared action text.
void Text_ASE::Stop(void) {
    if (state) {
        state = 1;
    }
}



// On the first try, enables all matching ring sets and plays snd if
// any matched. Sets active even on a miss, blocking another try.
void RingMaster_ASE::Activate(void) {
    if (!active) {
        if (ActivateRingSetByName(name)) {
            snd->Play();
        }
        active = 1;
    }
}

// Starts the ring event unloaded. All US ring records supply the name needed to reach the ready state.
RingMaster_ASE::RingMaster_ASE(void) : state(0) {}

// Clears state at destruction. Stop disables the ring set and Unload releases its sound.
RingMaster_ASE::~RingMaster_ASE(void) { state = 0; }

// Reads a ring set event (fails without "name") and makes its ringon.sfx sound; length defaults to -1 (on at once).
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
    snd = CreateSound2D("ringon.sfx", kSndClassCountdown);
    return 1;
}

// Deletes the ring sound if present and clears its pointer.
void RingMaster_ASE::Unload(void) {
    if (snd) {
        delete snd;
    }
    snd = 0;
}

// Unused class label. Ring activation and expiry use the individual set name copied from the event.
const char* RingMaster_ASE::Name(void) { return "RingMaster_ASE"; }

// Reports busy until the first tick for untimed rings or until strictly past the end time for timed rings.
int RingMaster_ASE::State(void) { return state; }

// ActionSequence::Start begins a ready ring-set event, entering
// state 2 and recording gPhysicsTime while ignoring reverse.
int RingMaster_ASE::Begin(int reverse) {
    if (state == 1) {
        state = 2;
        start = gPhysicsTime;
        return 1;
    }
    return 0;
}

// While running: a negative length switches the ring set on at once (delay unused) and finishes; otherwise it is
// switched on once delay has passed since Begin and off again, finishing, once length more has passed.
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

// Stop and Rearm disable all matching ring sets, set state to 1,
// stop snd if playing and clear active.
void RingMaster_ASE::Stop(void) {
    FindAndDisableRingSet(name);
    state = 1;
    if (snd && snd->playing) {
        snd->Stop();
    }
    active = 0;
}

// Makes the event that the table's "type" names (12 kinds, "obstacle" to "lightning") and loads it; returns 0,
// deleting it, for an unknown type or a failed Load.
ActionSequenceEvent* CreateActionSequenceEvent(ValueNode* node) {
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
void ActionSequenceCommand(const char* name) {
    if (!name) {
        DebugPrint("actseqs resetting");
        ResetActionSequences();
        return;
    }
    ActionSequence* sequence = FindActionSequenceByName(name);
    if (!sequence) {
        DebugPrint("actseq is unknown; known sequences listed below");
        for (int i = 0; i < gActionSequences.count; i++) {
            DebugPrint(
                gActionSequences[i]->name); // no "%s": the game has no third "%s" here (this function is stripped)
        }
    } else {
        DebugPrint("starting actseq %s", name);
        StartActionSequence(sequence, 1);
    }
}
