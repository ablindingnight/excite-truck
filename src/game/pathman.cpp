// Path manager: objects register with a path file ("pathman" clients); paths
// that contain "loop" restart forever, others are started by name from action sequences through
// path groups (all clients of an object, or "*", that have the path). A "pathman" console command
// ("<object> <path>" or "<path>") is built in, but nothing registers it. Every frame the active clients step along
// their path and their pose, velocity and spin are pushed to the object.
// Talks to: path, actseq, obstacles, ground.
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
    // Path seconds per second; negative runs backwards.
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

u8 gPathMemoryWarned;
PathMan* gPathMan;

// Creates the registered path manager and starts its client count at zero.
void InitializePathManager(void) { new ("pathman") PathMan(); }

// Adds a path client for the object: its name, a follower on the loaded path file and, when one of the file's paths
// has "loop" in its name, the loop flag, which starts it active at speed 1. It is never grounded (groundOffset 0).
// Attaches the effect emitters of the same name to the object.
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

// Groups clients that have the requested path and match the object name or wildcard, returning null for no matches.
PathMover* CreatePathGroup(const char* object, const char* path) { return gPathMan->CreateGroup(object, path); }

// Deletes the group's array of client pointers while leaving the clients with the path manager.
inline PathGroup::~PathGroup(void) { delete[] data; }


// Takes the maximum follower length starting at zero. For negative speed, Start reads this
// before selecting the new paths.
inline f32 PathGroup::Length(void) {
    f32 r = 0.0f;
    for (int i = 0; i < count; i++) {
        r = MaxF(r, data[i]->follower->GetLength());
    }
    return r;
}

// Takes the maximum of zero and all follower times in the group.
inline f32 PathGroup::Time(void) {
    f32 r = 0.0f;
    for (int i = 0; i < count; i++) {
        r = MaxF(r, data[i]->follower->t);
    }
    return r;
}

// Starts every client of the group on the group's path at speed, at time 0. A negative speed starts at the group's
// Length() instead, which is read before the clients select the path: the longest of the paths they were on before.
// An already active client still restarts after a silent DebugPrint call.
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

// Sets every path follower in the group to time zero.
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

// Sets each client's active flag from its loop flag and sets every follower's time to zero.
inline void PathMan::Reset(void) {
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        c->active = c->loop;
        c->follower->SetTime(0.0f);
    }
}

// For each active client: steps the follower by speed / 59.94 and gives the object the path's pose, velocity and spin
// (times 59.94). The grounded tests never pass: RegisterPathClient sets grounded to 0 and nothing else writes it.
// Running forwards, at the end a looping client restarts and another stops; running backwards (speed below 0), a
// non-looping client stops at the start.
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

// For each client named object ("*" matches all) that has a path called path, selects it, sets time 0, speed 1.0f and
// active; returns 1 if any client was started, else 0.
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

// Console command, which nothing registers: "<object> <path>" triggers that path on that object's clients, "<path>"
// on all clients; prints "pathman: triggered ..." or "... not found" and returns 1.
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
