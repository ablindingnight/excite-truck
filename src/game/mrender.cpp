// Sets up the view for menus, racing and replays, including each half of the screen in Versus.
// Video startup requests standard display. The Wii widescreen setting forces widescreen even if
// the game requests standard. Widescreen shows more to either side of the camera.
// Unused: letterbox mode would shrink the view vertically and draw black bars above and below.
// The game uses standard or widescreen display. The Options screen draws no display selector.
// Each frame begins by resetting texture statistics and ends by updating the texture cache.
// Each view has a screen rectangle, camera and field of view. Drawing a flat overlay can temporarily
// replace the camera. The game restores the saved camera when it finishes drawing the overlay.
// Drawing into a texture normally skips the widescreen adjustment. Water reflections keep the
// wider field of view. The game also sets fog, lighting and solid colours for filling the screen.
// To decide whether to draw an object, the game can test a sphere enclosing it. Even if the sphere
// fits on screen, the game rejects it if its nearest point along the viewing direction lies beyond
// 85 percent of the distance to the far plane. Individual screen points must lie strictly between
// the near and far planes. When the course shows a start and finish line on the ground, one sphere
// grows to enclose all the line's triangles so the game can test the whole line at once.
// Talks to: vidsetup, sysconfig, options, world, gameloop, replay, water, gx, texture, model, sfline.
#include "game/drsurf.h"
#include "game/gx.h"
#include "game/drtex.h"
#include "game/cmdline.h"
#include "game/mem.h"
#include "game/vidsetup.h"
#include "game/matrixutil.h"
#include "game/common.h"
#include "game/modelinfo.h"
#include "game/gendrawlist.h"

#include "game/options.h"
#include "game/tristrip.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/pool.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"
#include <math.h>
#include "game/texture.h"
#include "game/model.h"
#include "game/vec3_inl.h"
#include "game/sysconfig.h"





#include "game/viewport.h"


// A pooled triangle strip that is drawn only when its bounding sphere is on screen.
struct DrawListWrapper {
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);
    DrawListWrapper(int maxVertices);
    ~DrawListWrapper(void);
    void Add(int color, int strip, f32 x, f32 y, f32 z, f32 u, f32 v);
    void Draw(void);

    GenericDrawList* fx;  // offset 0x0
    // Centre of a bounding sphere grown to hold each vertex; Draw skips it when off screen.
    ValVec3 pos;  // offset 0x4
    f32 radius;  // offset 0x10
    s32 count;   // offset 0x14
};


s32 gRenderCullMode;
u8 lbl_8055FC34;  // written, never read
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
// What is being drawn: 0 outside a frame, 1 in a frame, 2 a textured draw, 3 weather, 4 the shadow alpha pass,
// 6 a strip. Only IsOutsideScene reads it, testing for 0.
s32 gRenderDrawState;
u8 gIgnoreScreenScale;   // set while drawing into a texture or the letterbox bars: no widescreen or letterbox scaling
bool gRenderTextureWidescreenFov;
u32 gRenderFogColor;  // fog colour
u32 gRenderAmbientColor;
u32 gRenderLightColor;
s32 gShadowAlphaColor;
f32 gProjectionScale;
u8 gWidescreenDisplay;  // widescreen
u8 gLetterbox;  // letterbox
u8 gUseNarrowScreenMargins;  // never written, so always 0
u8 gStripDrawOpen;  // set by BeginStripDraw, never cleared; AddStripDrawVertex adds a vertex only while it is set
s32 gDisplayType;  // display type
u8 gFullscreenAddWarned;
s32 gDrawListWrapperPoolUsers;  // draw lists alive
Pool* gDrawListWrapperPool;
u32 gRenderClearColor = 0xFF7F7F7F;  // clear colour
f32 gRenderLightScale = 1.0f;        // light
f32 gWidescreenScale = 1.0f;        // horizontal squeeze
f32 gLetterboxScale = 1.0f;        // vertical squeeze
s32 gRenderOptionCallback = -1;          // prefs callback
ValMatrix gSavedRenderCamera;  // saved camera
ValMatrix gRenderCamera;  // camera
RVec3 gRenderLightDir(0.0f, -1.0f, 0.0f);  // light direction
// The saved near/far planes and the current field of view.
struct FovState {
    f32 near;     // offset 0x0
    f32 far;      // offset 0x4
    f32 fov;      // offset 0x8
    f32 pad[10];  // offset 0xC
};

FovState gCameraProjection;

void ApplyRenderLightScale(void);

// Empty renderer callback for loading the options chunk.
void render_options_changed(void) {}

// Sets gDisplayType (1 whenever OptWidescreen or the system is widescreen) and its flags and scales: 1 widescreen,
// 2 letterbox, else normal; saves "display_type" when options are loaded.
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

// Returns the stored display type for the aspect controls. A widescreen system setting forces type 1.
s32 GetDisplayType(void) { return gDisplayType; }

// Resets the camera, viewport, projection and fog colour, calls SetDisplayType(0) and makes the model buffers; with
// options loaded, syncs "display_type" and registers the "mr" callback.
void InitializeRenderer(void) {
    gRenderCamera.rot.Identity();
    gRenderCamera.pos.Set(0.0f, 0.0f, 0.0f);
    gViewportX = 0;
    gViewportY = 0;
    gViewportWidth = 10;
    gViewportHeight = 10;
    gViewportAspect = (f32)gViewportWidth / (f32)gViewportHeight;
    InitializeModelBuffers();
    lbl_8055FC34 = 0;
    SetupCameraProjection(1.0f, 100.0f, DegToRad(75.0f));
    gRenderDrawState = 0;
    SetGxFogColor(0xC9, 0xC9, 0xEB);
    UseDefaultLightSet();
    SetDisplayType(0);
    SwapCullMode(0);
    if (AreOptionsLoaded()) {
        SyncOptionInt(1, "display_type", &gDisplayType);
        gRenderOptionCallback = RegisterOptionCallback("mr", render_options_changed);
    }
}

// Removes the render option callback and resets its handle only when options are loaded.
// Calls mrModelEnd either way.
void ShutdownRenderState(void) {
    if (AreOptionsLoaded()) {
        RemoveOptionCallback(gRenderOptionCallback, render_options_changed);
        gRenderOptionCallback = -1;
    }
    mrModelEnd();
}

// Starts a render frame: resets the texture cache stats and starts the GX frame.
void BeginRenderFrame(void) {
    gRenderDrawState = 1;
    ResetTextureCacheStats();
    BeginGxFrame();
}

// Ends the GX frame and updates the texture cache.
void FinishRenderFrame(void) {
    FinishGxFrame();
    UpdateTextureCache();
    gRenderDrawState = 0;
}

// Points the camera from the eye at the target, with the x axis from up crossed with the view direction.
void SetupCameraOrientation(ValMatrix* cam, const ValVec3* eye, const ValVec3* target) {
    ValVec3 up;
    up.Set(0.0f, 1.0f, 0.0f);
    cam->pos = *eye;
    SubtractVec3(&cam->rot.z, *target, *eye);
    PSVECNormalize(&cam->rot.z, &cam->rot.z);
    PSVECCrossProduct(&up, &cam->rot.z, &cam->rot.x);
    PSVECNormalize(&cam->rot.x, &cam->rot.x);
    PSVECCrossProduct(&cam->rot.z, &cam->rot.x, &cam->rot.y);
}

// Copies the supplied camera into gRenderCamera and passes that copy to SetGxCamera.
void SetRenderCamera(const ValMatrix* cam) {
    gRenderCamera = *cam;
    SetGxCamera(&gRenderCamera);
}

// Returns a pointer to the live render camera matrix.
ValMatrix* GetCameraMatrix(void) { return &gRenderCamera; }

// Stores the ARGB color for subsequent ClearRenderScreen calls.
void SetRenderClearColor(u32 color) { gRenderClearColor = color; }

// Saves the current viewport and sets the given one.
Viewport::Viewport(int x, int y, int w, int h) {
    this->x = gViewportX;
    this->y = gViewportY;
    this->w = gViewportWidth;
    this->h = gViewportHeight;
    SetRenderViewport(x, y, w, h);
}

// Passes the saved viewport rectangle back through SetRenderViewport on scope exit.
Viewport::~Viewport(void) { SetRenderViewport(x, y, w, h); }

// Sets the render viewport, with y and h squeezed toward the screen's middle by gLetterboxScale when letterboxed
// (unless gIgnoreScreenScale); updates gViewportAspect and the texture size scale.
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

// Requests a depth clear and includes the stored clear color when the low bit is set.
void ClearRenderScreen(int a) { ClearGxScreen(gRenderClearColor, a & 1); }

// Requests color and depth clears with the supplied ARGB value. The track map passes 0x00FFFFFF.
void mrClearColorAndDepth(u32 color) { ClearGxScreen(color, 1); }

// Returns the straight-line distance from the render camera position to the point.
f32 GetDistanceToCamera(const ValVec3* point) { return PSVECDistance(&gRenderCamera.pos, point); }

// Returns the squared distance from the render camera position to the point.
f32 GetSquaredDistanceToCamera(const ValVec3* point) { return PSVECSquareDistance(&gRenderCamera.pos, point); }

// Get2DViewMatrix's view without its x scaling, and with d always over gWidescreenScale (even with gIgnoreScreenScale);
// Begin2DDrawUnscaled and DrawSplitScreenMessages use it.
void GetScreenCameraFrame(ValMatrix* m) {
    f32 d = 0.5f * gViewportWidth / gCameraTanHalfFov;
    d *= 1.0f / gWidescreenScale;
    m->rot.x.x = 1.0f;
    m->rot.x.y = 0.0f;
    m->rot.x.z = 0.0f;
    m->rot.y.x = 0.0f;
    m->rot.y.y = -1.0f;
    m->rot.y.z = 0.0f;
    m->rot.z.x = 0.0f;
    m->rot.z.y = 0.0f;
    m->rot.z.z = 1.0f;
    m->pos.Set(gViewportX + 0.5f * gViewportWidth, gViewportY + 0.5f * gViewportHeight, -d);
}

// Centre the camera on the current view for flat drawings. Reverse the vertical axis so screen coordinates grow down.
// Place the camera behind the drawing plane by half the view width divided by the tangent of half
// the effective field of view. When screen scaling applies, divide both this distance and the
// horizontal axis scale by the widescreen factor.
void Get2DViewMatrix(ValMatrix* m) {
    f32 d = 0.5f * gViewportWidth / gCameraTanHalfFov;
    if (!gIgnoreScreenScale) {
        d *= 1.0f / gWidescreenScale;
    }
    m->rot.x.x = gIgnoreScreenScale ? 1.0f : 1.0f / gWidescreenScale;
    m->rot.x.y = 0.0f;
    m->rot.x.z = 0.0f;
    m->rot.y.x = 0.0f;
    m->rot.y.y = -1.0f;
    m->rot.y.z = 0.0f;
    m->rot.z.x = 0.0f;
    m->rot.z.y = 0.0f;
    m->rot.z.z = 1.0f;
    m->pos.Set(gViewportX + 0.5f * gViewportWidth, gViewportY + 0.5f * gViewportHeight, -d);
}

// Copies the current render camera matrix into the caller's storage.
void GetRenderCamera(ValMatrix* out) { *out = gRenderCamera; }

// Calls BindTexture with the supplied id and sets the render draw state to 2.
void BeginTexturedDraw(int tex) {
    BindTexture(tex);
    gRenderDrawState = 2;
}

// Selects a light set for the frame, falling back to set 0 when full, then begins the textured draw.
void BeginTexturedDrawWithMatrix(int tex, const ValMatrix* frame) {
    UseLightSetForFrame(frame);
    BeginTexturedDraw(tex);
}

// Selects the default light set before beginning the textured draw.
void BeginTexturedDrawWorld(int tex) {
    UseDefaultLightSet();
    BeginTexturedDraw(tex);
}

// Saves the render camera, sets the 2D view camera and starts a textured draw.
void Begin2DDraw(int tex) {
    ValMatrix m;
    gSavedRenderCamera = gRenderCamera;
    gRenderCameraSaved = 1;
    Get2DViewMatrix(&m);
    SetRenderCamera(&m);
    BeginTexturedDrawWorld(tex);
}

// The same with the screen camera frame, which has no widescreen scaling of x.
void Begin2DDrawUnscaled(int tex) {
    ValMatrix m;
    gSavedRenderCamera = gRenderCamera;
    gRenderCameraSaved = 1;
    GetScreenCameraFrame(&m);
    SetRenderCamera(&m);
    BeginTexturedDrawWorld(tex);
}

// Ends a textured draw and puts back the saved render camera, if one was saved.
void EndTexturedDraw(void) {
    gRenderDrawState = 1;
    if (gRenderCameraSaved) {
        SetRenderCamera(&gSavedRenderCamera);
    }
    gRenderCameraSaved = 0;
}

// Draws colored triangles in index order, passing the index count as the number of vertices to emit.
void mrDrawIndexedColorTriangles(const void* vertices, int vertex_count, const u16* idx, int index_count) {
    DrawColVtxTriangles(vertices, vertex_count, idx, index_count);
}

// Starts a triangle strip draw of prim vertices; BeginTriStrip ignores the count and always starts, so this returns 1.
int BeginStripDraw(int prim) {
    if (BeginTriStrip(prim)) {
        gStripDrawOpen = 1;
        gRenderDrawState = 6;
        return 1;
    }
    return 0;
}

// Adds a vertex once BeginStripDraw has set the flag. AddStripVertex returns zero and EndStripDraw leaves it set.
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip) {
    gStripDrawOpen = gStripDrawOpen && !AddStripVertex(x, y, z, u, v, color, strip);
}

// Ends the triangle strip and returns to textured draw state 2.
void EndStripDraw(void) {
    EndTriStrip();
    gRenderDrawState = 2;
}

// World point to screen: camera space first (take off the camera position, then a dot with each camera axis),
// then the viewport mapping.
void TransformWorldToScreen(const ValVec3* world_point, ValVec3* out) {
    const Vec* r = &gRenderCamera.rot.x;
    SubtractVec3(out, *world_point, gRenderCamera.pos);
    MulVecTSelf(out, r);
    f32 depth = MaxF(gCameraNear, out->z);
    f32 k = 1.0f / (gCameraTanHalfFov * depth);
    f32 sx = k * out->x;
    f32 sy = gViewportAspect * (k * -out->y);
    out->x = gViewportX + 0.5f * gViewportWidth * (1.0f + sx);
    out->y = gViewportY + 0.5f * gViewportHeight * (1.0f + sy);
}

// Returns the viewport width divided by height for the terrain visibility calculation.
f32 GetViewportAspect(void) { return gViewportAspect; }

// Whether the point's depth is between the near and far planes and its x and y lie inside the viewport widened by
// margin.
int IsScreenPointVisible(const ValVec3* screen_point, f32 margin) {
    return screen_point->z > gCameraNear + FLT_EPSILON && screen_point->z < gCameraFar - FLT_EPSILON &&
        screen_point->x >= gViewportX - margin && screen_point->x < margin + (gViewportX + gViewportWidth) &&
        screen_point->y >= gViewportY - margin && screen_point->y < margin + (gViewportY + gViewportHeight);
}

// Reports whether the renderer is in state zero, outside a render frame.
int IsOutsideScene(void) { return gRenderDrawState == 0; }

// Begins a 2D draw with the weather texture and then selects draw state 3.
void BeginWeatherDraw(int tex) {
    Begin2DDraw(tex);
    gRenderDrawState = 3;
}

// Switches to state 2 before textured draw cleanup restores any saved camera and leaves draw state 1.
void EndWeatherDraw(void) {
    gRenderDrawState = 2;
    EndTexturedDraw();
}

// Draws a textured rectangle as a 4 vertex strip.
void DrawTexturedScreenRect(int x0, int y0, int x1, int y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    if (BeginTriStrip(4)) {
        AddStripVertex(x1, y0, 0.0f, u1, v0, color, 0);
        AddStripVertex(x0, y0, 0.0f, u0, v0, color, 0);
        AddStripVertex(x1, y1, 0.0f, u1, v1, color, 1);
        AddStripVertex(x0, y1, 0.0f, u0, v1, color, 1);
        EndTriStrip();
    }
}

// Makes texture tex the render target, with gIgnoreScreenScale set (b == 1 keeps the widescreen field of view); tex -1
// or -2 copies the frame into that target and goes back to screen scaling.
void SetRenderToTexture(int tex, int b) {
    if (tex != -1 && tex != -2) {
        gRenderTextureWidescreenFov = b == 1;
        gIgnoreScreenScale = 1;
    } else {
        gIgnoreScreenScale = 0;
        gRenderTextureWidescreenFov = 0;
    }
    SetRenderTexture(tex);
}

// Begins a 2D draw with texture ID -1, which selects the null texture.
void Begin2DUntexturedDraw(void) { Begin2DDraw(-1); }

// Ends the draw and restores the render camera if the 2D setup saved one.
void End2DDraw(void) { EndTexturedDraw(); }

// Draws a rectangle of one color as a 4 vertex strip.
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color) {
    if (BeginTriStrip(4)) {
        AddStripVertex(x1, y0, 0.0f, 0.0f, 0.0f, color, 0);
        AddStripVertex(x0, y0, 0.0f, 0.0f, 0.0f, color, 0);
        AddStripVertex(x1, y1, 0.0f, 0.0f, 0.0f, color, 1);
        AddStripVertex(x0, y1, 0.0f, 0.0f, 0.0f, color, 1);
        EndTriStrip();
    }
}

// Fills the whole screen with the color.
void FillScreen(u32 color) {
    Begin2DUntexturedDraw();
    DrawFilledRect(0, 0, gScreenWidth, gScreenHeight, color);
    End2DDraw();
}

// Ignores the color and calls DebugPrint only if the warning flag was clear.
void mrFullscreenAdd(u32) {
    if (gFullscreenAddWarned) {
        return;
    }
    gFullscreenAddWarned = 1;
    DebugPrint("%s", "mrFullscreenAdd NOT SUPPORTED!  ANDREW_H IS LAME!");
}

// Returns 1 if the sphere at center is in the view frustum, its far limit pulled in by 0.15f * gCameraFar, setting
// any *depth to z - radius; any *clip is set to 1 whatever the result.
int TestSphereVisibilityDepth(const ValVec3* center, u8* clip, f32* depth, f32 radius) {
    if (clip) {
        *clip = 1;
    }
    ValMatrix* c = &gRenderCamera;
    ValVec3 d;
    SubtractVec3(&d, *center, c->pos);
    f32 z = PSVECDotProduct(&d, &c->rot.z);
    if (z < gCameraNear - radius || z > gCameraFar + radius) {
        return 0;
    }
    if (z - radius > gCameraFar - 0.15f * gCameraFar) {
        return 0;
    }
    f32 x = FAbs(PSVECDotProduct(&d, &c->rot.x));
    f32 lim = z * gCameraTanHalfFov;
    f32 m = MaxF(0.0f, lim);
    if (x > m + radius * gCameraSecHalfFov) {
        return 0;
    }
    f32 y = FAbs(PSVECDotProduct(&d, &gRenderCamera.rot.y));
    lim = z * gCameraTanHalfFovY;
    m = MaxF(0.0f, lim);
    if (y > m + radius * gCameraSecHalfFovY) {
        return 0;
    }
    if (depth) {
        *depth = z - radius;
    }
    return 1;
}

// Tests sphere visibility without depth output. Sets a supplied clip byte to 1 even if the sphere is rejected.
int TestSphereVisibility(const ValVec3* center, u8* clip, f32 radius) {
    return TestSphereVisibilityDepth(center, clip, NULL, radius);
}

// Tests a sphere without clip or depth output. Rejects it if its near edge lies beyond 85% of the far distance.
int IsSphereOnScreen(const ValVec3* center, f32 radius) { return TestSphereVisibility(center, NULL, radius); }

// Saves the near and far planes and sets both to scale times their value.
void PushCameraDepthScale(f32 scale) {
    f32 near = gCameraNear;
    f32 far = gCameraFar;
    gCameraProjection.near = near;
    gCameraProjection.far = far;
    gCameraNear = near * scale;
    gCameraFar = far * scale;
    SetupCameraProjection(near * scale, far * scale, gCameraProjection.fov);
}

// Rebuilds the projection from the saved near and far distances and the most recently recorded field of view.
void RestoreCameraProjection(void) {
    SetupCameraProjection(gCameraProjection.near, gCameraProjection.far, gCameraProjection.fov);
}

// Saves the current near plane, far plane and field of view for the destructor, then applies the supplied projection.
Perspective::Perspective(f32 near, f32 far, f32 fov) {
    this->near = gCameraNear;
    this->far = gCameraFar;
    this->fov = gCameraFovAngle;
    SetupCameraProjection(near, far, fov);
}

// Reapplies the saved near and far planes and original field of view on scope exit.
Perspective::~Perspective(void) { SetupCameraProjection(near, far, fov); }

// Returns the horizontal field of view after any widescreen adjustment.
f32 GetEffectiveFov(void) { return gEffectiveFov; }

// Returns the projection's input field of view before widescreen adjustment.
f32 GetCameraFovAngle(void) { return gCameraFovAngle; }

// Save the requested field of view and the near and far distances. For a wide screen, widen the angle
// unless screen scaling is off. Water reflections ask to keep the wider angle even with scaling off.
// Use the effective angle and the view's width and height to set the limits for visibility tests.
// Update the graphics hardware projection and the scale used to choose texture detail.
void SetupCameraProjection(f32 near, f32 far, f32 fov) {
    u8 ignoreScreenScale = gIgnoreScreenScale;
    gCameraNear = near;
    gCameraFar = far;
    gCameraFovAngle = fov;
    gCameraProjection.fov = fov;
    if (!ignoreScreenScale || gRenderTextureWidescreenFov) {
        if (!(FAbs(gWidescreenScale - 1.0f) <= FLT_EPSILON)) {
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
    f32 a = sin(M_PI / 2.0f - fov / 2);
    gCameraSecHalfFov = 1.0f / a;
    gCameraTanHalfFovY = gCameraTanHalfFov / gViewportAspect;
    f32 v = atan(gCameraTanHalfFovY);
    f32 fovY = 2.0f * v;
    gCameraSecHalfFovY = 1.0f / (f32)sin(M_PI / 2.0f - fovY / 2);
    f32 aspect = ignoreScreenScale ? 1.0f : gWidescreenScale / gLetterboxScale;
    SetGxProjection(gCameraNear, gCameraFar, fov, aspect);
    SetTextureSizeScale(gViewportWidth, gCameraTanHalfFov);
}

// Gives the tangent and sine of half the field of view and the near and far planes.
void GetProjectionParams(f32* tanHalf, f32* near, f32* far, f32* sinHalf) {
    *tanHalf = gCameraTanHalfFov;
    *near = gCameraNear;
    *far = gCameraFar;
    *sinHalf = gCameraSinHalfFov;
}

// Sets TEV register 0 to white with the supplied alpha converted to a clamped byte.
void SetDrawAlpha(f32 alpha) { SetGxTevAlpha(alpha); }

// Restores opaque white in TEV register 0 and resets the cached alpha to 255.
void ResetTevAlpha(void) { SetGxTevAlpha(1.0f); }

// Sets the fog color (the rgb of the color) and returns the old one.
u32 SetFogColor(u32 color) {
    u32 old = gRenderFogColor;
    gRenderFogColor = color;
    SetGxFogColor((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
    return old;
}

// Sets the ambient color (the rgb of the color) and returns the old one.
u32 SetRenderAmbientColor(u32 color) {
    u32 old = gRenderAmbientColor;
    gRenderAmbientColor = color;
    SetGxAmbientColor((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
    return old;
}

// Sets the light color (the rgb of the color) and returns the old one.
u32 SetRenderLightColor(u32 color) {
    u32 old = gRenderLightColor;
    gRenderLightColor = color;
    SetGxLightColor((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
    return old;
}

// Sends the current render light direction and scale together to GX.
void ApplyRenderLightScale(void) { SetGxLightDirection(&gRenderLightDir, gRenderLightScale); }

// Sets the light scale and returns the old one.
f32 SetRenderLightScale(f32 scale) {
    f32 old = gRenderLightScale;
    gRenderLightScale = scale;
    ApplyRenderLightScale();
    return old;
}

// Stores the direction and current scale in GX light state and marks it dirty for the next update.
void SetRenderLightDirection(const ValVec3* dir) {
    gRenderLightDir = *dir;
    ApplyRenderLightScale();
}

// Returns a pointer to the renderer's current light direction.
RVec3* GetLightDirection(void) { return &gRenderLightDir; }

// Ignores the proposed texture LOD bias and returns zero from the driver stub.
f32 SwapTexLodBias(f32) { return drGetTextureLodBias(); }

// Returns 1 for normal display or 0.75 for widescreen. The unused letterbox mode also sets 0.75.
f32 GetWidescreenScale(void) { return gWidescreenScale; }

// Reports whether the renderer selected widescreen mode, excluding letterbox.
int IsWidescreen(void) { return gWidescreenDisplay; }

// Returns the letterbox flag for overlays and margins. It stays clear because no menu selects type 2.
int IsLetterbox(void) { return gLetterbox; }

// Always returns 0: nothing writes gUseNarrowScreenMargins.
int UseNarrowScreenMargins(void) { return gUseNarrowScreenMargins; }

// In letterbox mode: full-screen viewport, ClearRenderScreen(2), a 90 degree projection and black top and bottom
// bars; with bars set in widescreen or letterbox mode, black side bars too. Bars of 1 px or less are skipped.
void DrawLetterboxBars(int bars) {
    gIgnoreScreenScale = 1;
    if (gLetterbox) {
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        ClearRenderScreen(2);
        SetupCameraProjection(gCameraNear, gCameraFar, DegToRad(90.0f));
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

// Returns the name stored on the model element's first surface.
char* GetImageRefName(const MElem* elem) { return elem->list->surfs[0]->name; }

// Returns viewport height before GX scaling for water projection. The letterbox adjustment is unused.
s32 GetViewportHeight(void) { return gViewportHeight; }

// Returns the viewport's Y origin for subtraction from the projected water position.
s32 GetViewportY(void) { return gViewportY; }

// Returns viewport width for water texture coordinates. The overlay editor's input queue stays empty.
s32 GetViewportWidth(void) { return gViewportWidth; }

// Returns the viewport's X origin for subtraction from the projected water position.
s32 GetViewportX(void) { return gViewportX; }

// Sets the cull mode and returns the old one.
s32 SwapCullMode(s32 mode) {
    s32 old = gRenderCullMode;
    gRenderCullMode = mode;
    SetCullMode(mode);
    return old;
}

// Starts the shadow alpha pass with the color; returns whether it started.
int BeginShadowAlphaDraw(int color) {
    ClearBoundTexture();
    if (BeginShadowAlphaPass(1)) {
        gShadowAlphaColor = color;
        gRenderDrawState = 4;
        return 1;
    }
    return 0;
}

// Ends the shadow alpha pass: blends gShadowAlphaColor over the screen where the pass wrote alpha, then puts the
// render state back.
void EndShadowAlphaDraw(void) {
    DrawShadowAlphaBuffer(gShadowAlphaColor);
    SetupRenderState();
    gRenderDrawState = 1;
}

// Takes a block from the 16-wrapper "DrawListWrapper::pool", which the first live wrapper creates and the last one's
// delete frees; a 17th live wrapper is fatal (Pool::Alloc). size and tag are ignored.
void* DrawListWrapper::operator new(size_t size, const char* tag) {
    if (gDrawListWrapperPoolUsers == 0) {
        gDrawListWrapperPool = new ("DrawListWrapper::pool") Pool("DrawListWrapper::pool", 0x10, sizeof(DrawListWrapper));
    }
    void* p = gDrawListWrapperPool->Alloc();
    if (p) {
        gDrawListWrapperPoolUsers++;
    }
    return p;
}

// Returns the wrapper to the pool. The last user deletes the pool and clears the pool pointer.
void DrawListWrapper::operator delete(void* p) {
    gDrawListWrapperPool->Free(p);
    if (--gDrawListWrapperPoolUsers == 0) {
        delete gDrawListWrapperPool;
        gDrawListWrapperPool = NULL;
    }
}

// Creates the generic draw list for CreateMrDrawList with a zero count and zeroed bounding sphere.
DrawListWrapper::DrawListWrapper(int maxVertices) {
    fx = CreateGenericDrawList(maxVertices);
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    radius = 0.0f;
    count = 0;
}

// Deletes the wrapped draw list and its index and vertex arrays.
DrawListWrapper::~DrawListWrapper(void) { DeleteGenericDrawList(fx); }

// Adds the vertex (x, y, z) to fx with AddTriangleStrip and grows the sphere (pos, radius) just enough to hold it;
// the first vertex starts the sphere at radius 0.
void DrawListWrapper::Add(int color, int strip, f32 x, f32 y, f32 z, f32 u, f32 v) {
    if (count == 0) {
        pos.x = x;
        pos.y = y;
        pos.z = z;
        radius = 0.0f;
    } else {
        ValVec3 p;
        p.x = x;
        p.y = y;
        p.z = z;
        f32 dist = PSVECDistance(&pos, &p);
        if (dist > radius) {
            ValVec3 d;
            SubtractVec3(&d, p, pos);
            PSVECNormalize(&d, &d);
            f32 grow = 0.5f * (dist - radius);
            pos.AddScaled(d, grow);
            radius = 0.5f * (radius + dist);
        }
    }
    AddTriangleStrip(fx, x, y, z, color, u, v, strip);
    count++;
}

// Draws the generic draw list when the sphere is on screen.
void DrawListWrapper::Draw(void) {
    if (IsSphereOnScreen(&pos, radius)) {
        DrawGenericDrawList(fx);
    }
}

// Allocates a pooled wrapper and an empty draw list. The ground start/finish line requests 186 vertices.
DrawListWrapper* CreateMrDrawList(int maxVertices) { return new ("mrDrawList") DrawListWrapper(maxVertices); }

// Deletes the draw list wrapper, returning its slot and freeing the pool when the last user leaves.
void DeleteMrDrawList(DrawListWrapper* draw_list) { delete draw_list; }

// Adds a vertex to the draw list and updates the bounding sphere used to test visibility.
void AddMrDrawListVertex(DrawListWrapper* draw_list, int color, int strip, f32 x, f32 y, f32 z, f32 u, f32 v) {
    draw_list->Add(color, strip, x, y, z, u, v);
}

// Draws the wrapped list if its bounding sphere passes the camera visibility test.
void DrawMrDrawList(DrawListWrapper* draw_list) { draw_list->Draw(); }
