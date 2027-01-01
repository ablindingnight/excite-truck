#ifndef GAME_CARLAYOUT_H
#define GAME_CARLAYOUT_H
// Shared damage layout (carlayout.cpp). Dents use numbered bones. Detached panels use separate boxes by part bit.
// The chosen bone.mvl tables leave the link count and wheel entries zero.
#include "game/common.h"

// One deformable damage bone and its travel limits (carlayout.cpp).
struct LayoutBone {
    // Bone array index used to select the matching damage goal and to tell DentBodyPoint which point to dent.
    int id;           // offset 0x0
    ValVec3 min;      // offset 0x4: travel limits, in metres
    // Upper travel limits, metres (the bone's "travel_max", in inches); dents are clamped between min and max.
    ValVec3 max;      // offset 0x10
    // The bone's "link_center", inches made metres; damage finds the bone nearest a hit by it.
    ValVec3 center;   // offset 0x1C
    // The layout parser stores dmg_dist with an eight-inch default. Damage code never reads it.
    f32 dmgDist;      // offset 0x28
    // Scales the dent displacement from a push. Comes from the bone node even when a mod overrides the travel limits.
    f32 weakness;     // offset 0x2C
    // No US bone sets is_welded, so this test excludes no candidates from the nearest impact point search.
    u8 welded;        // offset 0x30
};

// Axis-aligned bounding box for a detachable panel.
struct LayoutBounds {
    // Lower panel corner indexed by part bit. No bounds table leaves it zero. A present table requires each min key.
    ValVec3 min;  // offset 0x0
    // Upper corner for ShedPanel. The offset applied to the panel is minus half the sum of the two corners.
    ValVec3 max;  // offset 0xC
};

// Unused: a constraint between two damage bones. The links in bone.val lose out to bone.mvl.
struct LayoutLink {
    // One end of a damage link, a bone index from 1 through 161. Damage can follow the link in either direction.
    int i;       // offset 0x0
    // Second bone index, valid from 1 through 161. Damage can traverse the link in either direction.
    int j;       // offset 0x4
    // Scales the push along the link. At lengths of 0.01 or less it scales the whole push instead.
    f32 linear;  // offset 0x8
    // Scales the part of the dent push perpendicular to the link before the axial and upward terms are added.
    f32 planar;  // offset 0xC
    // Upward push per unit of dent magnitude. No US link sets pop, so propagation adds no lift.
    f32 pop;     // offset 0x10
};

// One of four wheel entries in CarLayout. The bone ID and three axis scales stay zero when no wheel node is found.
struct LayoutWheel {
    // The layout parser saves bone_id here. No wheel code looks up a bone through this entry.
    int boneId;  // offset 0x0
    // No US wheel node supplies x_scale. Both a missing node and a missing key leave this unused scale at zero.
    f32 xScale;  // offset 0x4
    // The layout parser stores y_scale or zero. No game code applies this wheel scale.
    f32 yScale;  // offset 0x8
    // The layout parser stores z_scale or zero. No game code applies this wheel scale.
    f32 zScale;  // offset 0xC
};

// Layout cached by car name for CarBody and CarModel. It holds bones, links, wheels,
// bounds and the physics table.
struct CarLayout {
    // Last consecutive "bone_N" + 1 (bones[0] unused; 0 with no bone_1); damage points and bone surfaces use it.
    int numBones;               // offset 0x0
    LayoutBone bones[162];      // offset 0x4, indexed from 1
    // Unused: with links, DentBodyPoint would follow either endpoint and skip the point it came from.
    LayoutLink* links;          // offset 0x20EC
    // The bone table's "link" entries (counted, then filled); 0 without a bone table. DentBodyPoint walks them.
    int numLinks;               // offset 0x20F0
    // Parsed LF, RF, LR and RR bone IDs and scales. Missing slots stay zero and the game never reads the array.
    LayoutWheel wheels[4];      // offset 0x20F4
    // Alias of the layout's physics table used to look up wheel classes, chassis data and the normal engine sound.
    ValueTable* physics;        // offset 0x2134
    // Panel boxes indexed by part bit number. ShedPanel gets the bounds and the negative of their midpoint.
    LayoutBounds bounds[32];    // offset 0x2138
    // Owns the layout's physics.val table. The physics member aliases it until the last layout reference goes away.
    ValueTable* physicsTable;   // offset 0x2438
    // Layout cache key. The loader keeps up to 31 characters and lookup compares the name without regard to case.
    char name[0x20];            // offset 0x243C
    // A case-insensitive name match adds a reference. The last release unlinks and deletes the layout.
    int refs;                   // offset 0x245C
    // Next layout in the shared cache. Loading prepends a layout and the last release unlinks it.
    CarLayout* next;            // offset 0x2460
};

int PlayMovieFile(const char*);
CarLayout* GetCarLayout(const char* car);
void ShowOptionsCredits(void);

#endif
