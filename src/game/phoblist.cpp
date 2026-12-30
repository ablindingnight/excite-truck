// PhobList: a 100x100 grid of physics-object lists over the track (20-unit
// cells), with a separate list for large objects, built from a fixed node pool.
// physcol uses it to find nearby objects. Talks to: physcol, phystask.
#include "game/mem.h"
#include "game/common.h"
#include "game/phoblist.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"



#include "game/phobnode.h"

// The grid cell (0 to 99) of a coordinate: (v + 1000) / 20, clamped.
static inline int CellIndex(f32 v) {
    int i;
    v += 1000.0f;
    i = v / 20.0f;
    if (i < 0) {
        i = 0;
    } else if (i >= 100) {
        i = 99;
    }
    return i;
}

s32 gPhobNodePoolSize = 512;  // node count

PhobNode* gPhobNodePool;  // node pool
PhobCell* gPhobGrid;  // grid
PhobNode* gFreePhobNodes;  // free nodes
PhobCell* gBigPhobList;  // large objects

// Takes a node off the free list (gFreePhobNodes), next cleared; none left is a fatal error ("PhobList: out of nodes").
PhobNode* AllocPhobNode(void) {
    if (gFreePhobNodes) {
        PhobNode* n = gFreePhobNodes;
        gFreePhobNodes = n->next;
        n->next = 0;
        return n;
    }
    GamePanic("PhobList: out of nodes");
    return 0;
}

// Pushes the node onto the front of the free list without releasing its storage.
void FreePhobNode(PhobNode* n) {
    n->next = gFreePhobNodes;
    gFreePhobNodes = n;
}

// Allocates the pool of gPhobNodePoolSize nodes (initially 512), the 100 by 100 grid and the large-object list; every
// node starts free.
void InitPhobList(void) {
    gPhobNodePool = new ("phobnode_pool") PhobNode[gPhobNodePoolSize];
    gPhobGrid = new ("phoblist") PhobCell[100 * 100];
    gFreePhobNodes = 0;
    gBigPhobList = new ("bigphoblist") PhobCell;
    for (int i = 0; i < gPhobNodePoolSize; i++) {
        PhobNode* n = &gPhobNodePool[i];
        n->next = gFreePhobNodes;
        gFreePhobNodes = n;
    }
}

// Deletes the big physics object list and frees the node pool and grid arrays. Leaves the three pointers unchanged.
void FreePhobList(void) {
    delete gBigPhobList;
    delete[] gPhobNodePool;
    delete[] gPhobGrid;
}

// The large-object list for a radius over 20, else the grid cell at the position (index z * 100 + x).
PhobCell* GetPhobCell(const ValVec3* pos, f32 radius) {
    if (radius > 20.0f) {
        return gBigPhobList;
    }
    int x = CellIndex(pos->x);
    int z = CellIndex(pos->z);
    return &gPhobGrid[z * 100 + x];
}

// Gives the cells that the box of the position +- 9.6 in x and z touches (1, 2 or 4), then the large-object list; n
// counts that list too.
void FindCellNeighbors(PhobCell** out, int* n, const ValVec3* pos) {
    int x0 = CellIndex(pos->x - 0.48f * 20.0f);
    int x1 = CellIndex(0.48f * 20.0f + pos->x);
    int z0 = CellIndex(pos->z - 0.48f * 20.0f);
    int z1 = CellIndex(0.48f * 20.0f + pos->z);
    if (x0 != x1) {
        if (z0 != z1) {
            *n = 4;
            out[0] = &gPhobGrid[z0 * 100 + x0];
            out[1] = &gPhobGrid[z0 * 100 + x1];
            out[2] = &gPhobGrid[z1 * 100 + x0];
            out[3] = &gPhobGrid[z1 * 100 + x1];
        } else {
            *n = 2;
            out[0] = &gPhobGrid[z0 * 100 + x0];
            out[1] = &gPhobGrid[z0 * 100 + x1];
        }
    } else if (z0 != z1) {
        *n = 2;
        out[0] = &gPhobGrid[z0 * 100 + x0];
        out[1] = &gPhobGrid[z1 * 100 + x0];
    } else {
        *n = 1;
        out[0] = &gPhobGrid[z0 * 100 + x0];
    }
    out[(*n)++] = gBigPhobList;
}

// Pushes the object on the front of the cell's list.
void AddPhobNodeToCell(PhobCell* c, CollVolume* p) {
    PhobNode* n = AllocPhobNode();
    n->phob = p;
    n->next = c->head;
    c->head = n;
}

// Removes the object from the cell's list; an object that is not there is a fatal error.
void RemovePhobFromCell(PhobCell* cell, CollVolume* phob) {
    PhobNode* prev = cell->head;
    PhobNode* n;
    if (prev->phob == phob) {
        cell->head = prev->next;
        FreePhobNode(prev);
        return;
    }
    while ((n = prev->next) != 0) {
        if (n->phob == phob) {
            prev->next = n->next;
            FreePhobNode(n);
            return;
        }
        prev = n;
    }
    GamePanic("PhobList: removing unknown phob");
}
