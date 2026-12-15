// Car UI model (0x80253258-0x80257284): the car shown in the menus (body, shadow, wheels and the
// efx bone mesh read from the car's .car folder), its resource loader and the menu state that
// draws it. Names are guesses apart from the file names, value keys and messages.
// Main types: CarUIModel, CarUIScreen; the resource loaders are asynchronous.
// Talks to: model, wheelmod, mrender, cenvmap, res (loading); used by garage and other menu screens.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/joint.h"
#include "game/gtime.h"
#include "game/vidsetup.h"
#include "game/mem.h"
#include "game/res.h"
#include "game/ovlayout.h"
#include "game/heightfld.h"
#include "game/gx.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/tscale.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/rvec.h"
#include "game/tadds.h"
#include "game/wheelsetup.h"
#include "game/mtx33.h"
#include "game/menustate.h"
#include "game/gamedb.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "macros.h"
#include "game/units.h"
#include <revolution/MTX.h>
#include "game/strcopy.h"
#include <math.h>
/* Helper unproven: retail creates 2250.0f (the far clip passed in CarUIScreen::Draw) as the FIRST .sdata2 entry, so an
   unused static function with that literal was compiled before any other code (the linker drops it; the constant
   stays). A one-field const struct read in Draw gives the same pool. */
static f32 FarClip(void) { return 2250.0f; }

// The car viewer's frame: a Mat3 + position, with an empty constructor (its constructor shapes the copies, so
// it stays apart from vecmatrix.h's VecMatrix). Were "Basis"/"Frame", names other units use differently (port ODR).
// /* Helper names unproven */
struct CarUIFrame {
    CarUIFrame(void) {}
    Mat3 b;  // offset 0x0
    Vec pos;  // offset 0x24
};

// Mtx33: mtx33.h.

#include "game/carsetup.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/ease.h"
#include "game/mat3_inl.h"

extern "C" {
void SetDefaultCarModelMask(u32* flags);
void* LoadCarMesh(const char* name);
void ReleaseCarMesh(void* p);
void UnloadWheelMod(void* w);
u32 GetWheelModSize(void);
void* CreateWheelModIn(const char* cls, void* buf);
void DrawWheelModel(void* w, const CarUIFrame* f);
void DrawWheelShadow(void* w, const CarUIFrame* f, f32 a);
f32 GetTireRadius(void* w);
void LoadCarPhysicsValues(CarSetup* s, const char* name);
s32 mrModelLoad(const char* name, s32 inst, const char* prefix);
void mrModelUnload(s32 model);
void DrawModelMasked(s32 model, const CarUIFrame* mtx, s32 mat, u32 mask);
s32 mrCreateBoneVectorCommand(int a, Vec* p, s32 n);
s32 mrCreateBoneVectorWordCommand(int a, Vec* p, s32 n, int b, s32* c, int d);
void DrawModelShadowVolume(s32 model, const CarUIFrame* frame, s32 mat, f32 t);
u32 ParseHexMask(const char* name);
const CarUIFrame* GetCameraMatrix(void);
void SetRenderLightDirection(const Vec* dir);
}




static inline void Lift(Vec* v, f32 y) {
    v->x = 0.0f;
    v->y = y;
    v->z = 0.0f;
}

static inline void Identity(CarUIFrame* f) {
    f->b.x.x = 1.0f;
    f->b.x.y = 0.0f;
    f->b.x.z = 0.0f;
    f->b.y.x = 0.0f;
    f->b.y.y = 1.0f;
    f->b.y.z = 0.0f;
    f->b.z.x = 0.0f;
    f->b.z.y = 0.0f;
    f->b.z.z = 1.0f;
    f->pos.x = 0.0f;
    f->pos.y = 0.0f;
    f->pos.z = 0.0f;
}

// Copies at most n - 1 characters and always terminates.

static inline int IsFront(int i) { return i == 0 || i == 1; }
static inline int IsLeft(int i) {
    int left = 1;
    if (i != 0 && i != 2) {
        left = 0;
    }
    return left;
}

// Odd smoothstep: -2|x|^3 + 3x^2 with the sign of x, for x in [-1, 1].

class CarUIModel {
public:
    const Vec& WheelPosition(int index) const;
    CarUIModel(void);
    ~CarUIModel(void);
    void Reset(void);
    void Load(const char* name);
    void Unload(void);
    void LoadEfx(const char* path);
    void UnloadEfx(void);
    void SetPose(const CarUIFrame* f, const f32* wheel_y, const f32* steer);
    void Draw(void);
    void DrawShadow(void);
    void DrawEfx(void);

    u8 loaded;         // offset 0x0
    f32 start;         // offset 0x4
    s32 anim;          // offset 0x8
    s32 animSet;       // offset 0xC
    s32 model;         // offset 0x10
    s32 shadow;        // offset 0x14
    void* fwheels;     // offset 0x18
    void* rwheels;     // offset 0x1C
    void* fwheelBuf;   // offset 0x20
    void* rwheelBuf;   // offset 0x24
    s32 efx;           // offset 0x28
    s32 facingPos;     // offset 0x2C
    s32 facingNeg;     // offset 0x30
    s32 numBones;      // offset 0x34
    u32 groupMask;     // offset 0x38
    ValVec3 bones[80]; // offset 0x3C
    s32* boneset;      // offset 0x3FC
    char name[0x20];   // offset 0x400
    Vec offset;        // offset 0x420
    Vec wheelPos[4];   // offset 0x42C
    CarSetup setup;    // offset 0x45C
    f32 rideHeight;    // offset 0x594
    CarUIFrame frame;       // offset 0x598
    f32 wheelY[4];     // offset 0x5C8
    CarUIFrame wheels[4];   // offset 0x5D8
};

extern "C" {

void SetCarUiLight(void) {
    Vec d;
    Vec v;
    SetVec(&v, 0.0f, 250.0f, -150.0f);
    TScale(&d, &v, -1.0f);
    PSVECNormalize(&d, &d);
    SetRenderLightDirection(&d);
}

}  // extern "C"

void CarUIModel::Reset(void) {
    loaded = 0;
    shadow = -1;
    model = -1;
    rwheels = 0;
    fwheels = 0;
    name[0] = 0;
    memset(&efx, 0, 0x3D8);
    efx = -1;
    Identity(&frame);
    for (int i = 0; i < sizeof(wheels) / sizeof(wheels[0]); i++) {
        Identity(&wheels[i]);
    }
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = 0.0f;
    memset(&setup, 0, sizeof(CarSetup));
    rideHeight = 0.0f;
}

CarUIModel::CarUIModel(void) {
    Reset();
    start = GetElapsedSeconds();
    animSet = 0;
    anim = 0;
    fwheelBuf = MemAlloc("fwheelbuf", GetWheelModSize());
    rwheelBuf = MemAlloc("rwheelbuf", GetWheelModSize());
}

CarUIModel::~CarUIModel(void) {
    MemFreeType1(fwheelBuf);
    MemFreeType1(rwheelBuf);
}

void CarUIModel::Load(const char* carName) {
    char path[0x100];
    char file[0x20];
    SafeSprintf(path, 0x100, "%s.car", carName);
    SafeStrCopy(name, carName, 0x20);
    SafeSprintf(file, 0x20, "%s/low1.mod", path);
    model = mrModelLoad(file, 0, path);
    SafeSprintf(file, 0x20, "%s/shadow1.mod", path);
    shadow = mrModelLoad(file, 0, path);
    SafeSprintf(file, 0x20, "%s/physics.val", path);
    ValueTable* table = LoadValueTable(file);
    fwheels = CreateWheelModIn(table->FindChild("front")->GetValue("wheel_class"), fwheelBuf);
    rwheels = CreateWheelModIn(table->FindChild("rear")->GetValue("wheel_class"), rwheelBuf);
    LoadCarPhysicsValues(&setup, carName);
    int i;
    for (i = 0; i < 4; i++) {
        setup.wheels[i].radius = IsFront(i) ? GetTireRadius(fwheels) : GetTireRadius(rwheels);
    }
    offset = setup.modelOffset;
    f32 wheelbase = setup.wheelbase;
    f32 ftrack = setup.ftrack;
    f32 rtrack = setup.rtrack;
    rideHeight = setup.wheels[3].rideHeight;
    FreeValueTable(table);
    for (i = 0; i < 4; i++) {
        int left = IsLeft(i);
        int front = IsFront(i);
        Vec p;
        p.x = 0.5f * (left ? -1.0f : 1.0f) * (front ? ftrack : rtrack);
        p.y = setup.wheels[i].radius - setup.wheels[i].rideHeight;
        p.z = wheelbase * (0.5f * (front ? 1.0f : -1.0f));
        wheelPos[i] = p;
    }
    LoadEfx(path);
    loaded = 1;
}

void CarUIModel::Unload(void) {
    if (loaded) {
        loaded = 0;
        mrModelUnload(model);
        mrModelUnload(shadow);
        UnloadWheelMod(fwheels);
        UnloadWheelMod(rwheels);
        UnloadEfx();
        Reset();
    }
}

void CarUIModel::LoadEfx(const char* path) {
    if (efx == -1) {
        ValueNode* node;
        char file[0x100];
        SafeSprintf(file, 0x100, "%s/efxmesh.val", path);
        ValueTable* table = TryLoadValueTable(file);
        if (!table) {
            efx = -1;
            numBones = 0;
            boneset = 0;
            return;
        }
        char bonesetName[0x100] = {0};
        if (table->HasChild("boneset")) {
            node = table->FindChild("boneset");
            sprintf(bonesetName, "%s/%s", path, node->GetValue("mesh_name"));
            char mod[0x100];
            SafeSprintf(mod, 0x100, "%s/%s", path, node->GetValue("model_name"));
            efx = mrModelLoad(mod, 0, path);
            facingPos = node->GetIntValue("facing_pos");
            facingNeg = node->GetIntValue("facing_neg");
            numBones = node->GetIntValue("num_bones");
            if (node->Has("group_mask")) {
                groupMask = ParseHexMask(node->GetValue("group_mask"));
            } else {
                groupMask = -1;
            }
        } else {
            GamePanic("carmodelview: %s has no boneset table", file);
        }
        if (table->HasChild("at_rest")) {
            ValV3 zero(0.0f, 0.0f, 0.0f);
            ValueNode* rest_node = table->FindChild("at_rest");
            for (int i = 0; i < numBones; i++) {
                char key[0x20];
                SafeSprintf(key, 0x20, "%d", i);
                bones[i] = rest_node->GetVec3Or(key, zero);
            }
        } else {
            memset(bones, sizeof(bones), 0);
        }
        const char* susp[4] = {"lf", "rf", "lr", "rr"};
        if (table->HasChild("susp")) {
            ValueNode* s = table->FindChild("susp");
            for (int j = 0; j < 4; j++) {
                s->GetInt(susp[j], -1);
            }
        }
        FreeValueTable(table);
        if (bonesetName[0]) {
            boneset = (s32*)LoadCarMesh(bonesetName);
        } else {
            boneset = 0;
        }
    }
}

void CarUIModel::UnloadEfx(void) {
    if (efx != -1) {
        mrModelUnload(efx);
        efx = -1;
    }
    if (boneset) {
        ReleaseCarMesh(boneset);
        boneset = 0;
    }
}

void CarUIModel::SetPose(const CarUIFrame* f, const f32* wheel_y, const f32* steer) {
    CarUIFrame w;
    ValVec3 flip_rotation;
    ValVec3 steer_rotation;
    Vec world_offset;
    Vec t;
    frame = *f;
    MulVecM(&world_offset, &offset, &frame.b);
    frame.pos.x = frame.pos.x + world_offset.x;
    frame.pos.y = frame.pos.y + world_offset.y;
    frame.pos.z = frame.pos.z + world_offset.z;
    for (int i = 0; i < 4; i++) {
        wheelY[i] = wheel_y[i];
        int left = IsLeft(i);
        w = *f;
        MulVecM(&t, &wheelPos[i], &w.b);
        w.pos.x = w.pos.x + t.x;
        w.pos.y = w.pos.y + t.y;
        w.pos.z = w.pos.z + t.z;
        f32 h = wheel_y[i];
        w.pos.x = w.pos.x + w.b.y.x * h;
        w.pos.y = w.pos.y + w.b.y.y * h;
        w.pos.z = w.pos.z + w.b.y.z * h;
        if (!left) {
            flip_rotation.x = 0.0f;
            flip_rotation.y = 3.1415927f;
            flip_rotation.z = 0.0f;
            TurnEuler(&w.b, flip_rotation);
        }
        steer_rotation.x = steer[i] * (left ? 1.0f : -1.0f);
        steer_rotation.y = 0.0f;
        steer_rotation.z = 0.0f;
        TurnEuler(&w.b, steer_rotation);
        wheels[i] = w;
    }
}

void CarUIModel::Draw(void) {
    Vec tmp[80];
    memset(tmp, 0, sizeof(tmp));
    f32 t = LerpRange(0.0f, 0.25f, 0.0f, 1.0f, GetElapsedSeconds() - start);
    s32 frameNo = LerpPackedColor(animSet, anim, Ease(t));
    s32 mat = mrCreateBoneVectorWordCommand(1, tmp, 0x50, 1, &frameNo, 1);
    u32 flags;
    SetDefaultCarModelMask(&flags);
    flags |= 0x10000000;
    DrawModelMasked(model, &frame, mat, flags);
    for (int i = 0; i < 4; i++) {
        if (IsFront(i)) {
            DrawWheelModel(fwheels, &wheels[i]);
        } else {
            DrawWheelModel(rwheels, &wheels[i]);
        }
    }
    DrawEfx();
}

void CarUIModel::DrawShadow(void) {
    DrawModelShadowVolume(shadow, &frame, -1, 40.0f);
    for (int i = 0; i < 4; i++) {
        if (IsFront(i)) {
            DrawWheelShadow(fwheels, &wheels[i], 40.0f);
        } else {
            DrawWheelShadow(rwheels, &wheels[i], 40.0f);
        }
    }
}

void CarUIModel::DrawEfx(void) {
    const CarUIFrame* f = &frame;
    if (efx != -1) {
        const CarUIFrame* cam = GetCameraMatrix();
        Vec p = cam->b.x;
        Vec* positive_facing = &bones[facingPos];
        *positive_facing = p;
        Vec* negative_facing = &bones[facingNeg];
        TScale(negative_facing, &p, -1.0f);
        s32* bone_set = boneset;
        if (bone_set) {
            for (int i = 0; i < sizeof(wheelY) / sizeof(wheelY[0]); i++) {
                Lift(&bones[bone_set[0x33 + i]], wheelY[i] - offset.y);
            }
        }
        DrawModelMasked(efx, f, mrCreateBoneVectorCommand(1, &bones[1], numBones), groupMask);
    }
}

// The pose a car is shown in: its frame, wheel heights and steering.
// A view of minworld.cpp's MWSlot (GetMinWorldSlot copies one out), under its own name: its field types differ
// from minworld's (CarUIFrame vs MWMtx, f32[4] vs MWV4); merging them is open.
struct CarUISlotView {
    CarUIFrame frame;     // offset 0x0
    u8 valid;        // offset 0x30
    u8 pad31[0xF];
    f32 wheelY[4];   // offset 0x40
    f32 steer[4];    // offset 0x50
    Vec shadow;      // offset 0x60 (Update: the shine offset, -13.33 along the pose's forward axis)
    u8 pad6C[0xC];
};

class AsyncResourceSet {
public:
    void Finish(void);
    int Status(void);
};


f32 Dot(float, float, float, float, float, float);
extern "C" {
AsyncResourceSet* CreateAsyncResourceSet(s32 size, const char* name);
int RestartAsyncResourceSet(AsyncResourceSet* s, const char* name);
void DeleteAsyncResourceSet(AsyncResourceSet* s);

void InitWheelMods(void);
void FreeWheelMods(void);
void CalculateBillboardFrame(void* p);
void LoadEnvironmentMaps(int a);
void FreeEnvMaps(void);
void UpdateEnvMaps(const CarUIFrame* f, const Vec* position, int a);
void ShutdownMinWorld(void);
void CreateMinWorldCar(void);
void ReleaseMinWorld(void);
void UpdateMinWorld(f32 dt);
void GetMinWorldSlot(s32 index, struct CarUISlotView* p);
void SetupMinWorldCar(s32 index, CarSetup* s);
void SetMenuParticleTimeStep(f32 t);
void UpdateMenuParticles(void);
void InitUIStuntEmitters(void);
void FreeUIStuntEmitters(void);
void EmitUIStuntSpin(const CarUIFrame* f, const Vec* off, f32 a, f32 b, f32 c);
void DrawMenuParticles(void);
void UpdateMenuStuntFloorEffect(f32* p, f32* a, u32* b, f32 dt);
void SetStuntFog(f32 b, u32 a);
void RestoreUIStuntFog(void);
void ShutdownGroundVis(void);
void BuildVisibleGround(const CarUIFrame* f);
void DrawUIGround(void);
void GetFogRange(f32* a, f32* b, f32* c);
void DrawWholeModel(s32 model, const CarUIFrame* frame);
void mrSetBillboardBoneVectors(void* p);
void GetModelBox(s32 model, Vec* box);
f32 GetModelRadius(s32 model);
void ClearTextureRemaps(void);
void SetRenderCamera(const CarUIFrame* f);
void SetRenderClearColor(int a);
void SetRenderViewport(int a, int b, s32 w, s32 h);
void ClearRenderScreen(int a);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
void mrDrawIndexedColorTriangles(void* v, int nv, u16* idx, int ni);
void FillScreen(u32 a);
f32 GetCameraFovAngle(void);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void GetProjectionParams(f32* a, f32* b, f32* c, f32* d);
u32 SetFogColor(u32 c);
u32 SetRenderAmbientColor(u32 c);
u32 SetRenderLightColor(u32 c);
f32 SetRenderLightScale(f32 a);
f32 GetWidescreenScale(void);
int BeginShadowAlphaDraw(u32 a);
void CopyScreenTexture(void);
}

void* operator new(size_t size, const char* name);

extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height

// The custom-view interface (as in achview): its all-pure vtable is the 0x28 zero bytes after IMenuState's in .data.
// Declared first: MWCC emits a unit's weak vtables in reverse declaration order.
class IMenuCustomView {
public:
    virtual ~IMenuCustomView(void) = 0;
    virtual void SetCar(const char* name) = 0;
    virtual void Unk10(void) = 0;
    virtual void Update(int x, int y, int w, int h, f32 dt) = 0;  // 0x14, menucustomview.h order
    virtual void SetupCamera(void) = 0;
    virtual void Draw(void) = 0;
    virtual int Unk20(void) = 0;
    virtual void Unk24(void) = 0;
};

inline IMenuCustomView::~IMenuCustomView(void) {}


// The menu state the car view sits in; it only tracks whether it is active.
class CarUIState : public MenuState {
public:
    CarUIState(void) { active = 0; }
    virtual ~CarUIState(void) {}
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Draw(void);

    u8 active;  // offset 0x18
};

// A named async resource set shared between car views.
struct ResourceLoader {
    ResourceLoader(const char* const& name) { set = CreateAsyncResourceSet(0x16E360, name); }
    int IsIdle(void) { return set->Status() == 0; }
    char name[0x20];        // offset 0x0
    AsyncResourceSet* set;  // offset 0x20
    s32 refs;               // offset 0x24
};

class CarUIScreen : public IMenuCustomView {
public:
    CarUIScreen(int mode);
    virtual ~CarUIScreen(void);
    virtual void SetCar(const char* name);
    virtual void Unk10(void);
    virtual void Update(int x, int y, int w, int h, f32 dt);
    virtual void SetupCamera(void);
    virtual void Draw(void);
    virtual int Unk20(void);
    virtual void Unk24(void);
    void Init(const char* view);
    void LoadView(const char* view);
    void Camera(int x, int y, int w, int h, f32 yaw, f32 pitch);
    void Activate(void);
    void Deactivate(void);
    void UnloadModel(void);
    int ModelLoaded(void);
    void SetAnim(u32 a);
    void SetShine(u8 a);
    void DrawLights(void);
    void DrawFloor(f32 a, u32 color);

    s32 index;            // offset 0x4
    CarUIModel* model;    // offset 0x8
    u32 anim;             // offset 0xC
    char carName[0x20];   // offset 0x10
    u8 pending;           // offset 0x30
    f32 requestTime;      // offset 0x34
    char loadName[0x20];  // offset 0x38
    char loading[0x20];   // offset 0x58
    char loaded[0x20];    // offset 0x78
    f32 time;             // offset 0x98
    f32 pitch;            // offset 0x9C
    f32 yaw;              // offset 0xA0
    f32 unkA4;            // offset 0xA4
    CarUIFrame cam;            // offset 0xA8
    s32 unkD8;            // offset 0xD8
    u8 tint;              // offset 0xDC
    u8 nextTint;          // offset 0xDD
    s32 unkE0;            // offset 0xE0
    s32 bg;               // offset 0xE4
    s32 tex;              // offset 0xE8
    f32 dist;             // offset 0xEC
    Vec camOffset;        // offset 0xF0
    CarUIState state;     // offset 0xFC
    u8 shine;             // offset 0x118
    f32 unk11C;           // offset 0x11C
    s32 mode;             // offset 0x120
};

struct WheelHit {
    const char* name;  // offset 0x0
    f32 hit;           // offset 0x4
    f32 angle;         // offset 0x8
};

WheelHit gCarUIWheelHits[4] = {{"lf", 0.0f, 0.0f}, {"rf", 0.0f, 0.0f}, {"lr", 0.0f, 0.0f}, {"rr", 0.0f, 0.0f}};

u8 gCarUITrackScene;   // track scene mode
f32 gCarUIFrameTime;  // frame time
f32 gCarUITotalTime;  // total time
s32 gResourceLoaderCount;  // loader count
s32 gCarUIViewCount;  // view count
u8 gCarUIClearWarned;
u8 gCarUIBackgroundWarned;
u8 gCarUIEnvMapWarned;
u8 gCarUIBackbufferWarned;
ResourceLoader* gResourceLoaders[4];
Vec gCarUICameraTarget;  // camera target
CarUIScreen* gCarUIScreens[4];

static inline void CreateLoader(void) {
    ResourceLoader* loader = new ("ResLoader") ResourceLoader("caruimod");
    gResourceLoaders[gResourceLoaderCount] = loader;
    gResourceLoaderCount++;
}

static inline void RemoveIdleLoader(ResourceLoader* loader, ResourceLoader** slot, int index) {
    if (loader) {
        DeleteAsyncResourceSet(loader->set);
        delete loader;
    }
    gResourceLoaderCount--;
    memmove(slot, slot + 1, (gResourceLoaderCount - index) * 4);
}


static inline void DestroyLoader(void) {
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (gResourceLoaders[i]->IsIdle()) {
            RemoveIdleLoader(gResourceLoaders[i], &gResourceLoaders[i], i);
            return;
        }
    }
    GamePanic("ResourceLoader::DestroyOne - didn't find an idle ResourceLoader - did you forget to call "
              "ResourceLoader::Unload?");
}

static inline void ReleaseLoader(const char* name) {
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (!strcasecmp(gResourceLoaders[i]->name, name)) {
            ResourceLoader* loader = gResourceLoaders[i];
            if (--loader->refs == 0) {
                loader->set->Finish();
                SafeStrCopy(loader->name, "", 0x20);
            }
            return;
        }
    }
}

static inline int AcquireLoader(const char* name) {
    ResourceLoader* loader;
    int idle = -1;
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (gResourceLoaders[i]->IsIdle()) {
            idle = i;
        } else if (!strcasecmp(gResourceLoaders[i]->name, name)) {
            gResourceLoaders[i]->refs++;
            return 1;
        }
    }
    loader = gResourceLoaders[idle];
    SafeStrCopy(loader->name, name, 0x20);
    if (RestartAsyncResourceSet(loader->set, loader->name)) {
        loader->refs = 1;
        return 1;
    }
    DebugPrint("caruimod: failed to load %s (too big?)", loader->name);
    SafeStrCopy(loader->name, "", 0x20);
    loader->refs = 0;
    return 0;
}

static inline int LoaderReady(const char* name) {
    if (!name[0]) {
        DebugPrint("ResourceLoader: Checking if unnamed resource is loaded???");
        return 0;
    }
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (!strcasecmp(gResourceLoaders[i]->name, name)) {
            return gResourceLoaders[i]->set->Status() == 2;
        }
    }
    return 0;
}


extern "C" {

Vec GetFramePosition(s32 model, const char* name) {
    ValMatrix* joint_frame = 0;
    FindJointMatrixByName(model, name, &joint_frame);
    return joint_frame->origin;
}

}
// Retail retains this diagnostic. The accessor name and invalid-index fallback are unverified.
inline const Vec& CarUIModel::WheelPosition(int index) const {
    if ((u32)index >= sizeof(wheelPos) / sizeof(wheelPos[0])) {
        DebugPrint("%d is not a valid wheel index", index);
        return wheelPos[0];
    }
    return wheelPos[index];
}

extern "C" {

void InitializeCarSlotView(CarUISlotView* slot_view, s32 model, CarUIModel* ui_model) {
    memset(slot_view, 0, sizeof(CarUISlotView));
    slot_view->valid = 1;
    if (ui_model->loaded) {
        for (int i = 0; i < 4; i++) {
            slot_view->wheelY[i] = ui_model->setup.modelOffset.y;
            if (model != -1) {
                slot_view->wheelY[i] -= In(8.0f);
            }
        }
    }
    if (model != -1) {
        const Vec& front_right = GetFramePosition(model, "front_r");
        const Vec& front_left = GetFramePosition(model, "front_l");
        const Vec& rear_center = GetFramePosition(model, "rear_c");
        // PROVISIONAL: the original midpoint vector type and construction are unproven.
        ValV3 mid(Lerp(front_left.x, front_right.x, 0.5f), Lerp(front_left.y, front_right.y, 0.5f), Lerp(front_left.z, front_right.z, 0.5f));
        slot_view->frame.b.z.x = mid.x - rear_center.x;
        slot_view->frame.b.z.y = mid.y - rear_center.y;
        slot_view->frame.b.z.z = mid.z - rear_center.z;
        slot_view->frame.b.x.x = front_right.x - front_left.x;
        slot_view->frame.b.x.y = front_right.y - front_left.y;
        slot_view->frame.b.x.z = front_right.z - front_left.z;
        PSVECCrossProduct(&slot_view->frame.b.z, &slot_view->frame.b.x, &slot_view->frame.b.y);
        PSVECCrossProduct(&slot_view->frame.b.y, &slot_view->frame.b.z, &slot_view->frame.b.x);
        PSVECNormalize(&slot_view->frame.b.x, &slot_view->frame.b.x);
        PSVECNormalize(&slot_view->frame.b.y, &slot_view->frame.b.y);
        PSVECNormalize(&slot_view->frame.b.z, &slot_view->frame.b.z);
        TAddS(&gCarUICameraTarget, &mid, &slot_view->frame.b.z, -1.5566f);
        TAddS(&gCarUICameraTarget, &gCarUICameraTarget, &slot_view->frame.b.y, 1.2283f);
        if (ui_model->loaded) {
            f32 rad = GetTireRadius(ui_model->fwheels);
            f32 back;
            const Vec& wheel = ui_model->WheelPosition(1);
            f32 h = -slot_view->wheelY[1];
            back = -(In(6.0f) + wheel.z);
            slot_view->frame.pos.x = mid.x + slot_view->frame.b.z.x * back;
            slot_view->frame.pos.y = mid.y + slot_view->frame.b.z.y * back;
            slot_view->frame.pos.z = mid.z + slot_view->frame.b.z.z * back;
            f32 zero = 0.0f;
            f32 lift = zero + (h + (-wheel.y + rad));
            slot_view->frame.pos.x = slot_view->frame.pos.x + slot_view->frame.b.y.x * lift;
            slot_view->frame.pos.y = slot_view->frame.pos.y + slot_view->frame.b.y.y * lift;
            slot_view->frame.pos.z = slot_view->frame.pos.z + slot_view->frame.b.y.z * lift;
        } else {
            slot_view->frame.pos = gCarUICameraTarget;
        }
    } else {
        Identity(&slot_view->frame);
    }
}

}  // extern "C"


// PROVISIONAL: original viewport helper API/input ownership is unproven.
static inline void ViewportGeometry(f32 h, const f32& w, const f32& y, const f32& x,
                                    f32& hw, f32& hh, f32& cx, f32& cy) {
    // Retail multiplies by the half constant (0.5f first operand), width before height: the constant is
    // created before the height conversion, so it colours after it (f1).
    hw = w * 0.5f;
    hh = h * 0.5f;
    cy = y + hh;
    cx = x + hw;
}
void CarUIScreen::Camera(int x, int y, int w, int h, f32 yaw, f32 pitch) {
    if (gCarUITrackScene || mode == 0) {
        f32 d = dist;
        f32 offX = 0.0f;
        f32 b;
        f32 offY = offX;
        int w2 = (f32)ceil(w / GetWidescreenScale());
        f32 hw;
        f32 hh;
        f32 cx;
        f32 cy;
        x -= (w2 - w) / 2;
        ViewportGeometry((f32)h, (f32)w2, (f32)y, (f32)x, hw, hh, cx, cy);
        f32 proj;
        f32 dummy;
        GetProjectionParams(&proj, &dummy, &dummy, &dummy);
        f32 aspect = (proj * hh) / hw;
        if (aspect > proj) {
            pitch *= 3.0f;
        }
        if (state.active) {
            f32 l = (f32)state.x - cx;
            f32 t = (f32)state.y - cy;
            f32 r = l + (f32)state.w;
            b = t + (f32)state.h;
            f32 p = MaxF(0.01f, proj);
            f32 f = hw / p;
            f32 a1 = (f32)AbsD((f32)atan(l / f));
            f32 a2 = (f32)AbsD((f32)atan(r / f));
            f32 ax;
            if (l < 0.0f && r > 0.0f) {
                ax = a1 + a2;
            } else {
                ax = (f32)AbsD(a2 - a1);
            }
            f32 b1 = (f32)AbsD((f32)atan(t / f));
            f32 b2 = (f32)AbsD((f32)atan(b / f));
            f32 ay;
            if (t < 0.0f && b > 0.0f) {
                ay = b1 + b2;
            } else {
                ay = (f32)AbsD(b2 - b1);
            }
            ax = MIN(ax, ay);
            f32 s = sin(0.5f * ax);
            s = 0.01f > s ? 0.01f : s;
            d = 3.190296f / s;
            f32 mx = 0.5f * (l + r);
            f32 my = 0.5f * (t + b);
            offX = mx * (proj * d) / hw;
            offY = my * (-aspect * d) / hh;
        }
        CarUISlotView pose;
        if (gCarUITrackScene) {
            GetMinWorldSlot(index, &pose);
        } else {
            InitializeCarSlotView(&pose, bg, model);
        }
        // PROVISIONAL: original pitch-workspace lifetime and borrowed multiply input.
        Mtx33 rx;
        Mtx33* rotation = &rx;
        Mtx33* m = (Mtx33*)&cam;
        for (int i = 0; i < 400; i++) {
            f32 c = cos(pitch);
            f32 s = sin(pitch);

            rx.x.x = 1.0f;
            rx.x.y = 0.0f;
            rx.x.z = 0.0f;
            rx.y.x = 0.0f;
            rx.y.y = c;
            rx.y.z = s;
            rx.z.x = 0.0f;
            rx.z.y = -s;
            rx.z.z = c;
            f32 c2 = cos(yaw);
            f32 s2 = sin(yaw);
            cam.b.x.x = c2;
            cam.b.x.y = 0.0f;
            cam.b.y.x = 0.0f;
            cam.b.x.z = -s2;
            cam.b.y.y = 1.0f;
            cam.b.y.z = 0.0f;
            cam.b.z.x = s2;
            cam.b.z.y = 0.0f;
            cam.b.z.z = c2;
            Mat3Mul(m, rotation, m);
            TAddS(&cam.pos, &gCarUICameraTarget, &cam.b.z, -d);
            // PROVISIONAL: original camera-axis translation grouping is unproven.
            TAddS(&cam.pos, &cam.pos, &cam.b.x, -offX);
            f32 clearance;
            f32 ny = -offY;
            TAddS(&cam.pos, &cam.pos, &cam.b.y, ny);
            clearance = 2.0f * aspect;
            if (!gCarUITrackScene) {
                break;
            }
            f32 ground = GetHeightfieldHeight(0, cam.pos.x, cam.pos.z);
            if (ground + clearance < cam.pos.y) {
                break;
            }
            pitch += 1.5707964f / 800.0f;
        }
    } else {
        Identity(&cam);
        TurnEuler(&cam.b, RVec3(0.0f, yaw, 0.0f));
        TurnEuler(&cam.b, RVec3(pitch, 0.0f, 0.0f));
        f32 rideHeightv = model->rideHeight;
        cam.pos.y -= rideHeightv;
        cam.pos.z -= dist;
        cam.pos.y += camOffset.y;
        cam.pos.x += camOffset.x;
        cam.pos.z += camOffset.z;
        MulVecM(&cam.pos, &cam.pos, &cam.b);
    }
}

void CarUIScreen::Init(const char* view) {
    shine = 0;
    unk11C = 0.0f;
    nextTint = 0;
    tint = 0;
    pending = 0;
    time = 1.5f;
    Identity(&cam);
    unkD8 = -1;
    dist = 6.0f;
    camOffset.x = 0.0f;
    camOffset.y = 0.0f;
    camOffset.z = 0.0f;
    carName[0] = 0;
    loadName[0] = 0;
    loading[0] = 0;
    loaded[0] = 0;
    anim = 0xFF000000;
    if (view) {
        LoadView(view);
    }
    tex = LoadTextureByName("showtile.tex", 0);
    CreateLoader();
    CreateLoader();
    model = new ("CarUISM") CarUIModel;
    Activate();
}

void CarUIScreen::LoadView(const char* view) {
    const char* file = "carview.val";
    if (ResourceExists(file)) {
        ValueTable* table = LoadValueTable(file);
        if (table->HasChild(view)) {
            ValueNode* node = table->FindChild(view);
            dist = node->GetFloat("camera_dist", 6.0f);
            const ValVec3& v = node->GetVec3Or("camera_offset", ValV3(0.0f, 0.0f, 0.0f));
            camOffset.x = v.x;
            camOffset.y = v.y;
            camOffset.z = v.z;
            ValueNode* w = node->FindChild("wheels");
            if (w) {
                gCarUIWheelHits[0].hit = w->GetFloat("lf_hit", 0.0f);
                gCarUIWheelHits[0].angle = w->GetFloat("lf_angle", 0.0f);
                gCarUIWheelHits[1].hit = w->GetFloat("rf_hit", 0.0f);
                gCarUIWheelHits[1].angle = w->GetFloat("rf_angle", 0.0f);
                gCarUIWheelHits[2].hit = w->GetFloat("lr_hit", 0.0f);
                gCarUIWheelHits[2].angle = w->GetFloat("lr_angle", 0.0f);
                gCarUIWheelHits[3].hit = w->GetFloat("rr_hit", 0.0f);
                gCarUIWheelHits[3].angle = w->GetFloat("rr_angle", 0.0f);
            }
        } else {
            DebugPrint("CarUIModel: Can't find Val table %s in Val file %s!!!", view, file);
        }
        FreeValueTable(table);
    } else {
        DebugPrint("CarUIModel: Can't load Valfile %s!!!!", file);
    }
}

extern "C" {

void LoadCarUIResources(int environment_maps) {
    WaitForResourceSet("hobbyset.res");
    WaitForResourceSet("part.res");
    WaitForResourceSet("race.res");
    WaitForAsyncResourceSet("swlmap.tex");
    LoadEnvironmentMaps(environment_maps != 0);
    InitWheelMods();
    gCarUITrackScene = 0;
    InitUIStuntEmitters();
}

void FreeCarUIAssets(void) {
    if (gCarUITrackScene) {
        ShutdownGroundVis();
        ShutdownMinWorld();
    }
    FreeUIStuntEmitters();
    FreeWheelMods();
    FreeEnvMaps();
    ClearTextureRemaps();
}

}  // extern "C"

CarUIScreen::CarUIScreen(int m) {
    mode = m;
    Init(0);
}

CarUIScreen::~CarUIScreen(void) {
    Deactivate();
    delete model;
    gxForgetTexture(tex);
    DestroyLoader();
    DestroyLoader();
}

void CarUIScreen::UnloadModel(void) { model->Unload(); }

int CarUIScreen::ModelLoaded(void) { return model->loaded; }

void CarUIScreen::SetAnim(u32 a) { anim = a; }

void CarUIScreen::SetShine(u8 a) { shine = a; }

void CarUIScreen::SetCar(const char* name) {
    if (loading[0]) {
        ReleaseLoader(loading);
        loading[0] = 0;
    }
    SafeStrCopy(carName, name, 0x20);
    pending = 1;
    if (loaded[0]) {
        requestTime = GetElapsedSeconds();
    } else {
        requestTime = -10000.0f;
    }
}

void CarUIScreen::Unk10(void) {}

void CarUIScreen::Unk24(void) {}

void CarUIScreen::Activate(void) {
    if (gCarUIViewCount == 0) {
        LoadCarUIResources(mode);
    }
    if (gCarUITrackScene) {
        CreateMinWorldCar();
        UpdateMinWorld(0.02f);
        bg = mrModelLoad("sky.mod", 0, 0);
    } else {
        bg = -1;
        if (mode == 0) {
            bg = mrModelLoad("cc_back.mod", 0, 0);
        }
    }
    index = gCarUIViewCount;
    gCarUIViewCount++;
    gCarUIScreens[index] = this;
    pitch = 0.197f;
    yaw = 2.452f;
    unkA4 = 0.059f;
}

void CarUIScreen::Deactivate(void) {
    model->Unload();
    if (loaded[0]) {
        ReleaseLoader(loaded);
    }
    if (loading[0]) {
        ReleaseLoader(loading);
    }
    if (gCarUITrackScene) {
        ReleaseMinWorld();
    }
    if (bg != -1) {
        mrModelUnload(bg);
        bg = -1;
    }
    loaded[0] = 0;
    loading[0] = 0;
    loadName[0] = 0;
    carName[0] = 0;
    if (--gCarUIViewCount == 0) {
        FreeCarUIAssets();
    }
}


void CarUIScreen::Update(int x, int y, int w, int h, f32 dt) {
    gCarUIFrameTime = dt;
    if (IsTakingScreenshot()) {
        dt = 0.0f;
        gCarUIFrameTime = dt;
    }
    if (index == 0) {
        gCarUITotalTime += dt;
    }
    if (gCarUITrackScene && index == 0) {
        UpdateMinWorld(dt);
    }
    int ready = 0;
    if (pending && GetElapsedSeconds() - requestTime > 0.45f) {
        ready = 1;
    }
    if (ready && !loading[0]) {
        pending = 0;
        SafeSprintf(loading, 0x20, "%s.car", carName);
        SafeStrCopy(loadName, carName, 0x20);
        if (!AcquireLoader(loading)) {
            DebugPrint("caruimod: load failed (%s)", loading);
            loading[0] = 0;
        }
    } else if (loading[0] && LoaderReady(loading)) {
        if (loaded[0]) {
            model->Unload();
            ReleaseLoader(loaded);
        }
        model->Load(loadName);
        SetShine((FindVehicleNamed(loadName, 0)->flags >> 2) & 1);
        if (gCarUITrackScene) {
            SetupMinWorldCar(index, &model->setup);
        }
        SafeStrCopy(loaded, loading, 0x20);
        loading[0] = 0;
        CarUIModel* nm = model;
        loadName[0] = 0;
        nm->animSet = nm->anim = anim;
        tint = nextTint;
    }
    if (!loading[0]) {
        CarUIModel* m = model;
        if (m->loaded && !pending) {
            u32 want = anim;
            if (m->anim != want) {
                if (m->anim != 0) {
                    f32 t = LerpRange(0.0f, 0.25f, 0.0f, 1.0f, GetElapsedSeconds() - m->start);
                    m->animSet = LerpPackedColor(m->animSet, m->anim, Ease(t));
                } else {
                    m->animSet = want;
                }
                m->anim = want;
                m->start = GetElapsedSeconds();
            }
        }
    }
    time = time + dt;
    if (!model->loaded) {
        if (time > 2.0f) {
            yaw = yaw + (6.2831855f / 15.0f) * dt;
            pitch = Lerp(pitch, 0.197f, 0.02f);
        }
        Camera(x, y, w, h, yaw, pitch);
    } else {
        f32 box[6];
        GetModelBox(model->model, (Vec*)box);
        GetModelRadius(model->model);
        // The box diagonal: retail computes it and drops the result (its user was stripped).
        sqrt(Sq(box[1] - box[0]) + Sq(box[3] - box[2]) + Sq(box[5] - box[4]));
        sqrt(2.0);
        if (index == 0) {
            SetMenuParticleTimeStep(gCarUITotalTime);
            for (int i = 0; i < gCarUIViewCount; i++) {
                if (gCarUIScreens[i]->shine) {
                    Vec off;
                    off.x = 0.0f;
                    off.y = 0.0f;
                    off.z = 0.0f;
                    if (mode == 0) {
                        CarUISlotView p;
                        if (gCarUITrackScene) {
                            GetMinWorldSlot(i, &p);
                        } else {
                            InitializeCarSlotView(&p, bg, model);
                            TScale(&p.shadow, &p.frame.b.z, -Mph(30.0f));
                        }
                        off = p.shadow;
                    }
                    EmitUIStuntSpin(&gCarUIScreens[i]->model->frame, &off, 1.0f, 2.5f, 1.0f);
                }
            }
            UpdateMenuParticles();
        }
        f32 b;
        f32 c;
        f32 a;
        f32 d;
        GetProjectionParams(&a, &b, &c, &d);
        if (time > 2.0f) {
            yaw = yaw + (6.2831855f / 15.0f) * dt;
            pitch = Lerp(pitch, 0.197f, 0.02f);
        }
        Camera(x, y, w, h, yaw, pitch);
    }
}

void CarUIScreen::SetupCamera(void) {
    Vec t;
    t.x = 0.0f;
    t.y = 0.0f;
    t.z = 0.0f;
    if (mode == 0) {
        CarUISlotView p;
        if (gCarUITrackScene) {
            GetMinWorldSlot(index, &p);
        } else {
            InitializeCarSlotView(&p, bg, model);
        }
        t = p.frame.pos;
    }
    UpdateEnvMaps(&cam, &t, 0);
    if (!gCarUIClearWarned) {
        gCarUIClearWarned = 1;
        DebugPrint("%s", "GC: CarUIModel is clearing screen");
    }
    if (!gCarUIBackgroundWarned) {
        gCarUIBackgroundWarned = 1;
        DebugPrint("%s", "GC: because this screen has no background right now");
    }
    if (!gCarUIEnvMapWarned) {
        gCarUIEnvMapWarned = 1;
        DebugPrint("%s", "GC: and the GC envmap stomps the backbuffer");
    }
    if (!gCarUIBackbufferWarned) {
        gCarUIBackbufferWarned = 1;
        DebugPrint("%s", "GC: so no one is actually clearing the backbuffer besides me");
    }
    SetRenderClearColor(0);
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    ClearRenderScreen(-1);
}

struct LightDirs {
    Vec d[3];
};


void CarUIScreen::DrawLights(void) {
    LightDirs dirs = {{{0.7f, -0.7f, 0.0f}, {0.0f, -0.7f, 0.7f}, {-0.7f, -0.7f, 0.0f}}};
    CarUIFrame f;
    Vec l;
    Vec up;
    ValVec3 z;
    ValVec3 y;
    ValVec3 x;
    for (int i = 0; i < sizeof(dirs) / sizeof(dirs.d[0]) + 1; i++) {
        f = *GetCameraMatrix();
        f.b.y.y = 1.0f;
        f.b.x.y = 0.0f;
        f.b.z.y = 0.0f;
        SetVec(&x, f.b.x.x, 0.0f, f.b.x.z);
        SetVec(&z, f.b.z.x, 0.0f, f.b.z.z);
        PSVECCrossProduct(&z, &x, &y);
        PSVECNormalize(&x, &x);
        PSVECNormalize(&y, &y);
        PSVECCrossProduct(&x, &y, &z);
        f.b.x = x;
        f.b.y = y;
        f.b.z = z;
        const Vec* d;
        if (i > 0) {
            d = &dirs.d[i - 1];
        } else {
            up.x = 0.0f;
            up.y = 1.0f;
            up.z = 0.0f;
            d = &up;
        }
        MulVecM(&l, d, &f.b);
        SetRenderLightDirection(&l);
        if (BeginShadowAlphaDraw(0x14000000)) {
            if (model->loaded) {
                model->DrawShadow();
            }
            CopyScreenTexture();
        }
    }
}

struct FloorVtx {
    Vec pos;    // offset 0x0
    u32 color;  // offset 0xC
    f32 s;      // offset 0x10
    f32 t;      // offset 0x14
};

// PROVISIONAL: real vertex input ownership; the original helper API is unproven.
static inline void SetFloorVertex(FloorVtx* dst, f32 x, f32 y, f32 z, u32 color) {
    dst->pos.x = x;
    dst->pos.y = y;
    dst->pos.z = z;
    dst->s = 1.333f * x;
    dst->t = 1.333f * z;
    dst->color = color;
}
void CarUIScreen::DrawFloor(f32 a, u32 color) {
    f32 z0;
    FillScreen(-1);
    CarUIFrame saved = *GetCameraMatrix();
    CarUIFrame f = saved;
    f.pos.y *= -1.0f;
    CarUIModel* m = model;
    if (m->loaded) {
        f32 ride = m->rideHeight;
        f32 rad = GetTireRadius(m->fwheels);
        f.pos.y = f.pos.y + (m->wheels[0].pos.y + (m->frame.pos.y - ride) - rad - 0.03f);
    }
    f.b.x.y *= -1.0f;
    f.b.y.y *= -1.0f;
    f.b.z.y *= -1.0f;
    SetRenderCamera(&f);
    if (model->loaded) {
        if (shine) {
            SetStuntFog(a, color);
        }
        model->Draw();
        if (shine) {
            RestoreUIStuntFog();
            DrawMenuParticles();
        }
    }
    SetRenderCamera(&saved);
    FillScreen(0x40FFFFFF);
    m = model;
    f32 y;
    if (m->loaded) {
        y = m->wheels[0].pos.y - GetTireRadius(m->fwheels);
    } else {
        y = 0.0f;
    }
    FloorVtx vertices[301];
    u16 idx[150 * 9];
    vertices[0].pos.y = y;
    vertices[0].pos.x = 0.0f;
    vertices[0].pos.z = 0.0f;
    vertices[0].s = 0.0f;
    vertices[0].t = 0.0f;
    vertices[0].color = 0x20FFFFFF;
    f32 step = 6.2831855f / 150.0f;
    int i;
    for (i = 0; i < 150; i++) {
        f32 fi = i;
        f32 c = 1.333f * (f32)cos(fi * step);
        f32 s = 1.333f * (f32)sin(fi * step);
        z0 = 2.5f * s;
        SetFloorVertex(&vertices[1 + i * 2], 2.5f * c, y, z0, 0x20FFFFFF);
        SetFloorVertex(&vertices[2 + i * 2], 5.0f * c, y, 5.0f * s, 0x00FFFFFF);
    }
    u16* triangle_indices;
    for (i = 0; i < 150; i++) {
        triangle_indices = &idx[i * 9];
        triangle_indices[0] = 0;
        triangle_indices[1] = i * 2 + 1;
        triangle_indices[2] = i * 2 + 3;
        triangle_indices[3] = i * 2 + 1;
        triangle_indices[4] = i * 2 + 2;
        triangle_indices[5] = i * 2 + 3;
        triangle_indices[6] = i * 2 + 3;
        triangle_indices[7] = i * 2 + 2;
        triangle_indices[8] = i * 2 + 4;
        for (int k = 0; k < 9; k++) {
            if (triangle_indices[k] > 300) {
                triangle_indices[k] -= 300;
            }
        }
    }
    BeginTexturedDrawWorld(tex);
    mrDrawIndexedColorTriangles(vertices, 301, idx, 1350);
    EndTexturedDraw();
}

struct ColorState {
    u32 color;  // offset 0x0
    f32 a;      // offset 0x4
    f32 b;      // offset 0x8
    f32 c;      // offset 0xC
    u8 alpha;   // offset 0x10
};

void CarUIScreen::Draw(void) {
    CarUIFrame saved = *GetCameraMatrix();
    CarUISlotView p;
    if (gCarUITrackScene) {
        GetMinWorldSlot(index, &p);
        for (int i = 0; i < 4; i++) {
            p.wheelY[i] = p.wheelY[i] < -In(12.0f) ? p.wheelY[i] : -In(12.0f);
        }
    } else {
        InitializeCarSlotView(&p, bg, model);
    }
    SetupCameraProjection(1.0f, 2250.0f, GetCameraFovAngle());
    SetRenderCamera(&cam);
    SetCarUiLight();
    SetRenderLightScale(1.0f);
    if (mode == 1) {
        SetRenderAmbientColor(0xAAAAC8);
    } else {
        SetRenderAmbientColor(0x555766);
    }
    SetRenderLightColor(0xFFF5D9);
    u8 env[0x30];
    CalculateBillboardFrame(env);
    mrSetBillboardBoneVectors(env);
    f32 refl;
    u32 reflColor;
    UpdateMenuStuntFloorEffect(&unk11C, &refl, &reflColor, gCarUIFrameTime);
    if (model->loaded) {
        model->SetPose(&p.frame, p.wheelY, p.steer);
    }
    if (mode == 1) {
        DrawFloor(refl, reflColor);
    }
    if (bg != -1) {
        CarUIFrame id;
        Identity(&id);
        CarUIFrame* f = &id;
        if (gCarUITrackScene) {
            id.pos.x = cam.pos.x;
            id.pos.y = cam.pos.y;
            id.pos.z = cam.pos.z;
            DrawWholeModel(bg, f);
        } else {
            DrawModelMasked(bg, f, 0, 1);
        }
    }
    if (gCarUITrackScene) {
        BuildVisibleGround(&cam);
        DrawUIGround();
    }
    if (mode == 0 && BeginShadowAlphaDraw(0x50000000)) {
        if (model->loaded) {
            model->DrawShadow();
        }
        CopyScreenTexture();
    }
    if (mode == 1) {
        DrawLights();
    }
    ColorState st;
    if (tint) {
        st.alpha = SetFogEnabled(1);
        st.color = SetFogColor(0xFF000000);
        GetFogRange(&st.a, &st.b, &st.c);
        StoreAndSetFogRange(1.0f, 1.01f, 1.0f);
    } else {
        memset(&st, 0, 0x14);
    }
    if (shine && !tint) {
        SetStuntFog(refl, reflColor);
    }
    if (model->loaded) {
        model->Draw();
    }
    if (shine && !tint) {
        RestoreUIStuntFog();
    }
    if (tint) {
        SetFogColor(st.color);
        StoreAndSetFogRange(st.a, st.b, st.c);
        SetFogEnabled(st.alpha);
    }
    if (bg != -1) {
        CarUIFrame id;
        Identity(&id);
        DrawModelMasked(bg, &id, 0, 2);
    }
    if (shine) {
        DrawMenuParticles();
    }
    SetRenderCamera(&saved);
}

int CarUIScreen::Unk20(void) { return 0; }

void CarUIState::Enter(void) { active = 1; }

void CarUIState::Exit(void) { active = 0; }

void CarUIState::Draw(void) {}
