// Fan info: per-cell terrain summaries on grids of 4..64 units (each cell's
// dominant material, the materials present and a height), loaded from faninfo.fnf or computed from the
// layer weights and terrain heights. Names are guesses apart from the file name and messages.
// Talks to: heightfld, lweight, res.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/heightfld.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/faninfo.h"
#include "game/ptrint.h"
#include <math.h>

#include "game/mapcell.h"
#include "game/round.h"

extern "C" {
u32 GetLayerWeight(short x, short z, int layer);
}


u32 gEmptyFanItems;

u8 gFanInfoLoaded;            // loaded from faninfo.fnf
FanCell* gFanInfoGrids[0x41];  // grids by cell size
// Fallback ground cell returned for queries outside the track bounds. Name unproven.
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

// Sets a cell's materials-present mask (bits 0 to 5) and dominant material (bits 6 to 8).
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

// Cells in a grid of this cell size: (0x400 / (size * 2)) squared; the map spans -0x200 to 0x200.
int GetFanGridCellCount(short size) {
    int n = 0x400 / (size * 2);
    return n * n;
}

// Reads faninfo.fnf (version 2): records of a grid size, a count and that many cell words, which replace the cell
// bits except the top 9 bits and bit 9.
void LoadFanInfoFile(void) {
    const char* name = "faninfo.fnf";
    WaitForAsyncResourceSet(name);
    gFanInfoLoaded = 0;
    u32 version;
    s32 size;
    bool swapped;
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
                for (u32 i = 0; i < size / sizeof(u32); i++) {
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

// Allocates and clears a grid for each cell size 4, 8, 16, 32 and 64, then loads the file.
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

// Index of the cell holding (x, z) in a row-major grid; cells are size * 2 wide, centred on size plus a multiple of
// size * 2 from -0x200.
int GetFanCellIndex(int x, int z, int size) {
    int row = (z - size + 0x200) / (size * 2);
    return (x - size + 0x200) / (size * 2) + row * (0x400 / (size * 2));
}

void OnFanVisibilityMasksSet(void) {}

void InitFanGround(void) {
    InitFanInfo();
    gDefaultFanCell.items = (Item**)&gEmptyFanItems;
    gDefaultFanCell.head = 0;
    gDefaultFanCell.ground.bits = 0x200;
    // Materials present: bit 2; dominant material: 2.
    gDefaultFanCell.ground.bits = (((gDefaultFanCell.ground.bits & ~0x3F) | 4) & ~0x1C0) | ((2 << 6) & 0x1C0);
    gDefaultFanCell.ground.bits |= 0x800000;
}

void EndFanGround(void) {
    FreeFanGrids();
}

// The cell of that size at (x, z), or the default cell outside -0x200 to 0x200.
FanCell* GetFanCell(short x, short z, int size) {
    if (x < -0x200 || x >= 0x200 || z < -0x200 || z >= 0x200) {
        return (FanCell*)&gDefaultFanCell;
    }
    return &gFanInfoGrids[size][GetFanCellIndex(x, z, size)];
}

// Size 4 sums the 6 layer weights over its sample points (5 by 5, spaced 2 apart) and marks the layers with weight;
// the dominant material is the layer with the largest total. Larger sizes combine their four half-size cells: the
// dominant material is the one dominant in most of them (ties go to the lower layer number).
void ComputeFanCellMaterial(short x, short z, int size) {
    u32 mask;
    mask = 0;
    int counts[6];
    memset(counts, 0, sizeof(counts));
    if (size == 4) {
        for (short px = x - size; px <= x + size; px += 2) {
            for (short pz = z - size; pz <= z + size; pz += 2) {
                for (int i = 0; i < 6; i++) {
                    int weight = GetLayerWeight(px, pz, i);
                    counts[i] += weight;
                    if (weight) {
                        mask |= 1 << i;
                    }
                }
            }
        }
    } else {
        short half = size / 2;
        for (int k = 0; k < 4; k++) {
            int dx = -half;
            if (k & 1) {
                dx = half;
            }
            short px = x + dx;
            short pz = z + ((k & 2) ? half : -half);
            FanCell* cell = GetFanCell(px, pz, half);
            mask |= cell->bits & 0x3F;
            counts[(cell->bits >> 6) & 7]++;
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

// Without a loaded file, stores each cell's height index (the heightfield height plus 12, rounded) in bits 14 to 22
// and sets the 4 bit field in bits 10 to 13 to 1.
void FanInfoSetVisibilityMasks(void) {
    if (!gFanInfoLoaded) {
        for (short s = 4; s <= 0x40; s *= 2) {
            for (short x = s - 0x200; x < 0x200; x += s * 2) {
                for (short z = s - 0x200; z < 0x200; z += s * 2) {
                    FanCell* cell = GetFanCell(x, z, s);
                    f32 h = GetHeightfieldHeight(0, x * kMapCellSize, z * kMapCellSize) - -12.0f;
                    int height_index = Round(h);
                    cell->bits = (cell->bits & ~0x7FC000) | (height_index << 14);
                    cell->bits = (cell->bits & ~0x3C00) | ((int)((f32)ceil(4.0f / 3.0f) - 1.0f) << 10);
                }
            }
        }
        OnFanVisibilityMasksSet();
    }
}

}  // extern "C"
