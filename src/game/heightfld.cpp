// Reads track.gnd for two kinds of ground query. Both add the displacement of each terrain layer
// times its current morph weight, so the surface can rise and fall during a race.
// 1. World setup indexes tiles in a 96 by 96 grid. Each tile stores 32 by 32 heights as 16-bit values
//    and describes the surface material in runs along each row.
// 2. ProjectToGround sets any surface flags passed in to zero. It needs at least one of the four cell
//    corners to have a tile and a material other than the hole marker. The first usable corner supplies
//    the material and fills missing heights in a four by four patch. A spline gives the height and
//    optional normal. On failure the output point and material stay untouched.
// 3. GetHeightfieldHeight rounds to a grid point without checking the material. A missing tile gives
//    height zero and, if requested, an upward normal.
// 4. For objects that follow the ground, keep up to three layer contributions per registered height.
//    Physics reapplies them as weights change. World teardown clears the list and race unload frees the ground.
// Unused: a made-up test ground. World setup always loads track.gnd.
// Talks to: world, raceload, ground, groundvis, phystask, carbody, res.
#include "game/surftype.h"
#include "game/floatval.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/heightfld.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/round.h"
#include <math.h>
#include "game/mapcell.h"



// A 32x32 tile of the ground (0x894).
struct GTile {
    // Height = base + scale * h[x][z], plus the weighted layers.
    f32 base;        // offset 0x0
    f32 scale;       // offset 0x4
    // Returns a writable sample in a tile's 32 by 32 height grid for byte swapping at load time.
    u16& At(int i, int j) { return h[i][j]; }
    u16 h[32][32];   // offset 0x8
    // Tile coordinates, in 32-cell tiles.
    s32 x;           // offset 0x808
    s32 z;           // offset 0x80C
    u32 rows[32];    // offset 0x810 (material run offsets per z)
    // First of the tile's GLayer chain, -1 for none.
    s32 layer;       // offset 0x890
};

// A weighted displacement layer over one tile (0x810).
struct GLayer {
    // Adds (base + scale * h[x][z]) * gHeightMorphWeights[weight].
    f32 base;        // offset 0x0
    f32 scale;       // offset 0x4
    // Gives the loader a reference to one 16-bit morph layer sample so it can swap the bytes in place.
    u16& At(int i, int j) { return h[i][j]; }
    u16 h[32][32];   // offset 0x8
    // Index into gHeightMorphWeights and gHeightMorphSpeeds, not a weight itself.
    s32 weight;      // offset 0x808
    // Next GLayer in the chain, -1 at the end.
    s32 next;        // offset 0x80C
};

struct GItem {
    // Byte-swapped with the item and never read.
    u32 w[4];
};

struct GroundHeader {
    // Cell x = scaleX * (world x + offX), and z likewise.
    f32 offX;        // offset 0x0
    f32 offZ;        // offset 0x4
    // Cells per world unit.
    f32 scaleX;      // offset 0x8
    f32 scaleZ;      // offset 0xC
    // 0: sample the generated fake field instead, which the game never makes.
    s32 tiled;       // offset 0x10
    s32 numTiles;    // offset 0x14
    GTile* tiles;    // offset 0x18
    s32 numLayers;   // offset 0x1C
    GLayer* layers;  // offset 0x20
    s32 numItems;    // offset 0x24
    // Byte-swapped at load and never read.
    GItem* items;    // offset 0x28
    // Never read.
    u32 runBytes;    // offset 0x2C
    // Material runs; GTile::rows holds offsets into them.
    u8* runs;        // offset 0x30
    f32 GetHeight(ValVec3* normal, f32 x, f32 z);
    GTile* TileAt(int tx, int tz);
};

struct FakeField {
    // Both 256 when GenerateHeightField makes the field (the game never does); coordinates are masked.
    s32 w;       // offset 0x0
    s32 h;       // offset 0x4
    // Unused: w * h heights, read at z * w + x.
    f32* data;   // offset 0x8
    s32 padC;
};

// A point whose height follows the layer weights (0x20).
struct Deform {
    // The y that ApplyHeightDeforms rewrites.
    f32* out;        // offset 0x0
    // Height with all the weights at 0, keeping the offset from the ground.
    f32 base;        // offset 0x4
    struct {
        // Index into gHeightMorphWeights, not a weight.
        s32 weight;  // offset 0x8
        // Height change at weight 1.
        f32 k;       // offset 0xC
    // The three layers (of 75) that move this point most.
    } terms[3];
};



f32 gHeightMorphWeights[75];          // layer weights
f32 gHeightMorphSpeeds[75];          // Layer-weight changes per second, used to calculate vertical terrain speed.
u16 gHeightTileMap[96][96];      // tile index (0xFFFF: none)
FakeField gFakeHeightfield;
Deform gHeightDeforms[0x2000];

GroundHeader* gTrackGround;
void (*gReleaseHeightHeader)(void*);   // releases the header
s32 lbl_8055E998;  // written, never read
s32 gGroundTileOriginX;              // tile origin x
s32 gGroundTileOriginZ;              // tile origin z
u8 gHeightFieldLoaded;               // loaded
s32 gHeightDeformCount[2];           // deform count

// The tile at tile coordinates (tx, tz) from gHeightTileMap, which starts at the lowest tile x and z; 0 outside its 96
// by 96 entries or where no tile is placed.
inline GTile* GroundHeader::TileAt(int tx, int tz) {
    int ix = tx - gGroundTileOriginX;
    int iz = tz - gGroundTileOriginZ;
    if (ix < 0 || iz < 0) {
        return 0;
    }
    if (ix >= 96 || iz >= 96) {
        return 0;
    }
    u16 i = gHeightTileMap[ix][iz];
    if (i == 0xFFFF) {
        return 0;
    }
    return &tiles[i];
}

int SampleFakeHeightfield(int x, int z, f32* out, s32* mat, s16* unused);

// Reads an unscaled tile sample at local X and Z. Normal calculation also reads its neighbors before adding morphs.
static inline u16 TileH(const GTile* t, int local_x, int local_z) { return t->h[local_x][local_z]; }

// Height (and material, if mat is given) at grid point (x, z): the fake heightfield on untiled ground, else the tile's
// height plus its layers times gHeightMorphWeights; 0 at negative x or z, off the tiles, or on material 0xFF.
static inline int Sample(int x, int z, f32* out, s32* mat, s16* unused) {
    if (x < 0 || z < 0) {
        return 0;
    }
    GroundHeader* g = gTrackGround;
    if (!g->tiled) {
        return SampleFakeHeightfield(x, z, out, mat, unused);
    }
    int tx = x / 32;
    int tz = z / 32;
    int local_x = x - tx * 32;
    int local_z = z - tz * 32;
    GTile* t = g->TileAt(tx, tz);
    if (!t) {
        return 0;
    }
    f32 h = t->base + t->scale * TileH(t, local_x, local_z);
    s32 layer_index = t->layer;
    if (layer_index >= 0) {
        for (GLayer* l = &gTrackGround->layers[layer_index]; l; l = l->next >= 0 ? &gTrackGround->layers[l->next] : 0) {
            f32 v = l->scale * l->h[local_x][local_z];
            h += gHeightMorphWeights[l->weight] * (l->base + v);
        }
    }
    u8* run = g->runs + t->rows[local_z];
    int n = 0;
    int material;
    for (;;) {
        // Advance across RLE material spans until local_x falls inside the current run.
        u8 span = run[1];
        if (n + span > local_x) {
            material = run[0];
            break;
        }
        n += span;
        run += 2;
    }
    if (material != 0xFF) {
        *out = h;
        if (mat) {
            *mat = material;
        }
        return 1;
    }
    return 0;
}

// Sample reads untiled heights here. Each coordinate is masked by
// its dimension minus one and the material, if requested, is zero.
int SampleFakeHeightfield(int x, int z, f32* out, s32* mat, s16* unused) {
    if (mat) {
        *mat = 0;
    }
    x &= gFakeHeightfield.w - 1;
    z &= gFakeHeightfield.h - 1;
    *out = gFakeHeightfield.data[z * gFakeHeightfield.w + x];
    return 1;
}

// The cubic from p1 (t = 0) to p2 (t = 1) with slopes m1 and m2 at its ends.
static inline f32 Hermite(f32 p1, f32 p2, f32 m1, f32 m2, f32 t) {
    f32 d = p2 - p1;
    f32 t2 = t * t;
    f32 t3 = t2 * t;
    f32 c3 = m1 + m2 - 2.0f * d;
    f32 c2 = 3.0f * d - 2.0f * m1 - m2;
    return p1 + (m1 * t + (c3 * t3 + c2 * t2));
}

// Interpolate between the middle two of four heights sampled one grid step apart.
// Use the neighbors on either side of each endpoint to set its slope.
static inline f32 CatmullRom(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    return Hermite(p1, p2, 0.5f * (p2 - p0), 0.5f * (p3 - p1), t);
}

// SampleHeightPatch uses Catmull-Rom on the 4 by 4 grid, first along X and then along Z.
f32 EvalHeightPatch(const f32 g[4][4], f32 fx, f32 fz) {
    f32 col[4];
    for (int i = 0; i < 4; i++) {
        col[i] = CatmullRom(g[0][i], g[1][i], g[2][i], g[3][i], fx);
    }
    return CatmullRom(col[0], col[1], col[2], col[3], fz);
}

// The same cubic; when `deriv` is given it also receives the slope at t.
static inline f32 HermiteD(f32 p1, f32 p2, f32 m1, f32 m2, f32 t, f32* deriv) {
    f32 d = p2 - p1;
    f32 c3 = m1 + m2 - 2.0f * d;
    f32 c2 = 3.0f * d - 2.0f * m1 - m2;
    f32 t2 = t * t;
    f32 t3 = t2 * t;
    if (deriv) {
        *deriv = m1 + (3.0f * c3 * t2 + 2.0f * c2 * t);
    }
    return p1 + (m1 * t + (c3 * t3 + c2 * t2));
}

// The smooth curve through four heights that lie `stride` floats apart, between the second and the third.
static inline f32 SplinePD(const f32* p, int stride, f32 t, f32* deriv) {
    // Guard against invalid sample strides before evaluating the spline.
    if (stride < 1) {
        return 0.0f;
    }
    f32 p2 = p[stride * 2];
    f32 p0 = p[0];
    f32 p1 = p[stride];
    f32 p3 = p[stride * 3];
    f32 k = 0.5f;
    f32 m1 = k * (p2 - p0);
    f32 m2 = k * (p3 - p1);
    return HermiteD(p1, p2, m1, m2, t, deriv);
}

// Height and slopes of a 4x4 patch at (fx, fz): one spline along each column, then one across the results.
f32 EvalSplineHeightNormal(const f32 g[4][4], ValVec3* normal, f32 fx, f32 fz) {
    f32 col[4];
    f32 dcol[4];
    for (int i = 0; i < 4; i++) {
        col[i] = SplinePD(&g[0][i], 4, fx, &dcol[i]);
    }
    f32 dz;
    f32 h = SplinePD(col, 1, fz, &dz);
    ValVec3 n;
    n.Set(-SplinePD(dcol, 1, fz, 0), 1.0f / gTrackGround->scaleX, -dz);
    PSVECNormalize(&n, &n);
    *normal = n;
    return h;
}

// Spline height at (x + fx, z + fz) from the 4x4 grid points around cell (x, z), and the normal if asked; 0 when none
// of the cell's four corners has ground, the first that does giving mat.
int SampleHeightPatch(int x, int z, f32* out, s32* mat, s16* unused, ValVec3* normal, f32 fx, f32 fz) {
    f32 fallback_height;
    if (!Sample(x, z, &fallback_height, mat, unused) && !Sample(x + 1, z, &fallback_height, mat, unused) &&
        !Sample(x, z + 1, &fallback_height, mat, unused) && !Sample(x + 1, z + 1, &fallback_height, mat, unused)) {
        return 0;
    }
    f32 height_grid[4][4];
    for (int j = 0; j < 4; j++) {
        int i;
        for (i = 0; i < 4; i++) {
            if (!Sample(x + i - 1, z + j - 1, &height_grid[i][j], 0, 0)) {
                height_grid[i][j] = fallback_height;
            }
        }
    }
    if (normal) {
        *out = EvalSplineHeightNormal(height_grid, normal, fx, fz);
    } else {
        *out = EvalHeightPatch(height_grid, fx, fz);
    }
    return 1;
}

// Ground projection and height queries turn world x and z into a
// grid square and fractional offsets for SampleHeightPatch.
int QueryGroundAtWorldPos(f32* out, s32* mat, s16* unused, ValVec3* normal, f32 x, f32 z) {
    GroundHeader* g = gTrackGround;
    f32 fx = g->scaleX * (x + g->offX);
    f32 ix;
    f32 fz = g->scaleZ * (z + g->offZ);
    ix = floor(fx);
    f32 iz = floor(fz);
    return SampleHeightPatch((int)ix, (int)iz, out, mat, unused, normal, fx - ix, fz - iz);
}

// The 32x32 height swaps are plain loops.
void FixupGround(GroundHeader* g) {
    SwapWords(g, sizeof(GroundHeader) / sizeof(u32));
    g->tiles = (GTile*)((u8*)g + (u32)g->tiles);
    g->layers = (GLayer*)((u8*)g + (u32)g->layers);
    g->items = (GItem*)((u8*)g + (u32)g->items);
    g->runs = (u8*)g + (u32)g->runs;
    memset(gHeightTileMap, -1, sizeof(gHeightTileMap));
    gGroundTileOriginZ = 0;
    gGroundTileOriginX = 0;
    int minZ = 0;
    int minX = 0;
    int maxX = 0;
    int maxZ = 0;
    int i;
    // Swap the tile data and find the minimum X and Z that will serve as the grid origin.
    for (i = 0; i < g->numTiles; i++) {
        GTile* t = &g->tiles[i];
        SwapWord(&t->base);
        SwapWord(&t->scale);
        for (int a = 0; a < 32; a++) {
            for (int b = 0; b < sizeof(t->h) / sizeof(t->h[0]); b++) {
                SwapHalf(&t->At(b, a));
            }
        }
        SwapWord(&t->x);
        SwapWord(&t->z);
        SwapWords(t->rows, sizeof(t->rows) / sizeof(t->rows[0]));
        SwapWord(&t->layer);
        if (i == 0) {
            gGroundTileOriginX = minX = maxX = t->x;
            gGroundTileOriginZ = minZ = maxZ = t->z;
        } else {
            minX = gGroundTileOriginX = MinI(t->x, gGroundTileOriginX);
            minZ = gGroundTileOriginZ = MinI(t->z, gGroundTileOriginZ);
            maxX = MaxI(t->x, maxX);
            maxZ = MaxI(t->z, maxZ);
        }
    }
    DebugPrint("ground: grid %d,%d - %d,%d (%d x %d)", minX, minZ, maxX, maxZ, maxX - minX, maxZ - minZ);
    // Index the 96 by 96 map relative to those minima. Later tiles win at duplicate coordinates.
    for (i = 0; i < g->numTiles; i++) {
        GTile* t = &g->tiles[i];
        if (t->x < gGroundTileOriginX || t->z < gGroundTileOriginZ || t->x - gGroundTileOriginX >= 96 ||
            t->z - gGroundTileOriginZ >= 96) {
            GamePanic("ground: out of range tile %d, %d (%d x %d)", t->x - gGroundTileOriginX,
                      t->z - gGroundTileOriginZ, 96, 96);
        }
        gHeightTileMap[t->x - gGroundTileOriginX][t->z - gGroundTileOriginZ] = i;
    }
    for (i = 0; i < g->numLayers; i++) {
        GLayer* l = &g->layers[i];
        SwapWord(&l->base);
        SwapWord(&l->scale);
        for (int a = 0; a < 32; a++) {
            for (int b = 0; b < sizeof(l->h) / sizeof(l->h[0]); b++) {
                SwapHalf(&l->At(b, a));
            }
        }
        SwapWord(&l->weight);
        SwapWord(&l->next);
    }
    for (i = 0; i < g->numItems; i++) {
        SwapWords(&g->items[i], sizeof(GItem) / sizeof(u32));
    }
}

// Gets "track.gnd" ('Grnd') once its async load is done, panics on a version other than 0, and runs FixupGround on the
// first fetch since it was loaded; 0 when ResourceGet fails. load_ground calls it.
GroundHeader* LoadGroundHeader(void) {
    u32 ver = 0;
    bool swapped;
    const char* name = "track.gnd";
    WaitForAsyncResourceSet(name);
    GroundHeader* g = (GroundHeader*)ResourceGet(name, 'Grnd', &ver, 0, 0, &swapped);
    if (g) {
        if (ver != 0) {
            GamePanic("ground: version mismatch on %s (%x != %x)", name, ver, 0);
        }
        if (swapped) {
            FixupGround(g);
        }
    }
    return g;
}

// Releases the track.gnd resource when track cleanup calls the height header release hook.
void ReleaseHeightHeader(void* p) { ReleaseResource(p); }


// Makes a fake 256 by 256 height field and its header (scaled over 1024 map cells): heights from sums of sine and
// cosine waves of falling amplitude, damped along a ring around the middle.
GroundHeader* GenerateHeightField(void) {
    gFakeHeightfield.h = 256;
    gFakeHeightfield.w = 256;
    int w;
    GroundHeader* g = new ("fake-GroundHeader") GroundHeader;
    memset(g, 0, sizeof(GroundHeader));
    int z;
    f32 size = 1024.0f;
    size *= kMapCellSize;
    g->offZ = g->offX = size / 2.0f;
    g->scaleX = g->scaleZ = gFakeHeightfield.w / size;
    gFakeHeightfield.data = new ("heightfield") f32[gFakeHeightfield.w * gFakeHeightfield.h];
    for (z = 0; z < gFakeHeightfield.w; z++) {
        int dz = z - 128;
        for (int x = 0; x < gFakeHeightfield.h; x++) {
            int dx = x - 128;
            FloatVal h = 0.0f;  // the one-float FloatVal
            f32 k = 1.0f;
            f32 r2 = Sq(dz) + Sq(dx);
            if (r2 > 36.25f * 36.25f && r2 < 2025.0f) {
                f32 r = sqrt(r2);
                if (r > 40.625f) {
                    r = 40.625f - (r - 40.625f);
                }
                k = LerpRange(36.25f, 38.125f, 1.0f, 0.8f, r);
            }

            f32 a = 15.0f;
            w = gFakeHeightfield.w;
            for (int n = w / 2; n > 16; n /= 2) {
                h += a * (1.0f + (f32)sin(2.0f * M_PI * ((f32)(z * 2) / n)));
                h += a * (1.0f + (f32)cos(2.0f * M_PI * ((f32)(x * 2) / n)));
                a *= 0.6f * k;
            }
            gFakeHeightfield.data[w * x + z] = h;
        }
    }
    return g;
}

// Unused fake terrain cleanup would delete the ground header allocated by GenerateHeightField.
void DeleteHeightHeader(void* p) { delete (GroundHeader*)p; }

// Loads gTrackGround from "track.gnd" with the release FreeTrackHeightfield uses, then the surface types;
// with fake set it uses the generated fake heightfield instead, but HeightfieldBegin's only call (world.cpp) passes 0.
void load_ground(int fake) {
    lbl_8055E998 = 0;
    if (!fake) {
        gTrackGround = LoadGroundHeader();
        DebugPrint("load_ground: %p", gTrackGround);
        gReleaseHeightHeader = ReleaseHeightHeader;
    } else {
        gTrackGround = GenerateHeightField();
        gReleaseHeightHeader = DeleteHeightHeader;
    }
    gHeightFieldLoaded = 1;
    LoadSurfaceTypes();
}

// Empty hook after track resource queuing. It makes no separate heightfield request.
void QueueTrackHeightfield(void) {}

// Undoes load_ground: frees the fake height data if any, releases gTrackGround the way it was loaded and resets the
// surface types (ReleaseTrackResources calls it).
void FreeTrackHeightfield(void) {
    if (gFakeHeightfield.data) {
        delete[] gFakeHeightfield.data;
        gFakeHeightfield.data = 0;
    }
    gReleaseHeightHeader(gTrackGround);
    gReleaseHeightHeader = 0;
    gTrackGround = 0;
    gHeightFieldLoaded = 0;
    ResetSurfaceTypes();
}

// Loads track.gnd and surface types at world startup. The only caller passes zero, leaving fake terrain unused.
void HeightfieldBegin(int fake) { load_ground(fake); }

// Empty world shutdown hook. Track resource cleanup releases the heightfield separately.
void HeightfieldEnd(void) {}

// Projects the point in onto the ground: out gets in's x and z with the spline height there, plus the normal and mat
// when asked; returns 0, leaving out alone, where there is no ground. *flags is only set to 0.
int ProjectToGround(s16* flags, const ValVec3* in, ValVec3* out, ValVec3* normal, s32* mat) {
    if (flags) {
        *flags = 0;
    }
    f32 h;
    s32 material = 0xFF;
    f32 x = in->x;
    f32 z = in->z;
    if (QueryGroundAtWorldPos(&h, &material, flags, normal, x, z)) {
        if (mat) {
            *mat = material;
        }
        out->Set(in->x, h, in->z);
        return 1;
    }
    return 0;
}

// Always returns a car light scale of 1 regardless of the terrain hint or position.
f32 GetTerrainCarLightScale(s16, f32, f32) {
    return 1.0f;
} // carbody passes (surface flags, x, z); the game ignores them

// Stores one terrain morph weight for ground height queries and registered object height adjustments.
void SetHeightMorphWeight(int i, f32 w) { gHeightMorphWeights[i] = w; }

// Stores zero on reset or the weight change times the physics frame rate for terrain vertical speed.
void SetHeightMorphSpeed(int i, f32 w) { gHeightMorphSpeeds[i] = w; }

// Unused. The chunk disable flag stays clear. With no chunks the game draws far models instead of calling this.
void OnHeightfieldFallback(int) {}

// Resets the registration count so the new world's first terrain height adjustment starts at slot zero.
void ResetHeightDeforms(void) { gHeightDeformCount[0] = 0; }

// Ends terrain height updates for the old world by clearing the count without writing to the registered heights.
void ClearHeightDeforms(void) { gHeightDeformCount[0] = 0; }

// Returns the ground height at world X and Z, or -1000 if the height query fails.
f32 GetTerrainHeightOrDefault(f32 x, f32 z) {
    f32 h = -1000.0f;
    QueryGroundAtWorldPos(&h, 0, 0, 0, x, z);
    return h;
}

// The ground height at (x, z), and the normal when asked. Untiled ground asks QueryGroundAtWorldPos; tiled ground takes
// the nearest sample of its 32 by 32 tile plus each morph layer times its weight, and the normal from the neighbouring
// samples. With no ground or no tile it gives 0 and straight up.
inline f32 GroundHeader::GetHeight(ValVec3* normal, f32 x, f32 z) {
    if (!tiled) {
        f32 h = 0.0f;
        if (!QueryGroundAtWorldPos(&h, 0, 0, normal, x, z)) {
            h = 0.0f;
            if (normal) {
                normal->x = 0.0f;
                normal->y = 1.0f;
                normal->z = 0.0f;
            }
        }
        return h;
    }
    f32 fx = scaleX * (x + offX);
    f32 fz = scaleZ * (z + offZ);
    int ix = Round(fx);
    int iz = Round(fz);
    int tx = ix / 32;
    int tz = iz / 32;
    int lx = ix - tx * 32;
    int lz = iz - tz * 32;
    f32 h;
    GTile* t = TileAt(tx, tz);
    if (!t) {
        if (normal) {
            normal->x = 0.0f;
            normal->y = 1.0f;
            normal->z = 0.0f;
        }
        return 0.0f;
    }
    // Pair even samples with the next neighbor and odd samples with the previous one on each axis.
    if (normal) {
        int ox = lx ^ 1;
        int oz = lz ^ 1;
        h = t->base + t->scale * TileH(t, lx, lz);
        f32 hz;
        f32 hx = t->base + t->scale * TileH(t, ox, lz);
        hz = t->base + t->scale * TileH(t, lx, oz);
        if (t->layer >= 0) {
            GroundHeader* gg = gTrackGround;
            for (GLayer* l = &gg->layers[t->layer]; l; l = l->next >= 0 ? &gg->layers[l->next] : 0) {
                f32 w = gHeightMorphWeights[l->weight];
                h += w * (l->base + l->scale * l->h[lx][lz]);
                hx += w * (l->base + l->scale * l->h[ox][lz]);
                hz += w * (l->base + l->scale * l->h[lx][oz]);
            }
        }
        hx -= h;
        hz -= h;
        f32 sx = (lx & 1 ? -1.0f : 1.0f) / scaleX;
        f32 sz = (lz & 1 ? -1.0f : 1.0f) / scaleZ;
        normal->Set(-hx * sx, AbsD(sx * sz), -hz * sz);
        PSVECNormalize(normal, normal);
        return h;
    }
    h = t->base + t->scale * TileH(t, lx, lz);
    if (t->layer >= 0) {
        GroundHeader* gg = gTrackGround;
        for (GLayer* l = &gg->layers[t->layer]; l; l = l->next >= 0 ? &gg->layers[l->next] : 0) {
            f32 v = l->scale * l->h[lx][lz];
            h += gHeightMorphWeights[l->weight] * (l->base + v);
        }
    }
    return h;
}

// Queries the current track ground for height at X and Z and optionally writes the surface normal.
f32 GetHeightfieldHeight(ValVec3* normal, f32 x, f32 z) {
    return gTrackGround->GetHeight(normal, x, z);
}


// Makes the height *out at (x, z) follow the terrain morph. Tries each of the 75 weights alone at one and keeps
// the three that move the ground most, skipping changes that are practically zero; if none move it, nothing is
// kept. With fixed set, the point keeps its current height above the ground. Otherwise *out is taken as its
// height with all weights at zero. The weights are restored.
void AddHeightDeform(f32* out, int fixed, f32 x, f32 z) {
    Deform* deform = &gHeightDeforms[gHeightDeformCount[0]++];
    deform->out = out;
    f32 base = GetTerrainHeightOrDefault(x, z);
    f32 saved[75];
    for (int i = 0; i < 75; i++) {
        saved[i] = gHeightMorphWeights[i];
        gHeightMorphWeights[i] = 0.0f;
    }
    f32 h0 = GetTerrainHeightOrDefault(x, z);
    if (!fixed) {
        base = h0;
    }
    int n = 0;
    deform->base = h0 + (*out - base);
    for (int i = 0; i < 3; i++) {
        deform->terms[i].weight = 0;
        deform->terms[i].k = 0.0f;
    }
    for (int i = 0; i < 75; i++) {
        gHeightMorphWeights[i] = 1.0f;
        f32 dh = GetTerrainHeightOrDefault(x, z) - h0;
        if (!(FAbs(dh) <= FLT_EPSILON)) {
            if (n >= 3) {
                int k = -1;
                f32 m = 0.0f;
                for (int j = 0; j < 3; j++) {
                    if (k < 0 || AbsFloat(deform->terms[j].k) < AbsFloat(m)) {
                        k = j;
                        m = deform->terms[j].k;
                    }
                }
                if (FAbs(deform->terms[k].k) < FAbs(dh)) {
                    deform->terms[k].k = dh;
                    deform->terms[k].weight = i;
                }
            } else if (n < 3) {
                deform->terms[n].weight = i;
                deform->terms[n].k = dh;
                n++;
            }
        }
        gHeightMorphWeights[i] = 0.0f;
    }
    for (int i = 0; i < 75; i++) {
        gHeightMorphWeights[i] = saved[i];
    }
    int any = 0;
    for (int i = 0; i < 3; i++) {
        f32 a = AbsD(deform->terms[i].k);
        if (!(a <= FLT_EPSILON)) {
            any = 1;
        }
    }
    if (!any) {
        gHeightDeformCount[0]--;
    }
}

// Rewrites each y that AddHeightDeform recorded (such as a pickup's pos.y) from its base and terms under the current
// morph weights; UpdatePhysicsTick calls it through UpdateHeightDeforms.
void ApplyHeightDeforms(void) {
    Deform* deform = gHeightDeforms;
    for (int i = 0; i < gHeightDeformCount[0]; i++, deform++) {
        f32 height = deform->base;
        for (int j = 0; j < 3; j++) {
            height += deform->terms[j].k * gHeightMorphWeights[deform->terms[j].weight];
        }
        *deform->out = height;
    }
}

// The ground height at (x, z) with every morph weight at 0 (they are put back after); -1000 where there is no ground.
f32 GetUndeformedGroundHeight(f32 x, f32 z) {
    f32 saved[75];
    int i;
    for (i = 0; i < 75; i++) {
        saved[i] = gHeightMorphWeights[i];
        gHeightMorphWeights[i] = 0.0f;
    }
    f32 h = GetTerrainHeightOrDefault(x, z);
    for (i = 0; i < 75; i++) {
        gHeightMorphWeights[i] = saved[i];
    }
    return h;
}

// Fills out, up to capacity, with the morph weight index of each layer at the grid point nearest (x, z) whose
// displacement there is more than min_height in size, and returns how many (0 off the tiled ground). q is not used.
int FindGroundLayersAt(void* q, f32 x, f32 z, int* out, f32 min_height, int capacity) {
    GroundHeader* g = gTrackGround;
    if (!g->tiled) {
        return 0;
    }
    f32 fx = g->scaleX * (x + g->offX);
    f32 fz = g->scaleZ * (z + g->offZ);
    int ix = Round(fx);
    int iz = Round(fz);
    if (ix < 0 || iz < 0) {
        return 0;
    }
    int tx = ix / 32;
    int tz = iz / 32;
    int lx = ix - tx * 32;
    int lz = iz - tz * 32;
    GTile* t = g->TileAt(tx, tz);
    if (!t) {
        return 0;
    }
    int n = 0;
    s32 li = t->layer;
    if (li >= 0) {
        GLayer* l = &gTrackGround->layers[li];
        for (;;) {
            if (FAbs(l->base + l->scale * l->h[lx][lz]) > min_height && n < capacity) {
                out[n++] = l->weight;
            }
            if (l->next < 0) {
                break;
            }
            l = &gTrackGround->layers[l->next];
        }
    }
    return n;
}

// How fast the terrain morph moves the ground at the grid point nearest (x, z): each layer's displacement there times
// gHeightMorphSpeeds[weight], summed; 0 off the tiled ground. q is unused.
f32 GetTerrainMorphSpeedAt(void* q, f32 x, f32 z) {  // q: the caller passes body+0x6C (unused here)
    GroundHeader* g = gTrackGround;
    if (!g->tiled) {
        return 0.0f;
    }
    f32 fx = g->scaleX * (x + g->offX);
    f32 fz = g->scaleZ * (z + g->offZ);
    int ix = Round(fx);
    int iz = Round(fz);
    if (ix < 0 || iz < 0) {
        return 0.0f;
    }
    int tx = ix / 32;
    int tz = iz / 32;
    int lx = ix - tx * 32;
    int lz = iz - tz * 32;
    GTile* t = g->TileAt(tx, tz);
    if (!t) {
        return 0.0f;
    }
    f32 h = 0.0f;
    s32 li = t->layer;
    if (li >= 0) {
        GLayer* l = &gTrackGround->layers[li];
        for (;;) {
            f32 layer_height = l->base + l->scale * l->h[lx][lz];
            h += layer_height * gHeightMorphSpeeds[l->weight];
            if (l->next < 0) {
                break;
            }
            l = &gTrackGround->layers[l->next];
        }
    }
    return h;
}
