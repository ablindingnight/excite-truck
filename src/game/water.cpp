// Draws the course water, its reflections and the band of colour at the waterline.
// The Graphics settings in track.val can change the default water height of 0.7 metres.
// Each player gets a water surface if gen_water.tex exists, as it does on all US courses.
// The game always reports water present. Trucks, sounds and trails use the water height
// even if the game has no surface to draw.
// The surface grid has 64 rows of 16 points. The last row rises or falls to camera height.
// Despite the reversed names in the code, the near colour applies straight down from the camera.
// The closer the viewing direction is to the horizon, the more the far colour shows.
// The game mirrors the camera across water level for each 256 by 256 pixel reflection.
// The views share six sky images drawn once. Reflections can include scenery from wenv_mod.mod
// and, with one view, tree images. Versus widens both reflections and prepares them before drawing
// either view. More than four seconds after the race ends, the game prepares and draws just the first view.
// Unused: worldmodel.mod and env_sun.tex would add scenery and a sun. Both are absent from US courses.
// The gen_surf.mod waves need no grid. Drawing them advances one shared animation at a rate set
// by the viewed truck's speed. Unloading the models preserves the animation's place in its cycle.
// Talks to: groundvis, graf, world, tree, model, gndtex, carbody, carsnd, trail, waterpool.
#include "game/mem.h"
#include <stdio.h>
#include "game/mat3_inl.h"
#include "game/common.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/vidsetup.h"
#include "game/mrender.h"
#include "game/gndtex.h"
#include "game/res.h"
#include "game/ovlayout.h"
#include "game/water.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include <math.h>
#include "game/mapcell.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/rmtx.h"
#include "game/viewport.h"


// A coloured, textured vertex (0x18).
#include "game/tvtx.h"
#include "game/vec3_inl.h"
#include "game/world.h"
#include "game/gx.h"
#include "game/tree.h"
#include "game/sky.h"

// A 2x4 texture matrix.
struct TexMtx {
    // Rows u and v: 3 scales and an offset each.
    f32 m[2][4];
};


struct PtTable {
    // Seven (phase, alpha) points from 0 to 2 pi, lerped by get_surface_wave_alpha.
    V2 p[7];
};

struct RingTable {
    // The three rings DrawSurfWaves draws, a third of a turn apart.
    struct {
        // One ring: v scale 0.65, u offset y (0, 0.25, 0.5) and phase offset (0, 0.66 pi, 1.33 pi).
        f32 scale, y, phase;
    } r[3];
};

struct IdxTable {
    // A quad as two triangles, {0, 1, 2, 2, 1, 3} at both users.
    u16 i[6];
};

// The shared reflection cube (0x1B8).
struct Skybox {
    Skybox(const char* sunTex);
    // At the last skybox release, destroys all six face entries and forgets the sun texture unless its handle is -2.
    ~Skybox(void) {
        for (int i = 0; i < 6; i++) {
            DestroyTextureEntry(faces[i]);
        }
        if (sun != -2) {
            gxForgetTexture(sun);
        }
    }
    void RenderSides(void);
    // Six 256x256 render targets, one per cube face; RenderSides draws them once.
    s32 faces[6];      // offset 0x0
    // env_sun.tex, or -2 when missing; it never ships, so the sun is never drawn.
    s32 sun;           // offset 0x18
    // A camera frame looking out of each cube face, at the origin.
    ValMatrix frames[6];   // offset 0x1C
    // The white quad at z 1, from (-1, 1) to (1, -1), that draws a face.
    TVtx quad[4];     // offset 0x13C
    // The quad's two triangles: 0 1 2 and 1 2 3.
    u16 idx[6];        // offset 0x19C
    // Set once RenderSides has drawn the faces; they are not drawn again.
    u8 drawn;          // offset 0x1A8
    u8 pad1A9[0x1B8 - 0x1A9];  // offset 0x1A9: 12 more bytes, not touched in this unit (target new Skybox = 0x1B8)
};

class EnvBase {
public:
    virtual ~EnvBase(void);
    virtual void Render(const ValMatrix* cam, f32 fov) = 0;
    virtual s32 Target(void) = 0;
    virtual int IsValid(void) = 0;
    virtual f32 Scale(void) = 0;
    virtual void Mirror(ValMatrix* out, const ValMatrix* in, const ValVec3& up);
};

class WaterBase {
public:
    virtual ~WaterBase(void);
    virtual void Reflect(const ValMatrix* cam, f32 fov) = 0;
    virtual void Draw(void) = 0;
    virtual int IsValid(void) = 0;
};

class WaterEnvMap : public EnvBase {
public:
    void RenderFaces(f32 h, const ValMatrix& m);
public:
    WaterEnvMap(void);
    virtual ~WaterEnvMap(void);
    virtual void Render(const ValMatrix* cam, f32 fov);
    virtual s32 Target(void);
    virtual f32 Scale(void);
    virtual int IsValid(void);

    // The shared gWaterSkybox; the last WaterEnvMap to go deletes it.
    Skybox* sky;   // offset 0x4
    // The 256x256 reflection render target; water draws with it (Target).
    s32 target;    // offset 0x8
    // "worldmodel.mod", or -1; it never ships, so always -1.
    s32 world;     // offset 0xC
    // "wenv_mod.mod" if present (9 tracks ship one), else -1; drawn into the reflection.
    s32 envModel;  // offset 0x10
    // Field of view widening: 1.5 with two views, else 1.
    f32 scale;     // offset 0x14
};

class TexEnv : public EnvBase {
public:
    virtual ~TexEnv(void);
    virtual void Render(const ValMatrix* cam, f32 fov);
    virtual s32 Target(void);
    virtual f32 Scale(void);
    virtual int IsValid(void);

    // Unused: nothing makes a TexEnv, and nothing sets this.
    s32 tex;  // offset 0x4
};

class WaterSystem : public WaterBase {
public:
    WaterSystem(void);
    virtual ~WaterSystem(void);
    virtual void Reflect(const ValMatrix* cam, f32 fov);
    virtual void Draw(void);
    virtual int IsValid(void);

    // Two triangles per cell of the 64 by 16 vertex grid (63 x 15 cells, 0x1626 indexes).
    u16 idx[63][15][6];  // offset 0x4
    // watermsk.tex if present (29 ship), else -2; passed to the water material.
    s32 mask;            // offset 0x2C50
    // gen_waterd.tex if present (8 ship), else -2: the deep water texture.
    s32 deep;            // offset 0x2C54
    // The reflection map; Reflect renders it and Draw uses its Target and Scale. 0 without gen_water.tex.
    EnvBase* env;        // offset 0x2C58
    // Set to 1 only when gen_water.tex exists; CreateWaterSystem deletes a system left at 0.
    u8 valid;            // offset 0x2C5C
};

const char* gSurfWaveModelName = "gen_surf.mod";
// Unused in ET: only its texture name survives in .data.
static const char* SurfTex(void) { return "gen_surf.tex"; }
s32 gSurfWaveModel = -1;
u8 gWaterDrawEnabled = 1;
u8 gWaterReflectEnabled = 1;
f32 gWaterRippleScale = 4.0f;

s32 gWaterSystemCount;
f32 waterHeight;
u32 farWaterColor;  // far water color (the log line labels it N)
u32 nearWaterColor;  // near water color
u32 deepWaterSubColor;
u32 shimWaterColor;
f32 gWaterHeight;
f32 gSurfWavePhase;
s32 gWaterSkyboxUsers;
Skybox* gWaterSkybox;
f32 lbl_8055FB04;  // written, never read
WaterBase* gWaterSystems[4];

// Reads text as "r,g,b,a" decimals into a color packed as r, g, b, a (each masked with 0xFF, r in the top byte); else
// as "0x" hex; returns def when neither matches.
u32 ParseWaterColor(const char* text, u32 def) {
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 0;
    if (sscanf(text, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) {
        def = (r & 0xFF) << 24 | (g & 0xFF) << 16 | (b & 0xFF) << 8 | (a & 0xFF);
    } else {
        sscanf(text, "0x%x", &def);
    }
    return def;
}

// Divides the vector in place by its magnitude or 0.001, whichever is larger.
void NormalizePVec(ValVec3* v) {
    f32 s = 1.0f / MaxF(0.001f, PSVECMag(v));
    ScaleVector(v, *v, s);
}

// Sets the water defaults, then reads "water_height" and the "near_water_color", "far_water_color",
// "deep_water_sub_color" and "shim_water_color" strings from the Graphics node of track.val.
// Passes the four colours to silent DebugPrint when the node exists. Copies waterHeight to gWaterHeight.
void LoadWaterGraphicsSettings(void) {
    farWaterColor = 0xE0005030;
    waterHeight = 0.7f;
    nearWaterColor = 0xE0FFFFFF;
    deepWaterSubColor = 0x00202040;
    shimWaterColor = 0xE0001040;
    ValueTable* table = LoadValueTable("track.val");
    if (table) {
        ValueNode* node = table->HasChild("Graphics") ? table->FindChild("Graphics") : 0;
        if (node) {
            waterHeight = node->GetFloat("water_height", waterHeight);
            // The near key sets farWaterColor and the far key sets nearWaterColor, in that order.
            farWaterColor = ParseWaterColor(node->GetString("near_water_color", ""), farWaterColor);
            nearWaterColor = ParseWaterColor(node->GetString("far_water_color", ""), nearWaterColor);
            deepWaterSubColor = ParseWaterColor(node->GetString("deep_water_sub_color", ""), deepWaterSubColor);
            shimWaterColor = ParseWaterColor(node->GetString("shim_water_color", ""), shimWaterColor);
            DebugPrint("water colors: N %08x, F %08x DS %08x SH %08x", farWaterColor, nearWaterColor,
                        deepWaterSubColor, shimWaterColor);
        }
        FreeValueTable(table);
    }
    gWaterHeight = waterHeight;
}

// Maps the drawn view car's speed from 50 to 150 mph onto a surf wave scale clamped to 0.7 through 2.0.
f32 GetWaterSpeedScale(void) {
    CarInfo* c = GetCarInfo(GetViewCar(-1));
    f32 h = c->draw->speed;
    return LerpRange(Mph(50.0f), Mph(150.0f), 0.7f, 2.0f, h);
}

// Interpolates linearly between 7 (x, alpha) points from 0 to 2 pi: 0.6 at 0, 0.4 at 0.2 pi, 0 from 0.4 pi to pi,
// 1 from 1.7 pi to 1.9 pi, 0.6 at 2 pi; returns the last point's alpha (0.6) for x at or past 2 pi.
f32 get_surface_wave_alpha(f32 x) {
    PtTable t = {{
        {0.0f, 0.6f}, {0.2f * M_PI, 0.4f}, {0.4f * M_PI, 0.0f}, {M_PI, 0.0f},
        {1.7f * M_PI, 1.0f}, {1.9f * M_PI, 1.0f}, {2.0f * M_PI, 0.6f},
    }};
    for (unsigned int i = 1; i < 7; i++) {
        if (t.p[i].x > x) {
            return LerpRange(t.p[i - 1].x, t.p[i].x, t.p[i - 1].y, t.p[i].y, x);
        }
    }
    return t.p[6].y;
}

// When the gen_surf model is loaded: advances gSurfWavePhase by GetWaterSpeedScale() times the world frame time and
// draws the model in three passes (phase offsets 0, 0.66 pi and 1.33 pi), each with a texture matrix following the
// cosine of its phase and an alpha from get_surface_wave_alpha, at camera depth scale 1.01.
void DrawSurfWaves(void) {
    if (gSurfWaveModel == -1) {
        return;
    }
    f32 k = GetWaterSpeedScale();
    gSurfWavePhase += k * GetWorldFrameTime();
    RingTable rings = {{
        {0.65f, 0.0f, 0.0f}, {0.65f, 0.25f, 0.66f * M_PI}, {0.65f, 0.5f, 1.33f * M_PI},
    }};
    PushCameraDepthScale(1.01f);
    EnableTextureMatrix();
    for (u32 i = 0; i < 3; i++) {
        f32 a = fmod(gSurfWavePhase + rings.r[i].phase, 2.0f * M_PI);
        f32 h = LerpRange(-1.0f, 1.0f, 0.0f, 1.0f - rings.r[i].scale, cos(a));
        TexMtx m = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};
        f32 top = h + rings.r[i].scale;
        f32 inv = 1.0f / rings.r[i].scale;
        f32 off = -inv * h;
        m.m[0][3] = rings.r[i].y;
        m.m[1][1] = (1.0f + inv * (1.0f - top)) - off;
        m.m[1][3] = off;
        SetDrawAlpha(get_surface_wave_alpha(a));
        LoadTextureMatrix(0, m.m);
        mrModelDraw(gSurfWaveModel);
    }
    ResetTevAlpha();
    DisableTextureMatrix();
    RestoreCameraProjection();
}

WaterBase* CreateWaterSystem(void);

// Loads graphics settings and creates a water system per player. A non-null first system triggers a silent
// DebugPrint call. Loads gen_surf.mod into gSurfWaveModel if present and stores -1 otherwise.
void InitWater(void) {
    LoadWaterGraphicsSettings();
    gWaterSystemCount = GetWorldNumPlayers();
    for (int i = 0; i < gWaterSystemCount; i++) {
        gWaterSystems[i] = CreateWaterSystem();
        if (i == 0 && gWaterSystems[i]) {
            DebugPrint("water: system is active");
        }
    }
    gSurfWaveModel = ResourceExists(gSurfWaveModelName) ? mrModelLoad(gSurfWaveModelName, 0, 0) : -1;
}

// Deletes each water system that exists and clears its slot, sets gWaterSystemCount to 0, and unloads gSurfWaveModel
// when it is loaded (back to -1).
void FreeWaterSystems(void) {
    for (int i = 0; i < gWaterSystemCount; i++) {
        if (gWaterSystems[i]) {
            delete gWaterSystems[i];
            gWaterSystems[i] = 0;
        }
    }
    gWaterSystemCount = 0;
    if (gSurfWaveModel != -1) {
        mrModelUnload(gSurfWaveModel);
        gSurfWaveModel = -1;
    }
}

// Does nothing; base destructor of WaterSystem, which CreateWaterSystem and FreeWaterSystems delete.
inline WaterBase::~WaterBase(void) {}

// Always 1: it tests the gWaterSystems array (never null), not a system; 11 calls in car, sound, trail and pool code.
int HasWater(void) { return gWaterSystems != 0; }

// DrawWorldView draws the current view's water with fog off, then
// restores fog. The surf wave pass runs even if the water draw is off.
void DrawWater(void) {
    int v = GetCurrentViewIndex();
    if (gWaterSystems[v] && gWaterDrawEnabled) {
        int old = SetFogEnabled(0);
        gWaterSystems[v]->Draw();
        SetFogEnabled(old);
    }
    DrawSurfWaves();
}

// The water surface height from LoadWaterGraphicsSettings; car bodies, car sounds, trails and splashes read it.
f32 GetWaterHeight(void) { return gWaterHeight; }

// Passes the camera and field of view to Reflect if the current view has a water system.
void ReflectWaterCamera(const ValMatrix* cam, f32 fov) {
    int v = GetCurrentViewIndex();
    if (gWaterSystems[v]) {
        gWaterSystems[v]->Reflect(cam, fov);
    }
}

// Mirrors the camera about waterHeight by reflecting position and all three axes in Y.
// The up argument is unused.
void EnvBase::Mirror(ValMatrix* out, const ValMatrix* in, const ValVec3& up) {
    *out = *in;
    out->rot.x.y *= -1.0f;
    out->rot.y.y *= -1.0f;
    out->rot.z.y *= -1.0f;
    out->pos.y *= -1.0f;
    out->pos.y = out->pos.y + 2.0f * waterHeight;
}

// Creates a WaterEnvMap. Its IsValid always returns one, so the deletion branch is skipped.
EnvBase* CreateWaterEnvMap(void) {
    EnvBase* e = new ("waterenvmap") WaterEnvMap;
    if (e && !e->IsValid()) {
        delete e;
        e = 0;
    }
    return e;
}

// Does nothing; base destructor of WaterEnvMap, which ~WaterSystem deletes.
inline EnvBase::~EnvBase(void) {}

// Stores the model load result if the resource exists, or -1 otherwise.
static inline void LoadModel(s32* out, const char* name) {
    if (ResourceExists(name)) {
        *out = mrModelLoad(name, 0, 0);
    } else {
        *out = -1;
    }
}

// Loads sunTex (sun is -2 when it does not exist), makes a 256x256 render target and a camera frame for each of the six
// cube faces, and the quad that draws a face; drawn starts at 0, so RenderSides renders the faces when first used.
inline Skybox::Skybox(const char* sunTex) {
    if (ResourceExists(sunTex)) {
        sun = LoadTextureByName(sunTex, 0);
    } else {
        sun = -2;
    }
    // Create six 256x256 cubemap face render targets and orient each face camera frame.
    for (int i = 0; i < 6; i++) {
        faces[i] = CreateRenderTargetTexture(0x100, 0x100, 0, 0x60);
        ValMatrix* f = &frames[i];
        f->rot.Identity();
        frames[i].pos.x = 0.0f;
        frames[i].pos.y = 0.0f;
        frames[i].pos.z = 0.0f;
    }
    frames[1].rot.z.x = 0.0f;
    frames[1].rot.z.y = 0.0f;
    frames[1].rot.z.z = -1.0f;
    frames[1].rot.x.x = -1.0f;
    frames[1].rot.x.y = 0.0f;
    frames[1].rot.x.z = 0.0f;
    frames[2].rot.x.x = 0.0f;
    frames[2].rot.x.y = 0.0f;
    frames[2].rot.x.z = -1.0f;
    frames[2].rot.z.x = 1.0f;
    frames[2].rot.z.y = 0.0f;
    frames[2].rot.z.z = 0.0f;
    frames[3].rot.x.x = 0.0f;
    frames[3].rot.x.y = 0.0f;
    frames[3].rot.x.z = 1.0f;
    frames[3].rot.z.x = -1.0f;
    frames[3].rot.z.y = 0.0f;
    frames[3].rot.z.z = 0.0f;
    frames[4].rot.y.x = 0.0f;
    frames[4].rot.y.y = 0.0f;
    frames[4].rot.y.z = -1.0f;
    frames[4].rot.z.x = 0.0f;
    frames[4].rot.z.y = 1.0f;
    frames[4].rot.z.z = 0.0f;
    frames[5].rot.y.x = 0.0f;
    frames[5].rot.y.y = 0.0f;
    frames[5].rot.y.z = 1.0f;
    frames[5].rot.z.x = 0.0f;
    frames[5].rot.z.y = -1.0f;
    frames[5].rot.z.z = 0.0f;
    // Initialize the unit quad vertices and two-triangle index list used to draw each face.
    quad[0].pos.x = -1.0f;
    quad[0].pos.y = 1.0f;
    quad[0].pos.z = 1.0f;
    quad[0].color = 0xFFFFFFFF;
    quad[0].u = 0.0f;
    quad[0].v = 0.0f;
    quad[1].pos.x = 1.0f;
    quad[1].pos.y = 1.0f;
    quad[1].pos.z = 1.0f;
    quad[1].color = 0xFFFFFFFF;
    quad[1].u = 1.0f;
    quad[1].v = 0.0f;
    quad[2].pos.x = -1.0f;
    quad[2].pos.y = -1.0f;
    quad[2].pos.z = 1.0f;
    quad[2].color = 0xFFFFFFFF;
    quad[2].u = 0.0f;
    quad[2].v = 1.0f;
    quad[3].pos.x = 1.0f;
    quad[3].pos.y = -1.0f;
    quad[3].pos.z = 1.0f;
    quad[3].color = 0xFFFFFFFF;
    quad[3].u = 1.0f;
    quad[3].v = 1.0f;
    idx[0] = 0;
    idx[1] = 1;
    idx[2] = 2;
    idx[3] = 1;
    idx[4] = 2;
    idx[5] = 3;
    drawn = 0;
}

// Makes the 0x100 by 0x100 render target, loads "worldmodel.mod" (world) and "wenv_mod.mod" (envModel) when present
// (else -1), shares the "env_sun.tex" skybox (made by its first user, counted in gWaterSkyboxUsers), sets scale 1.0f.
WaterEnvMap::WaterEnvMap(void) {
    target = CreateRenderTargetTexture(0x100, 0x100, 0, 0);
    const char* name = "worldmodel.mod";
    LoadModel(&world, name);
    name = "wenv_mod.mod";
    LoadModel(&envModel, name);
    if (gWaterSkyboxUsers == 0) {
        gWaterSkybox = new ("skybox") Skybox("env_sun.tex");
    }
    gWaterSkyboxUsers++;
    sky = gWaterSkybox;
    scale = 1.0f;
}

// Destroys the render target, unloads the world and env models when loaded, and drops this map's use of the shared
// skybox, deleting gWaterSkybox when gWaterSkyboxUsers reaches 0.
WaterEnvMap::~WaterEnvMap(void) {
    if (target != -2) {
        DestroyTextureEntry(target);
        target = -2;
    }
    if (world != -1) {
        mrModelUnload(world);
        world = -1;
    }
    if (envModel != -1) {
        mrModelUnload(envModel);
        envModel = -1;
    }
    if (sky) {
        if (--gWaterSkyboxUsers == 0) {
            delete gWaterSkybox;
            gWaterSkybox = 0;
        }
        sky = 0;
    }
}

// Copies a 3x3 rotation; WaterEnvMap::RenderFaces copies each skybox face's rotation with it.
inline void CopySkyboxRotation(Mat3* out, const Mat3* in) { *out = *in; }

// Does nothing, leaving the field of view as it is; WaterEnvMap::RenderFaces calls it.
inline void AdjustEnvMapFov(f32* fov) {}

// Draws the skybox's sun texture (when it has one) as a white quad 0.6 * scale across at depth 0.9 * scale, from
// view's position with an identity rotation turned by Euler angles (-30 degrees, 0, 0).
inline void DrawEnvMapSun(const Skybox* skybox, const ValMatrix* view, f32 scale) {
    if (skybox->sun == -2) {
        return;
    }
    IdxTable idx = {{0, 1, 2, 2, 1, 3}};
    f32 r = 0.3f * scale;
    TVtx v[4];
    for (int i = 0; i < 4; i++) {
        v[i].pos.x = (i & 1) ? r : -r;
        v[i].pos.y = (i & 2) ? r : -r;
        v[i].pos.z = (0.9f * scale);
        v[i].u = (i & 1) ? 1.0f : 0.0f;
        v[i].v = (i & 2) ? 1.0f : 0.0f;
        v[i].color = 0xFFFFFFFF;
    }
    ValMatrix m;
    m.pos = view->pos;
    m.rot.Identity();
    TurnEuler(&m.rot, RVec3(-DegToRad(30.0f), 0.0f, 0.0f));
    BeginTexturedDrawWithMatrix(skybox->sun, &m);
    mrDrawIndexedColorTriangles(v, 4, idx.i, 6);
    EndTexturedDraw();
}

/* Renders the six cube faces of the environment map. */
inline void WaterEnvMap::RenderFaces(f32 h, const ValMatrix& m) {
    int i;
    f32 hf = h;
    Skybox* k = sky;
    AdjustEnvMapFov(&hf);
    Perspective ps(0.1f, 2.0f, hf);
    for (i = 0; i < 6; i++) {
        ValMatrix f;
        CopySkyboxRotation(&f.rot, &k->frames[i].rot);
        f.pos = m.pos;
        BeginTexturedDrawWithMatrix(k->faces[i], &f);
        mrDrawIndexedColorTriangles(k->quad, 4, k->idx, 6);
        EndTexturedDraw();
    }
    DrawEnvMapSun(k, &m, 1.0f);
}

/* Draws the six sky faces into their textures, once. */
inline void Skybox::RenderSides(void) {
    if (!drawn) {
        for (int i = 0; i < 6; i++) {
            BeginRenderTarget(faces[i]);
            SetRenderToTexture(faces[i], 0);
            Perspective p(1.0f, 2000.0f, DegToRad(90.0f));
            Viewport vp(0, 0, 0x100, 0x100);
            ValMatrix save;
            GetRenderCamera(&save);
            SetRenderCamera(&frames[i]);
            ClearRenderScreen(3);
            SkyDraw();
            SetRenderToTexture(-2, 0);
            SetRenderCamera(&save);
        }
        drawn = 1;
    }
}

// Renders the reflection into the 256x256 target from cam mirrored about waterHeight, the fov widened by scale (1.5
// with two views, else 1): sky cube faces and sun, the world model, the far trees (one view only) and the env model
// if loaded. The skybox faces are drawn into their own targets the first time (RenderSides).
void WaterEnvMap::Render(const ValMatrix* cam, f32 fov) {
    scale = (GetViewCount() == 2) ? 1.5f : 1.0f;
    sky->RenderSides();
    BeginRenderTarget(target);
    SetRenderToTexture(target, 1);
    ValMatrix m;
    ValMatrix save;
    Mirror(&m, cam, ValV3(0.0f, 1.0f, 0.0f));
    f32 h = 2.0f * (f32)atan(scale * (f32)tan(0.5f * fov));
    Perspective p(1.0f, 3000.0f, h);
    Viewport vp(0, 0, 0x100, 0x100);
    GetRenderCamera(&save);
    SetRenderCamera(&m);
    ClearRenderScreen(2);
    if (sky) {
        RenderFaces(h, m);
    }
    mrModelDraw(world);
    if (GetViewCount() == 1) {
        RenderFarTreeBatch(300.0f);
    }
    if (envModel != -1) {
        mrModelDraw(envModel);
    }
    SetRenderToTexture(-2, 0);
    SetRenderCamera(&save);
}

// Creates a water system for one player. A missing gen_water.tex leaves it invalid,
// so the factory deletes it and returns null.
WaterBase* CreateWaterSystem(void) {
    WaterBase* w = new ("water_quad") WaterSystem;
    if (w && !w->IsValid()) {
        delete w;
        w = 0;
    }
    return w;
}

// Unused helper. The water draw computes this same remainder directly from world time.
static double WaterScrollOffset(f32 ticks) { return fmod(0.04f * 10.0f * ticks, 1.0); }
// Which of the four viewport conversions in Draw went through WaterCoordinate is unknown.
static f32 WaterCoordinate(int index) { return (f32)index; }

// The number of a vertex in the grid, 16 to a row.
static inline u16 VertexAt(int row, int column) { return row * 16 + column; }

// Stays invalid unless "gen_water.tex" exists; then loads "watermsk.tex" (mask) and "gen_waterd.tex" (deep) when
// present, creates the env map, fills idx with two triangles per cell of the 64 by 16 vertex grid and becomes valid.
WaterSystem::WaterSystem(void) {
    const char* mskName = "watermsk.tex";
    const char* deepName = "gen_waterd.tex";
    valid = 0;
    mask = -2;
    deep = -2;
    env = 0;
    lbl_8055FB04 = 0.2f;
    if (!ResourceExists("gen_water.tex")) {
        return;
    }
    if (ResourceExists(mskName)) {
        mask = LoadTextureByName(mskName, 0);
    }
    env = CreateWaterEnvMap();
    if (ResourceExists(deepName)) {
        deep = LoadTextureByName(deepName, 0);
    }
    u16* p = &idx[0][0][0];
    for (int r = 0; r < 63; r++) {
        for (int c = 0; c < 15; c++) {
            int right = VertexAt(r, c + 1);
            int below = VertexAt(r + 1, c);
            *p++ = VertexAt(r, c);
            *p++ = right;
            *p++ = below;
            *p++ = below;
            *p++ = right;
            *p++ = VertexAt(r + 1, c + 1);
        }
    }
    valid = 1;
}

// Forgets the mask and deep textures when loaded (not -2) and deletes env when set.
WaterSystem::~WaterSystem(void) {
    if (mask != -2) {
        gxForgetTexture(mask);
    }
    if (deep != -2) {
        gxForgetTexture(deep);
    }
    if (env) {
        delete env;
    }
}

// Passes the camera and field of view to env when present. The water reflection switch stays on.
void WaterSystem::Reflect(const ValMatrix* cam, f32 fov) {
    if (env && gWaterReflectEnabled) {
        env->Render(cam, fov);
    }
}

// Moves the high alpha byte of ARGB to the low byte to produce RGBA.
u32 ArgbToRgba(u32 color) {
    u32 a = (color >> 24) & 0xFF;
    u32 r = (color >> 16) & 0xFF;
    u32 g = (color >> 8) & 0xFF;
    u32 b = color & 0xFF;
    return (g << 16 | b << 8) | (r << 24 | a);
}

// Draws the water: a 64 by 16 grid on the water plane along the camera's level heading, from the near plane to almost
// the far plane, coloured from farWaterColor to nearWaterColor by view angle and mapped onto the env target, then a
// shimWaterColor quad on the near plane below the water line.
void WaterSystem::Draw(void) {
    ValMatrix cam;
    GetRenderCamera(&cam);
    f32 h = cam.pos.y - gWaterHeight;
    f32 sx;
    f32 farZ;
    f32 nearZ;
    f32 dz;
    GetProjectionParams(&sx, &nearZ, &farZ, &dz);
    f32 nd = nearZ;
    f32 tilt = h * cam.rot.z.y;
    f32 far = 0.95f * farZ;
    sx = sx * (f32)sqrt(1.5625);
    TVtx* verts = (TVtx*)GroundAllocDrawData(0x6000);
    f32 vx = (f32)GetViewportX();
    f32 vy = (f32)GetViewportY();
    f32 viewport_height = (f32)GetViewportHeight();
    f32 viewport_width = GetViewportWidth();
    f32 k = 640.0f / (viewport_width * env->Scale());
    ValVec3 fwd;
    if (FAbs(cam.rot.z.y) < 0.99f) {
        fwd = cam.rot.z;
    } else {
        fwd = cam.rot.y;
    }
    fwd.y = 0.0f;
    f32 inv = 1.0f / MaxF(0.01f, PSVECMag(&fwd));
    ScaleVector(&fwd, fwd, inv);
    ValVec3 side;
    CalculateVectorCrossProduct(&side, fwd, RVec3(0.0f, 1.0f, 0.0f));
    for (int r = 0; r < 64; r++) {
        f32 t = (f32)r / 63.0f * ((f32)r / 63.0f);
        ValVec3 p = cam.pos;
        p.y = gWaterHeight;
        if (r == 63) {
            p.y = cam.pos.y;
        }
        f32 dist = Lerp(nd, far, t);
        dist += tilt;
        p.AddScaled(fwd, dist);
        // The row point in camera space: its offset from the camera, turned by the camera's three rows.
        ValVec3 lc;
        SubtractVec3(&lc, p, cam.pos);
        f32 x = Dot3(lc.x, cam.rot.x.x, lc.y, cam.rot.x.y, lc.z, cam.rot.x.z);
        f32 y = Dot3(lc.x, cam.rot.y.x, lc.y, cam.rot.y.y, lc.z, cam.rot.y.z);
        f32 z = Dot3(lc.x, cam.rot.z.x, lc.y, cam.rot.z.y, lc.z, cam.rot.z.z);
        lc.x = x;
        lc.y = y;
        lc.z = z;
        ValVec3 rel;
        SubtractVec3(&rel, p, cam.pos);
        f32 depth = lc.z;
        NormalizePVec(&rel);
        f32 down = -rel.y;
        f32 f = Clamp(1.0f - down, 0.0f, 1.0f);
        u32 col = ArgbToRgba(LerpPackedColor(farWaterColor, nearWaterColor, Sq(f)));
        for (int c = 0; c < 16; c++) {
            TVtx* v = &verts[r * 16 + c];
            f32 u = (2.0f * (f32)c / 15.0f - 1.0f) * depth * sx;
            ValVec3 wp;
            AddScaledVec3(&wp, p, side, u);
            v->pos = wp;
            v->color = col;
            ValVec3 s;
            TransformWorldToScreen(&v->pos, &s);
            // The viewport centring offsets are written inline here.
            f32 su = s.x - vx;
            v->u = (su + 0.5f * (640.0f - viewport_width)) / 640.0f;
            f32 sv = s.y - vy;
            v->v = (sv + 0.5f * (480.0f - viewport_height)) / 480.0f;
            v->u = 0.5f + (v->u - 0.5f) * k;
            v->v = 0.5f + 0.75f * ((v->v - 0.5f) * k);
        }
    }
    // Built and never read, as in the game.
    RVec3 anchor(cam.pos.x, 0.0f, cam.pos.z);
    BeginGroundDraw();
    TexMtx m = {{{0.04f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.04f, 0.0f}}};
    m.m[0][3] = fmod(0.04f * 10.0f * GetWorldTime(), 1.0);
    LoadTextureMatrix(2, m.m);
    f32 sh = cam.pos.y;
    sh = MaxF(0.25f * sh, 1.0f);
    u32 deepCol = LerpPackedColor(0, deepWaterSubColor, 1.0f / sh);
    BeginTexturedDrawWorld(env->Target());
    BeginWaterMaterial(env->Target(), deep, gWaterRippleScale, 1.0f / (1024.0f * kMapCellSize), mask, deepCol);
    DrawWaterGeometry(verts, 0x400, &idx[0][0][0], 0x1626);
    EndWaterMaterial();
    EndTexturedDraw();
    EndGroundDraw();
    ValMatrix cam2;
    GetRenderCamera(&cam2);
    f32 nz;
    f32 dummy;
    GetProjectionParams(&dummy, &nz, &dummy, &dummy);
    nz += 0.001f;
    ValVec3 c;
    AddScaledVec3(&c, cam2.pos, cam2.rot.z, nz);
    f32 sc = (gWaterHeight - c.y) / MaxF(0.001f, cam2.rot.y.y);
    ValVec3 q;
    AddScaledVec3(&q, c, cam2.rot.y, sc);
    ValVec3 ax = cam2.rot.z;
    ax.y = 0.0f;
    ValVec3 fw;
    CalculateVectorCrossProduct(&fw, RVec3(0.0f, 1.0f, 0.0f), ax);
    ValVec3 e0;
    ValVec3 e1;
    AddScaledVec3(&e0, q, fw, -10.0f);
    AddScaledVec3(&e1, q, fw, 10.0f);
    IdxTable qi = {{0, 1, 2, 2, 1, 3}};
    TVtx sv[4];
    for (int i = 0; i < 4; i++) {
        sv[i].pos = *((i & 1) ? &e1 : &e0);
        sv[i].pos.x += cam2.rot.y.x * ((i & 2) ? -10.0f : 0.0f);
        sv[i].pos.y += cam2.rot.y.y * ((i & 2) ? -10.0f : 0.0f);
        sv[i].pos.z += cam2.rot.y.z * ((i & 2) ? -10.0f : 0.0f);
        sv[i].v = 0.0f;
        sv[i].u = 0.0f;
        sv[i].color = shimWaterColor;
    }
    BeginTexturedDrawWorld(-1);
    mrDrawIndexedColorTriangles(sv, 4, qi.i, 6);
    EndTexturedDraw();
}

// The reflection render target; WaterSystem::Draw draws the water with it.
s32 WaterEnvMap::Target(void) { return target; }

// Field of view widening (1.5 with two views, else 1); WaterSystem::Draw divides by it.
f32 WaterEnvMap::Scale(void) { return scale; }

// Always 1, so CreateWaterEnvMap never deletes the map it makes.
int WaterEnvMap::IsValid(void) { return 1; }

// Unused environment type. Forgets the texture unless its handle is -2. Water uses WaterEnvMap.
TexEnv::~TexEnv(void) {
    if (tex != -2) {
        gxForgetTexture(tex);
    }
}

// Unused: nothing makes a TexEnv. Draws nothing.
void TexEnv::Render(const ValMatrix* cam, f32 fov) {}

// Unused: nothing makes a TexEnv. Returns tex.
s32 TexEnv::Target(void) { return tex; }

// Unused: nothing makes a TexEnv. Returns 1.
f32 TexEnv::Scale(void) { return 1.0f; }

// Unused: nothing makes a TexEnv. Returns 1.
int TexEnv::IsValid(void) { return 1; }

// valid: 1 only when gen_water.tex exists; CreateWaterSystem deletes a system without it.
int WaterSystem::IsValid(void) { return valid; }
