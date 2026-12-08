// RecPath manager (0x801DA6EC-0x801DB348): objects register with a path file ("pathman" clients); paths
// that contain "loop" restart forever, others are started by name - from action sequences through
// path groups (all clients of an object, or "*", that have the path) or from the console ("pathman"
// command: "<object> <path>" or "<path>"). Every frame the active clients step along their path and
// their pose, velocity and spin are pushed to the object. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/recpath.h"
#include "game/rigid.h"
#include "game/plainvec.h"
#include "game/strcopy.h"
#include "game/mathutil.h"

// PathMtx: common.h's PlainValMatrix.
struct PathFile;
struct RMtx;
struct RVec3;

extern "C" {
int strcmp(const char* a, const char* b);
char* strstr(const char* s, const char* sub);
int sscanf(const char* s, const char* fmt, ...);
void DebugPrint(const char* fmt, ...);  // debug print
void fn_8013B490(const char* fmt, ...);  // console print
PathFile* LoadPathFile(const char* name);
void fn_801D9F24(PathFile* f);
void InitializePathFollower(PathFollower* p, PathFile* f);
int PathFileHasPath(PathFollower* p, const char* name);
RecPath* GetFollowerPath(PathFollower* p, int i);
int SelectPathByName(PathFollower* p, const char* name);
void StepPathFollower(PathFollower* p, f32 dt);
void SetPathFollowerTime(PathFollower* p, f32 t);
int EvalPathFollower(PathFollower* p, PlainValMatrix* m, V3* vel, V3* angvel);
int IsPathFollowerAtEnd(PathFollower* p);
int IsPathFollowerAtStart(PathFollower* p);
f32 GetPathFollowerLength(PathFollower* p);
f32 GetUndeformedGroundHeight(f32 x, f32 z);  // ground height
f32 GetGroundHeightNoHint(f32 x, f32 z);  // ground height
void AttachEffectEmitter(const char* name, void* obj);
void RegisterUpdatable(class Updatable* u);  // register
void DecrementUpdatableCount(class Updatable* u);  // unregister
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

#include "game/pathmover.h"

#ifdef __MWERKS__
// game/updatable.h's Updatable as retail's pathman saw it: its inline destructor is retail's weak __dt__9UpdatableFv here.
class Updatable {
public:
    Updatable(void) { RegisterUpdatable(this); }
    virtual ~Updatable(void) { DecrementUpdatableCount(this); }
    virtual void vf0C(void) = 0;
    virtual void vf10(void) = 0;
    virtual void vf14(void) = 0;
    virtual void vf18(void) = 0;
};
#else
#include "game/updatable.h"
#endif

class ConsoleCmd {
public:
    virtual int Run(const char* args) = 0;
};


namespace {

struct PathClient {
    char name[0x10];         // offset 0x0
    u8 grounded;             // offset 0x10
    f32 groundOffset;        // offset 0x14
    u8 active;               // offset 0x18
    u8 loop;                 // offset 0x19
    f32 speed;               // offset 0x1C
    void* obj;               // offset 0x20
    PathFile* file;          // offset 0x24
    PathFollower* follower;  // offset 0x28
};

class PathGroup : public PathMover {
public:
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
    void Add(PathClient* c) { data[count++] = c; }

    PathClient** data;  // offset 0x4
    s32 count;          // offset 0x8
    s32 cap;            // offset 0xC
    char name[0x10];    // offset 0x10
};

class PathMan;
}
extern PathMan* lbl_8055E984;
namespace {

class PathMan : public Updatable, public ConsoleCmd {
public:
    PathMan(void) {
        lbl_8055E984 = this;
        count = 0;
    }
    virtual ~PathMan(void);
    virtual void vf0C(void);
    virtual void vf18(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual int Run(const char* args);

    PathClient clients[0x200];  // offset 0x8
    s32 count;                  // offset 0x5808
};

}  // namespace

ModuleTag lbl_8055E978;
u8 lbl_8055E980;  // warned about uninitialized memory
PathMan* lbl_8055E984;

extern "C" {

void InitializePathManager(void) { new ("pathman") PathMan(); }

void RegisterPathClient(void* obj, const char* name, const char* file) {
    int i;
    PathMan* m = lbl_8055E984;
    PathClient* c = &m->clients[m->count++];
    SafeStrCopy(c->name, name, 0x10);
    c->obj = obj;
    c->follower = new ("node") PathFollower();
    c->file = LoadPathFile(file);
    InitializePathFollower(c->follower, c->file);
    c->loop = 0;
    i = 0;
    for (;;) {
        RecPath* p = GetFollowerPath(c->follower, i++);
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

/* Helper name unproven: adds each found client to a new group. */
static inline void AddAll(PathGroup* g, PathClient** found, int n) {
    for (int j = 0; j < n; j++) {
        g->Add(found[j]);
    }
}

/* Helper name unproven */
static inline int FindMatchingClients(PathMan* m, PathClient** found, const char* object, const char* path) {
    int n;
    PathClient* c;
    bool any;
    int i;
    n = 0;
    any = strcmp(object, "*") == 0;
    c = m->clients;
    for (i = 0; i < m->count; c++, i++) {
        if ((any || strcmp(c->name, object) == 0) && PathFileHasPath(c->follower, path)) {
            found[n++] = c;
        }
    }
    return n;
}

PathMover* CreatePathGroup(const char* object, const char* path) {
    PathMan* m = lbl_8055E984;
    PathClient* found[0x200];
    const int n = FindMatchingClients(m, found, object, path);
    PathGroup* g = 0;
    if (n > 0) {
        g = new ("pathmanpath") PathGroup(path, n);
        AddAll(g, found, n);
    }
    return g;
}

}  // extern "C"

inline PathGroup::~PathGroup(void) { delete[] data; }


inline f32 PathGroup::Length(void) {
    f32 r = 0.0f;
    for (int i = 0; i < count; i++) {
        r = MaxF(r, GetPathFollowerLength(data[i]->follower));
    }
    return r;
}

inline f32 PathGroup::Time(void) {
    f32 r = 0.0f;
    for (int i = 0; i < count; i++) {
        r = MaxF(r, data[i]->follower->t);
    }
    return r;
}

inline void PathGroup::Start(f32 speed) {
    f32 t = (speed >= 0.0f) ? 0.0f : Length();
    for (int i = 0; i < count; i++) {
        PathClient* c = data[i];
        if (c->active) {
            DebugPrint("pathman: client %d already active (%s)", i, name);
        }
        c->active = 1;
        c->speed = speed;
        SelectPathByName(c->follower, name);
        SetPathFollowerTime(c->follower, t);
    }
}

inline int PathGroup::Done(void) {
    for (int i = 0; i < count; i++) {
        if (data[i]->active) {
            return 0;
        }
    }
    return 1;
}

inline void PathGroup::Reset(void) {
    for (int i = 0; i < count; i++) {
        SetPathFollowerTime(data[i]->follower, 0.0f);
    }
}

inline PathMan::~PathMan(void) {
    lbl_8055E984 = 0;
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        delete c->follower;
        fn_801D9F24(c->file);
    }
}

inline void PathMan::vf0C(void) {}

inline void PathMan::vf18(void) {}

inline void PathMan::vf10(void) {
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        c->active = c->loop;
        SetPathFollowerTime(c->follower, 0.0f);
    }
}

inline void PathMan::vf14(void) {
    for (int i = 0; i < count; i++) {
        PathClient* c = &clients[i];
        if (c->active || c->grounded) {
            if (c->active) {
                StepPathFollower(c->follower, 0.016683352f * c->speed);
            }
            PlainValMatrix mtx;
            V3 vel;
            V3 spin;
            if (EvalPathFollower(c->follower, &mtx, &vel, &spin)) {
                vel.x *= 59.94f;
                vel.y *= 59.94f;
                vel.z *= 59.94f;
                spin.x *= 59.94f;
                spin.y *= 59.94f;
                spin.z *= 59.94f;
                if (c->grounded) {
                    mtx.origin.y = GetGroundHeightNoHint(mtx.origin.x, mtx.origin.z) + c->groundOffset;
                }
                ((RigidBody*)c->obj)->SetState((const RMtx*)&mtx, (const RVec3*)&vel, (const RVec3*)&spin);
            } else if (!lbl_8055E980) {
                lbl_8055E980 = 1;
                DebugPrint("%s", "pathman: would have used uninitialized memory before");
            }
            if (c->speed >= 0.0f) {
                if (IsPathFollowerAtEnd(c->follower)) {
                    if (c->loop) {
                        SetPathFollowerTime(c->follower, 0.0f);
                    } else {
                        c->active = 0;
                    }
                }
            } else if (IsPathFollowerAtStart(c->follower) && !c->loop) {
                c->active = 0;
            }
        }
    }
}

static inline int Trigger(PathMan* m, const char* object, const char* path) {
    bool any;
    any = strcmp(object, "*") == 0;
    int found = 0;
    for (int i = 0; i < m->count; i++) {
        PathClient* c = &m->clients[i];
        if ((any || strcmp(c->name, object) == 0) && SelectPathByName(c->follower, path)) {
            SetPathFollowerTime(c->follower, 0.0f);
            c->active = 1;
            found = 1;
            c->speed = 1.0f;
        }
    }
    return found;
}

inline int PathMan::Run(const char* args) {
    char object[0x40];
    char path[0x40];
    if (sscanf(args, "%s %s", object, path) == 2) {
        if (Trigger(this, object, path)) {
            fn_8013B490("pathman: triggered %s, %s", object, path);
        } else {
            fn_8013B490("pathman: %s, %s not found", object, path);
        }
    } else if (sscanf(args, "%s", path) == 1) {
        if (Trigger(this, "*", path)) {
            fn_8013B490("pathman: triggered %s", path);
        } else {
            fn_8013B490("pathman: %s not found", path);
        }
    }
    return 1;
}
