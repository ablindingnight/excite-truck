// Track objects (0x801F7A0C-0x801FC8A8, "eventwob" / "trackwob"): object classes read from value
// tables (frames, shadows, composite/animation/sound/obstacle descriptions with their physical
// shapes), placing objects from the objects files with difficulty and token filtering, the static
// object lists with their collision volumes, animated and sound objects, and drawing. Names are
// guesses apart from the strings.
// Talks to: world, animobj, animstream, model, sphcoll, event, carmodel, base64.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/modelinfo.h"
#include "game/sound.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include <math.h>
// This unit retains the weak root shape table after StaticObject's table.
#define COLLSHAPE_BASE_DECL
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/shapes.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include <stdarg.h>
#include "game/byteswap.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
void* memset(void* p, int c, u32 n);
void* memcpy(void* d, const void* s, u32 n);
int strcasecmp(const char* a, const char* b);
int strcmp(const char* a, const char* b);
char* strrchr(const char* s, int c);
int sprintf(char* s, const char* fmt, ...);
int vsprintf(char* buf, const char* fmt, va_list args);
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
}

#include "game/strcopy.h"

#include "game/strcat.h"


// An object being placed (0x3C).
struct PlacedObj {
    PlacedObj(void) {
        node = 0;
        flags = 0;
    }
    PlainValMatrix frame;     // offset 0x0
    u32 flags;        // offset 0x30
    ValueNode* node;  // offset 0x34
    s32 level;        // offset 0x38
};

#include "game/objdesc.h"
#include "game/cartypes.h"
#include "game/obstshape.h"

class ObjDesc;
class ObstacleObjDesc;

struct ClassReader {
    int (*match)(const char* type);
    ObjDesc* (*read)(ValueNode* vn);
};

struct SkipList {
    const char* names[3];
};

struct TypeList {
    const char* names[24];
};

struct ReaderList {
    ClassReader r[4];
};

s32 gNextObjectHandle = -20000;
static inline SkipList MakeSkipList() {
    const SkipList skip = {{"floater", "gfx", 0}};
    return skip;
}
static const TypeList sTypes = {{
    "ball",  "box1",    "box2",    "wedge",         "cone",      "barrel",      "wall",    "post",
    "horse", "ring",    "polyhedra", "barrier",     "wobble",    "tube",        "so_ball", "so_wall",
    "torch", "do_ball", "do_tube", "static_sphere", "phys_mesh", "corner_ball", "so_tube", "void",
}};

extern "C" {
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
void mrModelUnload(void* model);
void* mrModelLoad(const char* model, int a, int b);
void InitializeAnimationInstance(void* anim, void* stream, f32 t);
void ReleaseAnimRes(void* stream);
void FreeAnimationInstance(void* anim);
}

// A loaded class file (8).
struct ClassFile {
    ClassFile(const char* path) { table = TryLoadValueTable(path); }
    ~ClassFile(void) {
        if (table) {
            FreeValueTable(table);
        }
        table = 0;
    }
    ValueTable* table;  // offset 0x0
    ClassFile* next;    // offset 0x4
};

typedef int (*FacingFn)(const PlainValMatrix* f);

// A static object drawn from the lists (0x48).
struct StaticOb {
    StaticOb(ObstacleObjDesc* d, const PlainValMatrix* f, PlainValMatrix* v, s32 i);
    ~StaticOb(void) { mrModelUnload(model); }
    void* model;       // offset 0x0
    PlainValMatrix frame;      // offset 0x4
    PlainValMatrix* vol;       // offset 0x34
    FacingFn facing;   // offset 0x38
    s32 id;            // offset 0x3C
    u8 visible;        // offset 0x40
    u8 hidden;         // offset 0x41
    StaticOb* next;    // offset 0x44
};

// An animated object (0x6C).
struct TrackAnimObj {
    ~TrackAnimObj(void) {
        InitializeAnimationInstance(anim, 0, 0.0f);
        for (int i = 0; i < count; i++) {
            ReleaseAnimRes(streams[i]);
        }
        FreeAnimationInstance(anim);
    }
    PlainValMatrix frame;       // offset 0x0
    void* anim;         // offset 0x30
    void* streams[8];   // offset 0x34
    s32 count;          // offset 0x54
    u8 tag;             // offset 0x58
    u8 live;            // offset 0x59
    u8 f5A;             // offset 0x5A
    f32 liveRad2;       // offset 0x5C
    s32 state;          // offset 0x60
    const char* name;   // offset 0x64
    TrackAnimObj* next;     // offset 0x68
};

// A placed sound (0x18).
struct EWSound {
    EWSound(const PlacedObj* o);
    ~EWSound(void) {
        if (snd) {
            delete snd;
        }
        snd = 0;
    }
    PVec pos;        // offset 0x0
    u8 tag;          // offset 0xC
    Sound3D* snd;    // offset 0x10
    EWSound* next;   // offset 0x14
};


struct SolBuilder {
    SolBuilder(void) { head = 0; }
    ~SolBuilder(void) { head = 0; }
    StaticCollObject* head;  // offset 0x0
};

struct SolFile {
    s32 count;          // offset 0x0
    StaticCollObject** ents;    // offset 0x4
    u8 pad8[0x14 - 0x8];
    void (*done)(void*);  // offset 0x14
};

struct AnimSlot;

class WObj {
public:
    virtual ~WObj(void) {}
    virtual void Update(void);
    virtual void Draw(void) = 0;
    virtual void PostDraw(void);
};

class AnimObj : public WObj {
public:
    virtual ~AnimObj(void);
    virtual void Draw(void) = 0;
    virtual f32 Depth(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* s);
    PlainValMatrix frame;  // offset 0x4
    s32 offset;    // offset 0x34
    s16 flags;     // offset 0x38
};

class AnimModel : public AnimObj {
public:
    AnimModel(const char* msg, const char* model);  // msg: the physics message block (animobj.cpp)
    virtual ~AnimModel(void);
    virtual void Draw(void);
    void* model;  // offset 0x3C
};

struct ShadowRef {
    ShadowRef(void) {
        h = -1;
        extend = 0.0f;
        cutoff = 0.0f;
    }
    ~ShadowRef(void) {
        if (h != -1) {
            mrModelUnload((void*)h);
        }
    }
    s32 h;       // offset 0x0
    f32 extend;  // offset 0x4
    f32 cutoff;  // offset 0x8
};

// A static object with a shadow, drawn as an animated model (0x58).
class StaticObject : public AnimModel {
public:
public:
    StaticObject(const char* msg, const char* model, FacingFn fn, const ShadowDesc* s, int vis);
    virtual ~StaticObject(void);
    virtual void Draw(void);
    virtual void DrawShadow(void);
    int InitShadow(const ShadowDesc* s) {
        if (s->model) {
            shadow.h = (s32)mrModelLoad(s->model, 0, 0);
            shadow.extend = s->extend;
            shadow.cutoff = s->cutoff;
            return 1;
        }
        return 0;
    }
    FacingFn facing;      // offset 0x40
    ShadowRef shadow;     // offset 0x44
    u8 noDraw;            // offset 0x50
    StaticObject* next;   // offset 0x54
};

// ObjDesc (game/objdesc.h): its inline constructor.
inline ObjDesc::ObjDesc(int) {
    shadow.model = 0;
    shadow.extend = 0.0f;
    shadow.cutoff = 0.0f;
    shadow.count = 0;
    sibling = 0;
    next = 0;
    drop = -10.0f;
    hasFrame = 1;
    memset(name, 'a', sizeof(name));
    memset(model, 'a', sizeof(model));
    handle = (void*)-1;
}

// The physical description of an obstacle (0x84).
struct ObstacleDesc {
    ObstacleDesc(void);
    void Place(ValueNode* n, PlainValMatrix f, u32 fl) {
        frame = f;
        node = n;
        if (fl & 1) {
            flags = fl;
        }
    }
    u32 tag;          // offset 0x0
    u32 size;         // offset 0x4
    f32 mass;         // offset 0x8
    f32 inertia[3];   // offset 0xC
    PlainValMatrix frame;     // offset 0x18
    s32 surface;      // offset 0x48
    f32 friction;     // offset 0x4C
    s32 kind;         // offset 0x50
    u32 flags;        // offset 0x54
    union {
        f32 f[9];
        char name[0x24];
    } shape;          // offset 0x58
    s32 solId;        // offset 0x7C
    ValueNode* node;  // offset 0x80
};

class ObstacleObjDesc : public ObjDesc {
public:
public:
    ObstacleObjDesc(ValueNode* vn);
    virtual ~ObstacleObjDesc(void);
    virtual void Read(PlacedObj* o, ValueNode* vn);
    virtual void Create(const PlacedObj* o);
    virtual void Draw(const PlainValMatrix* f) const;
    virtual void Props(void* p, PlacedObj* o);
    ObstacleDesc phys;   // offset 0x10C
    u32 flags;           // offset 0x190
    const char* effect;  // offset 0x194
    s32 event;           // offset 0x198
    ValueNode* props;    // offset 0x19C
};

namespace {
class AnimDesc : public ObjDesc {
public:
    AnimDesc(ValueNode* vn);
    virtual ~AnimDesc(void);
    virtual void Create(const PlacedObj* o);
    bool HasModel(void) const { return animModel != 0; }
    PlainValMatrix place;            // offset 0x10C
    const char* animModel;   // offset 0x13C
    const char* streams[8];  // offset 0x140
    s32 numStreams;          // offset 0x160
    u8 looped;               // offset 0x164
    u8 streaming;            // offset 0x165
};
}  // namespace

class SoundDesc : public ObjDesc {
public:
    SoundDesc(void) : ObjDesc(0) {}
    virtual ~SoundDesc(void);
    virtual void Create(const PlacedObj* o);
    virtual void Props(void* p, PlacedObj* o);
};



struct RaceSlot {
    s32 type;       // offset 0x0
    u8 pad4[0x6C - 0x4];
    s32 vehicle;    // offset 0x6C
    u8 pad70[0x78 - 0x70];
};

// The race's object slots and how many are used.
struct RaceSlotList {
    RaceSlot slots[8];    // offset 0x0
    s32 count;            // offset 0x3C0
};

struct RaceDesc {
    char track[0x20];     // offset 0x0
    RaceSlotList list;    // offset 0x20
};

#include "game/vecmatrix.h"

#include "game/settings.h"

#include "game/tableref.h"
#include "game/mathutil.h"

struct ObjMsg {
    s32 id;      // offset 0x0
    u8 visible;  // offset 0x4
};

struct EWState {
    u8 cur;   // tag given to new objects
    u8 view;  // tag being shown
};


extern "C" {
int DecodeBase64String(void* out, int size, const char* text);
s32 GetDifficultyLevelIndex(const char* level);
s32 GetDifficultyLevel(void);
void* LoadModelInfo(const char* model);
void ReleaseModelInfo(void* model);
void DrawModelMasked(void* model, const PlainValMatrix* f, int a, int mode);
void DrawModelShadowVolume(void* model, const PlainValMatrix* f, int a, f32 alpha);
void TransformPointByMtx(void* out, const void* p, const PlainValMatrix* m);
s32 GetSurfaceTypeId(const char* surface);
void GamePanic(const char* fmt, ...);
void DebugPrint(const char* fmt, ...);
ValueNode* GetEmptyValueNode(void);
void OnObjectPlaced(ObjDesc* d, PlacedObj* o);
void fn_80204014(void* p, ValueNode* node, ValueNode* props);
extern "C++" Settings* GetRaceEventInfo(void);
void fn_8020401C(RaceDesc* r);
void fn_80204020(void);
int IsTrackObjectsLoaded(void);
void fn_80204050(void);
void fn_80203FF8(void);
void RegisterEventHandler(int (*cb)(ObjMsg*), int type);
void EventUnInstallHandler(int (*cb)(ObjMsg*));
void* CreateAnimationInstance(const char* model, int streaming, int c);
void* LoadAnimationResource(const char* stream);
void SetAnimationLoopMode(void* anim, int once);
void LoadAnimationFrameData(void* anim, f32 dt);
int IsAnimInstFinished(void* anim);
void DrawAnimInst(void* anim, TrackAnimObj* a);
int RandomIntInRange(int a, int b, int n);
f32 GetWorldFrameTime(void);
const VecMatrix* GetViewCamera(int view);  // the view camera (world.cpp's ViewState)
int GetMaxStreamedAnims(void);
void RegisterAnimObj(AnimObj* o);
f32 GetViewAspectScale(int view);
int SwapCullMode(int mode);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void fn_802C7AD4(void);
PVec* GetLightDirection(void);
PlainValMatrix* GetCameraMatrix(void);
f32 GetSquaredDistanceToCamera(const PVec* p);
void* BuildStaticCollisionTable(SolBuilder* b);
void PhysTaskSetSolGroup(void*);
SolFile* LoadSolFile(const char* name);
void GetGroundHeightAt(f32 x, f32 z, f32* y, int a);
f32 GetGroundHeightNoHint(f32 x, f32 z);
void AddStaticShadow(const char* model, const PlainValMatrix* f, u32 mask, f32 extend, f32 cutoff);
void RegisterShadowCaster(StaticObject* o);
void SpawnBigRing(const PlacedObj* o, f32 a);
void AddManualFabric(const char* table, const PlacedObj* o);
Sound3D* Create3DSound(const char* name, int cls, const RVec3* vel, const PVec* pos);
}

// A new solid object, tagged for the allocator.
inline StaticCollObject* NewSolObj(s32 id, s32 event, CollShape* s, const PlainValMatrix* f, ValueNode* node) {
    return new ("StaticObject") StaticCollObject(id, event, s, f, node);
}

extern f32 __float_epsilon[];

#include "game/sunelev.h"
RVec3 gZeroSoundVelocity(0.0f, 0.0f, 0.0f);
ObjDesc* gObjDescs;
u8 gTrackObjectsLoading;
EWState gTrackObjectViewTags;
u8 gInvincibilityTokensDisabled;
ClassFile* gClassFiles;
StaticObject* gStaticObjectList;
StaticOb* gStaticObList;
StaticOb* gStaticObjects;
StaticOb** gSortedStaticObjects;
s32 gStaticObjectCount;
TrackAnimObj* gTrackAnimObjects;
TrackAnimObj* lbl_8055EC60;
s32 gStreamedAnimCount;
ValueNode* gAnimObjectProperties;
EWSound* gEWSounds;
ValueNode* gObstacleSoundProps;
SolBuilder* gTrackSolBuilder;
s32 gNextSolObjectId;
u8 gPlacedObjectAlternate;

static inline void Lift(PlainValMatrix* f, f32 h) {
    f->origin.x += f->basis.y.x * h;
    f->origin.y += f->basis.y.y * h;
    f->origin.z += f->basis.y.z * h;
}

static inline int IsSkipType(ValueNode* vn) {
    int i;
    SkipList skip = MakeSkipList();
    const char* type = vn->GetValue("type");
    for (i = 0; skip.names[i]; i++) {
        if (strcasecmp(skip.names[i], type) == 0) {
            return 1;
        }
    }
    return 0;
}

static inline void StartAnim(TrackAnimObj* a) {
    if (a->state != 1) {
        int i = RandomIntInRange(0, 0, a->count);
        InitializeAnimationInstance(a->anim, a->streams[i], 0.0f);
    } else {
        InitializeAnimationInstance(a->anim, 0, 0.0f);
    }
}

static inline int FacingMode(const PlainValMatrix* f, const PVec* axis) {
    PlainValMatrix* cam = GetCameraMatrix();
    PVec d;
    d.x = f->origin.x - cam->origin.x;
    d.y = f->origin.y - cam->origin.y;
    d.z = f->origin.z - cam->origin.z;
    int behind = PSVECDotProduct(&d, axis) < 0.0f;
    return (behind ? 0x10 : 0x20) | 1;
}

extern "C" {

int IsTrackObjDrawEnabled(void) { return 1; }

// Make the basis right-handed.
void FixRightHandedBasis(PlainValMatrix* f) {
    PVec c;
    PSVECCrossProduct(&f->basis.x, &f->basis.y, &c);
    if (PSVECDotProduct(&c, &f->basis.z) < 0.0f) {
        f->basis.x.x *= -1.0f;
        f->basis.x.y *= -1.0f;
        f->basis.x.z *= -1.0f;
    }
}

int ReadValueForKey(ValueNode* vn, const char* key, void* out, int size) {
    int r = 0;
    if (vn->Has(key)) {
        r = DecodeBase64String(out, size, vn->GetValue(key));
    }
    return r;
}

void ReadOFrameTransform(PlainValMatrix* f, ValueNode* vn, const char* key) {
    if (ReadValueForKey(vn, key, f, sizeof(PlainValMatrix))) {
        int i;
        u32* w = (u32*)f;
        for (i = 0; i < 12; i++) {
            SwapWord(&w[i]);
        }
    } else {
        f->basis.x.Set(vn->GetVec3("basis_x"));
        f->basis.y.Set(vn->GetVec3("basis_y"));
        f->basis.z.Set(vn->GetVec3("basis_z"));
        f->origin.Set(vn->GetVec3("origin"));
    }
    FixRightHandedBasis(f);
}
}

void ObjDesc::Read(PlacedObj* o, ValueNode* vn) {
    if (vn->Has("unfloat_frame64")) {
        ReadOFrameTransform(&o->frame, vn, "unfloat_frame64");
        Lift(&o->frame, drop);
    }
    if (vn->Has("difficulty_level")) {
        o->level = GetDifficultyLevelIndex(vn->GetValue("difficulty_level"));
    } else {
        o->level = GetDifficultyLevel();
    }
    o->node = vn;
}

extern "C" {

void CalculateDropHeight(ValueNode* vn, ObjDesc* d) {
    if (d->model[0]) {
        ModelInfo* m = (ModelInfo*)LoadModelInfo(d->model);
        d->drop = 0.0254f + -m->box[2];
        ReleaseModelInfo(m);
    } else {
        d->drop = 0.0f;
    }
    d->drop = vn->GetFloat("drop_height", d->drop);
}

int InitializeFrameFromLocal(PlainValMatrix* f, ValueNode* vn, const PlainValMatrix* parent) {
    ValueNode* lf = vn->FindChild("local_frame");
    if (lf) {
        ReadOFrameTransform(f, lf, "frame64");
    } else {
        f->Identity();
    }
    if (parent) {
        TransformPointByMtx(&f->origin, &f->origin, parent);
        Mat3Mul(&f->basis, &f->basis, &parent->basis);
    }
    return lf || parent;
}

void ParseShadowDescriptor(ShadowDesc* s, ValueNode* vn) {
    s->model = vn->GetValue("model");
    s->extend = vn->GetFloat("extend_dist");
    s->cutoff = vn->GetFloat("cutoff_dist");
    int n = 0;
    for (int i = 0; vn->GetChildAt(i); i++) {
        ValueNode* c = vn->GetChildAt(i);
        if (strcasecmp(c->GetName(), "group") == 0) {
            s->groups[n].normal.Set(c->GetVec3("normal"));
            s->groups[n].id = c->GetIntValue("id");
            n++;
        }
    }
    s->count = n;
}

int IsCompositeType(const char* type) { return strcasecmp(type, "composite") == 0; }

int IsAnimationType(const char* type) { return strcasecmp(type, "animation") == 0; }

static inline const char* ObstacleSoundKey() { return "sound"; }

int IsObstacleSoundType(const char* type) { return strcasecmp(type, ObstacleSoundKey()) == 0; }

ObjDesc* ParseObjectChildren(ValueNode* vn);
ObjDesc* CreateAnimDesc(ValueNode* vn);
ObjDesc* CreateSoundDescriptor(ValueNode* vn);
ObjDesc* CreateObstacleDescriptor(ValueNode* vn);

static const ReaderList sReaders = {{
    {IsCompositeType, ParseObjectChildren},
    {IsAnimationType, CreateAnimDesc},
    {IsObstacleSoundType, CreateSoundDescriptor},
    {0, CreateObstacleDescriptor},
}};

ObjDesc* ParseObjectDescription(ValueNode* vn, const PlainValMatrix* parent, int named) {
    const char* type = vn->GetValue("type");
    ReaderList readers = sReaders;
    ObjDesc* d = 0;
    u32 i;
    for (i = 0; i < 4; i++) {
        if (!readers.r[i].match || readers.r[i].match(type)) {
            d = readers.r[i].read(vn);
            break;
        }
    }
    if (!IsCompositeType(type)) {
        SafeStrCopy(d->model, vn->GetValue("model"), sizeof(d->model));
        d->hasFrame = InitializeFrameFromLocal(&d->frame, vn, parent);
        CalculateDropHeight(vn, d);
        d->forbidden = vn->GetBool("forbidden_in_objects_file", 0);
        if (vn->FindChild("shadow")) {
            ParseShadowDescriptor(&d->shadow, vn->FindChild("shadow"));
        }
    } else {
        d->drop = vn->GetFloat("drop_height", d->drop);
    }
    if (named) {
        SafeStrCopy(d->name, vn->GetValue("name"), sizeof(d->name));
    }
    return d;
}

inline AnimDesc::AnimDesc(ValueNode* vn) : ObjDesc(0) {
    char key[32];
    animModel = vn->GetString("anim_model", vn->GetValue("model"));
    streams[0] = vn->GetValue("anim_stream");
    for (numStreams = 1; numStreams < 8; numStreams++) {
        sprintf(key, "anim_stream%d", numStreams + 1);
        if (!vn->Has(key)) {
            break;
        }
        streams[numStreams] = vn->GetValue(key);
    }
    looped = vn->GetBool("looped", 1);
    streaming = vn->GetBool("streaming", 1);
    vn->GetValue("name");
}

ObjDesc* CreateAnimDesc(ValueNode* vn) { return new ("AnimDI") AnimDesc(vn); }

ObjDesc* CreateSoundDescriptor(ValueNode* vn) { return new ("SoundDI") SoundDesc; }

int IsTypeInSkipList(ValueNode* vn);
int ParseObstacleData(ObstacleDesc* d, ValueNode* vn);

static inline void ReadObstacle(ObstacleObjDesc* d, ValueNode* vn) {
    d->flags = 0;
    d->phys.tag = 0;
    ParseObstacleData(&d->phys, vn);
    if (!IsTypeInSkipList(vn)) {
        d->flags |= 4;
    }
    if (vn->GetBool("facing_test", 0)) {
        d->flags |= 1;
    }
    if (vn->GetBool("refloat_on_load", 0)) {
        d->flags |= 0x100;
    }
    if (vn->GetBool("facing_x_test", 0)) {
        d->flags |= 0x20;
    }
    if (vn->GetBool("fabric", 0)) {
        d->flags |= 0x40;
        d->effect = vn->GetValue("effect");
    } else {
        d->effect = "";
    }
    if (vn->GetBool("draw_last", 0)) {
        d->flags |= 0x80;
    }
    if (vn->GetBool("onesided", 0)) {
        d->flags |= 0x200;
    }
    d->event = vn->GetInt("sobj_event", -1);
    d->props = vn->FindChild("default_properties");
}

inline ObstacleObjDesc::ObstacleObjDesc(ValueNode* vn) { ReadObstacle(this, vn); }

ObjDesc* CreateObstacleDescriptor(ValueNode* vn) {
    return new ("ObstacleDI") ObstacleObjDesc(vn);
}

int IsTypeInSkipList(ValueNode* vn) {
    SkipList skip = MakeSkipList();
    const char* type = vn->GetValue("type");
    const char** p;
    for (p = skip.names; *p; p++) {
        if (strcasecmp(*p, type) == 0) {
            return 1;
        }
    }
    return 0;
}
}

static inline u32 FindShape(ValueNode* vn) {
    TypeList names = sTypes;
    const char* type = vn->GetValue("type");
    u32 i = 0;
    while (strcasecmp(names.names[i], type) != 0) {
        if (++i == kObstShapeCount) {
            GamePanic("Unknown obj type: \"%s\"", type);
        }
    }
    return i;
}

static inline void ReadShape(ObstacleDesc* d, ValueNode* vn) {
    u32 i = FindShape(vn);
    d->kind = i;
    switch (i) {
    case kObstBall:
    case kObstSoBall:
    case kObstDoBall:
    case kObstStaticSphere:
        d->shape.f[0] = vn->GetFloat("rad");
        break;
    case kObstBox1:
    case kObstBox2:
    case kObstWedge:
    case kObstWall:
    case kObstSoWall:
        d->shape.f[0] = vn->GetFloat("dx");
        d->shape.f[1] = vn->GetFloat("dy");
        d->shape.f[2] = vn->GetFloat("dz");
        break;
    case kObstCone:
        d->shape.f[0] = vn->GetFloat("bottom_rad");
        d->shape.f[1] = vn->GetFloat("top_rad");
        d->shape.f[2] = vn->GetFloat("hit");
        break;
    case kObstHorse:
        d->shape.f[0] = vn->GetFloat("hit");
        d->shape.f[1] = vn->GetFloat("wid");
        d->shape.f[2] = vn->GetFloat("len");
        break;
    case kObstBarrel:
    case kObstPost:
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("hit");
        break;
    case kObstRing:
        d->shape.f[0] = vn->GetFloat("inner_rad");
        d->shape.f[1] = vn->GetFloat("ring_rad");
        break;
    case kObstPolyhedra:
        SafeStrCopy(d->shape.name, vn->GetString("phys_model", ""), 16);
        if (!d->shape.name[0]) {
            char* dot;
            SafeStrCopy(d->shape.name, vn->GetString("model", ""), 16);
            dot = strrchr(d->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(d->shape.name, ".pln", 16);
            }
        }
        break;
    case kObstPhysMesh:
        SafeStrCopy(d->shape.name, vn->GetString("phys_model", ""), 16);
        if (!d->shape.name[0]) {
            char* dot;
            SafeStrCopy(d->shape.name, vn->GetString("model", ""), 16);
            dot = strrchr(d->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(d->shape.name, ".msh", 16);
            }
        }
        break;
    case kObstBarrier: {
        u8* m = (u8*)LoadModelInfo(vn->GetValue("model"));
        memcpy(&d->shape, m + 0x2C, 0x1C);
        d->shape.f[6] = vn->GetFloat("front_top_z_adjust", 0.0f);
        ReleaseModelInfo(m);
        break;
    }
    case kObstWobble:
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("hit");
        break;
    case kObstTube:
    case kObstDoTube:
    case kObstSoTube:
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("len");
        d->shape.f[2] = 9.81f * vn->GetFloat("rolling_linear_decel_g", 0.0f);
        break;
    case kObstTorch: {
        d->shape.f[0] = vn->GetFloat("dx");
        d->shape.f[1] = vn->GetFloat("dy");
        d->shape.f[2] = vn->GetFloat("dz");
        ((PVec*)&d->shape.f[3])->Set(vn->GetVec3("fire_offset"));
        break;
    }
    case kObstCornerBall: {
        SafeStrCopy(&d->shape.name[0x14], vn->GetValue("model"), 16);
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("y_rad", d->shape.f[0]);
        ((PVec*)&d->shape.f[2])->Set(vn->GetVec3("offset"));
        break;
    }
    }
}

extern "C" {

int ParseObstacleData(ObstacleDesc* d, ValueNode* vn) {
    if (!IsSkipType(vn)) {
        d->tag = 'OBST';
        d->size = sizeof(ObstacleDesc);
        d->flags = 0;
        if (vn->Has("collide_ground")) {
            if (vn->GetBoolValue("collide_ground")) {
                d->flags |= 4;
            } else {
                d->flags |= 8;
            }
        }
        d->node = 0;
        d->mass = vn->GetFloat("mass", 1000.0f);
        d->inertia[0] = vn->GetFloat("mx", 10000.0f);
        d->inertia[1] = vn->GetFloat("my", 10000.0f);
        d->inertia[2] = vn->GetFloat("mz", 10000.0f);
        d->surface = vn->Has("surf_type") ? GetSurfaceTypeId(vn->GetValue("surf_type")) : 100;
        d->friction = vn->GetFloat("friction", 1.0f);
        ReadShape(d, vn);
        return 1;
    }
    d->tag = 0;
    return 0;
}
}

ObstacleDesc::ObstacleDesc(void) {}

ObjDesc::ObjDesc(void) {
    shadow.model = 0;
    shadow.extend = 0.0f;
    shadow.cutoff = 0.0f;
    shadow.count = 0;
    sibling = 0;
    next = 0;
    drop = -10.0f;
    hasFrame = 1;
    memset(name, 'a', sizeof(name));
    memset(model, 'a', sizeof(model));
    handle = (void*)-1;
}

extern "C" {

ObjDesc* ParseObjectChildren(ValueNode* vn) {
    PlainValMatrix f;
    const PlainValMatrix* parent = 0;
    ObjDesc* list;
    ValueNode* c;
    int i;
    if (InitializeFrameFromLocal(&f, vn, 0)) {
        parent = &f;
    }
    list = 0;
    i = 0;
    while ((c = vn->GetChildAt(i)) != 0) {
        if (strcmp(c->GetName(), "object") == 0) {
            ObjDesc* d = ParseObjectDescription(c, parent, 0);
            d->sibling = list;
            list = d;
        }
        i++;
    }
    return list;
}

void AddObjDesc(ObjDesc** list, ObjDesc* d);

ObjDesc* RegisterObjDesc(ValueNode* vn) {
    ObjDesc* d = ParseObjectDescription(vn, 0, 1);
    AddObjDesc(&gObjDescs, d);
    return d;
}

void AddObjDesc(ObjDesc** list, ObjDesc* d) {
    d->next = *list;
    *list = d;
}

int IsDynoNode(ValueNode* vn) { return strcasecmp(vn->GetName(), "dyno") == 0; }

int IsObjectPropertiesNode(ValueNode* vn) { return strcasecmp(vn->GetName(), "object_properties") == 0; }

void LoadClassFile(const char* fmt, ...) {
    char buf[0x100];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    ClassFile* e = new ("class_file") ClassFile(buf);
    if (e->table) {
        e->next = gClassFiles;
        gClassFiles = e;
    } else {
        delete e;
    }
}

ValueNode* FindNamedValueNode(int (*pred)(ValueNode*), const char* name) {
    ValueNode* n = 0;
    ClassFile* e = gClassFiles;
    while (!n && e) {
        int i = 0;
        while ((n = e->table->GetChild(i)) != 0) {
            if (pred(n) && strcasecmp(n->GetValue("name"), name) == 0) {
                break;
            }
            i++;
        }
        e = e->next;
    }
    if (!n) {
        GamePanic("Can't find \"%s\"", name);
    }
    return n;
}

ValueNode* FindDynoNode(const char* name) { return FindNamedValueNode(IsDynoNode, name); }

ValueNode* FindObjectPropertiesNode(const char* name) { return FindNamedValueNode(IsObjectPropertiesNode, name); }

ObjDesc* FindOrCreateObjDesc(const char* name) {
    ObjDesc* d;
    for (d = gObjDescs; d; d = d->next) {
        if (strcasecmp(name, d->name) == 0) {
            break;
        }
    }
    if (!d) {
        d = RegisterObjDesc(FindDynoNode(name));
    }
    return d;
}

void CreatePlacedObject(ObjDesc* d, const PlacedObj* parent, u32 flags) {
    if (flags & 2) {
        u32 f;
        ObjDesc* c;
        f = d->sibling != 0;
        bool odd = !gPlacedObjectAlternate;
        gPlacedObjectAlternate = odd;
        if (odd) {
            f |= 2;
        }
        for (c = d; c; c = c->sibling) {
            PlacedObj p;
            TransformPointByMtx(&p.frame.origin, &c->frame.origin, &parent->frame);
            Mat3Mul(&p.frame.basis, &c->frame.basis, (const Mat3*)parent);
            ValueNode* node = parent->node;
            p.flags = f;
            p.node = node;
            c->Create(&p);
        }
    }
    if (flags & 1) {
        OnObjectPlaced(d, (PlacedObj*)parent);
    }
}

void CreateDynamicObject(ValueNode* vn, u32 flags) {
    const char* name = vn->GetValue("dyno");
    ObjDesc* d = FindOrCreateObjDesc(name);
    PlacedObj p;
    d->Read(&p, vn);
    if (d->forbidden && !(flags & 4)) {
        GamePanic("eventwob: Someone tried to create a \"%s\", which is not allowed.", d);
    }
    if (p.level != GetDifficultyLevel()) {
        DebugPrint("eventwob: rejecting a \"%s\" based on difficulty level", name);
    } else if (gInvincibilityTokensDisabled && strcmp(name, "Star") == 0) {
        DebugPrint("eventwob: rejecting \"%s\" because invincibility tokens are disabled", name);
    } else {
        CreatePlacedObject(d, &p, flags);
    }
}

void ProcessObjectChildren(ValueNode* vn, u32 flags) {
    ValueNode* c;
    int i = 0;
    while ((c = vn->GetChildAt(i)) != 0) {
        if (strcasecmp(c->GetName(), "object") == 0) {
            CreateDynamicObject(c, flags);
        }
        i++;
    }
}

void DeleteSiblingObjects(ObjDesc* d) {
    ObjDesc* c = d->sibling;
    while (c) {
        ObjDesc* n = c->sibling;
        delete c;
        c = n;
    }
}

void FreeObjDescs(ObjDesc** list) {
    ObjDesc* c = *list;
    while (c) {
        DeleteSiblingObjects(c);
        ObjDesc* n = c->next;
        delete c;
        c = n;
    }
    *list = 0;
}

void LoadObjectDefinitions(const char* file, u32 flags) {
    ValueTable* t = TryLoadValueTable(file);
    if (t) {
        if (t->HasChild("objects")) {
            ProcessObjectChildren(t->FindChild("objects"), flags);
        }
        FreeValueTable(t);
    }
}

void LoadTrackObjects(void) {
    TableRef r("eventwob", "objects");
    if (r.node) {
        ProcessObjectChildren(r.node, 3);
    }
    LoadObjectDefinitions("def_objects.val", 3);
    if (GetRaceEventInfo()->vals->GetBool("load_bonus_items", 0)) {
        LoadObjectDefinitions("bonusitems.val", 3);
    }
    LoadObjectDefinitions("trackwob.val", 2);
}

int CompareStaticObIds(const void* a, const void* b) { return (*(StaticOb**)a)->id - (*(StaticOb**)b)->id; }

void CountAndSortStaticObjects(void) {
    int n;
    gStaticObjectCount = 0;
    for (StaticOb* o = gStaticObList; o; o = o->next) {
        if (o->id >= 0) {
            gStaticObjectCount++;
        }
    }
    for (StaticOb* o = gStaticObjects; o; o = o->next) {
        if (o->id >= 0) {
            gStaticObjectCount++;
        }
    }
    if (gStaticObjectCount >= 1) {
        gSortedStaticObjects = new ("StaticGOB tab") StaticOb*[gStaticObjectCount];
        n = 0;
        for (StaticOb* o = gStaticObList; o; o = o->next) {
            if (o->id >= 0) {
                gSortedStaticObjects[n++] = o;
            }
        }
        for (StaticOb* o = gStaticObjects; o; o = o->next) {
            if (o->id >= 0) {
                gSortedStaticObjects[n++] = o;
            }
        }
        qsort(gSortedStaticObjects, gStaticObjectCount, 4, CompareStaticObIds);
    }
}

int UpdateStaticObjectVisibility(ObjMsg* m) {
    if (gSortedStaticObjects) {
        int lo = 0;
        int hi = gStaticObjectCount - 1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            StaticOb* o = gSortedStaticObjects[mid];
            if (m->id > o->id) {
                lo = mid + 1;
            } else if (m->id < o->id) {
                hi = mid - 1;
            } else {
                o->visible = m->visible;
                return 8;
            }
        }
    }
    return 8;
}

int AllPlayerVehiclesFlagged(RaceDesc* r) {
    RaceSlot* s;
    int found = 0;
    RaceSlotList* list = &r->list;
    s = list->slots;
    for (int i = 0; i < list->count; s++, i++) {
        if (s->type == kCarPlayer) {
            found = 1;
            if (!(FindVehicle(s->vehicle)->flags & 4)) {
                return 0;
            }
        }
    }
    return found;
}

void InitTrackObjects(RaceDesc* r) {
    gObjDescs = 0;
    LoadClassFile("race.res/obstacle.val");
    LoadClassFile("%s.trk/obstacle.val", r);
    LoadClassFile("trackwob.val");
    LoadClassFile("treeclass.val");
    gStaticObList = 0;
    gTrackObjectsLoading = 1;
    gStaticObjects = 0;
    gSortedStaticObjects = 0;
    gStaticObjectCount = 0;
    gInvincibilityTokensDisabled = AllPlayerVehiclesFlagged(r);
    gNextObjectHandle = -20000;
    gTrackSolBuilder = new ("SolBuilder") SolBuilder;
    gNextSolObjectId = 10000;
    gStreamedAnimCount = 0;
    gAnimObjectProperties = FindObjectPropertiesNode("anim");
    gObstacleSoundProps = FindObjectPropertiesNode(ObstacleSoundKey());
    fn_8020401C(r);
    RegisterEventHandler(UpdateStaticObjectVisibility, 0xC);
}

void DeleteStaticObList(StaticOb** list);
void ClearAnimationObjectList(TrackAnimObj** list);
void DeleteClassFileList(ClassFile** list);
void ClearSoundList(EWSound** list);

void ShutdownTrackObjects(void) {
    EventUnInstallHandler(UpdateStaticObjectVisibility);
    fn_80204020();
    gObstacleSoundProps = 0;
    delete gTrackSolBuilder;
    gTrackSolBuilder = 0;
    if (gSortedStaticObjects) {
        delete[] gSortedStaticObjects;
    }
    DeleteStaticObList(&gStaticObList);
    DeleteStaticObList(&gStaticObjects);
    ClearAnimationObjectList(&gTrackAnimObjects);
    ClearAnimationObjectList(&lbl_8055EC60);
    FreeObjDescs(&gObjDescs);
    DeleteClassFileList(&gClassFiles);
    ClearSoundList(&gEWSounds);
}

void DeleteStaticObList(StaticOb** list) {
    StaticOb* c = *list;
    while (c) {
        StaticOb* n = c->next;
        delete c;
        c = n;
    }
    *list = 0;
}

void ClearAnimationObjectList(TrackAnimObj** list) {
    TrackAnimObj* c = *list;
    while (c) {
        TrackAnimObj* n = c->next;
        delete c;
        c = n;
    }
    *list = 0;
}

void DeleteClassFileList(ClassFile** list) {
    ClassFile* c = *list;
    while (c) {
        ClassFile* n = c->next;
        delete c;
        c = n;
    }
    *list = 0;
}

void ClearSoundList(EWSound** list) {
    EWSound* c = *list;
    while (c) {
        EWSound* n = c->next;
        delete c;
        c = n;
    }
    *list = 0;
}

void ResetTrackObjects(void) {
    StaticOb* o;
    TrackAnimObj* a;
    for (o = gStaticObList; o; o = o->next) {
        o->visible = 1;
    }
    for (o = gStaticObjects; o; o = o->next) {
        o->visible = 1;
    }
    for (a = gTrackAnimObjects; a; a = a->next) {
        if (a->count > 0) {
            StartAnim(a);
        }
    }
}

void fn_801FA298(void*) {
    if (!IsTrackObjectsLoaded()) {
        LoadTrackObjects();
    }
}

static inline int IsLive(TrackAnimObj* a, int near) { return a->live && near; }

void UpdateTrackAnimsAndSounds(void) {
    Sound3D* snd;
    f32 dt = GetWorldFrameTime();
    TrackAnimObj* a;
    EWSound* s;
    for (a = gTrackAnimObjects; a; a = a->next) {
        int near = PSVECSquareDistance(&GetViewCamera(0)->origin, &a->frame.origin) < a->liveRad2;
        int act;
        int state = a->state;
        if (state != 2) {
            act = 0;
            if (IsLive(a, near) && a->tag == gTrackObjectViewTags.view) {
                act = 1;
            }
            switch (state) {
            case 0:
                if (!act) {
                    gStreamedAnimCount--;
                    a->state = 1;
                    StartAnim(a);
                }
                break;
            case 1:
                if (act && gStreamedAnimCount < GetMaxStreamedAnims()) {
                    gStreamedAnimCount++;
                    a->state = 0;
                    StartAnim(a);
                }
                break;
            }
        }
        LoadAnimationFrameData(a->anim, dt);
        if (a->count > 1 && IsAnimInstFinished(a->anim)) {
            StartAnim(a);
        }
    }
    for (s = gEWSounds; s; s = s->next) {
        snd = s->snd;
        if (snd) {
            if (s->tag == gTrackObjectViewTags.view) {
                snd->stop = 0;
                snd->loop = 1;
                snd->start = 1;
            } else {
                snd->stop = 1;
                snd->restart = 0;
            }
        }
    }
    fn_80203FF8();
}

void DrawTrackObjects(void) {
    StaticOb* o;
    TrackAnimObj* a;
    for (o = gStaticObjects; o; o = o->next) {
        if (!o->hidden && o->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(o->model, o->vol ? o->vol : &o->frame, -1, -15);
        }
    }
    for (a = gTrackAnimObjects; a; a = a->next) {
        if (IsTrackObjDrawEnabled() && a->tag == gTrackObjectViewTags.view) {
            DrawAnimInst(a->anim, a);
        }
    }
}

void fn_801FA618(void) {
    u32 flags = GetWorldRaceOpts()->flags;
    int mode = 2;
    if (flags & 2) {
        mode = 1;
    }
    int old = SwapCullMode(mode);
    StaticObject* s;
    BeginModelQueue();
    for (s = gStaticObjectList; s; s = s->next) {
        if (s->noDraw && IsTrackObjDrawEnabled()) {
            DrawModelMasked(s->model, &s->frame, -1, -15);
        }
    }
    DrawAllTexPriorities();
    fn_802C7AD4();
    SwapCullMode(old);
}

void DrawStaticObList(void) {
    StaticOb* o;
    for (o = gStaticObList; o; o = o->next) {
        if (!o->hidden && o->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(o->model, o->vol ? o->vol : &o->frame, -1, -15);
        }
    }
}

void fn_801FA738(void) {
    u32 flags = GetWorldRaceOpts()->flags;
    int mode = 2;
    if (flags & 2) {
        mode = 1;
    }
    int old = SwapCullMode(mode);
    StaticOb* o;
    BeginModelQueue();
    for (o = gStaticObList; o; o = o->next) {
        if (o->hidden && o->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(o->model, o->vol ? o->vol : &o->frame, -1, -15);
        }
    }
    DrawAllTexPriorities();
    fn_802C7AD4();
    SwapCullMode(old);
}

void PlaceObjectWithLift(const char* name, const PlainValMatrix* f, ValueNode* node) {
    PlacedObj p;
    p.frame = *f;
    p.node = node;
    ObjDesc* d = FindOrCreateObjDesc(name);
    Lift(&p.frame, d->drop);
    CreatePlacedObject(d, &p, 2);
}

PlainValMatrix* AddSolObj(CollShape* s, const PlainValMatrix* f, s32 event) {
    s32 id = gNextSolObjectId++;
    SolBuilder* b;
    ValueNode* node = GetEmptyValueNode();
    b = gTrackSolBuilder;
    StaticCollObject* o = NewSolObj(id, event, s, f, node);
    o->next = b->head;
    b->head = o;
    return &o->pose;
}

void FinishTrackObjects(void) {
    CountAndSortStaticObjects();
    PhysTaskSetSolGroup(BuildStaticCollisionTable(gTrackSolBuilder));
    gTrackObjectsLoading = 0;
}

void LoadTrackObjectVolumes(void) {
    SolFile* f = LoadSolFile("track.sol");
    StaticOb* o;
    if (f) {
        for (int i = 0; i < gStaticObjectCount; i++) {
            StaticOb* s = gSortedStaticObjects[i];
            for (int j = 0; j < f->count; j++) {
                StaticCollObject* e = f->ents[j];
                if ((s32)e->f38 == s->id) {
                    s->vol = &e->pose;
                    break;
                }
            }
        }
        f->done(f);
    }
    fn_80204050();
    for (o = gStaticObList; o; o = o->next) {
        if (!o->vol) {
            GetGroundHeightAt(o->frame.origin.x, o->frame.origin.z, &o->frame.origin.y, 0);
        }
    }
    for (o = gStaticObjects; o; o = o->next) {
        if (!o->vol) {
            GetGroundHeightAt(o->frame.origin.x, o->frame.origin.z, &o->frame.origin.y, 0);
        }
    }
}

// Same body as ReadShape, not a call to it: an inline's temporaries ascend on the stack, these descend, so this copy was
// the plain function the compiler also inlined into ParseObstacleData (-inline auto). Source order forces the second copy here.
void ParseObstacleShapeData(ObstacleDesc* d, ValueNode* vn) {
    u32 i = FindShape(vn);
    d->kind = i;
    switch (i) {
    case kObstBall:
    case kObstSoBall:
    case kObstDoBall:
    case kObstStaticSphere:
        d->shape.f[0] = vn->GetFloat("rad");
        break;
    case kObstBox1:
    case kObstBox2:
    case kObstWedge:
    case kObstWall:
    case kObstSoWall:
        d->shape.f[0] = vn->GetFloat("dx");
        d->shape.f[1] = vn->GetFloat("dy");
        d->shape.f[2] = vn->GetFloat("dz");
        break;
    case kObstCone:
        d->shape.f[0] = vn->GetFloat("bottom_rad");
        d->shape.f[1] = vn->GetFloat("top_rad");
        d->shape.f[2] = vn->GetFloat("hit");
        break;
    case kObstHorse:
        d->shape.f[0] = vn->GetFloat("hit");
        d->shape.f[1] = vn->GetFloat("wid");
        d->shape.f[2] = vn->GetFloat("len");
        break;
    case kObstBarrel:
    case kObstPost:
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("hit");
        break;
    case kObstRing:
        d->shape.f[0] = vn->GetFloat("inner_rad");
        d->shape.f[1] = vn->GetFloat("ring_rad");
        break;
    case kObstPolyhedra:
        SafeStrCopy(d->shape.name, vn->GetString("phys_model", ""), 16);
        if (!d->shape.name[0]) {
            char* dot;
            SafeStrCopy(d->shape.name, vn->GetString("model", ""), 16);
            dot = strrchr(d->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(d->shape.name, ".pln", 16);
            }
        }
        break;
    case kObstPhysMesh:
        SafeStrCopy(d->shape.name, vn->GetString("phys_model", ""), 16);
        if (!d->shape.name[0]) {
            char* dot;
            SafeStrCopy(d->shape.name, vn->GetString("model", ""), 16);
            dot = strrchr(d->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(d->shape.name, ".msh", 16);
            }
        }
        break;
    case kObstBarrier: {
        u8* m = (u8*)LoadModelInfo(vn->GetValue("model"));
        memcpy(&d->shape, m + 0x2C, 0x1C);
        d->shape.f[6] = vn->GetFloat("front_top_z_adjust", 0.0f);
        ReleaseModelInfo(m);
        break;
    }
    case kObstWobble:
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("hit");
        break;
    case kObstTube:
    case kObstDoTube:
    case kObstSoTube:
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("len");
        d->shape.f[2] = 9.81f * vn->GetFloat("rolling_linear_decel_g", 0.0f);
        break;
    case kObstTorch: {
        d->shape.f[0] = vn->GetFloat("dx");
        d->shape.f[1] = vn->GetFloat("dy");
        d->shape.f[2] = vn->GetFloat("dz");
        ((PVec*)&d->shape.f[3])->Set(vn->GetVec3("fire_offset"));
        break;
    }
    case kObstCornerBall: {
        SafeStrCopy(&d->shape.name[0x14], vn->GetValue("model"), 16);
        d->shape.f[0] = vn->GetFloat("rad");
        d->shape.f[1] = vn->GetFloat("y_rad", d->shape.f[0]);
        ((PVec*)&d->shape.f[2])->Set(vn->GetVec3("offset"));
        break;
    }
    }
}

s32 AllocObjectHandles(s32 n) { return gNextObjectHandle -= n; }
}

SoundDesc::~SoundDesc(void) {}

ObstacleObjDesc::~ObstacleObjDesc(void) {}

void ObstacleObjDesc::Read(PlacedObj* o, ValueNode* vn) {
    ObjDesc::Read(o, vn);
    if (flags & 0x100) {
        Lift(&o->frame, -drop);
        o->frame.origin.y = GetGroundHeightNoHint(o->frame.origin.x, o->frame.origin.z);
        Lift(&o->frame, drop);
    }
}

void ObstacleObjDesc::Draw(const PlainValMatrix* f) const {
    int mode;
    if (flags & 1) {
        mode = FacingMode(f, &f->basis.z);
    } else {
        mode = -15;
    }
    DrawModelMasked(handle, f, -1, mode);
}

void ObstacleObjDesc::Props(void* p, PlacedObj* o) { fn_80204014(p, o->node, props); }

static int FacingNone(const PlainValMatrix* f);
static int FacingZ(const PlainValMatrix* f);
static int FacingX(const PlainValMatrix* f);
extern "C" {
PlainValMatrix* CreateCollisionFrame(SolBuilder* b, s32 id, s32 event, CollShape* s, const PlainValMatrix* f, ValueNode* node);
CollShape* CreateTubeCollisionShape(const ObstacleDesc* d);
CollShape* CreateRingVol(const ObstacleDesc* d);
CollShape* CreatePolyShapeCollision(ObstacleDesc* d);
CollShape* CreateObstacleCollisionShape(const ObstacleDesc* d);
CollShape* CreateWallCollisionShape(const ObstacleDesc* d);
}

static inline FacingFn PickFacing(u32 fl) {
    if (fl & 0x20) {
        return FacingX;
    }
    if (fl & 1) {
        return FacingZ;
    }
    return FacingNone;
}


static inline void RotVec(const PlainValMatrix* m, const PVec* v, PVec* out) {
    if (out == v) {
        f32 x = Dot3(v->x, m->basis.x.x, v->y, m->basis.y.x, v->z, m->basis.z.x);
        f32 y = Dot3(v->x, m->basis.x.y, v->y, m->basis.y.y, v->z, m->basis.z.y);
        f32 z = Dot3(v->x, m->basis.x.z, v->y, m->basis.y.z, v->z, m->basis.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(v->x, m->basis.x.x, v->y, m->basis.y.x, v->z, m->basis.z.x);
        out->y = Dot3(v->x, m->basis.x.y, v->y, m->basis.y.y, v->z, m->basis.z.y);
        out->z = Dot3(v->x, m->basis.x.z, v->y, m->basis.y.z, v->z, m->basis.z.z);
    }
}

inline StaticOb::StaticOb(ObstacleObjDesc* d, const PlainValMatrix* f, PlainValMatrix* v, s32 i) {
    FacingFn fn = PickFacing(d->flags);
    u32 fl = d->flags;
    model = mrModelLoad(d->model, 0, 0);
    frame = *f;
    hidden = (fl >> 9) & 1;
    vol = v;
    facing = fn;
    id = i;
    if (d->shadow.model) {
        PVec* light = GetLightDirection();
        u32 mask = -1;
        int j = 0;
        if (d->shadow.count > 0) {
            for (; j < d->shadow.count; j++) {
                PVec n;
                RotVec(&frame, &d->shadow.groups[j].normal, &n);
                if (PSVECDotProduct(light, &n) < 0.0f) {
                    mask &= ~(1 << d->shadow.groups[j].id);
                }
            }
        }
        AddStaticShadow(d->shadow.model, &frame, mask, d->shadow.extend, d->shadow.cutoff);
    }
}

inline StaticObject::StaticObject(const char* msg, const char* mdl, FacingFn fn, const ShadowDesc* s, int vis)
    : AnimModel(msg, mdl) {
    facing = fn;
    if (InitShadow(s)) {
        RegisterShadowCaster(this);
    }
    noDraw = vis;
    if (vis) {
        next = gStaticObjectList;
        gStaticObjectList = this;
    } else {
        next = 0;
    }
}

template <class T> void PushObject(T** list, T* o) {
    o->next = *list;
    *list = o;
}
/* Helper name unproven: creates the static obstacle for a placed object. */
static inline StaticOb* CreateWallGob(ObstacleObjDesc* desc, const PlainValMatrix* frame, PlainValMatrix* solid, s32 id) {
    return new ("wall-gob") StaticOb(desc, frame, solid, id);
}
static inline const char* EventObjectTag(const char* tag = "EWObject") { return tag; }

static inline const char* ObstaclePathKey(const char* key = "path") { return key; }
static inline const char* SolidIdKey(const char* const& key = "sol_id") { return key; }

static inline PlainValMatrix* MakeVolume(ObstacleObjDesc* d, const PlacedObj* o, s32 id) {
    PlainValMatrix* vol = 0;
    CollShape* shape;
    switch (d->phys.kind) {
    case kObstWall:
    case kObstSoWall:
        shape = CreateWallCollisionShape(&d->phys);
        break;
    case kObstSoBall:
    case kObstStaticSphere:
        shape = CreateObstacleCollisionShape(&d->phys);
        break;
    case kObstPolyhedra:
        shape = CreatePolyShapeCollision(&d->phys);
        break;
    case kObstRing:
        shape = CreateRingVol(&d->phys);
        break;
    case kObstSoTube:
        shape = CreateTubeCollisionShape(&d->phys);
        break;
    default:
        GamePanic("eventwob: unhandled static object subtype %x", static_cast<unsigned int>(d->phys.kind));
        shape = 0;
        break;
    }
    if (shape) {
        shape->SetSurface(d->phys.surface);
        vol = CreateCollisionFrame(gTrackSolBuilder, id, d->event, shape, &o->frame, o->node);
    }
    return vol;
}

inline void ObstacleObjDesc::Create(const PlacedObj* o) {
    s32 sol = -1;
    phys.solId = sol;
    if (flags & 4) {
        int vol;
        if (o->node && o->node->Has(ObstaclePathKey())) {
            vol = 0;
        } else {
            vol = 0;
            u32 k = phys.kind - 6;
            if (k <= 16 && ((1 << k) & 0x12319)) {
                vol = 1;
            }
        }
        if (vol) {
            PlainValMatrix* sx;
            s32 id = gNextSolObjectId++;
            sx = MakeVolume(this, o, id);
            StaticOb* so = CreateWallGob(this, &o->frame, sx, id);
            if (flags & 0x80) {
                PushObject(&gStaticObjects, so);
            } else {
                PushObject(&gStaticObList, so);
            }
            if (flags & 2) {
                SpawnBigRing(o, phys.shape.f[0]);
            }
            if (flags & 0x40) {
                AddManualFabric(effect, o);
            }
        } else {
            u32 fl = o->flags;
            phys.frame = o->frame;
            phys.node = o->node;
            if (fl & 1) {
                phys.flags = fl;
            }
            bool vis = (flags >> 9) & 1;
            StaticObject* so =
                new (EventObjectTag()) StaticObject((const char*)&phys, model, PickFacing(flags), &shadow, vis);
            RegisterAnimObj(so);
        }
    } else {
        sol = o->node ? o->node->GetInt(SolidIdKey(), -1) : -1;
        StaticOb* so = CreateWallGob(this, &o->frame, 0, sol);
        if (flags & 0x80) {
            PushObject(&gStaticObjects, so);
        } else {
            PushObject(&gStaticObList, so);
        }
        if (flags & 2) {
            SpawnBigRing(o, phys.shape.f[0]);
        }
        if (flags & 0x40) {
            AddManualFabric(effect, o);
        }
    }
}

extern "C" {


}

static inline int FacingNone(const PlainValMatrix* f) { return -15; }

static inline int FacingZ(const PlainValMatrix* f) { return FacingMode(f, &f->basis.z); }

static inline int FacingX(const PlainValMatrix* f) { return FacingMode(f, &f->basis.x); }

extern "C" {

inline PlainValMatrix* CreateCollisionFrame(SolBuilder* b, s32 id, s32 event, CollShape* s, const PlainValMatrix* f, ValueNode* node) {
    StaticCollObject* o = NewSolObj(id, event, s, f, node);
    o->next = b->head;
    b->head = o;
    return &o->pose;
}

static inline const char* AllocTubeVolume(const char* tag = "ewcv:tubevol") { return tag; }

inline CollShape* CreateTubeCollisionShape(const ObstacleDesc* d) {
    return new (AllocTubeVolume()) TubeShape(50000.0f, 1.0f, d->shape.f[0], d->shape.f[1]);
}

static inline const char* AllocRingVolume(const char* tag = "ewcv:ringvol") { return tag; }

inline CollShape* CreateRingVol(const ObstacleDesc* d) {
    return new (AllocRingVolume()) RingVol(50000.0f, 1.0f, d->shape.f[0], d->shape.f[1]);
}

static inline const char* AllocPolyVolume(const char* tag = "ewcv:polyvol") { return tag; }

inline CollShape* CreatePolyShapeCollision(ObstacleDesc* d) {
    f32 k = 50000.0f;
    return new (AllocPolyVolume()) PolyShape(0, d->shape.name, k, d->friction);
}

static inline const char* AllocSphereVolume(const char* tag = "ewcv:spherevol") { return tag; }

inline CollShape* CreateObstacleCollisionShape(const ObstacleDesc* d) {
    f32 k = 50000.0f;
    return new (AllocSphereVolume()) SphereShape(0, 0, k, 0.2f, d->shape.f[0], RVec3(0.0f, 0.0f, 0.0f));
}

static inline const char* AllocWallVolume(const char* tag = "ewcv:wallvol") { return tag; }

inline CollShape* CreateWallCollisionShape(const ObstacleDesc* d) {
    f32 k = 50000.0f;
    return new (AllocWallVolume()) BoxShape(k, 0.2f, d->shape.f);
}
}

// The release build compiles this destructor's debug report out, as in JSystem's JSUInputStream::~JSUInputStream
// (`if (!isGood()) OS_REPORT(...)`, tp): the inline test that is left is what keeps the destructor's own vtable store.
// Accessor name and the reported condition are unproven.
inline AnimDesc::~AnimDesc(void) {
    if (!HasModel()) {
        // OS_REPORT(...): compiled out in the release build
    }
}




namespace {
static inline void AnimSetup(TrackAnimObj* a, AnimDesc* d, ValueNode* node) {
    a->name = "unknown";
    a->anim = CreateAnimationInstance(d->animModel, d->streaming != 0, 0);
    a->count = d->numStreams;
    for (int i = 0; i < a->count; i++) {
        a->streams[i] = LoadAnimationResource(d->streams[i]);
    }
    SetAnimationLoopMode(a->anim, a->count <= 1);
    if (d->streaming) {
        a->state = 1;
        a->live = 1;
        if (node && gAnimObjectProperties) {
            a->liveRad2 = node->GetFloat("live_radius", gAnimObjectProperties->GetFloat("live_radius"));
        } else {
            a->liveRad2 = 100.0f;
        }
        a->liveRad2 = a->liveRad2 * a->liveRad2;
    } else {
        a->state = 2;
        StartAnim(a);
    }
    a->f5A = 0;
    a->frame = d->place;
    a->next = 0;
    a->tag = gTrackObjectViewTags.cur;
}
}  // namespace
inline void AnimDesc::Create(const PlacedObj* o) {
    place = o->frame;
    TrackAnimObj* a = new ("val-gob") TrackAnimObj;
    if (a) {
        AnimSetup(a, this, o->node);
    }
    PushObject(&gTrackAnimObjects, a);
}

extern "C" {

}

static inline const char* ObstacleVolumeKey() { return "volume"; }

static inline f32 ParseSoundRadius(ValueNode* node, f32 range, const char* key = "near_distance") { return node->GetFloat(key, range); }

inline EWSound::EWSound(const PlacedObj* o) : pos(o->frame.origin) {
    f32 vol;
    const char* name;
    ValueNode* node = o->node;
    name = node->GetString(ObstacleSoundKey(), gObstacleSoundProps->GetValue(ObstacleSoundKey()));
    vol = node->GetFloat(ObstacleVolumeKey(), gObstacleSoundProps->GetFloat(ObstacleVolumeKey()));
    snd = Create3DSound(name, 8, &gZeroSoundVelocity, &pos);
    if (snd) {
        snd->SetVolume(vol);
        snd->radius = ParseSoundRadius(node, snd->radius);
    }
    tag = gTrackObjectViewTags.cur;
}

static inline const char* EventSoundTag(const char* tag = "EWSound") { return tag; }

inline void SoundDesc::Create(const PlacedObj* o) {
    EWSound* s = new (EventSoundTag()) EWSound(o);
    PushObject(&gEWSounds, s);
}

extern "C" {

}

inline void SoundDesc::Props(void* p, PlacedObj* o) { fn_80204014(p, o->node, gObstacleSoundProps); }

inline f32 ObjDesc::vf1C(void) { return 0.0f; }

inline void ObjDesc::vf20(void) {}

inline void ObjDesc::vf24(void) {}

static inline void Unlink(StaticObject** pp, StaticObject* o) {
    StaticObject* s;
    while ((s = *pp) != 0) {
        if (s == o) {
            *pp = o->next;
            break;
        }
        pp = &s->next;
    }
}

inline StaticObject::~StaticObject(void) { Unlink(&gStaticObjectList, this); }

inline void StaticObject::Draw(void) {
    if (!noDraw && IsTrackObjDrawEnabled()) {
        DrawModelMasked(model, &frame, -1, -15);
    }
}



inline void StaticObject::DrawShadow(void) {
    f32 s = GetViewAspectScale(-1);
    f32 s2 = s * s;
    f32 dd = GetSquaredDistanceToCamera(&frame.origin);
    f32 d2 = dd * s2;
    f32 a;
    if (d2 > shadow.cutoff * shadow.cutoff) {
        f32 d = (f32)sqrt(d2);
        a = LerpRange(0.0f, 5.0f, shadow.extend, 0.0f, d - shadow.cutoff);
    } else {
        a = shadow.extend;
    }
    if (!((f32)__fabs(a) <= __float_epsilon[0])) {
        DrawModelShadowVolume((void*)shadow.h, &frame, -1, a);
    }
}
