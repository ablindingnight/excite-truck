// Render state ("mr", 0x802C82C0-0x802CA0A4): the display mode (normal, widescreen, letterbox), the
// viewport and its save/restore object, the camera matrix and its 2D/3D projection setups, the field
// of view with its derived frustum factors, sphere/point visibility tests, fog and clear colours,
// fullscreen and screen-rectangle fills, the "mrDrawList" pooled draw lists and the light
// direction. Names are guesses apart from the messages.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/pool.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"

BOOL OptWidescreen(void);

extern "C" {
double tan(double x);
double atan(double x);
double sin(double x);
double cos(double x);
void DebugPrint(const char* fmt, ...);  // debug print
int GetSystemAspectRatio(void);                   // console widescreen setting
int AreOptionsLoaded(void);                   // prefs loaded
void SetOptionInt(int owner, const char* key, s32 value);
void SyncOptionInt(int owner, const char* key, s32* value);
int RegisterOptionCallback(const char* name, void (*cb)(void));
void RemoveOptionCallback(int handle, void (*cb)(void));
void InitializeModelBuffers(void);
void mrModelEnd(void);
void SetGxFogColor(int r, int g, int b);
void SetGxAmbientColor(int r, int g, int b);
void SetGxLightColor(int r, int g, int b);
void fn_802C7758(void);
void UseLightSetForFrame(int a);
void ResetTextureCacheStats(void);
void BeginGxFrame(void);
void FinishGxFrame(void);
void UpdateTextureCache(void);
void SetGxCamera(void* mtx);
void SetGxViewport(int x, int y, int w, int h);
void SetTextureSizeScale(int w, f32 f);
void ClearGxScreen(u32 color, int a);
void BindTexture(s32);
void ClearBoundTexture(void);
struct ColVtx;
void DrawColVtxTriangles(ColVtx* verts, int unused, u16* idx, int n);
int BeginTriStrip(int prim);
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip);  // tristrip: adds a vertex
void EndTriStrip(void);
void SetRenderTexture(int a);
void SetGxProjection(f32 a, f32 b, f32 fov, f32 aspect);
void SetGxTevAlpha(f32 a);
void SetGxLightDirection(void* v, f32 a);
f32 fn_802D93E0(void);
int BeginShadowAlphaPass(int a);
void DrawShadowAlphaBuffer(int a);
void SetupRenderState(void);
void SetCullMode(int a);
void* CreateGenericDrawList(int a);
void DeleteGenericDrawList(void* p);
void AddTriangleStrip(void* p, f32 x, f32 y, f32 z, int a, f32 s, f32 t, int b);
void DrawGenericDrawList(void* p);
}

void* operator new(size_t size, const char* tag);

extern f32 __float_epsilon[];  // FLT_EPSILON
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height

// MrVec: rvec.h's RVec3.
// Camera: common.h's PlainValMatrix.
#include "game/viewport.h"


// A pooled triangle strip that is drawn only when its bounding sphere is on screen.
struct DrawListWrapper {
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);
    DrawListWrapper(int id);
    ~DrawListWrapper(void);
    void Add(int a, int b, f32 x, f32 y, f32 z, f32 s, f32 t);
    void Draw(void);

    void* fx;    // offset 0x0
    VecP pos;    // offset 0x4
    f32 radius;  // offset 0x10
    s32 count;   // offset 0x14
};

static inline f32 fabsf(f32 x) { return __fabs(x); }

static inline BOOL Equal(f32 a, f32 b) { return fabsf(a - b) <= __float_epsilon[0]; }


s32 gRenderDepthMode;  // depth mode
u8 lbl_8055FC34;
u8 gRenderCameraSaved;  // camera saved
f32 gCameraNear;  // near
f32 gCameraFar;  // far
f32 gCameraFovAngle;  // fov
f32 gCameraTanHalfFov;  // tan(fov / 2)
f32 gCameraSinHalfFov;  // sin(fov / 2)
f32 gEffectiveFov;  // effective fov
f32 gCameraTanHalfFovY;
f32 gCameraSecHalfFov;
f32 gCameraSecHalfFovY;
s32 gViewportX;  // viewport
s32 gViewportY;
s32 gViewportWidth;
s32 gViewportHeight;
f32 gViewportAspect;  // viewport aspect
s32 gRenderDrawState;  // draw state
u8 gIgnoreScreenScale;   // 2D
bool gRenderTextureWidescreenFov;
u32 gRenderFogColor;  // fog colour
u32 gRenderAmbientColor;
u32 gRenderLightColor;
s32 gShadowAlphaColor;
f32 gProjectionScale;
u8 gWidescreenDisplay;  // widescreen
u8 gLetterbox;  // letterbox
u8 lbl_8055FC8E;
u8 gStripDrawOpen;
s32 gDisplayType;  // display type
u8 gFullscreenAddWarned;
s32 gDrawListWrapperPoolUsers;  // draw lists alive
Pool* gDrawListWrapperPool;
u32 gRenderClearColor = 0xFF7F7F7F;  // clear colour
f32 gRenderLightScale = 1.0f;        // light
f32 gWidescreenScale = 1.0f;        // horizontal squeeze
f32 gLetterboxScale = 1.0f;        // vertical squeeze
s32 gRenderOptionCallback = -1;          // prefs callback
PlainValMatrix gSavedRenderCamera;  // saved camera
PlainValMatrix gRenderCamera;  // camera
RVec3 gRenderLightDir(0.0f, -1.0f, 0.0f);  // light direction
// The saved near/far planes and the current field of view.
struct FovState {
    f32 near;     // offset 0x0
    f32 far;      // offset 0x4
    f32 fov;      // offset 0x8
    f32 pad[10];  // offset 0xC
};

FovState gCameraProjection;

extern "C" {
void SetRenderViewport(int x, int y, int w, int h);
void SetupCameraProjection(f32 near, f32 far, f32 fov);
s32 SwapCullMode(s32 mode);
void BeginTexturedDrawWorld(int a);
void Begin2DDraw(int a);
void EndTexturedDraw(void);
void Begin2DUntexturedDraw(void);
void End2DDraw(void);
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color);
void ApplyRenderLightScale(void);
int IsSphereOnScreen(const VecP* p, f32 r);
}

extern "C" {

void fn_802C82C0(void) {}

void SetDisplayType(int type) {
    if (OptWidescreen() || GetSystemAspectRatio() == 1) {
        type = 1;
    }
    gDisplayType = type;
    if (AreOptionsLoaded()) {
        SetOptionInt(1, "display_type", gDisplayType);
    }
    gWidescreenDisplay = 0;
    gWidescreenScale = 1.0f;
    gLetterboxScale = 1.0f;
    gLetterbox = 0;
    switch (type) {
    case 0:
        DebugPrint("mr: normal mode");
        break;
    case 1:
        DebugPrint("mr: widescreen mode");
        gWidescreenDisplay = 1;
        gWidescreenScale = 0.75f;
        break;
    case 2:
        DebugPrint("mr: letterbox mode");
        gLetterbox = 1;
        gWidescreenScale = 0.75f;
        gLetterboxScale = 0.75f;
        break;
    }
}

s32 GetDisplayType(void) { return gDisplayType; }

void InitializeRenderer(void) {
    int n = 10;
    VecP* b = (VecP*)&gRenderCamera;
    b[0].x = 1.0f;
    b[0].y = 0.0f;
    b[0].z = 0.0f;
    b[1].x = 0.0f;
    b[1].y = 1.0f;
    b[1].z = 0.0f;
    b[2].x = 0.0f;
    b[2].y = 0.0f;
    b[2].z = 1.0f;
    b[3].x = 0.0f;
    b[3].y = 0.0f;
    b[3].z = 0.0f;
    gViewportX = 0;
    gViewportY = 0;
    gViewportWidth = n;
    gViewportHeight = n;
    gViewportAspect = (f32)n / (f32)n;
    InitializeModelBuffers();
    lbl_8055FC34 = 0;
    SetupCameraProjection(1.0f, 100.0f, DegToRad(75.0f));
    gRenderDrawState = 0;
    SetGxFogColor(0xC9, 0xC9, 0xEB);
    fn_802C7758();
    SetDisplayType(0);
    SwapCullMode(0);
    if (AreOptionsLoaded()) {
        SyncOptionInt(1, "display_type", &gDisplayType);
        gRenderOptionCallback = RegisterOptionCallback("mr", fn_802C82C0);
    }
}

void ShutdownRenderState(void) {
    if (AreOptionsLoaded()) {
        RemoveOptionCallback(gRenderOptionCallback, fn_802C82C0);
        gRenderOptionCallback = -1;
    }
    mrModelEnd();
}

void BeginRenderFrame(void) {
    gRenderDrawState = 1;
    ResetTextureCacheStats();
    BeginGxFrame();
}

void FinishRenderFrame(void) {
    FinishGxFrame();
    UpdateTextureCache();
    gRenderDrawState = 0;
}

void SetupCameraOrientation(PlainValMatrix* cam, const VecP* eye, const VecP* target) {
    VecP up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    cam->origin = *eye;
    cam->basis.z.x = target->x - eye->x;
    cam->basis.z.y = target->y - eye->y;
    cam->basis.z.z = target->z - eye->z;
    PSVECNormalize((const Vec*)&cam->basis.z, (Vec*)&cam->basis.z);
    PSVECCrossProduct((const Vec*)&up, (const Vec*)&cam->basis.z, (Vec*)&cam->basis.x);
    PSVECNormalize((const Vec*)&cam->basis.x, (Vec*)&cam->basis.x);
    PSVECCrossProduct((const Vec*)&cam->basis.z, (const Vec*)&cam->basis.x, (Vec*)&cam->basis.y);
}

void SetRenderCamera(const PlainValMatrix* cam) {
    gRenderCamera = *cam;
    SetGxCamera(&gRenderCamera);
}

PlainValMatrix* GetCameraMatrix(void) { return &gRenderCamera; }

void SetRenderClearColor(u32 color) { gRenderClearColor = color; }

}  // extern "C"

Viewport::Viewport(int x, int y, int w, int h) {
    this->x = gViewportX;
    this->y = gViewportY;
    this->w = gViewportWidth;
    this->h = gViewportHeight;
    SetRenderViewport(x, y, w, h);
}

Viewport::~Viewport(void) { SetRenderViewport(x, y, w, h); }

extern "C" {

void SetRenderViewport(int x, int y, int w, int h) {
    if (!gIgnoreScreenScale && gLetterbox) {
        int mid = gScreenHeight / 2;
        int ny = mid + (int)(0.5f + gLetterboxScale * (y - mid));
        h = (int)(0.5f + h * gLetterboxScale);
        y = ny;
    }
    gViewportWidth = w;
    gViewportX = x;
    gViewportY = y;
    gViewportHeight = h;
    gViewportAspect = (f32)w / (f32)h;
    SetGxViewport(x, y, w, h);
    SetTextureSizeScale(w, gCameraTanHalfFov);
}

void ClearRenderScreen(int a) { ClearGxScreen(gRenderClearColor, a & 1); }

void fn_802C88CC(u32 color) { ClearGxScreen(color, 1); }

f32 GetDistanceToCamera(const VecP* p) { return PSVECDistance((const Vec*)&gRenderCamera.origin, (const Vec*)p); }

f32 GetSquaredDistanceToCamera(const VecP* p) { return PSVECSquareDistance((const Vec*)&gRenderCamera.origin, (const Vec*)p); }

}  // extern "C"

extern "C" {

void GetScreenCameraFrame(PlainValMatrix* m) {
    f32 d = 0.5f * gViewportWidth / gCameraTanHalfFov;
    d *= 1.0f / gWidescreenScale;
    m->basis.x.x = 1.0f;
    m->basis.x.y = 0.0f;
    m->basis.x.z = 0.0f;
    m->basis.y.x = 0.0f;
    m->basis.y.y = -1.0f;
    m->basis.y.z = 0.0f;
    m->basis.z.x = 0.0f;
    m->basis.z.y = 0.0f;
    m->basis.z.z = 1.0f;
    m->origin.Set(gViewportX + 0.5f * gViewportWidth, gViewportY + 0.5f * gViewportHeight, -d);
}

void Get2DViewMatrix(PlainValMatrix* m) {
    f32 d = 0.5f * gViewportWidth / gCameraTanHalfFov;
    if (!gIgnoreScreenScale) {
        d *= 1.0f / gWidescreenScale;
    }
    f32 sq = gIgnoreScreenScale ? 1.0f : 1.0f / gWidescreenScale;
    m->basis.x.x = sq;
    m->basis.x.y = 0.0f;
    m->basis.x.z = 0.0f;
    m->basis.y.x = 0.0f;
    m->basis.y.y = -1.0f;
    m->basis.y.z = 0.0f;
    m->basis.z.x = 0.0f;
    m->basis.z.y = 0.0f;
    m->basis.z.z = 1.0f;
    m->origin.Set(gViewportX + 0.5f * gViewportWidth, gViewportY + 0.5f * gViewportHeight, -d);
}

void GetRenderCamera(PlainValMatrix* out) { *out = gRenderCamera; }

void BeginTexturedDraw(int a) {
    BindTexture(a);
    gRenderDrawState = 2;
}

void BeginTexturedDrawWithMatrix(int a, int b) {
    UseLightSetForFrame(b);
    BeginTexturedDraw(a);
}

void BeginTexturedDrawWorld(int a) {
    fn_802C7758();
    BeginTexturedDraw(a);
}

void Begin2DDraw(int a) {
    PlainValMatrix m;
    gSavedRenderCamera = gRenderCamera;
    gRenderCameraSaved = 1;
    Get2DViewMatrix(&m);
    SetRenderCamera(&m);
    BeginTexturedDrawWorld(a);
}

void Begin2DDrawUnscaled(int a) {
    PlainValMatrix m;
    gSavedRenderCamera = gRenderCamera;
    gRenderCameraSaved = 1;
    GetScreenCameraFrame(&m);
    SetRenderCamera(&m);
    BeginTexturedDrawWorld(a);
}

void EndTexturedDraw(void) {
    gRenderDrawState = 1;
    if (gRenderCameraSaved) {
        SetRenderCamera(&gSavedRenderCamera);
    }
    gRenderCameraSaved = 0;
}

void fn_802C8DB8(void* v, int nv, u16* idx, int ni) { DrawColVtxTriangles((ColVtx*)v, nv, idx, ni); }

int BeginStripDraw(int prim) {
    if (BeginTriStrip(prim)) {
        gStripDrawOpen = 1;
        gRenderDrawState = 6;
        return 1;
    }
    return 0;
}

}  // extern "C"

extern "C" {

void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip) {
    u8 open = 0;
    if (gStripDrawOpen && !AddStripVertex(x, y, z, u, v, color, strip)) {
        open = 1;
    }
    gStripDrawOpen = open;
}

void EndStripDraw(void) {
    EndTriStrip();
    gRenderDrawState = 2;
}

// World point to screen: camera space first (the camera read as twelve floats: three axes, then the position),
// then the viewport mapping.
void TransformWorldToScreen(const VecP* p, VecP* out) {
    const f32* m = (const f32*)&gRenderCamera;
    f32 z;
    f32 y;
    f32 x = p->x - m[9];
    out->x = x;
    y = p->y - m[10];
    out->y = y;
    z = p->z - m[11];
    out->z = z;
    f32 ry = m[1];
    f32 rz = m[2];
    f32 vx = x * m[0] + y * ry + z * rz;
    f32 uy = m[4];
    f32 uz = m[5];
    f32 vy = x * m[3] + y * uy + z * uz;
    f32 fy = m[7];
    f32 fz = m[8];
    f32 vz = x * m[6] + y * fy + z * fz;
    out->x = vx;
    out->y = vy;
    out->z = vz;
    f32 depth = gCameraNear > out->z ? gCameraNear : out->z;
    f32 k = 1.0f / (gCameraTanHalfFov * depth);
    f32 sx = k * out->x;
    f32 sy = gViewportAspect * (k * -out->y);
    out->x = gViewportX + 0.5f * gViewportWidth * (1.0f + sx);
    out->y = gViewportY + 0.5f * gViewportHeight * (1.0f + sy);
}

f32 GetViewportAspect(void) { return gViewportAspect; }

int IsScreenPointVisible(const VecP* p, f32 r) {
    int in = 0;
    if (p->z > gCameraNear + __float_epsilon[0] && p->z < gCameraFar - __float_epsilon[0] && p->x >= gViewportX - r &&
        p->x < r + (gViewportX + gViewportWidth) && p->y >= gViewportY - r &&
        p->y < r + (gViewportY + gViewportHeight)) {
        in = 1;
    }
    return in;
}

int IsOutsideScene(void) { return gRenderDrawState == 0; }

void BeginWeatherDraw(int a) {
    Begin2DDraw(a);
    gRenderDrawState = 3;
}

void EndWeatherDraw(void) {
    gRenderDrawState = 2;
    EndTexturedDraw();
}

void DrawTexturedScreenRect(int x0, int y0, int x1, int y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    if (BeginTriStrip(4)) {
        AddStripVertex(x1, y0, 0.0f, u1, v0, color, 0);
        AddStripVertex(x0, y0, 0.0f, u0, v0, color, 0);
        AddStripVertex(x1, y1, 0.0f, u1, v1, color, 1);
        AddStripVertex(x0, y1, 0.0f, u0, v1, color, 1);
        EndTriStrip();
    }
}

void SetRenderToTexture(int a, int b) {
    if (a != -1 && a != -2) {
        gRenderTextureWidescreenFov = b == 1;
        gIgnoreScreenScale = 1;
    } else {
        gIgnoreScreenScale = 0;
        gRenderTextureWidescreenFov = 0;
    }
    SetRenderTexture(a);
}

void Begin2DUntexturedDraw(void) { Begin2DDraw(-1); }

void End2DDraw(void) { EndTexturedDraw(); }

void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color) {
    if (BeginTriStrip(4)) {
        AddStripVertex(x1, y0, 0.0f, 0.0f, 0.0f, color, 0);
        AddStripVertex(x0, y0, 0.0f, 0.0f, 0.0f, color, 0);
        AddStripVertex(x1, y1, 0.0f, 0.0f, 0.0f, color, 1);
        AddStripVertex(x0, y1, 0.0f, 0.0f, 0.0f, color, 1);
        EndTriStrip();
    }
}

void FillScreen(u32 color) {
    Begin2DUntexturedDraw();
    DrawFilledRect(0, 0, gScreenWidth, gScreenHeight, color);
    End2DDraw();
}

void mrFullscreenAdd(u32) {
    if (gFullscreenAddWarned) {
        return;
    }
    gFullscreenAddWarned = 1;
    DebugPrint("%s", "mrFullscreenAdd NOT SUPPORTED!  ANDREW_H IS LAME!");
}

int TestPointVisibility(const VecP* p, u8* visible, f32* depth, f32 r) {
    if (visible) {
        *visible = 1;
    }
    PlainValMatrix* c = &gRenderCamera;
    VecP d;
    d.x = p->x - c->origin.x;
    d.y = p->y - c->origin.y;
    d.z = p->z - c->origin.z;
    f32 z = PSVECDotProduct((const Vec*)&d, (const Vec*)&c->basis.z);
    if (z < gCameraNear - r || z > gCameraFar + r) {
        return 0;
    }
    if (z - r > gCameraFar - 0.15f * gCameraFar) {
        return 0;
    }
    f32 x = fabsf(PSVECDotProduct((const Vec*)&d, (const Vec*)&c->basis.x));
    f32 lim = z * gCameraTanHalfFov;
    f32 m = MaxF(0.0f, lim);
    if (x > m + r * gCameraSecHalfFov) {
        return 0;
    }
    f32 y = fabsf(PSVECDotProduct((const Vec*)&d, (const Vec*)&gRenderCamera.basis.y));
    lim = z * gCameraTanHalfFovY;
    m = MaxF(0.0f, lim);
    if (y > m + r * gCameraSecHalfFovY) {
        return 0;
    }
    if (depth) {
        *depth = z - r;
    }
    return 1;
}

int TestSphereVisibility(const VecP* p, u8* visible, f32 r) { return TestPointVisibility(p, visible, NULL, r); }

int IsSphereOnScreen(const VecP* p, f32 r) { return TestSphereVisibility(p, NULL, r); }

void PushCameraDepthScale(f32 scale) {
    f32 near = gCameraNear;
    f32 far = gCameraFar;
    gCameraProjection.near = near;
    gCameraProjection.far = far;
    gCameraNear = near * scale;
    gCameraFar = far * scale;
    SetupCameraProjection(near * scale, far * scale, gCameraProjection.fov);
}

void RestoreCameraProjection(void) {
    SetupCameraProjection(gCameraProjection.near, gCameraProjection.far, gCameraProjection.fov);
}

}  // extern "C"

Perspective::Perspective(f32 near, f32 far, f32 fov) {
    this->near = gCameraNear;
    this->far = gCameraFar;
    this->fov = gCameraFovAngle;
    SetupCameraProjection(near, far, fov);
}

Perspective::~Perspective(void) { SetupCameraProjection(near, far, fov); }

extern "C" {

f32 GetEffectiveFov(void) { return gEffectiveFov; }

f32 GetCameraFovAngle(void) { return gCameraFovAngle; }

void SetupCameraProjection(f32 near, f32 far, f32 fov) {
    u8 is2D = gIgnoreScreenScale;
    gCameraNear = near;
    gCameraFar = far;
    gCameraFovAngle = fov;
    gCameraProjection.fov = fov;
    if (!is2D || gRenderTextureWidescreenFov) {
        if (!((f32)__fabs(gWidescreenScale - 1.0f) <= __float_epsilon[0])) {
            f32 q = (f32)tan(0.5f * fov) / gWidescreenScale;
            fov = 2.0f * (f32)atan(q);
        }
    }
    gEffectiveFov = fov;
    f32 s;
    f32 half = 0.5f * fov;
    s = sin(half);
    f32 t = s / (f32)cos(half);
    gCameraSinHalfFov = s;
    gCameraTanHalfFov = t;
    gProjectionScale = t;
    f32 a = sin(1.5707964f - fov / 2);
    gCameraSecHalfFov = 1.0f / a;
    gCameraTanHalfFovY = gCameraTanHalfFov / gViewportAspect;
    f32 v = atan(gCameraTanHalfFovY);
    gCameraSecHalfFovY = 1.0f / (f32)sin(1.5707964f - 2.0f * v / 2.0f);
    f32 aspect = is2D ? 1.0f : gWidescreenScale / gLetterboxScale;
    SetGxProjection(gCameraNear, gCameraFar, fov, aspect);
    SetTextureSizeScale(gViewportWidth, gCameraTanHalfFov);
}

void GetProjectionParams(f32* tanHalf, f32* near, f32* far, f32* sinHalf) {
    *tanHalf = gCameraTanHalfFov;
    *near = gCameraNear;
    *far = gCameraFar;
    *sinHalf = gCameraSinHalfFov;
}

void SetDrawAlpha(f32 a) { SetGxTevAlpha(a); }

void ResetTevAlpha(void) { SetGxTevAlpha(1.0f); }

u32 SetFogColor(u32 color) {
    u32 old = gRenderFogColor;
    gRenderFogColor = color;
    SetGxFogColor((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
    return old;
}

u32 SetRenderAmbientColor(u32 color) {
    u32 old = gRenderAmbientColor;
    gRenderAmbientColor = color;
    SetGxAmbientColor((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
    return old;
}

u32 SetRenderLightColor(u32 color) {
    u32 old = gRenderLightColor;
    gRenderLightColor = color;
    SetGxLightColor((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
    return old;
}

void ApplyRenderLightScale(void) { SetGxLightDirection(&gRenderLightDir, gRenderLightScale); }

f32 SetRenderLightScale(f32 v) {
    f32 old = gRenderLightScale;
    gRenderLightScale = v;
    ApplyRenderLightScale();
    return old;
}

void SetRenderLightDirection(const RVec3* dir) {
    gRenderLightDir = *dir;
    ApplyRenderLightScale();
}

RVec3* GetLightDirection(void) { return &gRenderLightDir; }

f32 fn_802C9A4C(f32) { return fn_802D93E0(); }

f32 GetWidescreenScale(void) { return gWidescreenScale; }

int IsWidescreen(void) { return gWidescreenDisplay; }

int IsLetterbox(void) { return gLetterbox; }

int fn_802C9A68(void) { return lbl_8055FC8E; }

void DrawLetterboxBars(int bars) {
    gIgnoreScreenScale = 1;
    if (gLetterbox) {
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        ClearRenderScreen(2);
        SetupCameraProjection(gCameraNear, gCameraFar, 1.5707964f);
    }
    if ((gWidescreenDisplay || gLetterbox) && bars) {
        int side = (gScreenWidth - (int)(0.5f + gScreenWidth * gWidescreenScale)) / 2;
        if (side > 1) {
            Begin2DUntexturedDraw();
            DrawFilledRect(0, 0, side, gScreenHeight, 0xFF000000);
            DrawFilledRect(gScreenWidth - side, 0, gScreenWidth, gScreenHeight, 0xFF000000);
            End2DDraw();
        }
    }
    if (gLetterbox) {
        int bar = (gScreenHeight - (int)(0.5f + gScreenHeight * gLetterboxScale)) / 2;
        if (bar > 1) {
            Begin2DUntexturedDraw();
            DrawFilledRect(0, 0, gScreenWidth, bar, 0xFF000000);
            DrawFilledRect(0, gScreenHeight - bar, gScreenWidth, gScreenHeight, 0xFF000000);
            End2DDraw();
        }
    }
    gIgnoreScreenScale = 0;
}

struct ImageData {
    u8 pad[4];
    u8** data;  // offset 0x4
};

struct ImageRef {
    u8 pad[8];
    ImageData* img;  // offset 0x8
};

u8* GetImageRefName(ImageRef* r) { return *r->img->data + 4; }

s32 GetViewportHeight(void) { return gViewportHeight; }

s32 GetViewportY(void) { return gViewportY; }

s32 GetViewportWidth(void) { return gViewportWidth; }

s32 GetViewportX(void) { return gViewportX; }

s32 SwapCullMode(s32 mode) {
    s32 old = gRenderDepthMode;
    gRenderDepthMode = mode;
    SetCullMode(mode);
    return old;
}

int fn_802C9C8C(int a) {
    ClearBoundTexture();
    if (BeginShadowAlphaPass(1)) {
        gShadowAlphaColor = a;
        gRenderDrawState = 4;
        return 1;
    }
    return 0;
}

void CopyScreenTexture(void) {
    DrawShadowAlphaBuffer(gShadowAlphaColor);
    SetupRenderState();
    gRenderDrawState = 1;
}

}  // extern "C"

void* DrawListWrapper::operator new(size_t size, const char* tag) {
    if (gDrawListWrapperPoolUsers == 0) {
        gDrawListWrapperPool = new ("DrawListWrapper::pool") Pool("DrawListWrapper::pool", 0x10, 0x18);
    }
    void* p = gDrawListWrapperPool->Alloc();
    if (p) {
        gDrawListWrapperPoolUsers++;
    }
    return p;
}

void DrawListWrapper::operator delete(void* p) {
    gDrawListWrapperPool->Free(p);
    if (--gDrawListWrapperPoolUsers == 0) {
        delete gDrawListWrapperPool;
        gDrawListWrapperPool = NULL;
    }
}

DrawListWrapper::DrawListWrapper(int id) {
    fx = CreateGenericDrawList(id);
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    radius = 0.0f;
    count = 0;
}

DrawListWrapper::~DrawListWrapper(void) { DeleteGenericDrawList(fx); }

void DrawListWrapper::Add(int a, int b, f32 x, f32 y, f32 z, f32 s, f32 t) {
    if (count == 0) {
        pos.x = x;
        pos.y = y;
        pos.z = z;
        radius = 0.0f;
    } else {
        VecP p;
        p.x = x;
        p.y = y;
        p.z = z;
        f32 dist = PSVECDistance((const Vec*)&pos, (const Vec*)&p);
        if (dist > radius) {
            VecP d;
            d.x = p.x - pos.x;
            d.y = p.y - pos.y;
            d.z = p.z - pos.z;
            PSVECNormalize((const Vec*)&d, (Vec*)&d);
            f32 grow = 0.5f * (dist - radius);
            pos.x += d.x * grow;
            pos.y += d.y * grow;
            pos.z += d.z * grow;
            radius = 0.5f * (radius + dist);
        }
    }
    AddTriangleStrip(fx, x, y, z, a, s, t, b);
    count++;
}

void DrawListWrapper::Draw(void) {
    if (IsSphereOnScreen(&pos, radius)) {
        DrawGenericDrawList(fx);
    }
}

extern "C" {

DrawListWrapper* CreateMrDrawList(int id) { return new ("mrDrawList") DrawListWrapper(id); }

void DeleteMrDrawList(DrawListWrapper* f) { delete f; }

void AddMrDrawListVertex(DrawListWrapper* f, int a, int b, f32 x, f32 y, f32 z, f32 s, f32 t) { f->Add(a, b, x, y, z, s, t); }

void DrawMrDrawList(DrawListWrapper* f) { f->Draw(); }

}  // extern "C"

