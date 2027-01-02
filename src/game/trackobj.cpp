// Track objects: the race's placed things. Each race, BeginWorld's InitTrackObjects loads the class files (race.res and
// the track's obstacle.val, trackwob.val, treeclass.val; their "dyno" nodes describe objects by name), then
// LoadTrackObjects places each "object" node (it names a dyno) of: the event's "objects" table (only excite_beta_race
// events, the Excite races, have one, in c_excite_beta_race.val: arrows, boulders, "ambsound"; Zone, Crush, Freestyle
// and turbo strip events have none); bonusitems.val (Stars, if the event has load_bonus_items, unless every player
// drives Mammoth_E); trackwob.val (scenery on paths, every mode; Kenya has none). treehit.cpp adds the tree drops
// (Canada branch, Fiji coconut); Freestyle's arrows and teleports are ringchal.cpp's. The dyno's "type" picks the kind:
// gfx (arrows): a StaticOb (fixed, drawn by this file), no solid; so_ball (boulders; no other solid-only type is
// placed): a StaticOb and a solid in the static collision group; void, phys_mesh, box1 (scenery), do_ball (Stars,
// drops): a StaticObject (a world object) drawn at its 'OBST' physics body's pose (obstacles.cpp); "sound": a looping
// 3D sound. StaticOb heights follow the terrain morphs. A paused tick skips the physics step: bodies and path scenery
// stay put, but each frame still draws them and re-arms the loops (HOME and escape pause them). Nothing here hides in
// the US: message 12 (a solid switched off) would hide the StaticOb of its id, but only felled trees (no StaticOb) send
// it, and no placed dyno has a break event (sobj_event); a taken Star is betarace.cpp's. Dead: composite, animation,
// shadows (no class file has a "shadow" node), facing, draw_last, fabric, the flag-2 ring, track.sol ids (all -1),
// def_objects.val (test set only), view tags (always 0). Talks to: world, phystask, obstacles, sol, sphcoll, model.
#include "game/shadowvol.h"
#include "game/racesetup.h"
#include "game/sphcoll.h"
#include "game/vec3_inl.h"
#include "game/fire.h"
#include "game/animstream.h"
#include "game/base64.h"
#include "game/fabric.h"

struct RaceSetup;
#include "game/solgroup.h"
#include "game/terrpick.h"
#include "game/event.h"
#include "game/mem.h"
#include <stdio.h>
#include "game/valmatrix_mul.h"
#include "game/vecmul.h"
#include <string.h>
#include "game/common.h"
#include "game/model.h"
#include "game/trackobj.h"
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
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/shapes.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include <stdarg.h>
#include <stdlib.h>
#include "game/byteswap.h"


#include "game/strcopy.h"

#include "game/strcat.h"


// An object being placed (0x3C).
struct PlacedObj {
    // Initializes the placed object's node pointer and flags to zero.
    PlacedObj(void) {
        node = 0;
        flags = 0;
    }
    // World frame: read from "unfloat_frame64" or built from the parent, lifted by the drop height.
    ValMatrix frame;     // offset 0x0
    // Flag 1: its description has siblings; flag 2: set on every other placement. Obstacles pass them on.
    u32 flags;        // offset 0x30
    // The object's value node (its parent's for siblings), for "path", "sol_id" and props; 0 if none.
    ValueNode* node;  // offset 0x34
    // "difficulty_level" as an index, else the current one; a dyno of another level is not made.
    s32 level;        // offset 0x38
};

#include "game/objdesc.h"
#include "game/cartypes.h"
#include "game/obstshape.h"
#include "game/trailevent.h"
#include "game/animobj.h"
#include "game/configroot.h"
#include "game/tableref.h"
#include "game/mathutil.h"
#include "game/sunelev.h"
#include "game/units.h"
#include "game/phystask.h"
#include "game/sol.h"
#include "game/physmsg.h"

class ObjDesc;
namespace {
class ObstacleObjDesc;
}  // namespace

struct ClassReader {
    // Type test; null matches every type (the last reader, obstacles).
    int (*match)(const char* type);
    // Makes the description for a type match accepted.
    ObjDesc* (*read)(ValueNode* vn);
};

struct SkipList {
    // "floater" and "gfx", then 0: types that get a StaticOb with no solid.
    const char* names[3];
};

struct TypeList {
    // The 24 obstacle type names, in kObst order; FindShape returns the index.
    const char* names[24];
};

struct ReaderList {
    // Composite, animation and sound readers, then the obstacle reader for any other type.
    ClassReader r[4];
};

s32 gNextObjectHandle = -20000;
// Returns a null-terminated skip list containing floater and gfx.
static inline SkipList MakeSkipList() {
    const SkipList skip = {{"floater", "gfx", 0}};
    return skip;
}
static const TypeList sTypes = {{
    "ball",  "box1",    "box2",    "wedge",         "cone",      "barrel",      "wall",    "post",
    "horse", "ring",    "polyhedra", "barrier",     "wobble",    "tube",        "so_ball", "so_wall",
    "torch", "do_ball", "do_tube", "static_sphere", "phys_mesh", "corner_ball", "so_tube", "void",
}};

// A loaded class file (8).
struct ClassFile {
    // Loads the value table at path (null when TryLoadValueTable finds none); made only by LoadClassFile.
    ClassFile(const char* path) { table = TryLoadValueTable(path); }
    // Releases the class file's value table if present and clears the table pointer.
    ~ClassFile(void) {
        if (table) {
            FreeValueTable(table);
        }
        table = 0;
    }
    // The class file's values; null when TryLoadValueTable found none, and then the file is not listed.
    ValueTable* table;  // offset 0x0
    ClassFile* next;    // offset 0x4
};

typedef int (*FacingFn)(const ValMatrix* f);

// A static object drawn from the lists (0x48).
struct StaticOb {
    StaticOb(ObstacleObjDesc* obstacle_desc, const ValMatrix* placement_frame, ValMatrix* collision_frame,
             s32 object_id);
    // Unloads the object's model; DeleteStaticObList runs it for both static lists from ShutdownTrackObjects.
    ~StaticOb(void) { mrModelUnload(model); }
    s32 model;         // offset 0x0
    // Placement frame; with no solid, LoadTrackObjectVolumes makes its y follow the terrain morphs.
    ValMatrix frame;      // offset 0x4
    // Drawn from this frame instead when set: MakeVolume's solid (a track.sol solid of the same id never: all are -1).
    ValMatrix* vol;       // offset 0x34
    // From PickFacing; never read (FacingNone on disc: no facing_test or facing_x_test ships).
    FacingFn facing;   // offset 0x38
    // Solid id, or sol_id (-1: no shipped node sets it) for floater/gfx; ids >= 0 are sorted for visibility messages.
    s32 id;            // offset 0x3C
    // Set by the static object visibility message (kPhysMsgStaticObjectVisibility; none matches in the US); 1 on reset.
    u8 visible;        // offset 0x40
    // "onesided": drawn by DrawOneSidedStaticObjects instead of the other draws.
    u8 one_sided;         // offset 0x41
    StaticOb* next;    // offset 0x44
};

// An animated object (0x6C).
struct TrackAnimObj {
    // Reinitializes the animation instance, releases each stream, then frees the instance.
    ~TrackAnimObj(void) {
        InitializeAnimationInstance(anim, 0, 0.0f);
        for (int i = 0; i < count; i++) {
            ReleaseAnimRes(streams[i]);
        }
        FreeAnimationInstance(anim);
    }
    // Unused: the description's place; live and drawn there.
    ValMatrix frame;       // offset 0x0
    AnimInst* anim;         // offset 0x30
    // Unused: the description's animation streams, count of them; one is picked at random each start.
    AnimRes* streams[8];   // offset 0x34
    // Unused: streams loaded; more than 1 picks a new one each time an animation ends, at most 1 loops.
    s32 count;          // offset 0x54
    // Unused: always 0, as are both view tags, so the tag test always passes.
    u8 tag;             // offset 0x58
    // Unused: 1 for streaming objects, never cleared; otherwise unset (state 2 never reads it).
    u8 live;            // offset 0x59
    // Unused: only zeroed by AnimSetup; nothing reads it.
    u8 f5A;             // offset 0x5A
    // Unused: squared playing range: live_radius (the node's, else the anim properties'; 100 if either is missing).
    f32 liveRad2;       // offset 0x5C
    // Unused: 0 streaming and playing, 1 streaming but idle (no stream), 2 not streaming, always playing.
    s32 state;          // offset 0x60
    // Unused: always "unknown"; nothing reads it.
    const char* name;   // offset 0x64
    TrackAnimObj* next;     // offset 0x68
};

// A placed sound (0x18).
namespace {
struct EWSound {
    EWSound(const PlacedObj* o);
    // Deletes the placed object's sound if present and clears the sound pointer.
    ~EWSound(void) {
        if (snd) {
            delete snd;
        }
        snd = 0;
    }
    // The placed object's position, kept for the 3D sound to follow.
    ValVec3 pos;     // offset 0x0
    // Always 0, as are both view tags: the sound always starts looping.
    u8 tag;          // offset 0xC
    // A kSndClassWind 3D sound at pos, volume and "near_distance" from the node; null if none was made.
    Sound3D* snd;    // offset 0x10
    EWSound* next;   // offset 0x14
};
}  // namespace


struct SolBuilder {
    // Starts with no solids; InitTrackObjects makes the one builder, gTrackSolBuilder, each race.
    SolBuilder(void) { head = 0; }
    // Only clears head and frees no solids; ShutdownTrackObjects deletes the builder.
    ~SolBuilder(void) { head = 0; }
    // Solids made while placing objects; FinishTrackObjects turns them into the sol group.
    StaticCollObject* head;  // offset 0x0
};

;

struct AnimSlot;

struct ShadowRef {
    // Starts with no shadow model handle (-1) and zero extend and cutoff distances.
    ShadowRef(void) {
        h = -1;
        extend = 0.0f;
        cutoff = 0.0f;
    }
    // Releases the shadow model reference if the handle differs from -1. Other users can keep the model loaded.
    ~ShadowRef(void) {
        if (h != -1) {
            mrModelUnload(h);
        }
    }
    // Shadow model handle loaded by InitShadow; -1 when the description names no shadow model (always, in the US).
    s32 h;       // offset 0x0
    // Shadow volume length, faded out over 5 units past cutoff.
    f32 extend;  // offset 0x4
    // Camera distance (scaled by the view aspect) up to which the full extend is drawn.
    f32 cutoff;  // offset 0x8
};

// A placed object drawn at its physics body's pose, as an animated model (0x58); its shadow never loads (see top).
class StaticObject : public AnimModel {
public:
public: StaticObject(const void* msg, const char* mdl, FacingFn fn, const ShadowDesc* s, int one_sided);
    virtual ~StaticObject(void);
    virtual void Draw(void);
    virtual void DrawShadow(void);
    // Always 0 in the US: no class file has a "shadow" node, so the model is 0. With one it would load the model, take
    // the extent and cutoff and return 1.
    int InitShadow(const ShadowDesc* shadow_desc) {
        if (shadow_desc->model) {
            shadow.h = mrModelLoad(shadow_desc->model, 0, 0);
            shadow.extend = shadow_desc->extend;
            shadow.cutoff = shadow_desc->cutoff;
            return 1;
        }
        return 0;
    }
    // From PickFacing; never read.
    FacingFn facing;      // offset 0x40
    // Never loaded in the US: no description names a shadow model (see top), so h stays -1.
    ShadowRef shadow;     // offset 0x44
    // "onesided": drawn by DrawOneSidedAnimObjects, not by Draw.
    u8 one_sided;            // offset 0x50
    StaticObject* next;   // offset 0x54
};

// Sets an ObjDesc's defaults, as both constructors need: no shadow, no sibling or next, drop -10.0f, hasFrame 1,
// name and model filled with 'a' and handle -1.
static inline void InitObjectDefaults(ObjDesc* obj) {
    obj->shadow.model = 0;
    obj->shadow.extend = 0.0f;
    obj->shadow.cutoff = 0.0f;
    obj->shadow.count = 0;
    obj->sibling = 0;
    obj->next = 0;
    obj->drop = -10.0f;
    obj->hasFrame = 1;
    memset(obj->name, 'a', sizeof(obj->name));
    memset(obj->model, 'a', sizeof(obj->model));
    obj->handle = -1;
}

// ObjDesc (game/objdesc.h): its inline constructor.
inline ObjDesc::ObjDesc(int) {
    InitObjectDefaults(this);
}

namespace {
class ObstacleObjDesc : public ObjDesc {
public:
public:
    ObstacleObjDesc(ValueNode* vn);
    virtual ~ObstacleObjDesc(void);
    virtual void Read(PlacedObj* placed_obj, ValueNode* node);
    virtual void Create(const PlacedObj* placed_obj);
    virtual void Draw(const ValMatrix* object_frame) const;
    virtual void Props(void* p, PlacedObj* o);
    // Shape and collision description from the node (ObstacleDesc::ParseData).
    ObstacleDesc phys;   // offset 0x10C
    // 4 unless floater/gfx; of the constructor's other masks only 0x100 and 0x200 occur on disc; 2 is never set.
    u32 flags;           // offset 0x190
    // "effect" for fabric objects, else ""; no shipped object sets fabric.
    const char* effect;  // offset 0x194
    // "sobj_event" (default -1), the event given to its solid; 100 in 3 shipped descriptions, none of them placed.
    s32 event;           // offset 0x198
    // "default_properties" child: the props TerrainPickObjectProps falls back on.
    ValueNode* props;    // offset 0x19C
};
}  // namespace

namespace {
class AnimDesc : public ObjDesc {
public:
    AnimDesc(ValueNode* vn);
    virtual ~AnimDesc(void);
    virtual void Create(const PlacedObj* placed_obj);
    // Unused: no shipped object has type "animation". Tests animModel for null; only ~AnimDesc calls it.
    bool HasModel(void) const { return animModel != 0; }
    // Unused: no shipped object has type "animation". The placed frame, copied to the object.
    ValMatrix place;            // offset 0x10C
    // Unused: "anim_model", else "model".
    const char* animModel;   // offset 0x13C
    // Unused: "anim_stream", then "anim_stream2" and on to the first missing key.
    const char* streams[8];  // offset 0x140
    // Unused: at least 1, at most 8.
    s32 numStreams;          // offset 0x160
    // Unused: "looped" (default 1); never read.
    u8 looped;               // offset 0x164
    // Unused: "streaming" (default 1): streamed objects play only near the camera.
    u8 streaming;            // offset 0x165
};

class SoundDesc : public ObjDesc {
public:
    // Takes the ObjDesc defaults; CreateSoundDescriptor makes it for type "sound" descriptions (the ambsound dyno).
    SoundDesc(void) : ObjDesc(0) {}
    virtual ~SoundDesc(void);
    virtual void Create(const PlacedObj* placed_obj);
    virtual void Props(void* p, PlacedObj* o);
};
}  // namespace



typedef CarDef RaceSlot;

// The race's object slots and how many are used.
typedef RaceCars RaceSlotList;




struct EWState {
    u8 cur;   // tag given to new objects
    u8 view;  // tag being shown
};



// A new solid object, tagged for the allocator.
inline StaticCollObject* NewSolObj(s32 id, s32 event, CollShape* shape, const ValMatrix* placement_frame,
                                   ValueNode* node) {
    return new ("StaticObject") StaticCollObject(id, event, shape, placement_frame, node);
}


RVec3 gZeroSoundVelocity(0.0f, 0.0f, 0.0f);
ObjDesc* gObjDescs;
u8 gTrackObjectsLoading;  // 1 while objects load; never read
EWState gTrackObjectViewTags;
u8 gInvincibilityTokensDisabled;
ClassFile* gClassFiles;
StaticObject* gStaticObjectList;  // the one-sided StaticObjects
StaticOb* gStaticObList;  // StaticObs without draw_last
StaticOb* gStaticObjects;  // draw_last StaticObs: always empty in the US (no draw_last ships)
StaticOb** gSortedStaticObjects;
s32 gStaticObjectCount;
TrackAnimObj* gTrackAnimObjects;
TrackAnimObj* lbl_8055EC60;  // a second list; only ever cleared
s32 gStreamedAnimCount;
ValueNode* gAnimObjectProperties;
EWSound* gEWSounds;
ValueNode* gObstacleSoundProps;
SolBuilder* gTrackSolBuilder;
s32 gNextSolObjectId;
u8 gPlacedObjectAlternate;

// Moves the placement origin by a signed distance along the object's local Y axis.
static inline void Lift(ValMatrix* placement_frame, f32 h) {
    placement_frame->pos.AddScaled(placement_frame->rot.y, h);
}

// Whether the node's "type" is one of the names on the skip list.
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

// Starts the object's animation: from a randomly chosen stream, unless its state is 1, which starts with no stream.
static inline void StartAnim(TrackAnimObj* anim_obj) {
    if (anim_obj->state != 1) {
        int i = RandomIntInRange(0, 0, anim_obj->count);
        InitializeAnimationInstance(anim_obj->anim, anim_obj->streams[i], 0.0f);
    } else {
        InitializeAnimationInstance(anim_obj->anim, 0, 0.0f);
    }
}

// Gives 0x11 when the dot product of the vector from the camera to the object with the axis is negative, else 0x21.
static inline int FacingMode(const ValMatrix* object_frame, const ValVec3* axis) {
    ValMatrix* cam = GetCameraMatrix();
    ValVec3 d;
    SubtractVec3(&d, object_frame->pos, cam->pos);
    int behind = PSVECDotProduct(&d, axis) < 0.0f;
    return (behind ? 0x10 : 0x20) | 1;
}

// Always returns 1, so the six draw tests on it in this file always pass.
int IsTrackObjDrawEnabled(void) { return 1; }

// Make the basis right-handed.
void FixRightHandedBasis(ValMatrix* object_frame) {
    ValVec3 c;
    PSVECCrossProduct(&object_frame->rot.x, &object_frame->rot.y, &c);
    if (PSVECDotProduct(&c, &object_frame->rot.z) < 0.0f) {
        ScaleVector(&object_frame->rot.x, object_frame->rot.x, -1.0f);
    }
}

// Decodes the node's base 64 value for the key into out; returns 0 when the node has no such key.
int ReadValueForKey(ValueNode* node, const char* key, void* out, int size) {
    int r = 0;
    if (node->Has(key)) {
        r = DecodeBase64String(out, size, node->GetValue(key));
    }
    return r;
}

// Reads the frame from the node's base 64 value for the key (word swapped), or else from its basis_x, basis_y,
// basis_z and origin; then fixes the basis to be right handed.
void ReadOFrameTransform(ValMatrix* object_frame, ValueNode* node, const char* key) {
    if (ReadValueForKey(node, key, object_frame, sizeof(ValMatrix))) {
        SwapWords(object_frame, sizeof(ValMatrix) / sizeof(u32));
    } else {
        object_frame->rot.x.Set(node->GetVec3("basis_x"));
        object_frame->rot.y.Set(node->GetVec3("basis_y"));
        object_frame->rot.z.Set(node->GetVec3("basis_z"));
        object_frame->pos.Set(node->GetVec3("origin"));
    }
    FixRightHandedBasis(object_frame);
}

// Reads a placed object's frame (lifted by the drop height) when the node has unfloat_frame64, its difficulty level
// (the current one when none is given) and its node.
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

// Sets the drop: one inch (0.0254) minus the model's box bottom (0 with no model), unless the node gives drop_height.
void CalculateDropHeight(ValueNode* node, ObjDesc* object_desc) {
    if (object_desc->model[0]) {
        ModelInfo* info = LoadModelInfo(object_desc->model);
        object_desc->drop = In(1.0f) + -info->box[2];
        ReleaseModelInfo(info);
    } else {
        object_desc->drop = 0.0f;
    }
    object_desc->drop = node->GetFloat("drop_height", object_desc->drop);
}

// Reads the node's local_frame (identity when it has none) and, with a parent, puts it in the parent's frame. Returns
// whether there was either.
int InitializeFrameFromLocal(ValMatrix* object_frame, ValueNode* node, const ValMatrix* parent) {
    ValueNode* local_frame = node->FindChild("local_frame");
    if (local_frame) {
        ReadOFrameTransform(object_frame, local_frame, "frame64");
    } else {
        object_frame->Identity();
    }
    if (parent) {
        MulRigidMtx(object_frame, *object_frame, parent);
    }
    return local_frame || parent;
}

// Unused: no class file has a "shadow" node. Reads the shadow's model, extend and cutoff and each "group" child.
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

// Tests for type "composite", which no shipped description has; used by ParseObjectDescription.
int IsCompositeType(const char* type) { return strcasecmp(type, "composite") == 0; }

// Tests for type "animation", which no shipped object has, so ParseObjectDescription never picks CreateAnimDesc.
int IsAnimationType(const char* type) { return strcasecmp(type, "animation") == 0; }

// Tests for type "sound", which picks CreateSoundDescriptor in ParseObjectDescription's reader table.
int IsObstacleSoundType(const char* type) { return strcasecmp(type, "sound") == 0; }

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

// Makes the description with the reader for the node's "type" (composite, animation, sound, else obstacle). A
// composite reads only drop_height; the others read model, the local frame within parent, the drop height,
// forbidden_in_objects_file and any "shadow" child. With named it also copies "name".
ObjDesc* ParseObjectDescription(ValueNode* node, const ValMatrix* parent, int named) {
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

// Reads the animation model (default the node's model) and up to 8 streams (anim_stream, anim_stream2 and on,
// stopping at the first that is missing), and the looped and streaming flags (default on).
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

// Unused: no shipped object has type "animation". ParseObjectDescription's reader for it: a new AnimDesc.
ObjDesc* CreateAnimDesc(ValueNode* node) { return new ("AnimDI") AnimDesc(node); }

// ParseObjectDescription's reader for type "sound": a new SoundDesc, ignoring the node.
ObjDesc* CreateSoundDescriptor(ValueNode* vn) { return new ("SoundDI") SoundDesc; }

int IsTypeInSkipList(ValueNode* node);


// Reads phys with ObstacleDesc::ParseData and sets flags from the node: 4 unless the type is "floater" or "gfx", then
// 1, 0x100, 0x20, 0x40, 0x80 and 0x200 for facing_test, refloat_on_load, facing_x_test, fabric (which also reads
// "effect", else ""), draw_last and onesided. Also keeps sobj_event (default -1) and "default_properties" as props.
inline ObstacleObjDesc::ObstacleObjDesc(ValueNode* node) {
    flags = 0;
    phys.kind = 0;
    phys.ParseData(node);
    if (!IsTypeInSkipList(node)) {
        flags |= 4;
    }
    if (node->GetBool("facing_test", 0)) {
        flags |= 1;
    }
    if (node->GetBool("refloat_on_load", 0)) {
        flags |= 0x100;
    }
    if (node->GetBool("facing_x_test", 0)) {
        flags |= 0x20;
    }
    if (node->GetBool("fabric", 0)) {
        flags |= 0x40;
        effect = node->GetValue("effect");
    } else {
        effect = "";
    }
    if (node->GetBool("draw_last", 0)) {
        flags |= 0x80;
    }
    if (node->GetBool("onesided", 0)) {
        flags |= 0x200;
    }
    event = node->GetInt("sobj_event", -1);
    props = node->FindChild("default_properties");
}

// Creates the fallback obstacle descriptor for an object outside the composite, animation and sound cases.
ObjDesc* CreateObstacleDescriptor(ValueNode* node) {
    return new ("ObstacleDI") ObstacleObjDesc(node);
}

// Whether the node's "type" is one of the names on the skip list.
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

// The index of the node's "type" in the obstacle type names; an unknown type is fatal.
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

// Sets obstacle_desc->type from the node's "type" (an unknown one is fatal) and reads that shape's sizes into shape;
// polyhedra and physics meshes take "phys_model", or else "model" with its extension changed to .pln or .msh; a
// barrier copies its model's box, a torch reads "fire_offset" and a corner ball "offset".
static inline void ReadShape(ObstacleDesc* obstacle_desc, ValueNode* node) {
    u32 i = FindShape(node);
    obstacle_desc->type = i;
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
        SafeStrCopy(obstacle_desc->shape.name, node->GetString("phys_model", ""), 16);  // 16 bytes including NUL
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
        ModelInfo* m = LoadModelInfo(node->GetValue("model"));
        // Copy the box and the following word, then replace that word with the barrier adjustment.
        memcpy(&obstacle_desc->shape, m->box, 0x1C);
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
        obstacle_desc->shape.f[2] = kGravity * node->GetFloat("rolling_linear_decel_g", 0.0f);
        break;
    case kObstTorch: {
        obstacle_desc->shape.dx = node->GetFloat("dx");
        obstacle_desc->shape.dy = node->GetFloat("dy");
        obstacle_desc->shape.dz = node->GetFloat("dz");
        obstacle_desc->shape.fire_offset = node->GetVec3("fire_offset");
        break;
    }
    case kObstCornerBall: {
        SafeStrCopy(obstacle_desc->shape.model, node->GetValue("model"), 16);
        obstacle_desc->shape.a = node->GetFloat("rad");
        obstacle_desc->shape.b = node->GetFloat("y_rad", obstacle_desc->shape.a);
        obstacle_desc->shape.centre = node->GetVec3("offset");
        break;
    }
    }
}

// Unless the node's type is "floater" or "gfx" (kind 0, returns 0), fills an 'OBST' description and returns 1:
// collide_ground sets flag 4 (true) or 8 (false); mass (default 1000), mx, my, mz (10000, into ix, iy, iz), surf_type
// (surface 100 when absent) and friction (1), then the shape from ReadShape.
int ObstacleDesc::ParseData(ValueNode* settings) {
    if (!IsSkipType(settings)) {
        kind = 'OBST';
        size = sizeof(ObstacleDesc);
        flags = 0;
        if (settings->Has("collide_ground")) {
            if (settings->GetBoolValue("collide_ground")) {
                flags |= 4;
            } else {
                flags |= 8;
            }
        }
        node = 0;
        mass = settings->GetFloat("mass", 1000.0f);
        ix = settings->GetFloat("mx", 10000.0f);
        iy = settings->GetFloat("my", 10000.0f);
        iz = settings->GetFloat("mz", 10000.0f);
        surface = settings->Has("surf_type") ? GetSurfaceTypeId(settings->GetValue("surf_type")) : 100;
        friction = settings->GetFloat("friction", 1.0f);
        ReadShape(this, settings);
        return 1;
    }
    kind = 0;
    return 0;
}

// Does nothing; built as the phys member of each ObstacleObjDesc.
ObstacleDesc::ObstacleDesc(void) {}

// Sets the defaults: no shadow model, shadow extend, cutoff and count 0, no sibling or next, drop -10.0f, hasFrame 1,
// name and model filled with 'a' and handle -1.
ObjDesc::ObjDesc(void) {
    InitObjectDefaults(this);
}

// Unused: would list a composite object's children in reverse file order. If the composite has a position
// and orientation, its children would be placed relative to them, except for nested composites, which
// would use their own placement. No shipped object class has the composite type.
ObjDesc* ParseObjectChildren(ValueNode* node) {
    ValMatrix parent_frame;
    const ValMatrix* parent = 0;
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

// Reads the object description from the node and adds it to the list of all descriptions.
ObjDesc* RegisterObjDesc(ValueNode* node) {
    ObjDesc* object_desc = ParseObjectDescription(node, 0, 1);
    AddObjDesc(&gObjDescs, object_desc);
    return object_desc;
}

// Inserts the object descriptor at the head of the supplied list.
void AddObjDesc(ObjDesc** list, ObjDesc* object_desc) {
    object_desc->next = *list;
    *list = object_desc;
}

// FindDynoNode's test: the node is named "dyno".
int IsDynoNode(ValueNode* node) { return strcasecmp(node->GetName(), "dyno") == 0; }

// FindObjectPropertiesNode's test: the node is named "object_properties".
int IsObjectPropertiesNode(ValueNode* node) { return strcasecmp(node->GetName(), "object_properties") == 0; }

// Loads the class file named by the format and adds it to the list; one with no table is dropped.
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

// Searches the class files for a node that passes pred and has the name; not finding one is fatal.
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

// The class files' "dyno" node of this name (fatal if none); FindOrCreateObjDesc makes new descriptions from it.
ValueNode* FindDynoNode(const char* name) { return FindNamedValueNode(IsDynoNode, name); }

// The class files' "object_properties" node of this name (fatal if none); InitTrackObjects looks up anim and sound.
ValueNode* FindObjectPropertiesNode(const char* name) { return FindNamedValueNode(IsObjectPropertiesNode, name); }

// The description of that name that is already in the list, made from the dyno node when there is none yet.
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

// With flags & 2, creates the description and each of its siblings in the parent's frame (each sibling's frame is
// relative to it); with flags & 1, calls OnObjectPlaced for the parent (terrpick.cpp: empty).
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
            MulRigidMtx(&placed_obj.frame, sibling_desc->frame, &parent->frame);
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

// Makes the object named by the node's "dyno", unless it is of the wrong difficulty level or is the Star while
// invincibility tokens are off (both are only logged). A forbidden object is fatal unless flags & 4.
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

// Creates each "object" child of the node.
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

// Deletes the siblings that follow the description.
void DeleteSiblingObjects(ObjDesc* object_desc) {
    ObjDesc* sibling_desc = object_desc->sibling;
    while (sibling_desc) {
        ObjDesc* next_sibling = sibling_desc->sibling;
        delete sibling_desc;
        sibling_desc = next_sibling;
    }
}

// Deletes each description with its siblings and empties the list.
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

// Loads the value table, if the file exists, and creates its "objects" children.
void LoadObjectDefinitions(const char* file, u32 flags) {
    ValueTable* table = TryLoadValueTable(file);
    if (table) {
        if (table->HasChild("objects")) {
            ProcessObjectChildren(table->FindChild("objects"), flags);
        }
        FreeValueTable(table);
    }
}

// Creates the objects of the event's table, def_objects.val, bonusitems.val (when the event has load_bonus_items)
// with flags 3, and trackwob.val with flags 2.
void LoadTrackObjects(void) {
    TableRef r("eventwob", "objects");
    if (r.node) {
        ProcessObjectChildren(r.node, 3);
    }
    LoadObjectDefinitions("def_objects.val", 3);
    if (GetRaceEventInfo()->node->GetBool("load_bonus_items", 0)) {
        LoadObjectDefinitions("bonusitems.val", 3);
    }
    LoadObjectDefinitions("trackwob.val", 2);
}

// qsort order for CountAndSortStaticObjects: ascending id, for UpdateStaticObjectVisibility's binary search.
int CompareStaticObIds(const void* a, const void* b) { return (*(StaticOb**)a)->id - (*(StaticOb**)b)->id; }

// Counts the objects with an id of 0 or more in gStaticObList and gStaticObjects into gStaticObjectCount and, when
// there are any, puts them in a new gSortedStaticObjects array sorted by id (UpdateStaticObjectVisibility searches it).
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
        qsort(gSortedStaticObjects, gStaticObjectCount, sizeof(StaticOb*), CompareStaticObIds);
    }
}

// Event handler: finds the static object with the message's id (binary search of the sorted list) and sets its
// visible flag. Returns 8. No US message matches one (see top).
int UpdateStaticObjectVisibility(const void* event_data) {
    const ObjMsg* visibility_msg = (const ObjMsg*)event_data;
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

// Whether there is a player car and each player's vehicle has flag 4.
int AllPlayerVehiclesFlagged(RaceSetup* race) {
    RaceSlot* slot;
    int found = 0;
    RaceSlotList* list = &race->cars;
    slot = list->defs;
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

// Clears the description list, the static object lists and counters (the animation object and sound lists are left as
// they are), loads the class files (race.res/obstacle.val, the track's obstacle.val, trackwob.val, treeclass.val),
// sets the loading flag, notes whether the invincibility tokens are off, makes the solid object builder, looks up the
// anim and sound object properties (fatal when missing), starts the terrain pick objects and hooks up the visibility
// event (type 0xC).
void InitTrackObjects(RaceSetup* race) {
    gObjDescs = 0;
    LoadClassFile("race.res/obstacle.val");
    LoadClassFile("%s.trk/obstacle.val", race->track);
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
    gObstacleSoundProps = FindObjectPropertiesNode("sound");
    TerrainPickBeginObjects(race);
    RegisterEventHandler(UpdateStaticObjectVisibility, kPhysMsgStaticObjectVisibility);
}

void DeleteStaticObList(StaticOb** list);
void ClearAnimationObjectList(TrackAnimObj** list);
void DeleteClassFileList(ClassFile** list);
void ClearSoundList(EWSound** list);

// Removes the visibility handler and frees the object lists, descriptions, class files, sounds and the solid object
// builder.
void ShutdownTrackObjects(void) {
    EventUnInstallHandler(UpdateStaticObjectVisibility);
    TerrainPickEndObjects();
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

// Deletes each object of the list and empties it.
void DeleteStaticObList(StaticOb** list) {
    StaticOb* object = *list;
    while (object) {
        StaticOb* next_object = object->next;
        delete object;
        object = next_object;
    }
    *list = 0;
}

// Deletes each object of the list and empties it.
void ClearAnimationObjectList(TrackAnimObj** list) {
    TrackAnimObj* anim_obj = *list;
    while (anim_obj) {
        TrackAnimObj* next_object = anim_obj->next;
        delete anim_obj;
        anim_obj = next_object;
    }
    *list = 0;
}

// Deletes each class file of the list and empties it.
void DeleteClassFileList(ClassFile** list) {
    ClassFile* class_file = *list;
    while (class_file) {
        ClassFile* next_file = class_file->next;
        delete class_file;
        class_file = next_file;
    }
    *list = 0;
}

// Deletes each sound of the list and empties it.
void ClearSoundList(EWSound** list) {
    EWSound* sound = *list;
    while (sound) {
        EWSound* next_sound = sound->next;
        delete sound;
        sound = next_sound;
    }
    *list = 0;
}

// Makes every StaticOb in gStaticObList and gStaticObjects visible again and restarts each animated object that has
// streams (count > 0). ResetWorldState calls it.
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

// Calls LoadTrackObjects if the loaded check returns false, which it always does in this build. WorldBeginCommon calls
// it once per race, after InitTrackObjects and LoadEventTable and before FinishTrackObjects (physics init).
void EnsureTrackObjectsLoaded(RaceSetup*) {
    if (!IsTrackObjectsLoaded()) {
        LoadTrackObjects();
    }
}


// Each frame, paused too (UpdateWorld): sounds of the shown view tag are set to loop, others stop; every tag is 0, so
// every sound loops. Unused part (no animated objects ship): those not in state 2 play (state 0, while fewer than
// GetMaxStreamedAnims do) when live, of the shown tag and within liveRad2 of view camera 0, else get no stream (state
// 1); all advance by the frame time.
void UpdateTrackAnimsAndSounds(void) {
    Sound3D* snd;
    f32 dt = GetWorldFrameTime();
    TrackAnimObj* anim_obj;
    EWSound* event_sound;
    for (anim_obj = gTrackAnimObjects; anim_obj; anim_obj = anim_obj->next) {
        int near = PSVECSquareDistance(&GetViewCamera(0)->pos, &anim_obj->frame.pos) < anim_obj->liveRad2;
        int act;
        int state = anim_obj->state;
        if (state != 2) {
            act = 0;
            int live = anim_obj->live && near;
            if (live && anim_obj->tag == gTrackObjectViewTags.view) {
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
    OnTrackAnimsAndSoundsUpdated();
}

// When IsTrackObjDrawEnabled, draws the visible StaticObs of gStaticObjects that are not one_sided (at vol, else frame)
// and the animated objects whose tag is gTrackObjectViewTags.view. DrawWorldObjects calls it after the effects. Draws
// nothing in the US: gStaticObjects needs draw_last and no animated object ships. The placed objects are drawn by
// DrawStaticObList and DrawOneSidedStaticObjects (StaticObs), StaticObject::Draw and DrawOneSidedAnimObjects.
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
            DrawAnimInst(anim_obj->anim, &anim_obj->frame);
        }
    }
}

// Draws the one_sided StaticObjects of gStaticObjectList (when IsTrackObjDrawEnabled) at their frames with cull mode 2,
// or 1 when GetWorldRaceOpts()->flags & 2 (mirror), then draws the texture priorities and restores the cull mode.
// "Anim" is the AnimObj class (posed by physics), not an animation: these are the trackwob.val scenery dynos with
// onesided = yes (most of them).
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
    mrDrawFinalPriority();
    SwapCullMode(old);
}

// When track object drawing is enabled, draws visible objects that are not one-sided.
// Uses vol when present, otherwise frame.
void DrawStaticObList(void) {
    StaticOb* object;
    for (object = gStaticObList; object; object = object->next) {
        if (!object->one_sided && object->visible && IsTrackObjDrawEnabled()) {
            DrawModelMasked(object->model, object->vol ? object->vol : &object->frame, -1, -15);
        }
    }
}

// Draws the visible one_sided StaticObs of gStaticObList (when IsTrackObjDrawEnabled), at vol, else frame, with cull
// mode 2, or 1 when GetWorldRaceOpts()->flags & 2, then draws the texture priorities and restores the cull mode.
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
    mrDrawFinalPriority();
    SwapCullMode(old);
}

// Offsets a copy of the placement frame along its local Y axis by drop before creating the object.
void PlaceObjectWithLift(const char* name, const ValMatrix* placement_frame, ValueNode* node) {
    PlacedObj placed_obj;
    placed_obj.frame = *placement_frame;
    placed_obj.node = node;
    ObjDesc* object_desc = FindOrCreateObjDesc(name);
    Lift(&placed_obj.frame, object_desc->drop);
    CreatePlacedObject(object_desc, &placed_obj, 2);
}

// Makes a solid with the next id from gNextSolObjectId, the event, the shape and the frame, puts it at the head of
// gTrackSolBuilder's list and returns its pose.
ValMatrix* AddSolObj(CollShape* shape, const ValMatrix* placement_frame, s32 event) {
    s32 id = gNextSolObjectId++;
    SolBuilder* builder;
    ValueNode* node = GetEmptyValueNode();
    builder = gTrackSolBuilder;
    StaticCollObject* obj = NewSolObj(id, event, shape, placement_frame, node);
    obj->next = builder->head;
    builder->head = obj;
    return &obj->pose;
}

// Sorts static objects with nonnegative IDs, installs the physics collision table and clears the loading flag.
void FinishTrackObjects(void) {
    CountAndSortStaticObjects();
    PhysTaskSetSolGroup(BuildStaticCollisionTable(&gTrackSolBuilder->head));
    gTrackObjectsLoading = 0;
}

// Points each sorted static object's vol at the "track.sol" solid with the same id (never: every track.sol id is -1),
// then, after TerrainPickAfterSolLoad, makes the y of each static object without a vol follow the terrain morphs.
void LoadTrackObjectVolumes(void) {
    SolGroup* sol_file = LoadSolFile("track.sol");
    StaticOb* object;
    if (sol_file) {
        for (int i = 0; i < gStaticObjectCount; i++) {
            StaticOb* static_object = gSortedStaticObjects[i];
            for (int j = 0; j < sol_file->count; j++) {
                StaticCollObject* obj = sol_file->items[j];
                if ((s32)obj->id == static_object->id) {
                    static_object->vol = &obj->pose;
                    break;
                }
            }
        }
        sol_file->release(sol_file);
    }
    TerrainPickAfterSolLoad();
    for (object = gStaticObList; object; object = object->next) {
        if (!object->vol) {
            AddGroundHeightDeform(object->frame.pos.x, object->frame.pos.z, &object->frame.pos.y, 0);
        }
    }
    for (object = gStaticObjects; object; object = object->next) {
        if (!object->vol) {
            AddGroundHeightDeform(object->frame.pos.x, object->frame.pos.z, &object->frame.pos.y, 0);
        }
    }
}

// Unused: no caller. The same body as ReadShape.
void ParseObstacleShapeData(ObstacleDesc* obstacle_desc, ValueNode* node) {
    u32 i = FindShape(node);
    obstacle_desc->type = i;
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
        ModelInfo* m = LoadModelInfo(node->GetValue("model"));
        // Copy the box and the following word, then replace that word with the barrier adjustment.
        memcpy(&obstacle_desc->shape, m->box, 0x1C);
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
        obstacle_desc->shape.f[2] = kGravity * node->GetFloat("rolling_linear_decel_g", 0.0f);
        break;
    case kObstTorch: {
        obstacle_desc->shape.dx = node->GetFloat("dx");
        obstacle_desc->shape.dy = node->GetFloat("dy");
        obstacle_desc->shape.dz = node->GetFloat("dz");
        obstacle_desc->shape.fire_offset = node->GetVec3("fire_offset");
        break;
    }
    case kObstCornerBall: {
        SafeStrCopy(obstacle_desc->shape.model, node->GetValue("model"), 16);
        obstacle_desc->shape.a = node->GetFloat("rad");
        obstacle_desc->shape.b = node->GetFloat("y_rad", obstacle_desc->shape.a);
        obstacle_desc->shape.centre = node->GetVec3("offset");
        break;
    }
    }
}

// Lowers the object handle counter (-20000 each race) by count and returns it. Tree hits (8000) and betarace's "?"
// pickups (1 each) give these negative handles to their solids as event ids, so a hit's event id names its owner.
s32 AllocObjectHandles(s32 count) { return gNextObjectHandle -= count; }

// Does nothing; FreeObjDescs deletes it at ShutdownTrackObjects. ClearSoundList frees its placed sounds.
SoundDesc::~SoundDesc(void) {}

// Does nothing; FreeObjDescs and DeleteSiblingObjects delete the obstacle descriptions at ShutdownTrackObjects.
ObstacleObjDesc::~ObstacleObjDesc(void) {}

// After the base read, flag 0x100 applies -drop, sets Y to ground height, then reapplies drop.
void ObstacleObjDesc::Read(PlacedObj* placed_obj, ValueNode* node) {
    ObjDesc::Read(placed_obj, node);
    if (flags & 0x100) {
        Lift(&placed_obj->frame, -drop);
        placed_obj->frame.pos.y = GetGroundHeightNoHint(placed_obj->frame.pos.x, placed_obj->frame.pos.z);
        Lift(&placed_obj->frame, drop);
    }
}

// Unused: nothing calls the Draw slot. Would check facing against the frame's Z axis when bit zero is set (no
// facing_test ships), else draw with mode -15.
void ObstacleObjDesc::Draw(const ValMatrix* object_frame) const {
    int mode;
    if (flags & 1) {
        mode = FacingMode(object_frame, &object_frame->rot.z);
    } else {
        mode = -15;
    }
    DrawModelMasked(handle, object_frame, -1, mode);
}

// Unused: nothing calls the Props slot. Would pass the node and default_properties to TerrainPickObjectProps.
void ObstacleObjDesc::Props(void* p, PlacedObj* o) { TerrainPickObjectProps(p, o->node, props); }

static int FacingNone(const ValMatrix* f);
static int FacingZ(const ValMatrix* object_frame);
static int FacingX(const ValMatrix* object_frame);
ValMatrix* CreateCollisionFrame(SolBuilder* builder, s32 id, s32 event, CollShape* shape,
                                const ValMatrix* placement_frame, ValueNode* node);
static CollShape* CreateTubeCollisionShape(const ObstacleDesc* obstacle_desc);
static CollShape* CreateRingVol(const ObstacleDesc* obstacle_desc);
static CollShape* CreatePolyShapeCollision(ObstacleDesc* obstacle_desc);
static CollShape* CreateObstacleCollisionShape(const ObstacleDesc* obstacle_desc);
static CollShape* CreateWallCollisionShape(const ObstacleDesc* obstacle_desc);

// Both static obstacle paths give X facing priority over Z.
// With neither flag set they use FacingNone.
static inline FacingFn PickFacing(u32 flags) {
    if (flags & 0x20) {
        return FacingX;
    }
    if (flags & 1) {
        return FacingZ;
    }
    return FacingNone;
}


// CreateWallGob builds this static obstacle for ObstacleObjDesc::Create and loads its model; the light-culled static
// shadow part never runs (no class file has a "shadow" node).
inline StaticOb::StaticOb(ObstacleObjDesc* obstacle_desc, const ValMatrix* placement_frame, ValMatrix* collision_frame,
                          s32 object_id) {
    FacingFn fn = PickFacing(obstacle_desc->flags);
    u32 object_flags = obstacle_desc->flags;
    model = mrModelLoad(obstacle_desc->model, 0, 0);
    frame = *placement_frame;
    one_sided = (object_flags >> 9) & 1;
    vol = collision_frame;
    facing = fn;
    id = object_id;
    if (obstacle_desc->shadow.model) {
        ValVec3* light = GetLightDirection();
        u32 mask = -1;
        int j = 0;
        if (obstacle_desc->shadow.count > 0) {
            for (; j < obstacle_desc->shadow.count; j++) {
                ValVec3 n;
                MulVecM(&n, &obstacle_desc->shadow.groups[j].normal, &frame.rot);
                if (PSVECDotProduct(light, &n) < 0.0f) {
                    mask &= ~(1 << obstacle_desc->shadow.groups[j].id);
                }
            }
        }
        AddStaticShadow(obstacle_desc->shadow.model, &frame, mask, obstacle_desc->shadow.extend,
                        obstacle_desc->shadow.cutoff);
    }
}

// InitShadow never succeeds in the US, so no shadow caster is registered. Only one-sided objects join
// gStaticObjectList.
inline StaticObject::StaticObject(const void* msg, const char* mdl, FacingFn fn, const ShadowDesc* s, int one_sided)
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

// Prepends the object to the list by linking it to the old head and replacing the head pointer.
template <class T> void PushObject(T** list, T* object) {
    object->next = *list;
    *list = object;
}
/* Creates the static obstacle for a placed object. */
static inline StaticOb* CreateWallGob(ObstacleObjDesc* desc, const ValMatrix* frame, ValMatrix* solid, s32 id) {
    return new ("wall-gob") StaticOb(desc, frame, solid, id);
}

// Makes the collision shape for phys.type (box for wall and so_wall, sphere for so_ball and static_sphere, poly shape
// for polyhedra, ring volume for ring, tube for so_tube; any other is fatal), gives it phys.surface and adds a solid to
// gTrackSolBuilder with the id and the event at the placed frame. Returns the solid's pose.
static inline ValMatrix* MakeVolume(ObstacleObjDesc* obstacle_desc, const PlacedObj* placed_obj, s32 id) {
    ValMatrix* vol = 0;
    CollShape* shape;
    switch (obstacle_desc->phys.type) {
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
        GamePanic("eventwob: unhandled static object subtype %x", static_cast<unsigned int>(obstacle_desc->phys.type));
        shape = 0;
        break;
    }
    if (shape) {
        shape->SetSurface(obstacle_desc->phys.surface);
        vol = CreateCollisionFrame(gTrackSolBuilder, id, obstacle_desc->event, shape, &placed_obj->frame,
                                   placed_obj->node);
    }
    return vol;
}

// Without flags & 4, adds a StaticOb with no solid and the node's sol_id. With it, a wall, ring, polyhedra, so_ball,
// so_wall, static_sphere or so_tube whose node has no "path" gets a StaticOb with a MakeVolume solid, and anything
// else a registered StaticObject made from phys (a body with a "path" follows it through pathman, obstacles.cpp). A
// StaticOb goes on gStaticObjects (flags & 0x80) or gStaticObList. Of the solid types only so_ball is placed in the US.
inline void ObstacleObjDesc::Create(const PlacedObj* placed_obj) {
    s32 sol = -1;
    phys.solId = sol;
    if (flags & 4) {
        int vol;
        if (placed_obj->node && placed_obj->node->Has("path")) {
            vol = 0;
        } else {
            vol = phys.type == kObstWall || phys.type == kObstRing || phys.type == kObstPolyhedra ||
                  phys.type == kObstSoBall || phys.type == kObstSoWall || phys.type == kObstStaticSphere ||
                  phys.type == kObstSoTube;
        }
        if (vol) {
            ValMatrix* collision_frame;
            s32 id = gNextSolObjectId++;
            collision_frame = MakeVolume(this, placed_obj, id);
            StaticOb* so = CreateWallGob(this, &placed_obj->frame, collision_frame, id);
            if (flags & 0x80) {
                PushObject(&gStaticObjects, so);
            } else {
                PushObject(&gStaticObList, so);
            }
            if (flags & 2) {
                SpawnBigRing(&placed_obj->frame, phys.shape.f[0]);
            }
            if (flags & 0x40) {
                AddManualFabric(effect, &placed_obj->frame);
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
                new ("EWObject") StaticObject(&phys, model, PickFacing(flags), &shadow, one_sided);
            RegisterAnimObj(so);
        }
    } else {
        sol = placed_obj->node ? placed_obj->node->GetInt("sol_id", -1) : -1;
        StaticOb* so = CreateWallGob(this, &placed_obj->frame, 0, sol);
        if (flags & 0x80) {
            PushObject(&gStaticObjects, so);
        } else {
            PushObject(&gStaticObList, so);
        }
        if (flags & 2) {
            SpawnBigRing(&placed_obj->frame, phys.shape.f[0]);
        }
        if (flags & 0x40) {
            AddManualFabric(effect, &placed_obj->frame);
        }
    }
}


// Unused: PickFacing stores it when neither facing flag is set, but no facing pointer is ever called. Returns -15.
static inline int FacingNone(const ValMatrix* f) { return -15; }

// Unused: PickFacing's pick for flag 1, stored but never called. FacingMode against the frame's Z axis.
static inline int FacingZ(const ValMatrix* object_frame) { return FacingMode(object_frame, &object_frame->rot.z); }

// Unused: PickFacing's pick for flag 0x20, stored but never called. FacingMode against the frame's X axis.
static inline int FacingX(const ValMatrix* object_frame) { return FacingMode(object_frame, &object_frame->rot.x); }

// Prepends a static collision object to the builder's list and returns its pose address.
inline ValMatrix* CreateCollisionFrame(SolBuilder* builder, s32 id, s32 event, CollShape* shape,
                                       const ValMatrix* placement_frame, ValueNode* node) {
    StaticCollObject* obj = NewSolObj(id, event, shape, placement_frame, node);
    obj->next = builder->head;
    builder->head = obj;
    return &obj->pose;
}

// Builds a TubeShape from rad and len for the so_tube volume case, unused by shipped object definitions.
static inline CollShape* CreateTubeCollisionShape(const ObstacleDesc* obstacle_desc) {
    return new ("ewcv:tubevol") TubeShape(50000.0f, 1.0f, obstacle_desc->shape.f[0], obstacle_desc->shape.f[1]);
}

// Builds a collision ring from inner_rad and ring_rad. No shipped obstacle defines this shape.
static inline CollShape* CreateRingVol(const ObstacleDesc* obstacle_desc) {
    return new ("ewcv:ringvol") RingVol(50000.0f, 1.0f, obstacle_desc->shape.f[0], obstacle_desc->shape.f[1]);
}

// Unused: no dyno has type polyhedra. Creates a polygon collision shape from the obstacle's shape name with stiffness
// 50000 and its friction as skin.
static inline CollShape* CreatePolyShapeCollision(ObstacleDesc* obstacle_desc) {
    f32 k = 50000.0f;
    return new ("ewcv:polyvol") PolyShape(0, obstacle_desc->shape.name, k, obstacle_desc->friction);
}

// Creates a sphere centered at the origin with radius shape.f[0], stiffness 50000 and skin 0.2.
static inline CollShape* CreateObstacleCollisionShape(const ObstacleDesc* obstacle_desc) {
    f32 k = 50000.0f;
    return new ("ewcv:spherevol") SphereShape(0, 0, k, 0.2f, obstacle_desc->shape.f[0], RVec3(0.0f, 0.0f, 0.0f));
}

// Unused: no dyno has type wall or so_wall. Creates a box from the wall's shape dimensions, stiffness 50000, skin 0.2.
static inline CollShape* CreateWallCollisionShape(const ObstacleDesc* obstacle_desc) {
    f32 k = 50000.0f;
    return new ("ewcv:wallvol") BoxShape(k, 0.2f, obstacle_desc->shape.f);
}

// The destructor tests for a missing model. The empty branch emits no report.
inline AnimDesc::~AnimDesc(void) {
    if (!HasModel()) {
        // OS_REPORT(...): compiled out in the release build
    }
}




namespace {
// Fills the animated object from the description: an instance of animModel and its streams (looping when there is at
// most one); a streaming one starts in state 1, live, with liveRad2 = live_radius squared (the node's, else the "anim"
// properties'; 100 when either is missing), others go to state 2 and start now. Takes place and the current view tag.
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
        anim_obj->liveRad2 = Sq(anim_obj->liveRad2);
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
// Unused: no shipped object has type "animation". Saves the frame and allocates a track animation object; setup checks
// the pointer, but list insertion dereferences it unconditionally.
inline void AnimDesc::Create(const PlacedObj* placed_obj) {
    place = placed_obj->frame;
    TrackAnimObj* anim_obj = new ("val-gob") TrackAnimObj;
    if (anim_obj) {
        AnimSetup(anim_obj, this, placed_obj->node);
    }
    PushObject(&gTrackAnimObjects, anim_obj);
}

// Makes a kSndClassWind 3D sound at the object's frame position from the node's "sound", sets its "volume" (both
// defaulting to gObstacleSoundProps) and radius "near_distance" if made, and sets tag to gTrackObjectViewTags.cur.
inline EWSound::EWSound(const PlacedObj* o) : pos(o->frame.pos) {
    f32 vol;
    const char* name;
    ValueNode* node = o->node;
    name = node->GetString("sound", gObstacleSoundProps->GetValue("sound"));
    vol = node->GetFloat("volume", gObstacleSoundProps->GetFloat("volume"));
    snd = Create3DSound(name, kSndClassWind, &gZeroSoundVelocity, &pos);
    if (snd) {
        snd->SetVolume(vol);
        snd->radius = node->GetFloat("near_distance", snd->radius);
    }
    tag = gTrackObjectViewTags.cur;
}


// Creates an EWSound from the placed object and adds it to the front of gEWSounds.
inline void SoundDesc::Create(const PlacedObj* placed_obj) {
    EWSound* event_sound = new ("EWSound") EWSound(placed_obj);
    PushObject(&gEWSounds, event_sound);
}


// Unused: nothing calls the Props slot. Would pass the node and the sound properties to TerrainPickObjectProps.
inline void SoundDesc::Props(void* p, PlacedObj* o) { TerrainPickObjectProps(p, o->node, gObstacleSoundProps); }

// Unused: nothing calls this slot. Returns 0.0f.
inline f32 ObjDesc::vf1C(void) { return 0.0f; }

// Unused: nothing calls this slot, and it does nothing.
inline void ObjDesc::vf20(void) {}

// Unused: like vf20, an empty slot that nothing calls.
inline void ObjDesc::vf24(void) {}

// Removes object from the singly linked list that starts at *pp; the list is left as it was if object is not in it.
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

// Takes the object off gStaticObjectList, where only one-sided objects are; world teardown deletes it.
inline StaticObject::~StaticObject(void) { Unlink(&gStaticObjectList, this); }

// Skips one-sided objects and calls DrawModelMasked with mask -15 for the rest. The draw switch always returns 1.
inline void StaticObject::Draw(void) {
    if (!one_sided && IsTrackObjDrawEnabled()) {
        DrawModelMasked(model, &frame, -1, -15);
    }
}



// Unused: no StaticObject is a shadow caster (see top). Would draw the shadow volume extruded by shadow.extend within
// shadow.cutoff of the camera (distance scaled by the view aspect), shrinking to 0 over the next 5; none at 0.
inline void StaticObject::DrawShadow(void) {
    f32 s = GetViewAspectScale(-1);
    f32 s2 = Sq(s);
    f32 dd = GetSquaredDistanceToCamera(&frame.pos);
    f32 d2 = dd * s2;
    f32 a;
    if (d2 > Sq(shadow.cutoff)) {
        f32 d = (f32)sqrt(d2);
        a = LerpRange(0.0f, 5.0f, shadow.extend, 0.0f, d - shadow.cutoff);
    } else {
        a = shadow.extend;
    }
    if (!(FAbs(a) <= FLT_EPSILON)) {
        DrawModelShadowVolume(shadow.h, &frame, -1, a);
    }
}
