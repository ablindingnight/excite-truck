// Path manager: moves placed track scenery along recorded paths: Canada's train and wheels and Finland's ski lift all
// race long, and pieces that track triggers set off (China rockfall1, Scotland tower and bridge, Fiji volcano and
// tnt0-7, ...). A client is one moving piece; a path is a named list of timed poses (keys, in seconds) in a .pth file.
// Order: InitializeRacePhysics makes the manager once per race; then each obstacle placed with a "path" key (only
// trackwob.val objects, loaded in every mode) registers in Obstacle::Init: its dyno name, its file, and the
// partemit.val emitters of that name, which ride with it. ActSeqResetAll then builds one group per phys_path sequence
// event: every client whose file has that path (all US phys_path events name object "*"). Race start and restart
// (ResetRacePhysics) put the bodies back where placed and every path at time 0, only the loops running. Each unpaused
// physics tick (59.94 a second; UpdatePhobs) advances each running client 1/59.94 s and poses its body on the path; the
// speed stored on the body is 59.94 times too big, as in the game (see Update). A client with a "loop" path (its only
// path; no phys_path names one) runs from the start and restarts at its end: 33 pieces in Canada, 20 in Finland. The
// rest wait for a phys_path event, then stop at their last key; only the act_morphrace*.val files of excite_beta_race
// events (the Excite races) have one, started by a betarace.cpp "?" pickup or a sequence's trigger. Clients: Canada 71,
// China 15, Fiji 51, Finland 354 (4 never move: empty files), Scotland 153, Mexico 7/38/38 (Easy/Opt1/Opt2), Kenya
// none. Dead: reverse runs (no sequence starts backwards), Time and Done (no caller), ground following (grounded is
// always 0), the console command (unregistered). Talks to: path, actseq, obstacles, phystask, partemit.
#include "game/path.h"
#include "game/updlist.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/pathman.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/recpath.h"
#include "game/rigid.h"
#include "game/plainvec.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/heightfld.h"
#include "game/vec3_inl.h"
#include "game/partemit.h"
#include "game/aiskill.h"

struct PathFile;
struct ValMatrix;
struct RVec3;



#include "game/pathmover.h"

#include "game/updatable.h"

class ConsoleCmd {
public:
    virtual int Run(const char* args) = 0;
};


namespace {

struct PathClient {
    char name[0x10];         // offset 0x0
    // Always 0, so Update never follows the ground and groundOffset stays 0.
    u8 grounded;             // offset 0x10
    f32 groundOffset;        // offset 0x14
    u8 active;               // offset 0x18
    // A path name containing "loop" sets it: moving from the start and after Reset.
    u8 loop;                 // offset 0x19
    // Path seconds per second: always +1 in the US (loops, Start, Trigger); negative would run backwards.
    f32 speed;               // offset 0x1C
    RigidBody* obj;          // offset 0x20
    PathFile* file;          // offset 0x24
    PathFollower* follower;  // offset 0x28
};

class PathGroup : public PathMover {
public:
    // Copies the path name with a 16-byte limit and allocates space for n client pointers in an empty group.
    PathGroup(const char* path, int n) {
        cap = n;
        SafeStrCopy(name, path, 0x10);
        count = 0;
        data = new ("pathclient") PathClient*[cap];
    }
    virtual ~PathGroup(void);
    virtual f32 Length(void);
    virtual f32 Time(void);
    virtual void Start(f32 speed);
    virtual int Done(void);
    virtual void Reset(void);
    // Appends a client pointer without checking capacity. The caller sizes the group for all matches.
    void Add(PathClient* c) { data[count++] = c; }

    PathClient** data;  // offset 0x4
    s32 count;          // offset 0x8
    s32 cap;            // offset 0xC
    // The path name Start() selects for each client.
    char name[0x10];    // offset 0x10
};

class PathMan;
}
extern PathMan* gPathMan;
namespace {

class PathMan : public Updatable, public ConsoleCmd {
public:
    // Registers this object as the global path manager with no clients yet.
    PathMan(void) {
        gPathMan = this;
        count = 0;
    }
    virtual ~PathMan(void);
    virtual void Init(void);
    virtual void End(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual int Run(const char* args);

    PathMover* CreateGroup(const char* object, const char* path);

    PathClient clients[0x200];  // offset 0x8
    s32 count;                  // offset 0x5808
};

}  // namespace

// Set when Update sends its "would have used uninitialized memory" warning (to the silent DebugPrint), so it goes once;
// never in the US: an active client always has a path (see RegisterPathClient and CreateGroup), so Eval never fails.
u8 gPathMemoryWarned;
PathMan* gPathMan;

// Creates the registered path manager and starts its client count at zero.
void InitializePathManager(void) { new ("pathman") PathMan(); }

// Obstacle::Init's call for an obstacle with a "path" (no check on the 512 slots; Finland's 354 is the most): adds a
// client with its name, a follower (path.cpp: its time and key on one path) at time 0 on the file's first path (none
// for an empty file) and, when one of the file's paths has "loop" in its name, the loop flag, which starts it active at
// speed 1. Never grounded. Attaches same-named emitters.
void RegisterPathClient(RigidBody* obj, const char* name, const char* file) {
    int i;
    PathMan* m = gPathMan;
    PathClient* c = &m->clients[m->count++];
    SafeStrCopy(c->name, name, 0x10);
    c->obj = obj;
    c->follower = new ("node") PathFollower();
    c->file = LoadPathFile(file);
    c->follower->Initialize(c->file);
    c->loop = 0;
    i = 0;
    for (;;) {
        RecPath* p = c->follower->GetPath(i++);
        if (!p) {
            break;
        }
        if (strstr(p->name, "loop")) {
            c->loop = 1;
            break;
        }
    }
    c->active = c->loop;
    if (c->loop) {
        c->speed = 1.0f;
    }
    c->grounded = 0;
    if (c->grounded) {
        Vec pos = {0.0f, 0.0f, 0.0f};
        c->groundOffset = pos.y - GetUndeformedGroundHeight(pos.x, pos.z);
    } else {
        c->groundOffset = 0.0f;
    }
    AttachEffectEmitter(name, obj);
}

// Collects the clients named object ("*" matches every client) whose path file has the path; returns a new PathGroup of
// them, or 0 when there are none.
inline PathMover* PathMan::CreateGroup(const char* object, const char* path) {
    PathClient* found[0x200];
    int n = 0;
    bool any = strcmp(object, "*") == 0;
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        if ((any || strcmp(c->name, object) == 0) && c->follower->HasPath(path)) {
            found[n++] = c;
        }
    }
    PathGroup* g = 0;
    if (n > 0) {
        g = new ("pathmanpath") PathGroup(path, n);
        for (int i = 0; i < n; i++) {
            g->Add(found[i]);
        }
    }
    return g;
}

// PhysPath_ASE::Reset's call (ActSeqResetAll, once per race): groups the clients that have the path and match the
// object name or wildcard, returning null for no matches (Mexico Opt1's arch_fall4 path is in no file).
PathMover* CreatePathGroup(const char* object, const char* path) { return gPathMan->CreateGroup(object, path); }

// Deletes the group's array of client pointers while leaving the clients with the path manager.
inline PathGroup::~PathGroup(void) { delete[] data; }


// Unused in the US: only a negative-speed Start reads it (see Start). The longest current path length, at least 0.
inline f32 PathGroup::Length(void) {
    f32 r = 0.0f;
    for (int i = 0; i < count; i++) {
        r = MaxF(r, data[i]->follower->GetLength());
    }
    return r;
}

// Unused: no caller (PhysPath_ASE calls only Start and Reset). The latest follower time in the group, at least 0.
inline f32 PathGroup::Time(void) {
    f32 r = 0.0f;
    for (int i = 0; i < count; i++) {
        r = MaxF(r, data[i]->follower->t);
    }
    return r;
}

// Starts every client of the group on the group's path at speed from time 0; an already active one restarts (the
// DebugPrint is silent). PhysPath_ASE::Update passes +1 in the US: a negative speed (start at Length(), the longest
// path the clients were on before) needs a reverse sequence start, which nothing makes.
inline void PathGroup::Start(f32 speed) {
    f32 t = (speed >= 0.0f) ? 0.0f : Length();
    for (int i = 0; i < count; i++) {
        PathClient* c = data[i];
        if (c->active) {
            DebugPrint("pathman: client %d already active (%s)", i, name);
        }
        c->active = 1;
        c->speed = speed;
        c->follower->SelectPath(name);
        c->follower->SetTime(t);
    }
}

// Unused PathMover override. Returns 1 when no client in the group is active.
inline int PathGroup::Done(void) {
    for (int i = 0; i < count; i++) {
        if (data[i]->active) {
            return 0;
        }
    }
    return 1;
}

// PhysPath_ASE::Stop's call (race start and restart): every follower in the group to time 0; active flags stay.
inline void PathGroup::Reset(void) {
    for (int i = 0; i < count; i++) {
        data[i]->follower->SetTime(0.0f);
    }
}

// DeleteAllUpdatables releases each path client's follower and path file here.
inline PathMan::~PathMan(void) {
    gPathMan = 0;
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        delete c->follower;
        ReleasePathFile(c->file);
    }
}

// Empty update list initialization hook for the newly constructed path manager.
inline void PathMan::Init(void) {}

// Leaves path client cleanup to the destructor after the update list's end pass.
inline void PathMan::End(void) {}

// ResetUpdatables' call (race start and restart): each client's active flag from its loop flag and every follower's
// time to zero; the selected path stays.
inline void PathMan::Reset(void) {
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        c->active = c->loop;
        c->follower->SetTime(0.0f);
    }
}

// UpdateUpdatables' call (unpaused ticks only). Each active client steps speed / 59.94 s; SetState poses its body
// there and stores velocity and spin as given. Eval's are already per second, as a body's are (RigidBody::Update adds
// vel * kFrameTime to pos), so the times-59.94 scale makes the stored velocity and spin 59.94 times too big, as in the
// game (RETAIL_BUGS; port log: the Canada train's 11.8 m/s stored as 710). The piece still moves at its recorded speed;
// other bodies' contacts read the stored one (sphcoll's push, friction and hit sound): not seen, as no truck touched
// one in 29 port runs. At the end a looping client goes back to 0; another stops at its last pose, keeping that speed.
// Never in the US: the grounded tests (always 0), the backward branch (speed +1), the warning (see gPathMemoryWarned).
inline void PathMan::Update(void) {
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        if (c->active || c->grounded) {
            if (c->active) {
                c->follower->Step(kFrameTime * c->speed);
            }
            ValMatrix mtx;
            RVec3 vel;
            RVec3 spin;
            if (c->follower->Eval(&mtx, &vel, &spin)) {
                ScaleVector(&vel, vel, kFramesPerSecond);
                ScaleVector(&spin, spin, kFramesPerSecond);
                if (c->grounded) {
                    mtx.pos.y = GetGroundHeightNoHint(mtx.pos.x, mtx.pos.z) + c->groundOffset;
                }
                c->obj->SetState(&mtx, vel, spin);
            } else if (!gPathMemoryWarned) {
                gPathMemoryWarned = 1;
                DebugPrint("%s", "pathman: would have used uninitialized memory before");
            }
            if (c->speed >= 0.0f) {
                if (c->follower->IsAtEnd()) {
                    if (c->loop) {
                        c->follower->SetTime(0.0f);
                    } else {
                        c->active = 0;
                    }
                }
            } else if (c->follower->IsAtStart() && !c->loop) {
                c->active = 0;
            }
        }
    }
}

// Unused: only Run (never registered) calls it. For each client named object ("*" matches all) that has a path called
// path, selects it, sets time 0, speed 1.0f and active; returns 1 if any client was started, else 0.
static inline int Trigger(PathMan* manager, const char* object, const char* path) {
    bool any = strcmp(object, "*") == 0;
    int found = 0;
    for (int i = 0; i < manager->count; i++) {
        PathClient* c = &manager->clients[i];
        if ((any || strcmp(c->name, object) == 0) && c->follower->SelectPath(path)) {
            c->follower->SetTime(0.0f);
            c->active = 1;
            found = 1;
            c->speed = 1.0f;
        }
    }
    return found;
}

// Unused: nothing registers this console command. "<object> <path>" triggers that path on that object's clients,
// "<path>" on all; the "pathman: triggered" / "not found" messages go to the empty PrintConsoleMessage. Returns 1.
inline int PathMan::Run(const char* args) {
    char object[0x40];
    char path[0x40];
    if (sscanf(args, "%s %s", object, path) == 2) {
        if (Trigger(this, object, path)) {
            PrintConsoleMessage("pathman: triggered %s, %s", object, path);
        } else {
            PrintConsoleMessage("pathman: %s, %s not found", object, path);
        }
    } else if (sscanf(args, "%s", path) == 1) {
        if (Trigger(this, "*", path)) {
            PrintConsoleMessage("pathman: triggered %s", path);
        } else {
            PrintConsoleMessage("pathman: %s not found", path);
        }
    }
    return 1;
}
