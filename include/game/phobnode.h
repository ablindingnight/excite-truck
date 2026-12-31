#ifndef GAME_PHOBNODE_H
#define GAME_PHOBNODE_H
// The physics-object grid (phoblist.cpp): each cell heads a list of nodes, one per object in it; physcol walks
// the cells around a position. The objects are collision volumes.

class CollVolume;

// A pooled list node that links a collision volume into a cell.
struct PhobNode {
    // Starts with no collision volume or next node, before the pool links the free list.
    PhobNode(void) {
        phob = 0;
        next = 0;
    }
    // The volume this node lists (AddPhobNodeToCell); collision, ray and ball-push walks read it, removal matches it.
    CollVolume* phob;  // offset 0x0
    // Next node: in its cell's list, or in the free pool (gFreePhobNodes) while free.
    PhobNode* next;    // offset 0x4
};

struct PhobCell {
    // Starts each grid cell and the separate large-object list with a null head.
    PhobCell(void) { head = 0; }
    // First node of the cell's list (new nodes go in front); removal unlinks from it, and every cell walk starts here.
    PhobNode* head;  // offset 0x0
};

// Walk over the objects of a set of grid cells (physcol, ball): the object, its list node and the cell.
struct PhobIter {
    CollVolume* p;  // CollidePhobs and PhysCollideCheckRay copy nd->phob here. PushNearbyBodies leaves it null.
    PhobNode* nd;  // Restarts at each cell's head and walks next. PushNearbyBodies reads phob straight from this node.
    PhobCell** w;  // Points into the array from FindCellNeighbors. Advance once per cell, even if its head is null.

    // Points the iterator at the supplied cell list with no node or collision volume selected yet.
    PhobIter(PhobCell** cells) : p(0), nd(0), w(cells) {}
};

#endif
