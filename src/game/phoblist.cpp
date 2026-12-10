// PhobList (0x801B5F40-0x801B64B4): a 100x100 grid of physics-object lists over the track (20-unit
// cells), with a separate list for large objects, built from a fixed node pool. Names are guesses
// apart from the messages and allocation tags.
// physcol uses it to find nearby objects. Talks to: physcol, phystask.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"

extern "C" void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

#include "game/phobnode.h"

// PhobPos: valvec3.h's ValVec3.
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

extern "C" {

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

void FreePhobNode(PhobNode* n) {
    n->next = gFreePhobNodes;
    gFreePhobNodes = n;
}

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

void FreePhobList(void) {
    delete gBigPhobList;
    delete[] gPhobNodePool;
    delete[] gPhobGrid;
}

PhobCell* GetPhobCell(const ValVec3* pos, f32 radius) {
    if (radius > 20.0f) {
        return gBigPhobList;
    }
    int x = CellIndex(pos->x);
    int z = CellIndex(pos->z);
    return &gPhobGrid[z * 100 + x];
}

void FindCellNeighbors(PhobCell** out, int* n, const ValVec3* pos) {
    int x0 = CellIndex(pos->x - 9.5999994f);
    int x1 = CellIndex(9.5999994f + pos->x);
    int z0 = CellIndex(pos->z - 9.5999994f);
    int z1 = CellIndex(9.5999994f + pos->z);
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

void AddPhobNodeToCell(PhobCell* c, CollVolume* p) {
    PhobNode* n = AllocPhobNode();
    n->phob = p;
    n->next = c->head;
    c->head = n;
}

void RemovePhobFromCell(PhobCell* c, CollVolume* p) {
    PhobNode* prev = c->head;
    PhobNode* n;
    if (prev->phob == p) {
        c->head = prev->next;
        FreePhobNode(prev);
        return;
    }
    while ((n = prev->next) != 0) {
        if (n->phob == p) {
            prev->next = n->next;
            FreePhobNode(n);
            return;
        }
        prev = n;
    }
    GamePanic("PhobList: removing unknown phob");
}

}  // extern "C"
