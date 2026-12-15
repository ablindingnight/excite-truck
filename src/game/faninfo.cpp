// Fan info (0x802BE364-0x802BECE4): per-cell terrain summaries on grids of 4..64 units (each cell's
// dominant material, the materials present and a height), loaded from faninfo.fnf or computed from the
// layer weights and terrain heights. Names are guesses apart from the file name and messages.
// Talks to: heightfld, lweight, res.
#include <string.h>
#include "game/common.h"
#include "game/heightfld.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/faninfo.h"
#include "game/ptrint.h"
#include <math.h>

#include "game/mapcell.h"

extern "C" {
void WaitForAsyncResourceSet(const char* name);
void* ResourceGet(const char* name, u32 tag, u32* version, u32* size, int flags, u8* swapped);
int ReleaseResource(void* res);
int GetLayerWeight(short x, short z, int layer);  // layer weight
}

void* operator new[](size_t size, const char* tag);

u32 gEmptyFanItems;

u8 gFanInfoLoaded;            // loaded from faninfo.fnf
FanCell* gFanInfoGrids[0x41];  // grids by cell size
// PROVISIONAL: ground-data and outside-cell types and names are unproven.
struct DefaultGroundData {
    u32 bits;
};
struct DefaultFanCellData {
    Item** items;
    TCell* head;
    DefaultGroundData ground;
};
typedef char AssertDefaultCellSize[sizeof(DefaultFanCellData) == sizeof(FanCell) ? 1 : -1];
DefaultFanCellData gDefaultFanCell;        // cell outside the map (a FanCell)

static inline void SetMaterial(FanCell* c, u32 mask, int material_index) {
    c->bits = (((c->bits & ~0x3F) | mask) & ~0x1C0) | ((material_index << 6) & 0x1C0);
}

extern "C" {
void FreeFanCellGrid(FanCell** grid);
int GetFanCellIndex(int x, int z, int size);
}


void FanCell::Clear(void) {
    head = 0;
    items = 0;
    bits = 0;
}

extern "C" {

int GetFanGridCellCount(short size) {
    int n = 0x400 / (size * 2);
    return n * n;
}

void LoadFanInfoFile(void) {
    const char* name = "faninfo.fnf";
    WaitForAsyncResourceSet(name);
    gFanInfoLoaded = 0;
    u32 version;
    u32 size;
    u8 swapped;
    u32* data = (u32*)ResourceGet(name, 'FINF', &version, &size, 0, &swapped);
    if (data) {
        if (version == 2) {
            u32* rec = data;
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
            if (swapped) {
#else
            if (0 && swapped) {  // PORT: FINF data is little-endian on disc: already native on a little-endian host
#endif
                u8* bytes = (u8*)data;
                for (u32 i = 0; i < size / 4; i++) {
                    u8 t = bytes[0];
                    bytes[0] = bytes[3];
                    bytes[3] = t;
                    t = bytes[1];
                    bytes[1] = bytes[2];
                    bytes[2] = t;
                    bytes += 4;
                }
            }
            while (*rec != 0) {
                int grid = *(s32*)rec;
                int n = rec[1];
                rec += 2;
                for (int i = 0; i < n; i++) {
                    FanCell* cell = &gFanInfoGrids[grid][i];
                    cell->bits = (cell->bits & 0xFF800200) | (*rec++ & 0x7FFDFF);
                }
            }
            gFanInfoLoaded = 1;
        } else {
            GamePanic("faninfo: Bad finfo ver %d", version);
        }
        ReleaseResource(data);
    }
}

void InitFanInfo(void) {
    for (u32 s = 4; s < 0x41; s *= 2) {
        int n = GetFanGridCellCount(s);
        gFanInfoGrids[s] = (FanCell*)new ("FanInfo[]") u8[n * sizeof(FanCell)];
        for (int i = 0; i < n; i++) {
            gFanInfoGrids[s][i].Clear();
        }
    }
    LoadFanInfoFile();
}

void FreeFanGrids(void) {
    for (u32 s = 4; s < 0x41; s *= 2) {
        FreeFanCellGrid(&gFanInfoGrids[s]);
    }
}

void FreeFanCellGrid(FanCell** grid) {
    if (*grid) {
        delete[] (u8*)*grid;
        *grid = NULL;
    }
}

int GetFanCellIndex(int x, int z, int size) {
    int row = (z - size + 0x200) / (size * 2);
    return (x - size + 0x200) / (size * 2) + row * (0x400 / (size * 2));
}

void fn_802BE7F4(void) {}

void InitFanGround(void) {
    InitFanInfo();
    gDefaultFanCell.items = (Item**)&gEmptyFanItems;
    gDefaultFanCell.head = 0;
    gDefaultFanCell.ground.bits = 0x200;
    // Materials present: bit 2; dominant material: 2.
    gDefaultFanCell.ground.bits =
        (((gDefaultFanCell.ground.bits & ~0x3F) | 4) & ~0x1C0) | ((2 << 6) & 0x1C0);
    gDefaultFanCell.ground.bits |= 0x800000;
}

void EndFanGround(void) { FreeFanGrids(); }

FanCell* GetFanCell(short x, short z, int size) {
    if (x < -0x200 || x >= 0x200 || z < -0x200 || z >= 0x200) {
        return (FanCell*)&gDefaultFanCell;
    }
    return &gFanInfoGrids[size][GetFanCellIndex(x, z, size)];
}

#pragma push
#pragma opt_dead_assignments off  /* Proven exact here by own scoped ablation; original spelling unproven. */
// Inline boundary supported by MWCC register allocation: single-value window 57.5..58.5;
// five distinct helper-free bodies miss 8/10/18/70/116 rows (asmcmp rows).
// Original helper structure and name unconfirmed.
static inline void AccumulateMaterialVote(int& total, int material, int weight, u32& presence) {
    // PROVISIONAL: the original presence-bit type and name are unproven.
    enum MaterialBit { kFirstMaterialBit = 1 };
    MaterialBit materialBit = kFirstMaterialBit;
    total += weight;
    if (weight) {
        presence |= materialBit << material;
    }
}

// PROVISIONAL: one complete child geometry, lookup and material-vote operation.
static inline void AccumulateChildMaterial(short x, short z, int parentSize, int corner,
                                          int (&counts)[6], u32& presence) {
    int childSize = parentSize / 2;
    short px = x + ((corner & 1) ? childSize : -childSize);
    short pz = z + ((corner & 2) ? childSize : -childSize);
    FanCell* cell = GetFanCell(px, pz, childSize);
    presence |= cell->bits & 0x3F;
    counts[(cell->bits >> 6) & 7]++;
}

// PROVISIONAL: query a real material layer, then apply its weighted vote.
static inline void SampleMaterialLayer(short px, short pz, int layer,
                                      int (&counts)[6], u32& presence) {
    int weight = GetLayerWeight(px, pz, layer);
    AccumulateMaterialVote(counts[layer], layer, weight, presence);
}

void ComputeFanCellMaterial(short x, short z, int size) {
    u32 mask;
    mask = 0;
    int counts[6];
    memset(counts, 0, sizeof(counts));
    if (size == 4) {
        for (short px = x - size; px <= x + size; px += 2) {
            for (short pz = z - size; pz <= z + size; pz += 2) {
                for (int i = 0; i < 6; i++) {
                    SampleMaterialLayer(px, pz, i, counts, mask);
                }
            }
        }
    } else {
        for (int k = 0; k < 4; k++) {
            AccumulateChildMaterial(x, z, size, k, counts, mask);
        }
    }
    int best = 0;
    for (int i = 1; i < 6; i++) {
        if (counts[best] < counts[i]) {
            best = i;
        }
    }
    SetMaterial(GetFanCell(x, z, size), mask, best);
}
#pragma pop

void FillDefaultFanCells(void) {
    if (!gFanInfoLoaded) {
        for (short s = 4; s <= 0x40; s *= 2) {
            for (short x = s - 0x200; x < 0x200; x += s * 2) {
                for (short z = s - 0x200; z < 0x200; z += s * 2) {
                    GetFanCell(x, z, s);
                    SetMaterial(GetFanCell(x, z, s), 2, 1);
                }
            }
        }
    }
}

void FanInfoSetVisibilityMasks(void) {
    if (!gFanInfoLoaded) {
        for (short s = 4; s <= 0x40; s *= 2) {
            for (short x = s - 0x200; x < 0x200; x += s * 2) {
                for (short z = s - 0x200; z < 0x200; z += s * 2) {
                    FanCell* cell = GetFanCell(x, z, s);
                    f32 h = GetHeightfieldHeight(0, (f32)x * kMapCellSize, (f32)z * kMapCellSize) - -12.0f;
                    int height_index = (int)((h < 0.0f) ? h - 0.5f : 0.5f + h);
                    cell->bits = (cell->bits & ~0x7FC000) | (height_index << 14);
                    cell->bits = (cell->bits & ~0x3C00) | ((int)((f32)ceil(4.0f / 3.0f) - 1.0f) << 10);
                }
            }
        }
        fn_802BE7F4();
    }
}

}  // extern "C"
