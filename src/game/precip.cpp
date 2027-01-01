// Draw the course weather. Rain, snow and splashes are for one player. Fog and
// lightning can also appear in split screen.
// 1. In rain or snow, keep up to 512 drops or flakes near the camera. Replace those
//    that leave the view and start over on a camera cut. Both respond to camera
//    movement. Wind also carries the snow.
// 2. Rain can splash off nearby trucks where their effect files mark surfaces for it.
//    Skip the truck the camera follows if that view hides its body.
// 3. Apply course fog before drawing the views. When drawing a sky, tint the view
//    during a flash and show the bolt when the weather calls for one and its model
//    loaded. With one view, draw the precipitation and add white at half flash strength.
// Runs but does nothing: the mist passes. No course defines a mist cloud.
// Talks to: weather, efxman, world, sky, partman, trkefx, mrender, model.
#include "game/efxcar.h"
#include "game/partman.h"
#include "game/gx.h"
#include "game/tristrip.h"
#include "game/v2ops.h"
#include "game/billboard.h"

struct EfxInfo;
#include "game/ground.h"
#include "game/loading.h"
#include "game/mem.h"
#include "game/partsys.h"
#include <stdio.h>
#include "game/vecmul.h"
#include <string.h>
#include "game/common.h"
#include "game/precip.h"
#include "game/v2.h"
#include "game/weather.h"
#include "game/mrender.h"

struct PartSys;
#include "game/efxman.h"
#include "game/driver.h"
#include "game/random.h"
#include "game/vidsetup.h"
#include "game/kernel.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/partparams.h"
#include <revolution/MTX/vec.h>
#include "game/dropsource.h"
#include "game/rvec.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include <math.h>


#include "game/worldstate.h"
#include "game/vec3_inl.h"

// Snow flakes in camera space: pts holds up to max points in front of the view (between near and far, inside the view
// frustum); vel and grav are camera-space vectors and driftX and driftY offset the screen overlay.
class SnowSystem {
public:
    SnowSystem(int n, int view_index);
    ~SnowSystem(void);
    void Reset(void);
    void Update(void);
    void Draw(void);
    void Wobble(void);
    void Frustum(void);
    void Drift(void);
    void Move(f32 turn, const ValMatrix* cam, const ValVec3* d);
    void Add(const ValVec3* p);
    void Fill(void);
    void Spawn(void);

    RVec3* pts;        // offset 0x0
    s32 count;       // offset 0x4
    s32 max;         // offset 0x8
    // snow.tex, for the flakes.
    s32 flakeTex;    // offset 0xC
    // snowquad.tex, for the screen overlay.
    s32 quadTex;     // offset 0x10
    f32 driftX;      // offset 0x14
    f32 driftY;      // offset 0x18
    s32 view;        // offset 0x1C
    // tan of half the view's field of view.
    f32 tanHalf;     // offset 0x20
    // The view's near plane + 0.3; far comes from a quadratic in the view's planes and width.
    f32 near;        // offset 0x24
    f32 far;         // offset 0x28
    // The camera's position and forward axis at the last Update.
    ValVec3 lastPos;  // offset 0x2C
    ValVec3 lastDir;  // offset 0x38
    ValVec3 vel;      // offset 0x44
    ValVec3 grav;     // offset 0x50
    // Random offsets of up to 0.1 per axis; flake i drifts by wob[i % 8].
    ValVec3 wob[8];   // offset 0x5C
};

// Rain streaks kept in camera space the same way (pts, count, max), with their own velocity and direction.
class RainSystem {
public:
    RainSystem(int n, int view_index);
    ~RainSystem(void);
    void Reset(void);
    void Update(void);
    void Draw(void);
    void Frustum(void);
    void Move(const ValVec3* d);
    void Add(const ValVec3* p);
    void Fill(void);
    void Spawn(void);

    RVec3* pts;         // offset 0x0
    s32 count;        // offset 0x4
    s32 max;          // offset 0x8
    // rain.tex.
    s32 tex;          // offset 0xC
    s32 view;         // offset 0x10
    // tan of half the view's field of view.
    f32 tanHalf;      // offset 0x14
    f32 near;         // offset 0x18
    f32 far;          // offset 0x1C
    // The camera's position at the last Update.
    ValVec3 lastPos;  // offset 0x20
    // Camera space streak velocity, always 0.25 long.
    ValVec3 vel;      // offset 0x2C
    // World up (0, 1, 0) in camera space.
    ValVec3 dir;      // offset 0x38
};

// Unused: a cloud of points read from a track effect node whose name starts with "mist" (no shipped table has one).
class Mist {
public:
    Mist(ValueNode* node);
    ~Mist(void);
    void Reset(void);
    void Update(void);
    void Draw(void);

    // Unused: the cloud's points (count of them), made by the constructor; Reset scatters them.
    RVec3* pts;         // offset 0x0
    // Unused: the node's "max": how many points.
    s32 count;        // offset 0x4
    // Unused: "size": billboards are drawn at 0.5 * size.
    f32 size;         // offset 0x8
    // Unused: "center", "rad", "hit": points start in a box, 0.7 * rad each way in x and z and 0 to hit above center.
    ValVec3 center;   // offset 0xC
    f32 rad;          // offset 0x18
    f32 hit;          // offset 0x1C
    // Unused: "v": the points' velocity.
    ValVec3 v;        // offset 0x20
    // Unused: the billboard texture, named by the node's "texture".
    s32 tex;          // offset 0x2C
    // Unused: log2(0.5 / size), the texture LOD bias.
    f32 pointScale;   // offset 0x30
    // Unused: "color": the fog colour.
    u32 color;        // offset 0x34
    // Unused: "density": the fog at the center, falling to 0 at rad.
    f32 density;      // offset 0x38
    // Unused: the fog density set by the last Update.
    f32 fogDensity;   // offset 0x3C
};

const char* gSnowQuadTexName = "snowquad.tex";
const char* gSnowTexName = "snow.tex";
const char* gRainTexName = "rain.tex";

f32 gSnowTexLodBias = log2(10.0);
f32 gRainTexLodBias = log2(2.0);
SnowSystem* gSnowSystemPtr;
RainSystem* gRainSystemPtr;
s32 gMistCount;
PartSys* gRainDropletParticles;
s32 gPrecipLightningModel;
s32 gPrecipWhiteTexture;
f32 gPrecipDeltaTime;
s32 gPrecipLastTime;
Mist* gMists[4];

DropSource gDropSources[8];

// In place, with no alias test.
static inline void MulTSelf(const void* basis, ValVec3* v) {
    const ValVec3* rows = static_cast<const ValVec3*>(basis);
    f32 x = Dot3(v->x, rows[0].x, v->y, rows[0].y, v->z, rows[0].z);
    f32 y = Dot3(v->x, rows[1].x, v->y, rows[1].y, v->z, rows[1].z);
    f32 z = Dot3(v->x, rows[2].x, v->y, rows[2].y, v->z, rows[2].z);
    v->x = x;
    v->y = y;
    v->z = z;
}

// Clamps a truncated value to 0 through 255 for alpha. No US mist nodes use it for color channels.
static inline int Alpha(f32 a) {
    int i = (int)a;
    i = MaxI(i, 0);
    return MinI(i, 0xFF);
}

// Frame time in seconds; while loading it comes from the millisecond clock, limited to 0.05 s.
f32 CalculatePrecipDeltaTime(void) {
    if (IsLoading()) {
        s32 now = GetMilliseconds();
        s32 d = now - gPrecipLastTime;
        gPrecipLastTime = now;
        return MinF(d / 1000.0f, 0.05f);
    }
    return GetWorldFrameTime();
}

// Returns the precipitation step in seconds, capped at 0.05 during loading and taken from the world frame otherwise.
f32 GetPrecipDeltaTime(void) { return gPrecipDeltaTime; }

void InitPrecipitation(WeatherDef* config);
void SplashRainOnCars(const EfxEntry* hits, int n);
void InitializeMistEffects(void);

// Set up rain or snow for one player. In all cases register the splash check, check
// for mist clouds and load the white flash texture and lightning model. No course
// overrides litening.mod with a lightning_model setting.
void InitializeWeatherEffects(void) {
    WeatherDef* c = GetWeatherDef();
    if (GetNumPlayers() == 1) {
        InitPrecipitation(c);
    }
    RegisterEfxCallback(SplashRainOnCars);
    InitializeMistEffects();
    gPrecipWhiteTexture = LoadTextureByName("white_st.tex", 0);
    const char* model = "litening.mod";
    ValueNode* node = FindTrackEffectNode("weather");
    if (node) {
        model = node->GetString("lightning_model", model);
    }
    gPrecipLightningModel = mrModelLoad(model, 0, 0);
}

void FreeMists(void);

// Frees what the weather effects loaded: the lightning model (gPrecipLightningModel), the white flash texture, the
// mists, the rain droplet particles and the snow and rain systems.
void ShutdownPrecip(void) {
    if (gPrecipLightningModel != -1) {
        mrModelUnload(gPrecipLightningModel);
        gPrecipLightningModel = -1;
    }
    gxForgetTexture(gPrecipWhiteTexture);
    FreeMists();
    if (gRainDropletParticles) {
        DestroyParticleSystem(gRainDropletParticles);
        gRainDropletParticles = 0;
    }
    if (gSnowSystemPtr) {
        delete gSnowSystemPtr;
        gSnowSystemPtr = 0;
    }
    if (gRainSystemPtr) {
        delete gRainSystemPtr;
        gRainSystemPtr = 0;
    }
}

void ResetMists(void);
void UpdateMists(void);
void DrawMists(void);

// Refill any rain or snow. The mist reset has no clouds to visit.
void ResetPrecip(void) {
    if (gRainSystemPtr) {
        gRainSystemPtr->Reset();
    }
    if (gSnowSystemPtr) {
        gSnowSystemPtr->Reset();
    }
    ResetMists();
}

// Steps the rain, snow and mists.
void UpdatePrecip(void) {
    gPrecipDeltaTime = CalculatePrecipDeltaTime();
    if (gRainSystemPtr) {
        gRainSystemPtr->Update();
    }
    if (gSnowSystemPtr) {
        gSnowSystemPtr->Update();
    }
    UpdateMists();
}

// Turns the fog on with the weather's colour and range, when the weather has fog.
void ApplyWeatherFog(void) {
    WeatherDef* c = GetWeatherDef();
    if (c->hasFog) {
        SetFogEnabled(1);
        SetFogColor(c->fogColor);
        StoreAndSetFogRange(c->fogStart, c->fogStop, c->fogDensity);
    }
}

// Switches off fog before particles and the world draw callback, even in split screen where glare is skipped.
void DisableFog(void) { SetFogEnabled(0); }

// With one view, check for mist, clear the fog range if course fog is on, draw rain
// or snow and add white at half the first view's flash strength during a flash.
void DrawWeatherEffects(void) {
    WeatherDef* c = GetWeatherDef();
    DrawMists();
    if (c->hasFog) {
        ClearGxFogRange();
    }
    if (gRainSystemPtr) {
        gRainSystemPtr->Draw();
    } else if (gSnowSystemPtr) {
        gSnowSystemPtr->Draw();
    }
    f32 f = GetWorld()->views[0].flash;
    if (!(FAbs(f) <= FLT_EPSILON)) {
        int a = Alpha(0.5f * (255.0f * f));
        BeginWeatherDraw(gPrecipWhiteTexture);
        DrawTexturedScreenRect(0, 0, gScreenWidth, gScreenHeight, 0.0f, 0.0f, 1.0f, 1.0f, a << 24 | 0xFFFFFF);
        EndWeatherDraw();
    }
}

// Draws the lightning flash tint over the screen (alpha 255 times the flash) and the lightning model turned by the
// view's angle.
void DrawLightning(void) {
    CamView* s = &GetWorld()->views[GetCurrentViewIndex()];
    if (!(FAbs(s->flash) <= FLT_EPSILON)) {
        int a = Alpha(255.0f * s->flash);
        BeginWeatherDraw(gPrecipWhiteTexture);
        DrawTexturedScreenRect(0, 0, gScreenWidth, gScreenHeight, 0.0f, 0.0f, 1.0f, 1.0f, a << 24 | 0xE6F0FF);
        EndWeatherDraw();
    }
    if (!(FAbs(s->lightning) <= FLT_EPSILON) && gPrecipLightningModel != -1) {
        ValMatrix m;
        m.pos = GetCameraMatrix()->pos;
        m.rot.SetRotY(s->angle);
        SetDrawAlpha(MinF(1.0f, 2.0f * s->lightning));
        DrawWholeModel(gPrecipLightningModel, &m);
        ResetTevAlpha();
    }
}

// Returns the magnitude of the two vectors' cross product, the area of the parallelogram they span.
static inline f32 Area(const ValVec3* a, const ValVec3* b) {
    ValVec3 c;
    PSVECCrossProduct(a, b, &c);
    return PSVECMag(&c);
}

// Reads a droplet source (normal, origin and two edge vectors sv and tv); a source with 2.5 times its area under 2 is
// a fatal error.
int ReadDroplet(Droplet* droplet, ValueNode* node) {
    if (node) {
        droplet->n = node->GetVec3("n");
        droplet->origin = node->GetVec3("origin");
        droplet->sv = node->GetVec3("sv");
        droplet->tv = node->GetVec3("tv");
        if (2.5f * Area(&droplet->sv, &droplet->tv) < 2.0f) {
            GamePanic("weather: droplet source is too small");
        }
        return 1;
    }
    return 0;
}

// Makes the droplet particle system and reads up to 4 "droplet" sources (source1 to source4) of each car.
void InitializeRainDroplets(void) {
    PartParams pd;
    char key[32];
    pd.type = 0;
    pd.maxParticles = 0x100;
    pd.maxLife = 0.35f;
    pd.spewRate = 1.0f;
    pd.spread.x = 1.65f;
    pd.spread.y = 1.65f;
    pd.spread.z = 1.65f;
    pd.velScale.x = 1.0f;
    pd.velScale.y = 1.0f;
    pd.velScale.z = 1.0f;
    pd.gravity = 1.0f;
    pd.priority = 5;
    pd.sizeConst = 0.035f;
    pd.sizeRamp = 0.035f;
    pd.alphaConst = 1.0f;
    pd.alphaRamp = -1.0f;
    pd.blueConst = 1.0f;
    pd.greenConst = 1.0f;
    pd.redConst = 1.0f;
    gRainDropletParticles = CreateParticleSystem(&pd, "droplets", "rain.tex");
    DropSource* s = gDropSources;
    for (int i = 0; i < GetEfxCarCount(); s++, i++) {
        EfxInfo* node = GetEffectInfo(i);
        s->count = 0;
        if (CheckEffectKeyExists(node, "droplet")) {
            ValueNode* d = FindEffectNode(node, "droplet");
            for (s->count = 0; s->count < 4; s->count++) {
                sprintf(key, "source%d", s->count + 1);
                if (!ReadDroplet(&s->drops[s->count], d->FindChild(key))) {
                    break;
                }
            }
        }
    }
}

// Makes a rain system of 512 times the density (0 to 1) streaks, and the droplet effects (InitializeRainDroplets).
void InitializeRainSystem(f32 density) {
    f32 d = Clamp(density, 0.0f, 1.0f);
    int n = 512.0f * d;
    gRainSystemPtr = new ("rain system") RainSystem(n, 0);
    InitializeRainDroplets();
}

// Clamps density to [0, 1], then creates snow for view 0 with room for floor(512 * density) points.
void InitializeSnowSystem(f32 density) {
    f32 d = Clamp(density, 0.0f, 1.0f);
    int n = 512.0f * d;
    gSnowSystemPtr = new ("snow system") SnowSystem(n, 0);
}

// Weather precip type 1 makes rain and 2 makes snow.
void InitPrecipitation(WeatherDef* config) {
    switch (config->precip) {
    case 1:
        InitializeRainSystem(1.0f);
        break;
    case 2:
        InitializeSnowSystem(1.0f);
        break;
    }
}

// Skip a near-zero time step or missing rain particles. Check trucks that pass the body
// visibility test and are at most 7.5 units away after scaling camera distance for the view.
// Reverse the rain streak direction and give it unit length. Use that camera-space direction
// directly with each splash surface's normal after rotating the normal into world space.
// The truck file's normal need not be perpendicular to the surface. Multiply the surface area
// by 2.5 and by the negative dot product of the two directions. Skip results below one.
// Round down and request between one and that many splashes at random points on the surface.
// Add three times the reflected direction to the truck's world velocity. The particle
// system checks space and rate and adds scatter.
void SplashRainOnCars(const EfxEntry* hits, int n) {
    int m;
    int k2;
    Droplet* d;
    if (FAbs(GetPrecipDeltaTime()) <= FLT_EPSILON || !gRainDropletParticles) {
        return;
    }
    f32 maxDist = 56.25f;
    const RainSystem* r = gRainSystemPtr;
    f32 inv = -(1.0f / (f32)sqrt(PSVECDotProduct(&r->vel, &r->vel)));
    ValVec3 dir;
    ScaleVector(&dir, r->vel, inv);
    for (int i = 0; i < n; hits++, i++) {
        DropSource* s = &gDropSources[hits->index];
        if (hits->dist > maxDist || !hits->active || s->count < 1) {
            continue;
        }
        EfxCar* o = hits->car;
        int j = 0;
        if (s->count > 0) for (d = s->drops; j < s->count; d++, j++) {
            ValVec3 nrm;
            MulVecM(&nrm, &d->n, &o->m.rot);
            f32 dot = PSVECDotProduct(&dir, &nrm);
            ValVec3 vel;
            ValVec3 c;
            PSVECCrossProduct(&d->sv, &d->tv, &c);
            int cnt = -dot * (2.5f * PSVECMag(&c));
            if (cnt < 1) {
                continue;
            }
            AddScaledVec3(&vel, dir, nrm, -2.0f * dot);
            AddScaledVec3(&vel, hits->car->vel, vel, 3.0f);
            m = EfxRandomMod(cnt) + 1;
            k2 = 0;
            if (m > 0) for (; k2 < m; k2++) {
                f32 a = EfxRandomFloat(0.0f, 1.0f);
                f32 b = EfxRandomFloat(0.0f, 1.0f);
                ValVec3 p;
                AddScaledVec3(&p, d->origin, d->sv, a);
                AddScaledVec3(&p, p, d->tv, b);
                MulVecM(&p, &p, &o->m.rot);
                AddVec3(&p, p, o->m.pos);
                EmitParticles(gRainDropletParticles, &p, &vel);
            }
        }
    }
}

// Runs but does nothing: skip split screen and find no nodes starting with "mist"
// in any of the single-player course effect tables.
void InitializeMistEffects(void) {
    gMistCount = 0;
    if (GetNumPlayers() > 1) {
        return;
    }
    ValueTable* table;
    for (int i = 0; (table = GetTrackEffectTable(i)) != 0; i++) {
        for (int j = 0; table->GetChild(j); j++) {
            ValueNode* node = table->GetChild(j);
            if (strncmp(node->GetName(), "mist", 4) == 0) {
                gMists[gMistCount] = new ("mist") Mist(node);
                gMistCount++;
            }
        }
    }
}

// Runs but does nothing: the count stays zero, so there are no mist clouds to free.
void FreeMists(void) {
    for (int i = 0; i < gMistCount; i++) {
        delete gMists[i];
    }
    gMistCount = 0;
}

// Runs but does nothing: no mist clouds to scatter or fog densities to reset.
void ResetMists(void) {
    for (int i = 0; i < gMistCount; i++) {
        gMists[i]->Reset();
    }
}

// Runs but does nothing: no mist clouds to move and no mist fog to adjust.
void UpdateMists(void) {
    for (int i = 0; i < gMistCount; i++) {
        gMists[i]->Update();
    }
}

// Runs but does nothing: no mist clouds to draw.
void DrawMists(void) {
    for (int i = 0; i < gMistCount; i++) {
        gMists[i]->Draw();
    }
}

// InitializeSnowSystem sets up the points and both textures for the snow system.
SnowSystem::SnowSystem(int n, int view_index) {
    pts = new ("snowflakes") RVec3[n];
    max = n;
    flakeTex = LoadTextureByName(gSnowTexName, 0);
    quadTex = LoadTextureByName(gSnowQuadTexName, 0);
    view = view_index;
    Reset();
}

// ShutdownPrecip releases both snow textures and the point array here.
SnowSystem::~SnowSystem(void) {
    gxForgetTexture(quadTex);
    quadTex = -1;
    gxForgetTexture(flakeTex);
    flakeTex = -1;
    delete[] pts;
    pts = 0;
}

// Back to defaults (tanHalf 1, near 0.5, far 5, no last camera position, direction or velocity, grav +y, no drift),
// then picks new wobble offsets and fills the volume with flakes.
void SnowSystem::Reset(void) {
    tanHalf = 1.0f;
    near = 0.5f;
    far = 5.0f;
    lastPos.x = 0.0f;
    lastPos.y = 0.0f;
    lastPos.z = 0.0f;
    lastDir.x = 0.0f;
    lastDir.y = 0.0f;
    lastDir.z = 0.0f;
    vel.x = 0.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;
    grav.x = 0.0f;
    grav.y = 1.0f;
    grav.z = 0.0f;
    driftY = 0.0f;
    driftX = 0.0f;
    Wobble();
    Fill();
}

// Moves the flakes with the camera and wind and spawns new ones; after a view cut it refills them.
void SnowSystem::Update(void) {
    ValMatrix cam;
    cam = *GetViewCamera(view);
    Frustum();
    ValVec3 d;
    ValVec3 c;
    ValVec3 g;
    g.x = 0.0f;
    g.y = -1.0f;
    g.z = 0.0f;
    MulVecT(&grav, &g, &cam.rot);
    ScaleVector(&vel, grav, 0.05f);
    if (!DidViewCut(view)) {
        SubtractVec3(&d, lastPos, cam.pos);
        MulTSelf(&cam.rot, &d);
        AddScaledVec3(&vel, vel, d, 0.2f);
        PSVECCrossProduct(&cam.rot.z, &lastDir, &c);
        Move(PSVECDotProduct(&cam.rot.y, &c), &cam, &d);
        Spawn();
        Drift();
    } else {
        Fill();
    }
    lastPos = cam.pos;
    lastDir = cam.rot.z;
}

// Limits a snow grid cell's right or bottom edge to the supplied screen extent.
static inline int ClipGridEdge(s32 limit, int edge) {
    return MinI(limit, edge);
}

// Draws the flakes as streaks, then a 64 pixel tiled overlay of snowquad.tex offset by the drift.
void SnowSystem::Draw(void) {
    if (count < 1) {
        return;
    }
    f32 old = SwapTexLodBias(gSnowTexLodBias);
    BeginTexturedDrawWithMatrix(flakeTex, GetCameraMatrix());
    f32 a = 1.0f / (4.0f * PSVECMag(&vel));
    int i = 255.0f * a;
    i = MaxI(0, i);
    if (BeginPrecipStrip(count, &vel, 0.05f, MinI(i, 0xFF))) {
        for (int j = 0; j < count; j++) {
            AddTriStripQuad(pts[j].x, pts[j].y, pts[j].z);
        }
        EndTriStripSprites();
    }
    EndTexturedDraw();
    SwapTexLodBias(old);
    BeginWeatherDraw(quadTex);
    for (int gx = 0; gx < gScreenWidth / 64 + 1; gx++) {
        for (int gy = 0; gy < gScreenHeight / 64 + 1; gy++) {
            int y1 = (gy + 1) * 64;
            DrawTexturedScreenRect(gx * 64, gy * 64, ClipGridEdge(gScreenWidth, (gx + 1) * 64),
                                   ClipGridEdge(gScreenHeight, y1), driftX + (gx * 7) / 3.0f, driftY + (gy * 7) / 5.0f,
                                   (1.0f + driftX) + (gx * 7) / 3.0f, (1.0f + driftY) + (gy * 7) / 5.0f, 0x6EFFFFFF);
        }
    }
    EndWeatherDraw();
}

// Fills eight wobble vectors with separate random values from -0.1 to 0.1 for each component.
void SnowSystem::Wobble(void) {
    for (int i = 0; i < 8; i++) {
        wob[i].Set(GetRandomFloatInRange(0, -0.1f, 0.1f), GetRandomFloatInRange(0, -0.1f, 0.1f),
                   GetRandomFloatInRange(0, -0.1f, 0.1f));
    }
}

// Refits the volume to the view: tanHalf = tan(fov / 2), near = 0.3f + the view's near plane, and far the larger root
// of a quadratic in the view's near and far planes and its width. SnowSystem::Update calls it each frame.
void SnowSystem::Frustum(void) {
    f32 half = 0.5f * GetViewFov(view);
    f32 n = GetViewNearPlane(view);
    f32 f = GetViewFarPlane(view);
    s32 x, y, w, h;
    GetViewRect(&x, &y, &w, &h, view);
    f32 t = tan(half);
    tanHalf = t;
    f32 k = 0.1f * 0.05f;
    f32 s = f + n;
    f32 b = -0.1f * s - 2.0f * f * n;
    f32 c = n * (f * k) - 0.05f * (w * (4.0f * n)) * (f - n) / (2.0f * t);
    near = 0.3f + n;
    far = (-b + (f32)sqrt(Sq(b) - 4.0f * s * c)) / (2.0f * s);
}

// Picks a new random overlay drift in -1.5 to 1.5.
void SnowSystem::Drift(void) {
    if (FAbs(GetPrecipDeltaTime()) <= FLT_EPSILON) {
        return;
    }
    driftX = EfxRandomFloat(-1.5f, 1.5f);
    driftY = EfxRandomFloat(-1.5f, 1.5f);
}

// Moves every flake by the wind, gravity, wobble and the camera's motion, and drops the ones that leave the frustum
// or the near and far range.
void SnowSystem::Move(f32 turn, const ValMatrix* cam, const ValVec3* d) {
    f32 tx = tanHalf / GetWidescreenScale();
    f32 ty = tanHalf;
    f32 dt = GetPrecipDeltaTime();
    ValVec3 wind;
    GetWindVelocity(&wind);
    wind.x = wind.x * (0.1f * dt);
    wind.y = wind.y * (0.1f * dt);
    wind.z = wind.z * (0.1f * dt);
    wind.y -= 1.2f * dt;
    MulVecT(&wind, &wind, &cam->rot);
    wind.x = wind.x + d->x / 4.0f;
    wind.y = wind.y + d->y / 4.0f;
    wind.z = wind.z + d->z / 4.0f;
    RVec3* out = pts;
    for (int i = 0; i < count; i++) {
        RVec3* p = &pts[i];
        ValVec3* w = &wob[i % 8];
        ValVec3 v;
        AddVec3(&v, *p, wind);
        v.AddScaled(*w, dt);
        v.x += turn * v.z;
        if (v.z > near && v.z < far && Sq(v.x) < Sq(v.z * tx) && Sq(v.y) < Sq(v.z * ty)) {
            *out = v;
            out++;
        }
    }
    count = out - pts;
}

// Copies one snow point into the next array slot and increments the point count.
void SnowSystem::Add(const ValVec3* p) {
    pts[count] = *p;
    count++;
}

// Fills the volume with randomly placed flakes between near and far.
void SnowSystem::Fill(void) {
    count = 0;
    while (count < max) {
        f32 z = EfxRandomFloat(near, far);
        f32 r = tanHalf * z;
        f32 x = EfxRandomFloat(-r, r);
        ValVec3 p;
        p.Set(x, EfxRandomFloat(-r, r), z);
        Add(&p);
    }
}

// Tops the flakes up to max: each at a random depth fraction r from near to far, at a random spot in view shifted along
// grav by 0.5 - 0.5r.
void SnowSystem::Spawn(void) {
    f32 asp = GetWidescreenScale();
    f32 ty = tanHalf;
    f32 tx = ty / asp;
    while (count < max) {
        f32 r = EfxRandomFloat(0.0f, 1.0f);
        f32 k = 0.5f - 0.5f * r;
        V2C g;
        g.Set(grav.x * k, grav.y * k);
        f32 ax = 1.0f - AbsFloat(g.x);
        f32 ay = 1.0f - AbsFloat(g.y);
        f32 rx = EfxRandomFloat(-ax, ax);
        f32 ry = EfxRandomFloat(-ay, ay);
        f32 z = Lerp(near, far, r);
        ValVec3 p;
        p.Set(tx * z * (g.x + rx), ty * z * (g.y + ry), z);
        Add(&p);
    }
}

// Allocates n points, loads the rain texture and stores the view index before calling Reset.
RainSystem::RainSystem(int n, int view_index) {
    pts = new ("raindrops") RVec3[n];
    max = n;
    tex = LoadTextureByName(gRainTexName, 0);
    view = view_index;
    Reset();
}

// Releases the rain texture and deletes the array of rain points.
RainSystem::~RainSystem(void) {
    gxForgetTexture(tex);
    delete[] pts;
}

// Back to defaults: tanHalf 1, near 0.5, far 5, lastPos zero and dir (0, 1, 0); then refills the volume with Fill.
void RainSystem::Reset(void) {
    tanHalf = 1.0f;
    near = 0.5f;
    far = 5.0f;
    lastPos.x = 0.0f;
    lastPos.y = 0.0f;
    lastPos.z = 0.0f;
    dir.x = 0.0f;
    dir.y = 1.0f;
    dir.z = 0.0f;
    Fill();
}

// Each frame: refits the frustum and sets dir to world +y in camera space; unless the view cut, vel becomes dir minus
// 1.5 times the last camera position in camera space, scaled to length 0.25, and the streaks move and respawn; after
// a cut vel is dir / 4 and the volume refills. Keeps the camera position for the next frame.
void RainSystem::Update(void) {
    const ValMatrix* cam = GetViewCamera(view);
    Frustum();
    ValVec3 d;
    ValVec3 g;
    g.x = 0.0f;
    g.y = 1.0f;
    g.z = 0.0f;
    MulVecT(&dir, &g, &cam->rot);
    if (!DidViewCut(view)) {
        InverseTransformPoint(&d, lastPos, cam);
        AddScaledVec3(&vel, dir, d, -1.5f);
        f32 inv = 1.0f / (f32)sqrt(PSVECDotProduct(&vel, &vel));
        vel.x = vel.x * (0.25f * inv);
        vel.y = vel.y * (0.25f * inv);
        vel.z = vel.z * (0.25f * inv);
        Move(&d);
        Spawn();
    } else {
        vel.x = dir.x / 4.0f;
        vel.y = dir.y / 4.0f;
        vel.z = dir.z / 4.0f;
        Fill();
    }
    lastPos = cam->pos;
}

// Draws the count points as tri strip quads of tex shaped by vel (BeginPrecipStrip with 0.015 and alpha 0xFF).
// Draws nothing when count is under 1. gRainTexLodBias goes to SwapTexLodBias, which ignores it.
void RainSystem::Draw(void) {
    if (count < 1) {
        return;
    }
    f32 old = SwapTexLodBias(gRainTexLodBias);
    BeginTexturedDrawWithMatrix(tex, GetCameraMatrix());
    if (BeginPrecipStrip(count, &vel, 0.015f, 0xFF)) {
        for (int i = 0; i < count; i++) {
            AddTriStripQuad(pts[i].x, pts[i].y, pts[i].z);
        }
        EndTriStripSprites();
    }
    EndTexturedDraw();
    SwapTexLodBias(old);
}

// Refits the volume to the view like SnowSystem::Frustum but with other constants: tanHalf = tan(fov / 2), near =
// 1.0f + the view's near plane, far from a quadratic in the view's near and far planes and its width.
void RainSystem::Frustum(void) {
    f32 half = 0.5f * GetViewFov(view);
    f32 n = GetViewNearPlane(view);
    f32 f = GetViewFarPlane(view);
    s32 x, y, w, h;
    GetViewRect(&x, &y, &w, &h, view);
    f32 t = tan(half);
    tanHalf = t;
    f32 s = f + n;
    f32 b = -0.5f * s - 2.0f * f * n;
    f32 c = n * (f / 8.0f) - 0.015f * (w * (4.0f * n)) * (f - n) / (2.0f * t);
    near = 1.0f + n;
    far = (-b + (f32)sqrt(Sq(b) - 4.0f * s * c)) / (2.0f * s);
}

// Moves each point by d plus dir times -10 times the frame time and keeps only those with z between near and far and x
// and y inside the view at that depth plus a 0.25 margin; pts is packed and count set to the number kept.
void RainSystem::Move(const ValVec3* d) {
    f32 tx = tanHalf / GetWidescreenScale();
    f32 ty = tanHalf;
    f32 k = -10.0f * GetPrecipDeltaTime();
    ValVec3 m;
    AddScaledVec3(&m, *d, dir, k);
    RVec3* out = pts;
    for (int i = 0; i < count; i++) {
        RVec3* p = &pts[i];
        ValVec3 v;
        AddVec3(&v, *p, m);
        if (v.z > near && v.z < far && Sq(v.x) < Sq(0.25f + v.z * tx) &&
            Sq(v.y) < Sq(0.25f + v.z * ty)) {
            *out = v;
            out++;
        }
    }
    count = out - pts;
}

// Copies one rain point into the next array slot and increments the point count.
void RainSystem::Add(const ValVec3* p) {
    pts[count] = *p;
    count++;
}

// Restarts the volume: count 0, then adds max points at a random z between near and far, each at a random x and y
// within tanHalf * z of the centre.
void RainSystem::Fill(void) {
    count = 0;
    while (count < max) {
        f32 z = EfxRandomFloat(near, far);
        f32 r = tanHalf * z;
        f32 x = EfxRandomFloat(-r, r);
        ValVec3 p;
        p.Set(x, EfxRandomFloat(-r, r), z);
        Add(&p);
    }
}

// Tops the streaks up to max. Unless vel.z is under -0.01, each goes at a random depth fraction r from near to far, at
// a random spot in view shifted along dir by 0.5 - 0.5r; otherwise the depth leans toward near (more as -vel.z grows)
// and the spot is anywhere in view at that depth.
void RainSystem::Spawn(void) {
    f32 asp = GetWidescreenScale();
    f32 ty = tanHalf;
    f32 tx = ty / asp;
    if (vel.z >= -0.01f) {
        while (count < max) {
            f32 r = EfxRandomFloat(0.0f, 1.0f);
            f32 k = 0.5f - 0.5f * r;
            V2C g;
            g.Set(dir.x * k, dir.y * k);
            f32 ax = 1.0f - AbsFloat(g.x);
            f32 ay = 1.0f - AbsFloat(g.y);
            f32 rx = EfxRandomFloat(-ax, ax);
            f32 ry = EfxRandomFloat(-ay, ay);
            f32 z = Lerp(near, far, r);
            ValVec3 p;
            p.Set(tx * z * (g.x + rx), ty * z * (g.y + ry), z);
            Add(&p);
        }
    } else {
        while (count < max) {
            f32 r = EfxRandomFloat(0.0f, 1.0f);
            f32 z = Lerp(near, far, -vel.z * (Sq(r) - r) + r);
            f32 a = EfxRandomFloat(-z, z);
            f32 b = EfxRandomFloat(-z, z);
            ValVec3 p;
            p.Set(tx * a, ty * b, z);
            Add(&p);
        }
    }
}

// No shipped mist node selects this code. It would truncate and clamp RGB components to bytes and set alpha to 255.
static inline u32 MistColorV(const ValVec3& c) { return ARGB(0xFF, Alpha(c.x), Alpha(c.y), Alpha(c.z)); }

// Unused: reads a mist node: "max" points, "size", "center", "rad", "hit", "v", "density", "texture" and "color"
// (each channel clamped to 0-255, alpha 0xFF), sets pointScale to log2(0.5 / size) (it goes to SwapTexLodBias, which
// ignores it), and snaps center to the ground or panics.
Mist::Mist(ValueNode* node) {
    count = node->GetIntValue("max");
    pts = new ("mist pts") RVec3[count];
    size = node->GetFloat("size");
    center = node->GetVec3("center");
    rad = node->GetFloat("rad");
    hit = node->GetFloat("hit");
    v = node->GetVec3("v");
    tex = LoadTextureByName(node->GetValue("texture"), 0);
    pointScale = log2(0.5f / size);
    color = MistColorV(node->GetVec3("color"));
    density = node->GetFloat("density");
    if (!SnapToGround(&center)) {
        GamePanic("weather: terrain lookup failed for '%s'", node->GetName());
    }
}

// Unused because no US effect table registers a mist. Releases the texture and deletes the point array.
Mist::~Mist(void) {
    gxForgetTexture(tex);
    delete[] pts;
}

// Unused: scatters points around center by up to 0.7 times rad in x and z and from zero to hit in y.
// Clears fog density even if there are no points.
void Mist::Reset(void) {
    for (int i = 0; i < count; i++) {
        pts[i].Set(center.x + EfxRandomFloat(0.7f * -rad, 0.7f * rad), center.y + EfxRandomFloat(0.0f, hit),
                   center.z + EfxRandomFloat(0.7f * -rad, 0.7f * rad));
    }
    fogDensity = 0.0f;
}

// Unused: while camera 0 is farther than rad from center: moves the points inside at v (per second) and puts the ones
// that left back on the upwind edge at a random height up to hit, with no fog; inside, the fog density is density
// times 1 - distance / rad. Sets the fog colour when the fog turns on or off, then the fog range (0.5 to 50).
void Mist::Update(void) {
    f32 d2 = PSVECSquareDistance(&GetViewCamera(0)->pos, &center);
    f32 a;
    if (d2 > Sq(rad)) {
        f32 dt = GetPrecipDeltaTime();
        ValPoint back;
        ValVec3 dv;
        dv.x = v.x * dt;
        dv.y = v.y * dt;
        dv.z = v.z * dt;
        back.x = v.x;
        back.y = v.z;
        f32 k = -rad * (1.0f / (f32)sqrt(Len2(back.x, back.y)));
        ScaleVector2f(&back, &back, k);
        ValPoint side = back;
        Perpendicular(&side);
        for (int i = 0; i < count; i++) {
            RVec3* p = &pts[i];
            if (PSVECSquareDistance(p, &center) < rad * rad) {
                AddVec3(p, *p, dv);
            } else {
                f32 r = EfxRandomFloat(-0.75f, 0.75f);
                f32 s = 1.0f - Sq(r);
                p->Set(center.x + side.x * r + back.x * s, center.y + EfxRandomFloat(0.0f, hit),
                       center.z + side.y * r + back.y * s);
            }
        }
        a = 0.0f;
    } else {
        a = density * (1.0f - (f32)sqrt(d2) / rad);
    }
    bool off = FAbs(a) <= FLT_EPSILON;
    if (off != (FAbs(fogDensity) <= FLT_EPSILON)) {
        SetFogColor(color);
    }
    StoreAndSetFogRange(0.5f, 50.0f, a);
    fogDensity = a;
}

// Unused: draws the points as billboards (0.5 * size) with an alpha of 2.55 per unit the camera is beyond half of rad
// from the center (up to 255), each fading out toward rad from the center; always clears the GX fog range after.
void Mist::Draw(void) {
    int a = Alpha(0.01f * (255.0f * (PSVECDistance(&GetCameraMatrix()->pos, &center) - 0.5f * rad)));
    if (a > 0) {
        f32 old = SwapTexLodBias(pointScale);
        BeginTexturedDrawWorld(tex);
        if (BeginBillboards(count)) {
            f32 k = a / Sq(rad);
            for (int i = 0; i < count; i++) {
                RVec3* p = &pts[i];
                int b = (int)(a - k * PSVECSquareDistance(p, &center));
                b = MaxI(b, 0);
                f32 s = 0.5f * size;
                f32 x = p->x;
                f32 y = p->y;
                f32 z = p->z;
                DrawBillboardQuad(MinI(b, a) << 24 | 0xFFFFFF, i, s, x, y, z);
            }
            EndBillboards();
        }
        EndTexturedDraw();
        SwapTexLodBias(old);
    }
    ClearGxFogRange();
}
