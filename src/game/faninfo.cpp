// Terrain cells for drawing the ground in Excite Race, Challenge, Versus and Tutorial. InitFanGround clears five
// grids and loads their material and visibility bits from faninfo.fnf. Each size is a half-width in map steps
// of 2 m. Sizes 4, 8, 16, 32 and 64 therefore cover squares 16 to 256 m across. EndFanGround frees the grids.
// Ground visibility uses the stored height and radius scale to test cells and the dominant material to pick detail.
// Trees and placed objects link into the same cells. Outside the map, lookups return a shared material 2 cell.
// Unused: rebuilding materials from layer weights needs the unreachable terrain editor (screen mode 21).
// Every track.gnd has a version 2 faninfo.fnf beside it, so the default fill and visibility calls run but do
// nothing. Their fallback loops and empty completion hook are unused.
// Talks to: groundvis, tree, xlobj, res, lweight, heightfld.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/lweight.h"
#include "game/res.h"
#include "game/heightfld.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/faninfo.h"
#include "game/ptrint.h"
#include <math.h>

#include "game/mapcell.h"
#include "game/round.h"
#include "game/byteswap.h"


Item* gEmptyFanItems;

u8 gFanInfoLoaded;            // loaded from faninfo.fnf
FanCell* gFanInfoGrids[0x41];  // grids by cell size
FanCell gDefaultFanCell;  // the cell returned for queries outside the map

// Sets a cell's materials-present mask (bits 0 to 5) and dominant material (bits 6 to 8).
static inline void SetMaterial(FanCell* c, u32 mask, int material_index) {
    c->bits = (((c->bits & ~0x3F) | mask) & ~0x1C0) | ((material_index << 6) & 0x1C0);
}

void FreeFanCellGrid(FanCell** grid);
int GetFanCellIndex(int x, int z, int size);


// Clears the cell's head and item pointers and resets all its bits.
void FanCell::Clear(void) {
    head = 0;
    items = 0;
    bits = 0;
}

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
                for (u32 i = 0; i < size / sizeof(u32); i++) {
                    SwapWord(&data[i]);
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

// Frees the fan grids for sizes 4, 8, 16, 32 and 64 and clears their pointers.
void FreeFanGrids(void) {
    for (u32 s = 4; s < 0x41; s *= 2) {
        FreeFanCellGrid(&gFanInfoGrids[s]);
    }
}

// Deletes a non-null fan grid as a byte array and clears the caller's pointer.
void FreeFanCellGrid(FanCell** grid) {
    if (*grid) {
        delete[] (u8*)*grid;
        *grid = NULL;
    }
}

// Row-major index for a cell centre. The first centre on each axis is -512 + size, the spacing twice size.
int GetFanCellIndex(int x, int z, int size) {
    int row = (z - size + 0x200) / (size * 2);
    return (x - size + 0x200) / (size * 2) + row * (0x400 / (size * 2));
}

// Unused: empty hook after the fallback height and mask loops (see top).
void OnFanVisibilityMasksSet(void) {}

// InitGroundVis sets up the fallback fan cell with an empty item
// list, material 2 and the no-skags flag.
void InitFanGround(void) {
    InitFanInfo();
    gDefaultFanCell.items = &gEmptyFanItems;
    gDefaultFanCell.head = 0;
    gDefaultFanCell.bits = 0x200;
    // Materials present: bit 2; dominant material: 2.
    SetMaterial(&gDefaultFanCell, 4, 2);
    gDefaultFanCell.bits |= kFanCellNoSkags;
}

// Frees the fan cell grids and clears their pointers during ground visibility shutdown.
void EndFanGround(void) {
    FreeFanGrids();
}

// The cell of that size at (x, z), or the default cell outside -0x200 to 0x200.
FanCell* GetFanCell(short x, short z, int size) {
    if (x < -0x200 || x >= 0x200 || z < -0x200 || z >= 0x200) {
        return &gDefaultFanCell;
    }
    return &gFanInfoGrids[size][GetFanCellIndex(x, z, size)];
}

// Unused: the editor would sum six layers over 5 by 5 samples spaced two steps apart for size 4. Larger sizes
// merge four children's masks and count their dominant layers. Highest total wins, lower layer wins a tie.
void ComputeFanCellMaterial(short x, short z, int size) {
    u32 mask = 0;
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

// Runs but does nothing (see top). Without the file this would set every cell to material 1 alone.
void FillDefaultFanCells(void) {
    if (!gFanInfoLoaded) {
        for (short s = 4; s <= 0x40; s *= 2) {
            for (short x = s - 0x200; x < 0x200; x += s * 2) {  // half the grid span
                for (short z = s - 0x200; z < 0x200; z += s * 2) {
                    GetFanCell(x, z, s);
                    SetMaterial(GetFanCell(x, z, s), 2, 1);
                }
            }
        }
    }
}

// Runs but does nothing (see top). The fallback would add 12 m to the height before rounding and set the
// radius field to 1. groundvis.cpp times this as "FanInfoSetVisibilityMasks".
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
