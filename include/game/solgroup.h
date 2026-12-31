#ifndef GAME_SOLGROUP_H
#define GAME_SOLGROUP_H

#include "game/common.h"
#include "game/shapes.h"

// A quadtree node over a group's item indices.
struct QuadNode {
    // First index in this node's range. Collision walks up to but excluding end and looks up the object through index.
    u16 first;  // offset 0x0
    // First excluded slot in the static object index table. Collision and ray queries visit first through end minus
    // one.
    u16 end;    // offset 0x2
    // Node index of its first of four children (0: a leaf); queries go down into one quadrant each level.
    u16 child;  // offset 0x4
    u16 pad6;  // FlattenSolQuadTree writes zero. The swap path includes this halfword with the three indices.
};

// A group of static world objects (track.sol, loaded by LoadSolFile, or a game-supplied one): the objects
// (shapes.h StaticCollObject; enabled flag at 0x40), a quadtree index over them and the function that frees the group.
// physcol collides against it, aiobst steers around it.
struct SolGroup {
    // Objects in items: track.sol's own count (swapped on load), or the list length BuildStaticCollisionTable got.
    s32 count;                     // offset 0x0
    // The count objects: pointers made from the loaded track.sol's offsets, or the table put after a built group.
    StaticCollObject** items;      // offset 0x4
    // Count of u16 indices, set from gSolEntryCount. LoadSolFile swaps the count and indices on swapped data.
    s32 index_count;               // offset 0x8
    // The index_count object indices (u16, after items); each node's first..end slice names items in it.
    u16* index;                    // offset 0xC
    // The quadtree nodes (after the index table; node 0 is the root); both queries walk from it, a .sol load swaps it.
    QuadNode* nodes;               // offset 0x10
    // Cleanup callback for this group. The table uses FreeSolTable and the other setup installs ReleaseSolGroup.
    void (*release)(SolGroup* g);  // offset 0x14
};

#endif
