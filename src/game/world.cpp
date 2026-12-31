// World: the drawing half of a race (physics.cpp runs the race), and the source of views and wind. Once per race
// gameloop_begin calls BeginWorld, which copies the RaceSetup, starts race systems (race rules (amaster.cpp), AI,
// effects and more), loads the track, walls and trees, makes the race objects (5 loose wheels, a CarModel per truck, 12
// loose panels, 64 scenery chunks) and finishes physics init; EndWorld frees it. Each frame (race or replay)
// UpdateWorld takes the newest physics state packet as gWorld, copies each view's camera (1, or one per split-screen
// player) and steps animated objects, each truck's place and state, effects, physics events, wind, track sounds and
// world objects. On a new packet serial (physics restarted the race or began the post-race) ResetWorldState first
// resets effects and more, and calls gWorldCallback = OnWorldResetOverlays (set by gameloop_begin), which clears the
// race overlays. DrawWorld draws each view; from 4 s after the race is done (IsArenaOver), only view 0, full screen.
// Mirror mode (race option flag 2: hard_difficulty, difficulty.val) flips the cameras' right axis, so the picture is
// mirrored, not the track; playcar.cpp flips steering and roll. No saving here ("ghost save" only names a loading-bar
// step; EndRaceResults only frees). To the world, unpausing a replay only sets lbl_8055EB08 (never read). Dead in the
// US: the 9 On... hooks listed at BeginWorld (empty), UpdateRaceAi (empty: physics drives the AI, aicar.cpp),
// gSkipWorldLifecycleHooks (only 0), the view mode (stays 0: no default or controls screen binds "mirror_control",
// event 3's button), the flags marked "never read", terrain chunks (count = 0 in all 8 terchunk.val), track animations
// (no "animation" objects), cloth (no fabric anchor), track.grf (none ships), car types but P and Q (player, AI),
// and the 64 scenery chunks (never placed: no US solid has an event id above 0, so soevent.cpp spawns none).
#include "game/cenvmap.h"
#include "game/shadowvol.h"
#include "game/camproj.h"
#include "game/graf.h"
#include "game/raceopts.h"
#include "game/arenabnd.h"
#include "game/sound.h"
#include "game/groundvis.h"
#include "game/idealline.h"
#include "game/stub16.h"
#include "game/recordmgr.h"
#include "game/vec3_inl.h"
#include "game/glare.h"
#include "game/drivmod.h"
#include "game/boats.h"
#include "game/fabric.h"

struct RaceOpts;

struct RaceSetup;
#include "game/event.h"
#include "game/terrpick.h"
#include "game/drsurf.h"
#include "game/amaster.h"
#include "game/texture.h"
#include "game/aidriver.h"
#include "game/physics.h"
#include "game/efxman.h"

#include "game/carrival.h"
#include "game/swlmap.h"
#include "game/water.h"
#include "game/difficulty.h"
#include "game/tunedash.h"
#include "game/mem.h"
#include "game/vidsetup.h"
#include "game/matrixutil.h"
#include <stdio.h>

#include <string.h>
#include "game/common.h"
#include "game/raceload.h"
#include "game/precip.h"
#include "game/carinfo.h"
#include "game/ground.h"
#include "game/v2.h"
#include "game/trackobj.h"
#include "game/mrender.h"
#include "game/res.h"
#include "game/cammgr.h"
#include "game/driver.h"
#include "game/random.h"
#include "game/sysupdate.h"
#include "game/cmdline.h"
#include "game/file.h"
#include "game/kernel.h"
#include "game/loadtimer.h"
#include "game/homebtn.h"
#include "game/heightfld.h"
#include "game/world.h"
#include "game/model.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sunelev.h"
#include "game/halfblack.h"
#include <math.h>
#include <stddef.h>
#include "game/carmodel.h"
#include "game/racer.h"
#include "game/shapes.h"
#include "game/animobj.h"
#include "game/raceprog.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"

#include "game/worldstate.h"
#include "game/cartypes.h"

// The part of a view kept between frames (0x38).
struct ViewState {
    // Does nothing; the gViewCameras views are built with it.
    ViewState(void) {}
    // The view's camera frame, copied from the world view each UpdateWorld; draws and env maps use it.
    ValMatrix cam;  // offset 0x0
    // The view's flags: 1 draws car bodies, 2 the x-ray suspension (never set); 0x10, or 0x20 changing, is a cut.
    u32 flags;   // offset 0x30
    // flags as of the update before; DidViewCut compares flag 0x20 with it.
    u32 prev;    // offset 0x34
};

struct StartOpts {
    // The race's car count; BeginPhysicsInit stores it as the physics "seed", read back as the car count.
    s32 car_count;
};

struct CarTypeMap {
    // Phob kind for the car: 'PCAR', 'ACAR', 'NCAR' or 'TRLR'; 0 ends gCarTypeMaps.
    s32 tag;
    // CarDef type it maps (P, Q, R, T); only P and Q occur. S has no entry: an S def would panic.
    s32 type;
    s32 size;  // of the start message
};

CarTypeMap* FindCarTypeMap(int type);

#include "game/wheelmod.h"

#include "game/animpoint.h"
#include "game/treehit.h"
#include "game/smoke.h"
#include "game/splitscr.h"
#include "game/stub15.h"
#include "game/stubs.h"
#include "game/sunflare.h"
#include "game/terchunk.h"
#include "game/trackgrf.h"
#include "game/trackmap.h"
#include "game/version.h"

// Unit-local (port ODR: other units define a different WheelSlot).
namespace {
struct WheelSlot {
    // 'WHLP': a loose wheel in gPhobTypes.
    s32 tag;   // offset 0x0
    // sizeof(WheelSlot), 0x28.
    s32 size;  // offset 0x4
    // 60 (pounds, as RigidBody::Init takes it).
    f32 body_mass;
    // X moment 90; the wheel spins about x.
    f32 ix;
    // Y moment 15.
    f32 iy;
    // Z moment 15.
    f32 iz;
    // 18 inches; SpawnLooseWheel replaces it with the car wheel's radius.
    f32 radius;
    // 500 lbf per inch, times stiffness_scale squared.
    f32 stiffness;
    // 0.6.
    f32 stiffness_scale;
    // 0.8, the sphere's skin.
    f32 skin;
};
}  // namespace

struct WobHeader {
    // 'Panl': a panel volume in gPhobTypes.
    s32 tag;   // offset 0x0
    // sizeof(WobHeader), 8.
    s32 size;  // offset 0x4
};

struct MutSlot {
    // 'MUTP': a mutable phob in gPhobTypes.
    s32 tag;   // offset 0x0
    // sizeof(MutSlot), 0x18.
    s32 size;  // offset 0x4
    // 100 (pounds).
    f32 body_mass;
    // X moment 1000, like iy and iz.
    f32 ix;
    // Y moment 1000.
    f32 iy;
    // Z moment 1000.
    f32 iz;
};

// The track walls are shapes.h's BoxShape (wall form).



StatePacket* gWorld;  // the world being run
u8 lbl_8055EB08;  // written, never read
s32 gLastWorldSerial;
u8 gWorldRunning;  // written, never read
u8 gSkipWorldLifecycleHooks;  // only ever 0
u8 gWorldActive;  // written, never read
f32 gWorldFrameTime;  // frame time
f32 gLastWorldTime;  // last world time
s32 gWorldFrameNumber;  // DrawWorld's frame count; never read
u8 gWorldUpdated;  // written, never read
void (*gWorldCallback)(void);
f32 gWorldUpdateTime;  // UpdateWorld's time in ms; never read
s32 gViewCount;  // views
s32 gWorldPlayerCount;  // players
s32 gWorldObjectCount;  // world objects
s32 gAnimObjectCount;  // animated objects
WObj** gWorldObjects;
AnimObj** gWorldAnimObjects;

s32 gLastViewButtonEventCounts[kWorldViewSlots];
s32 gWorldViewModes[kWorldViewSlots];
ViewState gViewCameras[kWorldViewSlots];
RaceSetup gWorldRaceSetup;
f32 gWind[4];  // wind direction and strength
char gCreateCarTimerLabel[0x40];

s32 gRaceState = 4;
s32 gDrawnViewIndex = -1;  // the view being drawn
s32 gRaceWallModel = -1;

void WorldBeginCommon(RaceSetup* setup);
void WorldEndCommon(RaceSetup* setup);
void ReflectWaterForDrawnView(void);
void DrawWorldView(void);
void InitRandomWind(void);
void UpdateWind(void);
void ResetWorldState(void);
void CreateWheelAnim(void);
void AddPanelAnimPoint(void);
void CreateMutableWob(void);
void CreateRaceCars(const RaceSetup* setup);
void CreateRaceObjects(RaceSetup* setup);
void DrawRaceWall(void);
void LoadRaceWalls(RaceSetup* setup);
void UnloadRaceWallModel(void);
void DrawWorldObjects(void);
f32 GetViewGlarePower(int view);

// Sets the sound player count and clears the sound player ids; then each player car entry gives its car number to the
// sound player id of its player number (flags & 3).
void AssignPlayerCarIndices(RaceSetup* setup) {
    int n = GetNumPlayers();
    int i;
    SetSoundPlayerCount(n);
    for (i = 0; i < n; i++) {
        SetSoundPlayerId(i, -1);
    }
    RaceCars* race_cars = &setup->cars;
    CarDef* d = race_cars->defs;
    int j;
    for (j = 0; j < race_cars->count; d++, j++) {
        if (d->type == kCarPlayer) {
            SetSoundPlayerId(d->flags & 3, j);
        }
    }
}

// Sets the sound player count to 0; WorldEndCommon calls it.
void ClearWorldSoundPlayers(void) { SetSoundPlayerCount(0); }

// Builds the race world for setup, in order: sound player ids, "race.res", fresh state, difficulty, env maps, car
// manager, results, physics init, effects, camera projection, race rules, AI, track objects, track, walls, trees,
// race objects (cars too), effects, end of physics init, gauges, render batches, chunks.
void WorldBeginCommon(RaceSetup* setup) {
    s32 t0;
    StartOpts o;
    AssignPlayerCarIndices(setup);
    t0 = GetMilliseconds();
    WaitForResourceSet("race.res");
    memcpy(&gWorldRaceSetup, setup, sizeof(RaceSetup));
    gWorldActive = 1;
    gWorldPlayerCount = GetNumPlayers();
    gViewCount = -1;
    LoadTimerMark("foo", 500.0f);
    InitTuneDash();
    KeepSystemAlive();
    gLastWorldSerial = -1;
    gWorld = 0;
    gWorldFrameNumber = 0;
    gWorldUpdated = 0;
    memset(gLastViewButtonEventCounts, 0, sizeof(gLastViewButtonEventCounts));
    for (int i = 0; i < kWorldViewSlots; i++) {
        gWorldViewModes[i] = 0;
    }
    InitRandomWind();
    gWorldRunning = 1;
    KeepSystemAlive();
    ResetCameraProjection();
    gWorldObjects = new ("world:objects[]") WObj*[720];
    gWorldAnimObjects = new ("world:wobjects[]") AnimObj*[720];
    gAnimObjectCount = 0;
    gWorldObjectCount = 0;
    lbl_8055EB08 = 1;
    LoadTimerMark("bar", 200.0f);
    ClearEventHandlers();
    memset(&o, 0, sizeof(o));
    o.car_count = setup->cars.count;
    KeepSystemAlive();
    InitializeDifficulty();
    LoadEnvironmentMaps(2);
    InitWheelMods();
    InitializeCarManager();
    BeginRaceResults(setup);
    KeepSystemAlive();
    BeginPhysicsInit(&setup->opts, setup->track, &o.car_count);
    // Set up effects and AI, load the track and race objects, then finish physics setup
    if (!gSkipWorldLifecycleHooks) {
        OnWorldSetup(setup);
    }
    BeginHeightDeforms();
    InitEfxSystems(setup);
    InitFabricManagers();
    InitRaceCameraProjection(&setup->opts.event);
    SetWorldClearColor();
    DriverModelBegin();
    WaitForTrackResources();
    InitializeArenaMaster(setup);
    BeginRacingLines();
    InitRaceAi(setup);
    InitTrackObjects(setup);
    OnWorldBegin(setup);
    LoadTimerMark("load track", 500.0f);
    HeightfieldBegin(0);
    LoadTrackGrafForRace(setup);
    LoadEventTable(GetEvent(setup->opts.event));
    KeepSystemAlive();
    EnsureTrackObjectsLoaded(setup);
    LoadRaceWalls(setup);
    LoadTrackTrees();
    CreateRaceObjects(setup);
    KeepSystemAlive();
    LoadAllEffects(setup);
    KeepSystemAlive();
    FinishPhysicsInit();
    KeepSystemAlive();
    AssignRivalCars();
    LoadTrackObjectVolumes();
    KeepSystemAlive();
    InitAllDashboardGauges();
    OnDashboardGaugesInitialized();
    KeepSystemAlive();
    LoadTimerMark("Textures", 1000.0f);
    InitWorldRenderBatches();
    KeepSystemAlive();
    InitTerrainChunks();
    KeepSystemAlive();
    LoadTimerEnd("-WorldBeginCommon", 1);
    fn_8000D878();
    VidInitGlare(1);
    fn_802C8218(0);
    TerrainPickBegin();
    KeepSystemAlive();
    DebugPrint("WorldBeginCommon: %d msec", GetMilliseconds() - t0);
    SetUIActive(1);
    KeepSystemAlive();
}

// Clears the already zero skip flag and runs WorldBeginCommon. The 9 On... hooks the world calls are all empty:
// OnWorldSetup, OnWorldBegin, OnWorldUpdate, OnWorldEnd, OnWorldTeardown, OnDashboardGaugesInitialized,
// OnDrawWorldFocus, OnEnvMapAfterTrackDraw and OnTrackMapFrame. ResetWorldState's gWorldCallback is not one of them.
void BeginWorld(RaceSetup* setup) {
    gSkipWorldLifecycleHooks = 0;
    WorldBeginCommon(setup);
}

// Tears down the race world: the UI, terrain pick, glare and physics, then the effects, AI, walls, track objects, race
// rules and world objects, race results, cars, env maps and track graphics, then the physics systems, difficulty, event
// state, camera projection, height deforms, arena bounds and the tune dash.
void WorldEndCommon(RaceSetup* setup) {
    int i;
    SetUIActive(0);
    ClearWorldSoundPlayers();
    TerrainPickEnd();
    FreeTerChunks();
    VidClearGlare();
    LoadTimerBegin("WorldEndCommon", 1, 1, 8500.0f);
    ReleaseTrackGrafLists();
    LoadTimerMark("PhysicsStop", 100.0f);
    EndPhysics();
    LoadTimerMark("EfxEnd", 100.0f);
    FreeAllEfx();
    FreeAIRaceData();
    OnWorldEnd();
    FreeFabricManagers();
    UnloadRaceWallModel();
    ShutdownTrackObjects();
    ShutdownArenaMaster();
    // Delete the world objects individually, then free both pointer arrays and clear the active world state.
    for (i = 0; i < gWorldObjectCount; i++) {
        delete gWorldObjects[i];
    }
    delete[] gWorldObjects;
    gWorldObjects = 0;
    LoadTimerMark("del wobject", 100.0f);
    delete[] gWorldAnimObjects;
    gWorldAnimObjects = 0;
    HeightfieldEnd();
    gAnimObjectCount = 0;
    gWorldObjectCount = 0;
    gWorldUpdated = 0;
    gWorld = 0;
    gWorldActive = 0;
    gWorldPlayerCount = 0;
    LoadTimerMark("ghost save", 100.0f);
    EndRaceResults();
    FreeCarInfo();
    ResetSkyAndFog();
    DriverModelEnd();
    FreeWheelMods();
    FreeEnvMaps();
    ClearTextureRemaps();
    UnloadTrackGrafForRace();
    ShutdownEfxSystems();
    // The skip flag bypasses only OnWorldTeardown here. Racing lines and physics still shut down.
    if (!gSkipWorldLifecycleHooks) {
        OnWorldTeardown(setup);
    }
    EndRacingLines();
    LoadTimerMark("+physics end", 100.0f);
    ShutdownPhysics();
    FreeDifficulty();
    LoadTimerMark("PhysicsEnd", 500.0f);
    EventEndWorld();
    CamProjectionEnd();
    EndHeightDeforms();
    gWorldRunning = 0;
    FreeArenaBounds();
    FreeTuneDash();
    fn_802E3D00();
    fn_8000D878();
}

// Runs WorldEndCommon; gameloop_end calls it.
void EndWorld(RaceSetup* setup) { WorldEndCommon(setup); }

// View i's mode, always 0 in the US (see top): LoadAllEffects reads view 0's, and the event 3 toggle never runs.
s32 GetWorldViewMode(int i) { return gWorldViewModes[i]; }

// Sets view i's mode; RunReplay sets view 0 to 0. DispatchWorldPlayerButtonEvents would set 0 or 3 on event 3 (none).
void SetWorldViewMode(int i, s32 v) { gWorldViewModes[i] = v; }

// The world clock (gWorld->time); 47 calls in 21 files.
f32 GetWorldTime(void) { return gWorld->time; }

// This frame's world time step; 43 calls in 19 files.
f32 GetWorldFrameTime(void) { return gWorldFrameTime; }

// Always -1, so CarModel::DrawDashboardOverlay never draws its overlay quad.
s32 GetDashboardOverlayTexture(void) { return -1; }

// The world state packet; 5 callers in graf.cpp, precip.cpp (2), racing.cpp and tutorial.cpp.
StatePacket* GetWorld(void) { return gWorld; }

// The world's race progress (time and laps); 11 calls in 10 files.
RaceProgress* GetRaceProgress(void) { return &gWorld->progress; }

// Takes the newest physics state packet as gWorld (frame time clamped to 0..0.5 s), copies each view's pose and
// flags into gViewCameras (x row negated under race option flag 2), resets the world state on a new serial, then
// updates objects, each car's place and state, effects, events, wind, track sounds, terrain (none) and AI (empty).
void UpdateWorld(void) {
    StatePacket* w;
    s64 start;
    int i;
    start = GetMicroseconds();
    w = PhysicsGetStatePacked();
    f64 dt = Clamp(w->time - gLastWorldTime, -0.5f, 0.5f);
    gWorldFrameTime = MaxF(dt, 0.0f);
    gLastWorldTime = w->time;
    gWorld = w;
    if (gViewCount != w->numViews) {
        VidInitGlare(w->numViews);
        gViewCount = w->numViews;
    }
    gWorldUpdated = 1;
    for (i = 0; i < gViewCount; i++) {
        CamView& v = gWorld->views[i];
        if (GetWorldRaceOpts()->flags & 2) {
            ScaleVector(&v.pose.rot.x, v.pose.rot.x, -1.0f);
        }
        gViewCameras[i].cam = v.pose;
        gViewCameras[i].prev = gViewCameras[i].flags;
        gViewCameras[i].flags = v.flags;
    }
    if (gLastWorldSerial != gWorld->serial) {
        gLastWorldSerial = gWorld->serial;
        ResetWorldState();
    }
    for (i = 0; i < gAnimObjectCount; i++) {
        gWorldAnimObjects[i]->Update(w->phobs);
    }
    for (i = 0; i < GetRealCarSlotCount(); i++) {
        SetCarParamsAndOrder(i, &gWorld->racers[i]);
    }
    FormatRaceTimes();
    EfxResetParticleTime();
    UpdateAllEfx();
    UpdateTrackModels();
    DispatchEventQueue(&w->msgs);
    DispatchEventQueue(&w->events);
    UpdateWind();
    UpdateTrackAnimsAndSounds();
    UpdateManualFabric();
    for (i = 0; i < gWorldObjectCount; i++) {
        gWorldObjects[i]->Update();
    }
    if (gViewCount == 1) {
        RequestTerChunkPrefetch(&CarAt(GetViewCar(0))->frame.pos);
    }
    UpdateTerrainChunkStreaming();
    UpdateRaceAi();
    OnWorldUpdate();
    gWorldUpdateTime = (s32)(GetMicroseconds() - start) / 1000.0f;
}

// Draws each world object, then the effect systems and the track objects.
void DrawWorldObjects(void) {
    int i;
    for (i = 0; i < gWorldObjectCount; i++) {
        gWorldObjects[i]->Draw();
    }
    DrawEfxSystems(0);
    DrawTrackObjects();
}

// Counts the frame and draws the world: weather fog, the swl map and env maps, each view's water reflection, then each
// view (DrawWorldView; texture cache only with 1 or 2 views). With several views it adds the split-screen overlay until
// the arena is over, with one the sun, flares, weather and glare; then turns fog off, updates particles and calls cb.
void DrawWorld(int unused, void (*cb)(void)) {
    int i;
    GetMicroseconds();
    gWorldFrameNumber++;
    ApplyWeatherFog();
    RenderSwlMap();
    UpdateEnvMaps(&gViewCameras[0].cam, &CarAt(GetViewCar(0))->frame.pos, gViewCount == 1);
    OnTrackMapFrame();
    SetWorldClearColor();
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    SetTextureCacheEnabled(gViewCount <= 2);
    for (i = 0; i < gViewCount; i++) {
        gDrawnViewIndex = i;
        ReflectWaterForDrawnView();
    }
    for (i = 0; i < gViewCount; i++) {
        gDrawnViewIndex = i;
        DrawWorldView();
    }
    SetTextureCacheEnabled(1);
    gDrawnViewIndex = -1;
    if (!IsArenaOver() && gViewCount > 1) {
        s32 x, y, w, h;
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        GetViewRect(&x, &y, &w, &h, 1);
        DrawSplitScreenOverlay();
    }
    if (gViewCount == 1) {
        f32 k;
        DrawSunAndFlares();
        DrawWeatherEffects();
        k = OptPaTest() ? 0.5f : gWorld->views[0].focus_distance;
        if (k > 0.1f) {
            OnDrawWorldFocus();
        }
        DrawGlare();
    }
    DisableFog();
    EfxUpdateParticles();
    if (cb) {
        cb();
    }
}

// Sets each of the 75 morph weights from the world.
void ApplyWorldMorphWeights(void) {
    int i;
    for (i = 0; i < 75; i++) {
        SetMorphWeight(i, gWorld->morph_weights[i]);
    }
}

// Sets up the water reflection for the drawn view (once the arena is over, only for view 0).
void ReflectWaterForDrawnView(void) {
    if (!IsArenaOver() || gDrawnViewIndex == 0) {
        ReflectWaterForView(gDrawnViewIndex);
    }
}

// Sets the morph weights, then draws view gDrawnViewIndex (only view 0, full screen, once the arena is over): viewport,
// camera and glare power, the sky and track, world objects, queued models, each car's second pass, water, boats, trees,
// ground placers, effects and the race wall, then each world object's PostDraw.
void DrawWorldView(void) {
    ApplyWorldMorphWeights();
    if (!IsArenaOver() || gDrawnViewIndex == 0) {
        ViewState* s = &gViewCameras[gDrawnViewIndex];
        s32 x = 0;
        s32 y = 0;
        s32 w = gScreenWidth;
        s32 h = gScreenHeight;
        if (!IsArenaOver()) {
            GetViewRect(&x, &y, &w, &h, gDrawnViewIndex);
        }
        SetRenderViewport(x, y, w, h);
        SetRenderCamera(&s->cam);
        VidSetGlarePower(gDrawnViewIndex, GetViewGlarePower(-1));
        DrawSkyAndTrack(&s->cam, 0);
        OnEnvMapAfterTrackDraw();
        BeginModelQueue();
        DrawWorldObjects();
        DrawAllTexPriorities();
        mrDrawFinalPriority();
        DrawOneSidedAnimObjects();
        CarModel** pp = gCarModels;
        int i;
        for (i = 0; i < kRaceCarSlots; i++, pp++) {
            CarModel* p = (u32)i < kRaceCarSlots ? *pp : 0;
            if (p) {
                p->DrawSecondPass();
            }
        }
        DrawWater();
        DrawBoats();
        DrawWorldTrees();
        DrawGroundPlacers();
        DrawEnvMapDebug();
        EndEnvironmentMapCapture();
        DrawAllEfx(0);
        DrawRaceWall();
        for (int i = 0; i < gWorldObjectCount; i++) {
            gWorldObjects[i]->PostDraw();
        }
    }
}

// The number of split-screen views; 33 calls in 14 files.
s32 GetViewCount(void) { return gViewCount; }

// The world's player count; game_loop, InitializeParticleEffects and InitWater read it.
s32 GetWorldNumPlayers(void) { return gWorldPlayerCount; }

// The view being drawn (gDrawnViewIndex); 12 calls in 9 files.
s32 GetCurrentViewIndex(void) { return gDrawnViewIndex; }

// Queues the previous camera target for the view (a negative view means the drawn view).
void QueuePrevViewTarget(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    QueuePrevCameraTarget(view);
}

// Queues the next camera target for the view (a negative view means the drawn view).
void QueueNextViewTarget(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    QueueNextCameraTarget(view);
}

// Sets the view's next camera target to the next active car after the view's car, wrapping around (a negative view
// means the drawn view).
void SelectNextViewCar(int view) {
    int i;
    int start;
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    i = GetViewCar(view);
    start = i;
    do {
        i++;
        i %= GetCamPlayerCount();
    } while (!GetCarInfo(i)->active && i != start);
    SetCameraNextTarget(i, view);
}

// The car of the view (a negative view means the drawn view).
int GetViewCar(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gWorld->views[view].car;
}

// When the view's button event count has changed since the last poll, gives the event type (the high 16 bits of its
// id) and argument (the low 16) and returns 1.
int PollWorldPlayerButtonEvent(int view, s32* event_type, s32* event_arg) {
    CamView* v = &gWorld->views[view];
    u32 event_count = v->button_event_count;
    if (event_count != gLastViewButtonEventCounts[view]) {
        gLastViewButtonEventCounts[view] = event_count;
        *event_type = v->button_event_id >> 16;
        if (event_arg) {
            *event_arg = v->button_event_id & 0xFFFF;
        }
        return 1;
    }
    return 0;
}

// Sets the view's next camera target to the player (a negative view means the drawn view).
void SetViewTargetCar(int player, int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    SetCameraNextTarget(player, view);
}

// The camera's car for the view (a negative view means the drawn view).
s32 GetViewTargetCar(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gWorld->cams[view];
}

// The view's camera matrix (a negative view means the drawn view).
ValMatrix* GetViewCamera(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return &gViewCameras[view].cam;
}

// The view's field of view (a negative view means the drawn view).
f32 GetViewFov(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gWorld->views[view].fov;
}

// 1 when flag 0x10 of the view's camera flags is set, or flag 0x20 differs from the previous world update's.
int DidViewCut(int view) {
    ViewState* s;
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    s = &gViewCameras[view];
    return (s->flags & 0x10) || ((s->flags ^ s->prev) & 0x20);
}

// The world's race setup; BuildGhostCarResourcePath reads its track, InitializeSkillOverrides drops the result.
RaceSetup* GetWorldRaceSetup(void) { return &gWorldRaceSetup; }

// The options of the world's race setup; 30 calls in 22 files.
RaceOpts* GetWorldRaceOpts(void) { return &gWorldRaceSetup.opts; }

// Appends an object to the world object list, with no bound check; RegisterAnimObj calls it.
void AddWorldObject(WObj* o) { gWorldObjects[gWorldObjectCount++] = o; }

// Registers the animation as a world object and appends it to the animation update list.
void RegisterAnimObj(AnimObj* anim_obj) {
    AddWorldObject(anim_obj);
    gWorldAnimObjects[gAnimObjectCount++] = anim_obj;
}

// Sets the hook ResetWorldState calls (the name is dropped); gameloop_begin sets OnWorldResetOverlays.
void SetWorldCallback(void (*f)(void), const char*) { gWorldCallback = f; }

// Clears the hook, whatever is passed; gameloop_end calls it with OnWorldResetOverlays.
void ClearWorldCallback(void (*)(void)) { gWorldCallback = 0; }

// Sets a flag nothing reads; RunReplay calls it when a paused replay resumes.
void MarkWorldResumed(void) { lbl_8055EB08 = 1; }

// The world's fade, or 255 when there is no world.
s32 GetWorldFadeAlpha(void) {
    if (gWorld) {
        return gWorld->fade;
    }
    return 0xFF;
}

// Returns the view's rumble as glare power, using the view being drawn for any negative index.
f32 GetViewGlarePower(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gWorld->views[view].rumble;
}

// The view's near plane (a negative view means the drawn view).
f32 GetViewNearPlane(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gWorld->views[view].nearZ;
}

// The view's far plane (a negative view means the drawn view).
f32 GetViewFarPlane(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gWorld->views[view].farZ;
}

// Gives the view's rectangle (a negative view means the drawn view).
void GetViewRect(s32* x, s32* y, s32* w, s32* h, int view) {
    CamView* v;
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    v = &gWorld->views[view];
    *x = v->x;
    *y = v->y;
    *w = v->w;
    *h = v->h;
}

// The view's tanHalf times 1 for one or two views, or 2 for three or four (a negative view means the drawn view).
f32 GetViewAspectScale(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    // By the number of views on the screen, less one.
    f32 aspect_scale[4] = {1.0f, 1.0f, 2.0f, 2.0f};
    int split = gViewCount - 1;
    return gWorld->views[view].tanHalf * aspect_scale[split];
}

// Flag 1 of the view camera.
u32 ViewShowsCarBody(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return gViewCameras[view].flags & 1;
}

// Flag 2 of the view camera.
u32 ViewShowsCarSuspension(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return (gViewCameras[view].flags >> 1) & 1;
}

// Flag 4 of the view.
u32 ViewShowsTargetCarShadow(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return (gWorld->views[view].flags >> 2) & 1;
}

// Flag 8 of the view.
u32 ViewShowsDashboard(int view) {
    if (view < 0) {
        view = gDrawnViewIndex;
    }
    return (gWorld->views[view].flags >> 3) & 1;
}

// The race state (4 at start, 0 reset, 1 from the green flag, 3 at the finish); 7 calls in 5 files.
s32 GetRaceState(void) { return gRaceState; }

// Sets the race state; ResetDeityRace (0), ProcessGreenFlagActivation (1) and FinishRaceState (3) call it.
void SetRaceState(s32 state) { gRaceState = state; }

// Picks a random wind direction (x and z from -1 to 1, y from -0.33 to 0.33, made unit length) and a strength from 0
// to 3.
void InitRandomWind(void) {
    gWind[0] = GetRandomFloatInRange(0, -1.0f, 1.0f);
    gWind[1] = GetRandomFloatInRange(0, -0.33f, 0.33f);
    gWind[2] = GetRandomFloatInRange(0, -1.0f, 1.0f);
    PSVECNormalize((ValVec3*)gWind, (ValVec3*)gWind);
    gWind[3] = GetRandomFloatInRange(0, 0.0f, 3.0f);
}

// 1 for a positive x, else -1; UpdateWind pushes the wind's x and z away from 0 with it.
static inline f32 Sign(f32 x) { return x > 0.0f ? 1.0f : -1.0f; }

// Adds random -0.05f to 0.05f amounts to the wind direction's x, y and z, clamps y to -0.33f to 0.33f (adding half the
// excess to x and z, away from 0, or negative at 0) and normalizes it, then moves the strength by -0.2f to 0.2f,
// within 0.0f to 3.0f.
void UpdateWind(void) {
    gWind[0] += GetRandomFloatInRange(0, -0.05f, 0.05f);
    gWind[1] += GetRandomFloatInRange(0, -0.05f, 0.05f);
    gWind[2] += GetRandomFloatInRange(0, -0.05f, 0.05f);
    if (gWind[1] > 0.33f) {
        f32 e = (gWind[1] - 0.33f) / 2.0f;
        gWind[0] += e * Sign(gWind[0]);
        gWind[1] = 0.33f;
        gWind[2] += e * Sign(gWind[2]);
    } else if (gWind[1] < -0.33f) {
        f32 e = (-0.33f - gWind[1]) / 2.0f;
        gWind[0] += e * Sign(gWind[0]);
        gWind[1] = -0.33f;
        gWind[2] += e * Sign(gWind[2]);
    }
    PSVECNormalize((ValVec3*)gWind, (ValVec3*)gWind);
    gWind[3] = Clamp(gWind[3] + GetRandomFloatInRange(0, -0.2f, 0.2f), 0.0f, 3.0f);
}

// The wind direction times its strength.
void GetWindVelocity(ValVec3* out) {
    f32 k = gWind[3];
    out->x = gWind[0] * k;
    out->y = gWind[1] * k;
    out->z = gWind[2] * k;
}

// Gives the wind direction and strength.
void GetWind(ValVec3* dir, f32* strength) {
    dir->x = gWind[0];
    dir->y = gWind[1];
    dir->z = gWind[2];
    *strength = gWind[3];
}

// Resets the shadow volumes and smoke, calls the world callback if set, then resets the effects, track objects and tree
// hit state, and clears the button event counts and the world frame and last times.
void ResetWorldState(void) {
    ResetShadowVolumes();
    ResetSmoke();
    if (gWorldCallback) {
        gWorldCallback();
    }
    ResetAllEfx();
    ResetTrackObjects();
    ResetTreeHitState();
    memset(gLastViewButtonEventCounts, 0, sizeof(gLastViewButtonEventCounts));
    gWorldFrameTime = gLastWorldTime = 0.0f;
}

// Hooks up a loose wheel animation object ('WHLP', mass 60, radius 18, stiffness 500).
void CreateWheelAnim(void) {
    WheelSlot w;
    w.tag = 'WHLP';
    w.size = sizeof(WheelSlot);
    w.body_mass = 60.0f;
    w.ix = 90.0f;
    w.iy = 15.0f;
    w.iz = 15.0f;
    w.radius = 18.0f;
    w.stiffness = 500.0f;
    w.stiffness_scale = 0.6f;
    w.skin = 0.8f;
    RegisterAnimObj(new ("wheel") WheelAnim(&w));
}

/* Unused, so the linker strips their code, while the object keeps their strings in .data */
static void EwobPlacementFailed(f32 x, f32 z) {
    DebugPrint("world: terrain failure at ewob placement (%0.2f, %0.2f)", x, z);
}

// Unused: no caller. Returns "tiki_torch".
static const char* EwobTorchName(void) { return "tiki_torch"; }

// Hooks up an animation point for a 'Panl' header with no other data.
void AddPanelAnimPoint(void) {
    WobHeader a;
    memset(&a, 0, sizeof(a));
    a.tag = 'Panl';
    a.size = sizeof(a);
    RegisterAnimObj(new ("MutableWob") AnimPoint(&a));
}

// Hooks up a mutable animation point ('MUTP', mass 100, inertias 1000).
void CreateMutableWob(void) {
    MutSlot m;
    m.tag = 'MUTP';
    m.size = sizeof(MutSlot);
    m.body_mass = 100.0f;
    m.ix = m.iy = m.iz = 1000.0f;
    RegisterAnimObj(new ("MutableWob") AnimPoint(&m));
}

CarTypeMap gCarTypeMaps[] = {
    {'PCAR', 0x50, sizeof(CarDesc)},
    {'ACAR', 0x51, sizeof(CarDesc)},
    {'NCAR', 0x52, sizeof(CarDesc)},
    {'TRLR', 0x54, sizeof(CarDesc)},
    {0, 0, 0},
};

// The car type table entry for the type; an unknown type is fatal.
CarTypeMap* FindCarTypeMap(int type) {
    CarTypeMap* m = gCarTypeMaps;
    while (m->tag) {
        if (m->type == type) {
            break;
        }
        m++;
    }
    if (!m->tag) {
        GamePanic("world: Can't map CarType %d", type);
    }
    return m;
}

// Waits for hobbyset.res and part.res, then for each car def in setup->cars fills one CarDesc (def, index, the size and
// kind from FindCarTypeMap, start cleared) and registers a new CarModel ("CarObject") for it. The switch also makes a
// PlayerCarModel ("GhostCarObject") for type 'S', but FindCarTypeMap has no 'S' entry, so such a def panics first.
void CreateRaceCars(const RaceSetup* setup) {
    const RaceCars* cars;
    const CarDef* d;
    int i;
    CarDesc racer;
    CarDesc* rp = &racer;  // one setup record on the stack, filled in for each car and handed to either car constructor
    WaitForResourceSet("hobbyset.res");
    WaitForResourceSet("part.res");
    cars = &setup->cars;
    DebugPrint("+create_cars: num_cars = %d", cars->count);
    d = cars->defs;
    for (i = 0; i < cars->count; d++, i++) {
        AnimObj* m;
        sprintf(gCreateCarTimerLabel, "Create car %i", i);
        KeepSystemAlive();
        LoadTimerMark(gCreateCarTimerLabel, 500.0f);
        rp->def = *d;
        rp->index = i;
        CarTypeMap* typeMap = FindCarTypeMap(d->type);
        rp->size = typeMap->size;
        rp->kind = typeMap->tag;
        memset(&rp->start, 0, sizeof(rp->start));
        ResetGroundHint(&rp->start.surface_flags);
        switch (d->type) {
        case 'S':
            m = new ("GhostCarObject") PlayerCarModel(rp, (CarDef*)d);
            break;
        default:
            m = new ("CarObject") CarModel(rp, d);
            break;
        }
        RegisterAnimObj(m);
    }
}

// Zeroes the whole race setup on construction, including the setup embedded in the rival race.
RaceSetup::RaceSetup(void) {
    memset(this, 0, sizeof(*this));
}

// Makes 5 wheel animations, the race cars, 12 panel animation points and 64 mutable wobs.
void CreateRaceObjects(RaceSetup* setup) {
    int i;
    for (i = 0; i < 5; i++) {
        CreateWheelAnim();
    }
    KeepSystemAlive();
    CreateRaceCars(setup);
    for (i = 0; i < 12; i++) {
        AddPanelAnimPoint();
    }
    for (i = 0; i < 64; i++) {
        CreateMutableWob();
    }
}

// When the race wall model exists, draws it at the viewed car's height scrolling with the world time and that height,
// in mode 2 (mode 1 when flag 2 of the race options is set), within range 50.
void DrawRaceWall(void) {
    if (gRaceWallModel != -1) {
        ValMatrix m;
        f32 a;
        f32 b;
        m.Identity();
        a = 1.0f - (f32)fmod(GetWorldTime(), 1.0);
        b = 0.0f;
        m.pos.y = CarAt(GetViewCar(gDrawnViewIndex))->frame.pos.y;
        b -= m.pos.y / GetRaceWallTextureHeight();
        u32 f = GetWorldRaceOpts()->flags;
        int mode = 2;
        if (f & 2) {
            mode = 1;
        }
        mrDrawScrollingModelInRange(gRaceWallModel, &m, mode, a, b, 50.0f);
    }
}

// Heightfield height under p's x and y; LoadRaceWalls puts wall points on the ground with it.
static inline f32 GroundY(const ValPoint& p) { return GetHeightfieldHeight(0, p.x, p.y); }

// Reads the event's "wall_file" and adds a wall box between each pair of consecutive "bound%d" ground points of each
// node (except "sfline"), closing back to bound0 unless the name has "line" and facing the other way for "Right"
// nodes; then loads the event's "wall_model".
void LoadRaceWalls(RaceSetup* setup) {
    EventInfo* ev = GetEvent(setup->opts.event);
    const char* file = ev->node->GetString("wall_file", 0);
    if (file) {
        ValueTable* table = LoadValueTable(file);
        int n = 0;
        // Walk road-boundary child nodes in the world setup table.
        ValueNode* node = table->GetChild(0);
        while (node) {
            // Classify each boundary node by left/right side and line type.
            bool right = strncasecmp(node->GetName(), "Right", 5) == 0;
            strncasecmp(node->GetName(), "Left", 4);
            bool line = strstr(node->GetName(), "line") != 0;
            if (strcmp(node->GetName(), "sfline") != 0 && node->Has("bound0")) {
                BOOL done = 0;
                int idx = 1;
                int count = 0;
                ValVec3 prev;
                V2C p0 = node->GetPoint("bound0");
                prev.x = p0.x;
                prev.y = 0.0f;
                prev.z = p0.y;
                prev.y = GroundY(p0);
                do {
                    char name[0x10];
                    BOOL ok;
                    ValPoint p;
                    SafeSprintf(name, sizeof(name), "bound%d", idx);
                    ok = 1;
                    if (node->Has(name)) {
                        p = node->GetPoint(name);
                    } else {
                        if (!line) {
                            p = node->GetPoint("bound0");
                        } else {
                            ok = 0;
                        }
                        done = 1;
                    }
                    if (ok) {
                        ValVec3 cur;
                        ValMatrix mtx;
                        ValVec3 c;
                        f32 len;
                        BoxShape* box;
                        cur.x = p.x;
                        cur.y = 0.0f;
                        cur.z = p.y;
                        cur.y = GroundY(p);
                        // Midpoint between the previous and current road-edge samples.
                        c.Set(Lerp(cur.x, prev.x, 0.5f),
                              Lerp(cur.y, prev.y, 0.5f),
                              Lerp(cur.z, prev.z, 0.5f));
                        // The midpoint is the origin; the tangent is set below.
                        mtx.pos = c;
                        mtx.rot.z.x = cur.x - prev.x;
                        mtx.rot.z.y = 0.0f;
                        mtx.rot.z.z = cur.z - prev.z;
                        len = PSVECMag(&mtx.rot.z) / 2.0f;
                        PSVECNormalize(&mtx.rot.z, &mtx.rot.z);
                        mtx.rot.y.x = 0.0f;
                        mtx.rot.y.y = 1.0f;
                        mtx.rot.y.z = 0.0f;
                        PSVECCrossProduct(&mtx.rot.y, &mtx.rot.z, &mtx.rot.x);
                        mtx.pos.y += 125.0f;
                        if (right) {
                            ScaleVector(&mtx.rot.x, mtx.rot.x, -1.0f);
                            ScaleVector(&mtx.rot.z, mtx.rot.z, -1.0f);
                        }
                        box = new ("wallvol") BoxShape(BOX_WALL, 0.2f, 375.0f, len);
                        box->SetSurface(0x3EA);
                        AddSolObj(box, &mtx, -1);
                        prev = cur;
                        idx++;
                        count++;
                    }
                    KeepSystemAlive();
                } while (!done);
                DebugPrint("Loaded %d walls from \"%s\"", count, node->GetName());
            }
            node = table->GetChild(++n);
        }
        FreeValueTable(table);
    }
    file = ev->node->GetString("wall_model", 0);
    if (file) {
        gRaceWallModel = mrModelLoad(file, 0, 0);
    }
}

// Not in the shipped game (stripped by the linker).
static void FsBlendReport(const char* format, int a, int r, int g, int b, int component_count) {
    DebugPrint(format, "%d %d %d %d");
    if (component_count == 4) {
        DebugPrint("fsblend: Set (%d,%d,%d,%d)", a, r, g, b);
    } else {
        DebugPrint("fsblend: Expected AAA RRR GGG BBB");
    }
}

// Unloads the race wall model, if loaded.
void UnloadRaceWallModel(void) {
    if (gRaceWallModel != -1) {
        mrModelUnload(gRaceWallModel);
    }
    gRaceWallModel = -1;
}
