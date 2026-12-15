// Track objects (0x801F7A0C-0x801FC8A8, "eventwob" / "trackwob"): object classes read from value
// tables (frames, shadows, composite/animation/sound/obstacle descriptions with their physical
// shapes), placing objects from the objects files with difficulty and token filtering, the static
// object lists with their collision volumes, animated and sound objects, and drawing. Names are
// guesses apart from the strings.
// Talks to: world, animobj, animstream, model, sphcoll, event, carmodel, base64.
#include <stdio.h>
#include "game/vecmul.h"
#include <string.h>
#include "game/common.h"
#include "game/difficulty.h"
#include "game/random.h"
#include "game/surftype.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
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
    u8 one_sided;         // offset 0x41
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
    StaticObject(const char* msg, const char* model, FacingFn fn, const ShadowDesc* s, int one_sided);
    virtual ~StaticObject(void);
    virtual void Draw(void);
    virtual void DrawShadow(void);
    int InitShadow(const ShadowDesc* shadow_desc) {
        if (shadow_desc->model) {
            shadow.h = (s32)mrModelLoad(shadow_desc->model, 0, 0);
            shadow.extend = shadow_desc->extend;
            shadow.cutoff = shadow_desc->cutoff;
            return 1;
        }
        return 0;
    }
    FacingFn facing;      // offset 0x40
    ShadowRef shadow;     // offset 0x44
    u8 one_sided;            // offset 0x50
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
    void Place(ValueNode* properties, PlainValMatrix placement_frame, u32 placement_flags) {
        frame = placement_frame;
        node = properties;
        if (placement_flags & 1) {
            flags = placement_flags;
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
    virtual void Read(PlacedObj* placed_obj, ValueNode* node);
    virtual void Create(const PlacedObj* placed_obj);
    virtual void Draw(const PlainValMatrix* object_frame) const;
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
    virtual void Create(const PlacedObj* placed_obj);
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
    virtual void Create(const PlacedObj* placed_obj);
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
void* LoadModelInfo(const char* model);
void ReleaseModelInfo(void* model);
void DrawModelMasked(void* model, const PlainValMatrix* mtx, int a, int mode);
void DrawModelShadowVolume(void* model, const PlainValMatrix* frame, int a, f32 alpha);
void TransformPointByMtx(void* out, const void* p, const PlainValMatrix* m);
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
const VecMatrix* GetViewCamera(int view);  // the view camera (world.cpp's ViewState)
int GetMaxStreamedAnims(void);
void RegisterAnimObj(AnimObj* anim_obj);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void fn_802C7AD4(void);
PVec* GetLightDirection(void);
f32 GetSquaredDistanceToCamera(const PVec* point);
void* BuildStaticCollisionTable(SolBuilder* b);
void PhysTaskSetSolGroup(void*);
SolFile* LoadSolFile(const char* name);
void AddStaticShadow(const char* model, const PlainValMatrix* f, u32 mask, f32 extend, f32 cutoff);
void RegisterShadowCaster(StaticObject* caster);
void SpawnBigRing(const PlacedObj* o, f32 a);
void AddManualFabric(const char* table, const PlacedObj* frame);
Sound3D* Create3DSound(const char* name, int cls, const RVec3* vel, const PVec* pos);
}

// A new solid object, tagged for the allocator.
inline StaticCollObject* NewSolObj(s32 id, s32 event, CollShape* shape, const PlainValMatrix* placement_frame, ValueNode* node) {
    return new ("StaticObject") StaticCollObject(id, event, shape, placement_frame, node);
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

static inline void Lift(PlainValMatrix* placement_frame, f32 h) {
    placement_frame->origin.x += placement_frame->basis.y.x * h;
    placement_frame->origin.y += placement_frame->basis.y.y * h;
    placement_frame->origin.z += placement_frame->basis.y.z * h;
}

static inline int IsSkipType(ValueNode* node) {
    int i;
    SkipList skip = MakeSkipList();
    const char* type = node->GetValue("type");
    for (i = 0; skip.names[i]; i++) {
        if (strcasecmp(skip.names[i], type) == 0) {
            return 1;
        }
    }
    return 0;
}

static inline void StartAnim(TrackAnimObj* anim_obj) {
    if (anim_obj->state != 1) {
        int i = RandomIntInRange(0, 0, anim_obj->count);
        InitializeAnimationInstance(anim_obj->anim, anim_obj->streams[i], 0.0f);
    } else {
        InitializeAnimationInstance(anim_obj->anim, 0, 0.0f);
    }
}

static inline int FacingMode(const PlainValMatrix* object_frame, const PVec* axis) {
    PlainValMatrix* cam = GetCameraMatrix();
    PVec d;
    d.x = object_frame->origin.x - cam->origin.x;
    d.y = object_frame->origin.y - cam->origin.y;
    d.z = object_frame->origin.z - cam->origin.z;
    int behind = PSVECDotProduct(&d, axis) < 0.0f;
    return (behind ? 0x10 : 0x20) | 1;
}

extern "C" {

int IsTrackObjDrawEnabled(void) { return 1; }

// Make the basis right-handed.
void FixRightHandedBasis(PlainValMatrix* object_frame) {
    PVec c;
    PSVECCrossProduct(&object_frame->basis.x, &object_frame->basis.y, &c);
    if (PSVECDotProduct(&c, &object_frame->basis.z) < 0.0f) {
        object_frame->basis.x.x *= -1.0f;
        object_frame->basis.x.y *= -1.0f;
        object_frame->basis.x.z *= -1.0f;
    }
}

int ReadValueForKey(ValueNode* node, const char* key, void* out, int size) {
    int r = 0;
    if (node->Has(key)) {
        r = DecodeBase64String(out, size, node->GetValue(key));
    }
    return r;
}

void ReadOFrameTransform(PlainValMatrix* object_frame, ValueNode* node, const char* key) {
    if (ReadValueForKey(node, key, object_frame, sizeof(PlainValMatrix))) {
        int i;
        u32* w = (u32*)object_frame;
        for (i = 0; i < 12; i++) {
            SwapWord(&w[i]);
        }
    } else {
        object_frame->basis.x.Set(node->GetVec3("basis_x"));
        object_frame->basis.y.Set(node->GetVec3("basis_y"));
        object_frame->basis.z.Set(node->GetVec3("basis_z"));
        object_frame->origin.Set(node->GetVec3("origin"));
    }
    FixRightHandedBasis(object_frame);
}
}

void ObjDesc::Read(PlacedObj* placed_obj, ValueNode* node) {
    if (node->Has("unfloat_frame64")) {
        ReadOFrameTransform(&placed_obj->frame, node, "unfloat_frame64");
        Lift(&placed_obj->frame, drop);
    }
    if (node->Has("difficulty_level")) {
        placed_obj->level = GetDifficultyLevelIndex(node->GetValue("difficulty_level"));
    } else {
        placed_obj->level = GetDifficultyLevel();
    }
    placed_obj->node = node;
}

extern "C" {

void CalculateDropHeight(ValueNode* node, ObjDesc* object_desc) {
    if (object_desc->model[0]) {
        ModelInfo* info = (ModelInfo*)LoadModelInfo(object_desc->model);
        object_desc->drop = 0.0254f + -info->box[2];
        ReleaseModelInfo(info);
    } else {
        object_desc->drop = 0.0f;
    }
    object_desc->drop = node->GetFloat("drop_height", object_desc->drop);
}

int InitializeFrameFromLocal(PlainValMatrix* object_frame, ValueNode* node, const PlainValMatrix* parent) {
    ValueNode* local_frame = node->FindChild("local_frame");
    if (local_frame) {
        ReadOFrameTransform(object_frame, local_frame, "frame64");
    } else {
        object_frame->Identity();
    }
    if (parent) {
        TransformPointByMtx(&object_frame->origin, &object_frame->origin, parent);
        Mat3Mul(&object_frame->basis, &object_frame->basis, &parent->basis);
    }
    return local_frame || parent;
}

void ParseShadowDescriptor(ShadowDesc* shadow_desc, ValueNode* node) {
    shadow_desc->model = node->GetValue("model");
    shadow_desc->extend = node->GetFloat("extend_dist");
    shadow_desc->cutoff = node->GetFloat("cutoff_dist");
    int n = 0;
    for (int i = 0; node->GetChildAt(i); i++) {
        ValueNode* group_node = node->GetChildAt(i);
        if (strcasecmp(group_node->GetName(), "group") == 0) {
            shadow_desc->groups[n].normal.Set(group_node->GetVec3("normal"));
            shadow_desc->groups[n].id = group_node->GetIntValue("id");
            n++;
        }
    }
    shadow_desc->count = n;
}

int IsCompositeType(const char* type) { return strcasecmp(type, "composite") == 0; }

int IsAnimationType(const char* type) { return strcasecmp(type, "animation") == 0; }

static inline const char* ObstacleSoundKey() { return "sound"; }

int IsObstacleSoundType(const char* type) { return strcasecmp(type, ObstacleSoundKey()) == 0; }

ObjDesc* ParseObjectChildren(ValueNode* node);
ObjDesc* CreateAnimDesc(ValueNode* node);
ObjDesc* CreateSoundDescriptor(ValueNode* vn);
ObjDesc* CreateObstacleDescriptor(ValueNode* node);

static const ReaderList sReaders = {{
    {IsCompositeType, ParseObjectChildren},
    {IsAnimationType, CreateAnimDesc},
    {IsObstacleSoundType, CreateSoundDescriptor},
    {0, CreateObstacleDescriptor},
}};

ObjDesc* ParseObjectDescription(ValueNode* node, const PlainValMatrix* parent, int named) {
    const char* type = node->GetValue("type");
    ReaderList readers = sReaders;
    ObjDesc* object_desc = 0;
    u32 i;
    for (i = 0; i < 4; i++) {
        if (!readers.r[i].match || readers.r[i].match(type)) {
            object_desc = readers.r[i].read(node);
            break;
        }
    }
    if (!IsCompositeType(type)) {
        SafeStrCopy(object_desc->model, node->GetValue("model"), sizeof(object_desc->model));
        object_desc->hasFrame = InitializeFrameFromLocal(&object_desc->frame, node, parent);
        CalculateDropHeight(node, object_desc);
        object_desc->forbidden = node->GetBool("forbidden_in_objects_file", 0);
        if (node->FindChild("shadow")) {
            ParseShadowDescriptor(&object_desc->shadow, node->FindChild("shadow"));
        }
    } else {
        object_desc->drop = node->GetFloat("drop_height", object_desc->drop);
    }
    if (named) {
        SafeStrCopy(object_desc->name, node->GetValue("name"), sizeof(object_desc->name));
    }
    return object_desc;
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

ObjDesc* CreateAnimDesc(ValueNode* node) { return new ("AnimDI") AnimDesc(node); }

ObjDesc* CreateSoundDescriptor(ValueNode* vn) { return new ("SoundDI") SoundDesc; }

int IsTypeInSkipList(ValueNode* node);
int ParseObstacleData(ObstacleDesc* obstacle_desc, ValueNode* node);

static inline void ReadObstacle(ObstacleObjDesc* obstacle_desc, ValueNode* node) {
    obstacle_desc->flags = 0;
    obstacle_desc->phys.tag = 0;
    ParseObstacleData(&obstacle_desc->phys, node);
    if (!IsTypeInSkipList(node)) {
        obstacle_desc->flags |= 4;
    }
    if (node->GetBool("facing_test", 0)) {
        obstacle_desc->flags |= 1;
    }
    if (node->GetBool("refloat_on_load", 0)) {
        obstacle_desc->flags |= 0x100;
    }
    if (node->GetBool("facing_x_test", 0)) {
        obstacle_desc->flags |= 0x20;
    }
    if (node->GetBool("fabric", 0)) {
        obstacle_desc->flags |= 0x40;
        obstacle_desc->effect = node->GetValue("effect");
    } else {
        obstacle_desc->effect = "";
    }
    if (node->GetBool("draw_last", 0)) {
        obstacle_desc->flags |= 0x80;
    }
    if (node->GetBool("onesided", 0)) {
        obstacle_desc->flags |= 0x200;
    }
    obstacle_desc->event = node->GetInt("sobj_event", -1);
    obstacle_desc->props = node->FindChild("default_properties");
}

inline ObstacleObjDesc::ObstacleObjDesc(ValueNode* node) { ReadObstacle(this, node); }

ObjDesc* CreateObstacleDescriptor(ValueNode* node) {
    return new ("ObstacleDI") ObstacleObjDesc(node);
}

int IsTypeInSkipList(ValueNode* node) {
    SkipList skip = MakeSkipList();
    const char* type = node->GetValue("type");
    const char** p;
    for (p = skip.names; *p; p++) {
        if (strcasecmp(*p, type) == 0) {
            return 1;
        }
    }
    return 0;
}
}

static inline u32 FindShape(ValueNode* node) {
    TypeList names = sTypes;
    const char* type = node->GetValue("type");
    u32 i = 0;
    while (strcasecmp(names.names[i], type) != 0) {
        if (++i == kObstShapeCount) {
            GamePanic("Unknown obj type: \"%s\"", type);
        }
    }
    return i;
}

static inline void ReadShape(ObstacleDesc* obstacle_desc, ValueNode* node) {
    u32 i = FindShape(node);
    obstacle_desc->kind = i;
    switch (i) {
    case kObstBall:
    case kObstSoBall:
    case kObstDoBall:
    case kObstStaticSphere:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        break;
    case kObstBox1:
    case kObstBox2:
    case kObstWedge:
    case kObstWall:
    case kObstSoWall:
        obstacle_desc->shape.f[0] = node->GetFloat("dx");
        obstacle_desc->shape.f[1] = node->GetFloat("dy");
        obstacle_desc->shape.f[2] = node->GetFloat("dz");
        break;
    case kObstCone:
        obstacle_desc->shape.f[0] = node->GetFloat("bottom_rad");
        obstacle_desc->shape.f[1] = node->GetFloat("top_rad");
        obstacle_desc->shape.f[2] = node->GetFloat("hit");
        break;
    case kObstHorse:
        obstacle_desc->shape.f[0] = node->GetFloat("hit");
        obstacle_desc->shape.f[1] = node->GetFloat("wid");
        obstacle_desc->shape.f[2] = node->GetFloat("len");
        break;
    case kObstBarrel:
    case kObstPost:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("hit");
        break;
    case kObstRing:
        obstacle_desc->shape.f[0] = node->GetFloat("inner_rad");
        obstacle_desc->shape.f[1] = node->GetFloat("ring_rad");
        break;
    case kObstPolyhedra:
        SafeStrCopy(obstacle_desc->shape.name, node->GetString("phys_model", ""), 16);
        if (!obstacle_desc->shape.name[0]) {
            char* dot;
            SafeStrCopy(obstacle_desc->shape.name, node->GetString("model", ""), 16);
            dot = strrchr(obstacle_desc->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(obstacle_desc->shape.name, ".pln", 16);
            }
        }
        break;
    case kObstPhysMesh:
        SafeStrCopy(obstacle_desc->shape.name, node->GetString("phys_model", ""), 16);
        if (!obstacle_desc->shape.name[0]) {
            char* dot;
            SafeStrCopy(obstacle_desc->shape.name, node->GetString("model", ""), 16);
            dot = strrchr(obstacle_desc->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(obstacle_desc->shape.name, ".msh", 16);
            }
        }
        break;
    case kObstBarrier: {
        u8* m = (u8*)LoadModelInfo(node->GetValue("model"));
        memcpy(&obstacle_desc->shape, m + 0x2C, 0x1C);
        obstacle_desc->shape.f[6] = node->GetFloat("front_top_z_adjust", 0.0f);
        ReleaseModelInfo(m);
        break;
    }
    case kObstWobble:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("hit");
        break;
    case kObstTube:
    case kObstDoTube:
    case kObstSoTube:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("len");
        obstacle_desc->shape.f[2] = 9.81f * node->GetFloat("rolling_linear_decel_g", 0.0f);
        break;
    case kObstTorch: {
        obstacle_desc->shape.f[0] = node->GetFloat("dx");
        obstacle_desc->shape.f[1] = node->GetFloat("dy");
        obstacle_desc->shape.f[2] = node->GetFloat("dz");
        ((PVec*)&obstacle_desc->shape.f[3])->Set(node->GetVec3("fire_offset"));
        break;
    }
    case kObstCornerBall: {
        SafeStrCopy(&obstacle_desc->shape.name[0x14], node->GetValue("model"), 16);
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("y_rad", obstacle_desc->shape.f[0]);
        ((PVec*)&obstacle_desc->shape.f[2])->Set(node->GetVec3("offset"));
        break;
    }
    }
}

extern "C" {

int ParseObstacleData(ObstacleDesc* obstacle_desc, ValueNode* node) {
    if (!IsSkipType(node)) {
        obstacle_desc->tag = 'OBST';
        obstacle_desc->size = sizeof(ObstacleDesc);
        obstacle_desc->flags = 0;
        if (node->Has("collide_ground")) {
            if (node->GetBoolValue("collide_ground")) {
                obstacle_desc->flags |= 4;
            } else {
                obstacle_desc->flags |= 8;
            }
        }
        obstacle_desc->node = 0;
        obstacle_desc->mass = node->GetFloat("mass", 1000.0f);
        obstacle_desc->inertia[0] = node->GetFloat("mx", 10000.0f);
        obstacle_desc->inertia[1] = node->GetFloat("my", 10000.0f);
        obstacle_desc->inertia[2] = node->GetFloat("mz", 10000.0f);
        obstacle_desc->surface = node->Has("surf_type") ? GetSurfaceTypeId(node->GetValue("surf_type")) : 100;
        obstacle_desc->friction = node->GetFloat("friction", 1.0f);
        ReadShape(obstacle_desc, node);
        return 1;
    }
    obstacle_desc->tag = 0;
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

ObjDesc* ParseObjectChildren(ValueNode* node) {
    PlainValMatrix parent_frame;
    const PlainValMatrix* parent = 0;
    ObjDesc* list;
    ValueNode* child;
    int i;
    if (InitializeFrameFromLocal(&parent_frame, node, 0)) {
        parent = &parent_frame;
    }
    list = 0;
    i = 0;
    while ((child = node->GetChildAt(i)) != 0) {
        if (strcmp(child->GetName(), "object") == 0) {
            ObjDesc* object_desc = ParseObjectDescription(child, parent, 0);
            object_desc->sibling = list;
            list = object_desc;
        }
        i++;
    }
    return list;
}

void AddObjDesc(ObjDesc** list, ObjDesc* object_desc);

ObjDesc* RegisterObjDesc(ValueNode* node) {
    ObjDesc* object_desc = ParseObjectDescription(node, 0, 1);
    AddObjDesc(&gObjDescs, object_desc);
    return object_desc;
}

void AddObjDesc(ObjDesc** list, ObjDesc* object_desc) {
    object_desc->next = *list;
    *list = object_desc;
}

int IsDynoNode(ValueNode* node) { return strcasecmp(node->GetName(), "dyno") == 0; }

int IsObjectPropertiesNode(ValueNode* node) { return strcasecmp(node->GetName(), "object_properties") == 0; }

void LoadClassFile(const char* fmt, ...) {
    char buf[0x100];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    ClassFile* class_file = new ("class_file") ClassFile(buf);
    if (class_file->table) {
        class_file->next = gClassFiles;
        gClassFiles = class_file;
    } else {
        delete class_file;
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
    ObjDesc* object_desc;
    for (object_desc = gObjDescs; object_desc; object_desc = object_desc->next) {
        if (strcasecmp(name, object_desc->name) == 0) {
            break;
        }
    }
    if (!object_desc) {
        object_desc = RegisterObjDesc(FindDynoNode(name));
    }
    return object_desc;
}

void CreatePlacedObject(ObjDesc* object_desc, const PlacedObj* parent, u32 flags) {
    if (flags & 2) {
        u32 placement_flags;
        ObjDesc* sibling_desc;
        placement_flags = object_desc->sibling != 0;
        bool odd = !gPlacedObjectAlternate;
        gPlacedObjectAlternate = odd;
        if (odd) {
            placement_flags |= 2;
        }
        for (sibling_desc = object_desc; sibling_desc; sibling_desc = sibling_desc->sibling) {
            PlacedObj placed_obj;
            TransformPointByMtx(&placed_obj.frame.origin, &sibling_desc->frame.origin, &parent->frame);
            Mat3Mul(&placed_obj.frame.basis, &sibling_desc->frame.basis, (const Mat3*)parent);
            ValueNode* node = parent->node;
            placed_obj.flags = placement_flags;
            placed_obj.node = node;
            sibling_desc->Create(&placed_obj);
        }
    }
    if (flags & 1) {
        OnObjectPlaced(object_desc, (PlacedObj*)parent);
    }
}

void CreateDynamicObject(ValueNode* node, u32 flags) {
    const char* name = node->GetValue("dyno");
    ObjDesc* object_desc = FindOrCreateObjDesc(name);
    PlacedObj placed_obj;
    object_desc->Read(&placed_obj, node);
    if (object_desc->forbidden && !(flags & 4)) {
        GamePanic("eventwob: Someone tried to create a \"%s\", which is not allowed.", object_desc);
    }
    if (placed_obj.level != GetDifficultyLevel()) {
        DebugPrint("eventwob: rejecting a \"%s\" based on difficulty level", name);
    } else if (gInvincibilityTokensDisabled && strcmp(name, "Star") == 0) {
        DebugPrint("eventwob: rejecting \"%s\" because invincibility tokens are disabled", name);
    } else {
        CreatePlacedObject(object_desc, &placed_obj, flags);
    }
}

void ProcessObjectChildren(ValueNode* node, u32 flags) {
    ValueNode* child;
    int i = 0;
    while ((child = node->GetChildAt(i)) != 0) {
        if (strcasecmp(child->GetName(), "object") == 0) {
            CreateDynamicObject(child, flags);
        }
        i++;
    }
}

void DeleteSiblingObjects(ObjDesc* object_desc) {
    ObjDesc* sibling_desc = object_desc->sibling;
    while (sibling_desc) {
        ObjDesc* next_sibling = sibling_desc->sibling;
        delete sibling_desc;
        sibling_desc = next_sibling;
    }
}

void FreeObjDescs(ObjDesc** list) {
    ObjDesc* object_desc = *list;
    while (object_desc) {
        DeleteSiblingObjects(object_desc);
        ObjDesc* next_desc = object_desc->next;
        delete object_desc;
        object_desc = next_desc;
    }
    *list = 0;
}

void LoadObjectDefinitions(const char* file, u32 flags) {
    ValueTable* table = TryLoadValueTable(file);
    if (table) {
        if (table->HasChild("objects")) {
            ProcessObjectChildren(table->FindChild("objects"), flags);
        }
        FreeValueTable(table);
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

int UpdateStaticObjectVisibility(ObjMsg* visibility_msg) {
    if (gSortedStaticObjects) {
        int lo = 0;
        int hi = gStaticObjectCount - 1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            StaticOb* object = gSortedStaticObjects[mid];
            if (visibility_msg->id > object->id) {
                lo = mid + 1;
            } else if (visibility_msg->id < object->id) {
                hi = mid - 1;
            } else {
                object->visible = visibility_msg->visible;
                return 8;
            }
        }
    }
    return 8;
}

int AllPlayerVehiclesFlagged(RaceDesc* race) {
    RaceSlot* slot;
    int found = 0;
    RaceSlotList* list = &race->list;
    slot = list->slots;
    for (int i = 0; i < list->count; slot++, i++) {
        if (slot->type == kCarPlayer) {
            found = 1;
            if (!(FindVehicle(slot->vehicle)->flags & 4)) {
                return 0;
            }
        }
    }
    return found;
}

void InitTrackObjects(RaceDesc* race) {
    gObjDescs = 0;
    LoadClassFile("race.res/obstacle.val");
    LoadClassFile("%s.trk/obstacle.val", race);
    LoadClassFile("trackwob.val");
    LoadClassFile("treeclass.val");
    gStaticObList = 0;
    gTrackObjectsLoading = 1;
    gStaticObjects = 0;
    gSortedStaticObjects = 0;
    gStaticObjectCount = 0;
    gInvincibilityTokensDisabled = AllPlayerVehiclesFlagged(race);
    gNextObjectHandle = -20000;
    gTrackSolBuilder = new ("SolBuilder") SolBuilder;
    gNextSolObjectId = 10000;
    gStreamedAnimCount = 0;
    gAnimObjectProperties = FindObjectPropertiesNode("anim");
    gObstacleSoundProps = FindObjectPropertiesNode(ObstacleSoundKey());
    fn_8020401C(race);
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
    StaticOb* object = *list;
    while (object) {
        StaticOb* next_object = object->next;
        delete object;
        object = next_object;
    }
    *list = 0;
}

void ClearAnimationObjectList(TrackAnimObj** list) {
    TrackAnimObj* anim_obj = *list;
    while (anim_obj) {
        TrackAnimObj* next_object = anim_obj->next;
        delete anim_obj;
        anim_obj = next_object;
    }
    *list = 0;
}

void DeleteClassFileList(ClassFile** list) {
    ClassFile* class_file = *list;
    while (class_file) {
        ClassFile* next_file = class_file->next;
        delete class_file;
        class_file = next_file;
    }
    *list = 0;
}

void ClearSoundList(EWSound** list) {
    EWSound* sound = *list;
    while (sound) {
        EWSound* next_sound = sound->next;
        delete sound;
        sound = next_sound;
    }
    *list = 0;
}

void ResetTrackObjects(void) {
    StaticOb* object;
    TrackAnimObj* anim_obj;
    for (object = gStaticObList; object; object = object->next) {
        object->visible = 1;
    }
    for (object = gStaticObjects; object; object = object->next) {
        object->visible = 1;
    }
    for (anim_obj = gTrackAnimObjects; anim_obj; anim_obj = anim_obj->next) {
        if (anim_obj->count > 0) {
            StartAnim(anim_obj);
        }
    }
}

void fn_801FA298(void*) {
    if (!IsTrackObjectsLoaded()) {
        LoadTrackObjects();
    }
}

static inline int IsLive(TrackAnimObj* anim_obj, int near) { return anim_obj->live && near; }

void UpdateTrackAnimsAndSounds(void) {
    Sound3D* snd;
    f32 dt = GetWorldFrameTime();
    TrackAnimObj* anim_obj;
    EWSound* event_sound;
    for (anim_obj = gTrackAnimObjects; anim_obj; anim_obj = anim_obj->next) {
        int near = PSVECSquareDistance(&GetViewCamera(0)->origin, &anim_obj->frame.origin) < anim_obj->liveRad2;
        int act;
        int state = anim_obj->state;
        if (state != 2) {
            act = 0;
            if (IsLive(anim_obj, near) && anim_obj->tag == gTrackObjectViewTags.view) {
                act = 1;
            }
            switch (state) {
            case 0:
                if (!act) {
                    gStreamedAnimCount--;
                    anim_obj->state = 1;
                    StartAnim(anim_obj);
                }
                break;
            case 1:
                if (act && gStreamedAnimCount < GetMaxStreamedAnims()) {
                    gStreamedAnimCount++;
                    anim_obj->state = 0;
                    StartAnim(anim_obj);
                }
                break;
            }
        }
        LoadAnimationFrameData(anim_obj->anim, dt);
        if (anim_obj->count > 1 && IsAnimInstFinished(anim_obj->anim)) {
            StartAnim(anim_obj);
        }
    }
    for (event_sound = gEWSounds; event_sound; event_sound = event_sound->next) {
        snd = event_sound->snd;
        if (snd) {
            if (event_sound->tag == gTrackObjectViewTags.view) {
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
    StaticOb* object;
    TrackAnimObj* anim_obj;
    for (object = gStaticObjects; object; object = object->next) {
        if (!object->one_sided && object->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(object->model, object->vol ? object->vol : &object->frame, -1, -15);
        }
    }
    for (anim_obj = gTrackAnimObjects; anim_obj; anim_obj = anim_obj->next) {
        if (IsTrackObjDrawEnabled() && anim_obj->tag == gTrackObjectViewTags.view) {
            DrawAnimInst(anim_obj->anim, anim_obj);
        }
    }
}

void DrawOneSidedAnimObjects(void) {
    u32 flags = GetWorldRaceOpts()->flags;
    int mode = 2;
    if (flags & 2) {
        mode = 1;
    }
    int old = SwapCullMode(mode);
    StaticObject* object;
    BeginModelQueue();
    for (object = gStaticObjectList; object; object = object->next) {
        if (object->one_sided && IsTrackObjDrawEnabled()) {
            DrawModelMasked(object->model, &object->frame, -1, -15);
        }
    }
    DrawAllTexPriorities();
    fn_802C7AD4();
    SwapCullMode(old);
}

void DrawStaticObList(void) {
    StaticOb* object;
    for (object = gStaticObList; object; object = object->next) {
        if (!object->one_sided && object->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(object->model, object->vol ? object->vol : &object->frame, -1, -15);
        }
    }
}

void DrawOneSidedStaticObjects(void) {
    u32 flags = GetWorldRaceOpts()->flags;
    int mode = 2;
    if (flags & 2) {
        mode = 1;
    }
    int old = SwapCullMode(mode);
    StaticOb* object;
    BeginModelQueue();
    for (object = gStaticObList; object; object = object->next) {
        if (object->one_sided && object->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(object->model, object->vol ? object->vol : &object->frame, -1, -15);
        }
    }
    DrawAllTexPriorities();
    fn_802C7AD4();
    SwapCullMode(old);
}

void PlaceObjectWithLift(const char* name, const PlainValMatrix* placement_frame, ValueNode* node) {
    PlacedObj placed_obj;
    placed_obj.frame = *placement_frame;
    placed_obj.node = node;
    ObjDesc* object_desc = FindOrCreateObjDesc(name);
    Lift(&placed_obj.frame, object_desc->drop);
    CreatePlacedObject(object_desc, &placed_obj, 2);
}

PlainValMatrix* AddSolObj(CollShape* shape, const PlainValMatrix* placement_frame, s32 event) {
    s32 id = gNextSolObjectId++;
    SolBuilder* builder;
    ValueNode* node = GetEmptyValueNode();
    builder = gTrackSolBuilder;
    StaticCollObject* obj = NewSolObj(id, event, shape, placement_frame, node);
    obj->next = builder->head;
    builder->head = obj;
    return &obj->pose;
}

void FinishTrackObjects(void) {
    CountAndSortStaticObjects();
    PhysTaskSetSolGroup(BuildStaticCollisionTable(gTrackSolBuilder));
    gTrackObjectsLoading = 0;
}

void LoadTrackObjectVolumes(void) {
    SolFile* sol_file = LoadSolFile("track.sol");
    StaticOb* object;
    if (sol_file) {
        for (int i = 0; i < gStaticObjectCount; i++) {
            StaticOb* static_object = gSortedStaticObjects[i];
            for (int j = 0; j < sol_file->count; j++) {
                StaticCollObject* obj = sol_file->ents[j];
                if ((s32)obj->id == static_object->id) {
                    static_object->vol = &obj->pose;
                    break;
                }
            }
        }
        sol_file->done(sol_file);
    }
    fn_80204050();
    for (object = gStaticObList; object; object = object->next) {
        if (!object->vol) {
            GetGroundHeightAt(object->frame.origin.x, object->frame.origin.z, &object->frame.origin.y, 0);
        }
    }
    for (object = gStaticObjects; object; object = object->next) {
        if (!object->vol) {
            GetGroundHeightAt(object->frame.origin.x, object->frame.origin.z, &object->frame.origin.y, 0);
        }
    }
}

// Same body as ReadShape, not a call to it: an inline's temporaries ascend on the stack, these descend, so this copy was
// the plain function the compiler also inlined into ParseObstacleData (-inline auto). Source order forces the second copy here.
void ParseObstacleShapeData(ObstacleDesc* obstacle_desc, ValueNode* node) {
    u32 i = FindShape(node);
    obstacle_desc->kind = i;
    switch (i) {
    case kObstBall:
    case kObstSoBall:
    case kObstDoBall:
    case kObstStaticSphere:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        break;
    case kObstBox1:
    case kObstBox2:
    case kObstWedge:
    case kObstWall:
    case kObstSoWall:
        obstacle_desc->shape.f[0] = node->GetFloat("dx");
        obstacle_desc->shape.f[1] = node->GetFloat("dy");
        obstacle_desc->shape.f[2] = node->GetFloat("dz");
        break;
    case kObstCone:
        obstacle_desc->shape.f[0] = node->GetFloat("bottom_rad");
        obstacle_desc->shape.f[1] = node->GetFloat("top_rad");
        obstacle_desc->shape.f[2] = node->GetFloat("hit");
        break;
    case kObstHorse:
        obstacle_desc->shape.f[0] = node->GetFloat("hit");
        obstacle_desc->shape.f[1] = node->GetFloat("wid");
        obstacle_desc->shape.f[2] = node->GetFloat("len");
        break;
    case kObstBarrel:
    case kObstPost:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("hit");
        break;
    case kObstRing:
        obstacle_desc->shape.f[0] = node->GetFloat("inner_rad");
        obstacle_desc->shape.f[1] = node->GetFloat("ring_rad");
        break;
    case kObstPolyhedra:
        SafeStrCopy(obstacle_desc->shape.name, node->GetString("phys_model", ""), 16);
        if (!obstacle_desc->shape.name[0]) {
            char* dot;
            SafeStrCopy(obstacle_desc->shape.name, node->GetString("model", ""), 16);
            dot = strrchr(obstacle_desc->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(obstacle_desc->shape.name, ".pln", 16);
            }
        }
        break;
    case kObstPhysMesh:
        SafeStrCopy(obstacle_desc->shape.name, node->GetString("phys_model", ""), 16);
        if (!obstacle_desc->shape.name[0]) {
            char* dot;
            SafeStrCopy(obstacle_desc->shape.name, node->GetString("model", ""), 16);
            dot = strrchr(obstacle_desc->shape.name, '.');
            if (dot) {
                *dot = 0;
                StrNCat(obstacle_desc->shape.name, ".msh", 16);
            }
        }
        break;
    case kObstBarrier: {
        u8* m = (u8*)LoadModelInfo(node->GetValue("model"));
        memcpy(&obstacle_desc->shape, m + 0x2C, 0x1C);
        obstacle_desc->shape.f[6] = node->GetFloat("front_top_z_adjust", 0.0f);
        ReleaseModelInfo(m);
        break;
    }
    case kObstWobble:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("hit");
        break;
    case kObstTube:
    case kObstDoTube:
    case kObstSoTube:
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("len");
        obstacle_desc->shape.f[2] = 9.81f * node->GetFloat("rolling_linear_decel_g", 0.0f);
        break;
    case kObstTorch: {
        obstacle_desc->shape.f[0] = node->GetFloat("dx");
        obstacle_desc->shape.f[1] = node->GetFloat("dy");
        obstacle_desc->shape.f[2] = node->GetFloat("dz");
        ((PVec*)&obstacle_desc->shape.f[3])->Set(node->GetVec3("fire_offset"));
        break;
    }
    case kObstCornerBall: {
        SafeStrCopy(&obstacle_desc->shape.name[0x14], node->GetValue("model"), 16);
        obstacle_desc->shape.f[0] = node->GetFloat("rad");
        obstacle_desc->shape.f[1] = node->GetFloat("y_rad", obstacle_desc->shape.f[0]);
        ((PVec*)&obstacle_desc->shape.f[2])->Set(node->GetVec3("offset"));
        break;
    }
    }
}

s32 AllocObjectHandles(s32 count) { return gNextObjectHandle -= count; }
}

SoundDesc::~SoundDesc(void) {}

ObstacleObjDesc::~ObstacleObjDesc(void) {}

void ObstacleObjDesc::Read(PlacedObj* placed_obj, ValueNode* node) {
    ObjDesc::Read(placed_obj, node);
    if (flags & 0x100) {
        Lift(&placed_obj->frame, -drop);
        placed_obj->frame.origin.y = GetGroundHeightNoHint(placed_obj->frame.origin.x, placed_obj->frame.origin.z);
        Lift(&placed_obj->frame, drop);
    }
}

void ObstacleObjDesc::Draw(const PlainValMatrix* object_frame) const {
    int mode;
    if (flags & 1) {
        mode = FacingMode(object_frame, &object_frame->basis.z);
    } else {
        mode = -15;
    }
    DrawModelMasked(handle, object_frame, -1, mode);
}

void ObstacleObjDesc::Props(void* p, PlacedObj* o) { fn_80204014(p, o->node, props); }

static int FacingNone(const PlainValMatrix* f);
static int FacingZ(const PlainValMatrix* object_frame);
static int FacingX(const PlainValMatrix* object_frame);
extern "C" {
PlainValMatrix* CreateCollisionFrame(SolBuilder* builder, s32 id, s32 event, CollShape* shape, const PlainValMatrix* placement_frame, ValueNode* node);
CollShape* CreateTubeCollisionShape(const ObstacleDesc* obstacle_desc);
CollShape* CreateRingVol(const ObstacleDesc* obstacle_desc);
CollShape* CreatePolyShapeCollision(ObstacleDesc* obstacle_desc);
CollShape* CreateObstacleCollisionShape(const ObstacleDesc* obstacle_desc);
CollShape* CreateWallCollisionShape(const ObstacleDesc* obstacle_desc);
}

static inline FacingFn PickFacing(u32 flags) {
    if (flags & 0x20) {
        return FacingX;
    }
    if (flags & 1) {
        return FacingZ;
    }
    return FacingNone;
}


inline StaticOb::StaticOb(ObstacleObjDesc* obstacle_desc, const PlainValMatrix* placement_frame, PlainValMatrix* collision_frame, s32 object_id) {
    FacingFn fn = PickFacing(obstacle_desc->flags);
    u32 object_flags = obstacle_desc->flags;
    model = mrModelLoad(obstacle_desc->model, 0, 0);
    frame = *placement_frame;
    one_sided = (object_flags >> 9) & 1;
    vol = collision_frame;
    facing = fn;
    id = object_id;
    if (obstacle_desc->shadow.model) {
        PVec* light = GetLightDirection();
        u32 mask = -1;
        int j = 0;
        if (obstacle_desc->shadow.count > 0) {
            for (; j < obstacle_desc->shadow.count; j++) {
                PVec n;
                MulVecM(&n, &obstacle_desc->shadow.groups[j].normal, &frame.basis);
                if (PSVECDotProduct(light, &n) < 0.0f) {
                    mask &= ~(1 << obstacle_desc->shadow.groups[j].id);
                }
            }
        }
        AddStaticShadow(obstacle_desc->shadow.model, &frame, mask, obstacle_desc->shadow.extend, obstacle_desc->shadow.cutoff);
    }
}

inline StaticObject::StaticObject(const char* msg, const char* mdl, FacingFn fn, const ShadowDesc* s, int one_sided)
    : AnimModel(msg, mdl) {
    facing = fn;
    if (InitShadow(s)) {
        RegisterShadowCaster(this);
    }
    this->one_sided = one_sided;
    if (one_sided) {
        next = gStaticObjectList;
        gStaticObjectList = this;
    } else {
        next = 0;
    }
}

template <class T> void PushObject(T** list, T* object) {
    object->next = *list;
    *list = object;
}
/* Helper name unproven: creates the static obstacle for a placed object. */
static inline StaticOb* CreateWallGob(ObstacleObjDesc* desc, const PlainValMatrix* frame, PlainValMatrix* solid, s32 id) {
    return new ("wall-gob") StaticOb(desc, frame, solid, id);
}
static inline const char* EventObjectTag(void) { return "EWObject"; }

static inline const char* ObstaclePathKey(void) { return "path"; }
static inline const char* SolidIdKey(void) { return "sol_id"; }

static inline PlainValMatrix* MakeVolume(ObstacleObjDesc* obstacle_desc, const PlacedObj* placed_obj, s32 id) {
    PlainValMatrix* vol = 0;
    CollShape* shape;
    switch (obstacle_desc->phys.kind) {
    case kObstWall:
    case kObstSoWall:
        shape = CreateWallCollisionShape(&obstacle_desc->phys);
        break;
    case kObstSoBall:
    case kObstStaticSphere:
        shape = CreateObstacleCollisionShape(&obstacle_desc->phys);
        break;
    case kObstPolyhedra:
        shape = CreatePolyShapeCollision(&obstacle_desc->phys);
        break;
    case kObstRing:
        shape = CreateRingVol(&obstacle_desc->phys);
        break;
    case kObstSoTube:
        shape = CreateTubeCollisionShape(&obstacle_desc->phys);
        break;
    default:
        GamePanic("eventwob: unhandled static object subtype %x", static_cast<unsigned int>(obstacle_desc->phys.kind));
        shape = 0;
        break;
    }
    if (shape) {
        shape->SetSurface(obstacle_desc->phys.surface);
        vol = CreateCollisionFrame(gTrackSolBuilder, id, obstacle_desc->event, shape, &placed_obj->frame, placed_obj->node);
    }
    return vol;
}

inline void ObstacleObjDesc::Create(const PlacedObj* placed_obj) {
    s32 sol = -1;
    phys.solId = sol;
    if (flags & 4) {
        int vol;
        if (placed_obj->node && placed_obj->node->Has(ObstaclePathKey())) {
            vol = 0;
        } else {
            vol = 0;
            u32 k = phys.kind - 6;
            if (k <= 16 && ((1 << k) & 0x12319)) {
                vol = 1;
            }
        }
        if (vol) {
            PlainValMatrix* collision_frame;
            s32 id = gNextSolObjectId++;
            collision_frame = MakeVolume(this, placed_obj, id);
            StaticOb* so = CreateWallGob(this, &placed_obj->frame, collision_frame, id);
            if (flags & 0x80) {
                PushObject(&gStaticObjects, so);
            } else {
                PushObject(&gStaticObList, so);
            }
            if (flags & 2) {
                SpawnBigRing(placed_obj, phys.shape.f[0]);
            }
            if (flags & 0x40) {
                AddManualFabric(effect, placed_obj);
            }
        } else {
            u32 placement_flags = placed_obj->flags;
            phys.frame = placed_obj->frame;
            phys.node = placed_obj->node;
            if (placement_flags & 1) {
                phys.flags = placement_flags;
            }
            bool one_sided = (flags >> 9) & 1;
            StaticObject* so =
                new (EventObjectTag()) StaticObject((const char*)&phys, model, PickFacing(flags), &shadow, one_sided);
            RegisterAnimObj(so);
        }
    } else {
        sol = placed_obj->node ? placed_obj->node->GetInt(SolidIdKey(), -1) : -1;
        StaticOb* so = CreateWallGob(this, &placed_obj->frame, 0, sol);
        if (flags & 0x80) {
            PushObject(&gStaticObjects, so);
        } else {
            PushObject(&gStaticObList, so);
        }
        if (flags & 2) {
            SpawnBigRing(placed_obj, phys.shape.f[0]);
        }
        if (flags & 0x40) {
            AddManualFabric(effect, placed_obj);
        }
    }
}


static inline int FacingNone(const PlainValMatrix* f) { return -15; }

static inline int FacingZ(const PlainValMatrix* object_frame) { return FacingMode(object_frame, &object_frame->basis.z); }

static inline int FacingX(const PlainValMatrix* object_frame) { return FacingMode(object_frame, &object_frame->basis.x); }

extern "C" {

inline PlainValMatrix* CreateCollisionFrame(SolBuilder* builder, s32 id, s32 event, CollShape* shape, const PlainValMatrix* placement_frame, ValueNode* node) {
    StaticCollObject* obj = NewSolObj(id, event, shape, placement_frame, node);
    obj->next = builder->head;
    builder->head = obj;
    return &obj->pose;
}

static inline const char* AllocTubeVolume(void) { return "ewcv:tubevol"; }

inline CollShape* CreateTubeCollisionShape(const ObstacleDesc* obstacle_desc) {
    return new (AllocTubeVolume()) TubeShape(50000.0f, 1.0f, obstacle_desc->shape.f[0], obstacle_desc->shape.f[1]);
}

static inline const char* AllocRingVolume(void) { return "ewcv:ringvol"; }

inline CollShape* CreateRingVol(const ObstacleDesc* obstacle_desc) {
    return new (AllocRingVolume()) RingVol(50000.0f, 1.0f, obstacle_desc->shape.f[0], obstacle_desc->shape.f[1]);
}

static inline const char* AllocPolyVolume(void) { return "ewcv:polyvol"; }

inline CollShape* CreatePolyShapeCollision(ObstacleDesc* obstacle_desc) {
    f32 k = 50000.0f;
    return new (AllocPolyVolume()) PolyShape(0, obstacle_desc->shape.name, k, obstacle_desc->friction);
}

static inline const char* AllocSphereVolume(void) { return "ewcv:spherevol"; }

inline CollShape* CreateObstacleCollisionShape(const ObstacleDesc* obstacle_desc) {
    f32 k = 50000.0f;
    return new (AllocSphereVolume()) SphereShape(0, 0, k, 0.2f, obstacle_desc->shape.f[0], RVec3(0.0f, 0.0f, 0.0f));
}

static inline const char* AllocWallVolume(void) { return "ewcv:wallvol"; }

inline CollShape* CreateWallCollisionShape(const ObstacleDesc* obstacle_desc) {
    f32 k = 50000.0f;
    return new (AllocWallVolume()) BoxShape(k, 0.2f, obstacle_desc->shape.f);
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
static inline void AnimSetup(TrackAnimObj* anim_obj, AnimDesc* anim_desc, ValueNode* node) {
    anim_obj->name = "unknown";
    anim_obj->anim = CreateAnimationInstance(anim_desc->animModel, anim_desc->streaming != 0, 0);
    anim_obj->count = anim_desc->numStreams;
    for (int i = 0; i < anim_obj->count; i++) {
        anim_obj->streams[i] = LoadAnimationResource(anim_desc->streams[i]);
    }
    SetAnimationLoopMode(anim_obj->anim, anim_obj->count <= 1);
    if (anim_desc->streaming) {
        anim_obj->state = 1;
        anim_obj->live = 1;
        if (node && gAnimObjectProperties) {
            anim_obj->liveRad2 = node->GetFloat("live_radius", gAnimObjectProperties->GetFloat("live_radius"));
        } else {
            anim_obj->liveRad2 = 100.0f;
        }
        anim_obj->liveRad2 = anim_obj->liveRad2 * anim_obj->liveRad2;
    } else {
        anim_obj->state = 2;
        StartAnim(anim_obj);
    }
    anim_obj->f5A = 0;
    anim_obj->frame = anim_desc->place;
    anim_obj->next = 0;
    anim_obj->tag = gTrackObjectViewTags.cur;
}
}  // namespace
inline void AnimDesc::Create(const PlacedObj* placed_obj) {
    place = placed_obj->frame;
    TrackAnimObj* anim_obj = new ("val-gob") TrackAnimObj;
    if (anim_obj) {
        AnimSetup(anim_obj, this, placed_obj->node);
    }
    PushObject(&gTrackAnimObjects, anim_obj);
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

static inline const char* EventSoundTag(void) { return "EWSound"; }

inline void SoundDesc::Create(const PlacedObj* placed_obj) {
    EWSound* event_sound = new (EventSoundTag()) EWSound(placed_obj);
    PushObject(&gEWSounds, event_sound);
}


inline void SoundDesc::Props(void* p, PlacedObj* o) { fn_80204014(p, o->node, gObstacleSoundProps); }

inline f32 ObjDesc::vf1C(void) { return 0.0f; }

inline void ObjDesc::vf20(void) {}

inline void ObjDesc::vf24(void) {}

static inline void Unlink(StaticObject** pp, StaticObject* object) {
    StaticObject* cursor;
    while ((cursor = *pp) != 0) {
        if (cursor == object) {
            *pp = object->next;
            break;
        }
        pp = &cursor->next;
    }
}

inline StaticObject::~StaticObject(void) { Unlink(&gStaticObjectList, this); }

inline void StaticObject::Draw(void) {
    if (!one_sided && IsTrackObjDrawEnabled()) {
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
