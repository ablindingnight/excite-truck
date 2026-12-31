#ifndef GAME_OBJDESC_H
#define GAME_OBJDESC_H
// A track object class read from a value table (trackobj.cpp; terrpick.cpp defines the empty Props/Draw
// defaults) and its shadow description.
#include "game/common.h"
#include "game/plainvec.h"

struct PlacedObj;

struct ShadowGroup {
    // Unused shadow group direction. The light test would rotate it by the placement frame. US objects lack groups.
    ValVec3 normal;  // offset 0x0
    // Unused shadow mask bit index. A negative light dot product would clear the bit, but no US groups load.
    s32 id;       // offset 0xC
};

// Shadow settings in ObjDesc, including the model, extend, cutoff and eight group slots.
// ParseShadowDescriptor adds groups without a bounds check.
struct ShadowDesc {
    // Model name for loading the shadow and for adding a static shadow. Each path first checks for a name.
    const char* model;      // offset 0x0
    // Shadow extrusion from extend_dist. Static objects use the full amount up to the cutoff and then taper it to zero.
    f32 extend;             // offset 0x4
    // Aspect-scaled camera distance where a static object's shadow starts shrinking. It reaches zero five units later.
    f32 cutoff;             // offset 0x8
    // Each group supplies a normal and a mask bit. A negative dot product with the rotated normal clears that bit.
    ShadowGroup groups[8];  // offset 0xC
    // Number of group children read for shadow masking. The loader assumes they fit the eight slots.
    s32 count;              // offset 0x8C
};

// An object class read from a value table (0x10C).
class ObjDesc {
public:
    // Case-insensitive lookup key. Initially filled with 'a' without a terminator. Named entries get a bounded copy.
    char name[0x20];    // offset 0x0
    ObjDesc* next;      // offset 0x20: next class
    ObjDesc* sibling;   // offset 0x24: next part of a composite
    // Lift applied to the placed frame. An obstacle with flag 0x100 removes it before sampling ground and reapplies it.
    f32 drop;           // offset 0x28
    // "forbidden_in_objects_file" (only the treeclass.val dyno_settings say yes). CreateDynamicObject panics on it
    // unless flag 4, which no caller passes (LoadTrackObjects gives 3 and 2); tree drops (PlaceObjectWithLift) skip it.
    u8 forbidden;       // offset 0x2C
    // Identity for US placements. A local frame would combine with its parent before the placement transform.
    ValMatrix frame;       // offset 0x30
    // Defaults to 1 and records the result of building the local frame. No game code tests this flag.
    u8 hasFrame;        // offset 0x60
    // The node's "model" (15 chars kept; 'a'-filled until read); drop height reads its box, static obstacles load it.
    char model[0x10];   // offset 0x61
    s32 handle;         // offset 0x74, model instance
    // The class node's "shadow" child; no shipped class file has one, so model stays 0 and no object shadow is made.
    ShadowDesc shadow;  // offset 0x78

    ObjDesc(void);
    ObjDesc(int);  // inline, defined in trackobj.cpp
    // Does not follow the sibling or next links on destruction. The two list walkers delete the descriptions.
    virtual ~ObjDesc(void) {}
    virtual void Read(PlacedObj* placed_obj, ValueNode* node);
    virtual void Create(const PlacedObj* o) = 0;
    virtual void Draw(const ValMatrix* f) const;
    virtual void Props(void* p, PlacedObj* o);
    virtual f32 vf1C(void);
    virtual void vf20(void);
    virtual void vf24(void);
};

#endif
