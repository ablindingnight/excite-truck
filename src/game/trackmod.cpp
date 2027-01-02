// Turn distant tree pictures towards the camera and give the menu truck display
// the same directions for its camera-facing parts. Also help orient the trophies.
// 1. Face opposite the camera's viewing direction. Follow its tilt up and down but
//    keep the horizontal edge level even when the camera rolls. Leave position alone.
// 2. When the player tilts an achievement trophy, make its up and forward directions
//    unit length as the trophy turns.
// Unused: a second way to draw courses would choose among 24 entries by model type. No course supplies
// the required track.grf. The entries could select parts of the sky, set sunlight, ambient light,
// shadow color and fog color, spin models, fade them with distance, scroll textures and hide faces
// turned away from the camera. Trying to set up a local flare source would stop loading with an error.
// Even with that file, only two of the 24 entries would get a direct request to draw. The sky entry
// draws the visible parts of the sky. With sun flares enabled, the sun entry checks whether the sun and
// flare are visible. The separate routines to turn pictures towards the camera or pick one of 32 views
// would never run. Placed scenery has its own option to face the camera. No placement enables it.
// Talks to: tree, caruimod, achview, objplace, graf, mlist, model, mrender, fabric, drone, sunflare.
#include "game/shadowvol.h"
#include "game/mem.h"
#include "game/matrixutil.h"
#include "game/common.h"
#include "game/mlist.h"
#include "game/trkefx.h"
#include "game/weather.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/vecmul.h"

#include "game/modeinl.h"
#include "game/world.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sunelev.h"
#include "game/tvtx.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/rvec.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/rmtx.h"
#include "game/mat3_inl.h"
#include "game/vec3_inl.h"
#include <math.h>

// A track object instance handed to its handler.
#include "game/tobj.h"

struct TNode {
    // Unused: never set (nothing builds a TNode or calls the DrawTree slot); the object whose model is drawn.
    TObj* obj;     // offset 0x0
    // Unused: never set; the subtree drawn before this node.
    TNode* left;   // offset 0x4
    // Unused: never set; the subtree drawn after this node.
    TNode* right;  // offset 0x8
};

// Every handler's base (vtable slots 0x8-0x2C).
#include "game/trackmod.h"

#include "game/trackinst.h"
#include "game/clamp01.h"
#include "game/sunflare.h"

struct BoneCmd;

u8* GetTObjData(TObj* track_obj);
int IsFaceFacingCamera(const ValMatrix* face_frame);
void DrawTrackModelTree(TNode* n);

// Unused track.grf helper. Copies the base vertex to each corner of a camera-facing quad.
inline void CopyTrackVertex(TVtx* dst, const TVtx* src) { *dst = *src; }

// Copies x, y and z into three consecutive floats. Only the unused multi-facing draw path calls this.
inline void CopyVector3Components(f32* dst, const ValVec3& src) {
    dst[0] = src.x;
    dst[1] = src.y;
    dst[2] = src.z;
}

// Unused track.grf helper. Supplies the horizontal angle for selecting one of 32 views of an object.
inline f32 TrackAtan2(f32 y, f32 x) { return atan2(y, x); }

// Normalizes a vector in place, including the trophy's rotation axes when the player tilts it.
inline void NormalizeVec3(ValVec3* v) { PSVECNormalize(v, v); }

// Returns lo + (hi - lo) * s without clamping. The cross-fade code uses 0.5 for each box midpoint.
static inline f32 LerpSpanFirst(f32 lo, f32 hi, f32 s) {
    f32 d = hi - lo;
    return lo + d * s;
}

// One rotating model (0x18).
struct Rot {
    // Unused track.grf rotator. Leaves the slot, position, rotation pointer and speed for Add to fill.
    Rot(void) {}
    // Unused: the MList matrix slot this rotator writes each update.
    s32 mtxSlot;   // offset 0x0
    // Unused: the object's position, written back unchanged with each new rotation.
    RVec3 pos;         // offset 0x4
    // Unused: the object's own rotation, applied after the spin.
    const Mat3* rot;    // offset 0x10
    // Unused: spin about Y per second of world time.
    f32 speed;     // offset 0x14
};

namespace {
class RotList : public TrackInst {
public:
    // Allocates an array of 16 rotation records and starts the list count at zero.
    RotList(void) {
        rots = new ("rotator tab") Rot[16];
        count = 0;
    }
    // Unused track.grf cleanup. Frees the rotator array, leaving the rotations it points to in the track objects.
    virtual ~RotList(void) { delete[] rots; }
    // Applies a Y rotation at speed times world time to each stored
    // rotation and writes the original position back with it.
    virtual void Update(MList* ctx) {
        for (int i = 0; i < count; i++) {
            Rot* r = &rots[i];
            ValMatrix m;
            f32 a = r->speed * GetWorldTime();
            m.rot.SetRotY(a);
            Mat3Mul(&m.rot, &m.rot, r->rot);
            m.pos = r->pos;
            UpdateMatrixSlot(ctx, r->mtxSlot, &m);
        }
    }
    // Unused without track.grf. Would call GamePanic before adding a seventeenth rotation.
    void Check(void) {
        if (count >= 16) {
            GamePanic("trackmod: exceeded rotator limit");
        }
    }

    // Unused: 16 records; Add fills the next one.
    Rot* rots;  // offset 0x4
    // Unused: records in use; Check panics at 16.
    s32 count;  // offset 0x8
};

// One cross-fading model (0x1C).
struct XFade {
    // Unused: the middle of the object's bounds; the fade goes by its camera distance.
    ValVec3 pos;    // offset 0x0
    // Unused: the object's model.
    s32 model;     // offset 0xC
    // Unused: 1 / (the object's data float - param1), so alpha goes 0 to 1 over that distance.
    f32 scale;     // offset 0x10
    // Unused: param1: the model is drawn only beyond this camera distance, its alpha rising from 0 there.
    f32 start;     // offset 0x14
    // Unused: MList piece id; drawn only while that piece is visible.
    s32 id;        // offset 0x18
};

class XFadeList : public TrackInst {
public:
    // XFadeList draws a visible model only beyond its start distance.
    // The fade uses the excess distance and resets alpha after the draw.
    void DrawFade(XFade** vis, int i) {
        XFade* f = vis[i];
        f32 d = GetDistanceToCamera(&f->pos);
        if (d > f->start) {
            SetDrawAlpha(Clamp(f->scale * (d - f->start), 0.0f, 1.0f));
            mrModelDraw(f->model);
            ResetTevAlpha();
        }
    }
public:
    // Unused track.grf fade list. Starts with none of its 48 entries in use.
    XFadeList(void) { count = 0; }
    // Unused track.grf update. The fade list checks visibility and distance when it draws.
    virtual void Update(MList* ctx) {}
    // The pass 4 callback collects visible fades in list order.
    // DrawFade draws a model only beyond its start distance.
    virtual void Draw(MList* ctx) {
        XFade* vis[48];
        int n = 0;
        int i;
        for (i = 0; i < count; i++) {
            if (IsMListPieceVisible(ctx, fades[i].id)) {
                vis[n++] = &fades[i];
            }
        }
        for (i = 0; i < n; i++) {
            DrawFade(vis, i);
        }
    }
    // Unused track.grf pass selector. Fading models go in pass 4, which the fixed near/far path skips.
    virtual int DrawPass(void) { return 4; }

    // Unused: up to 48; Add panics past that.
    XFade fades[48];  // offset 0x4
    s32 count;        // offset 0x544
};

// One scrolling-texture model (0x10).
struct Scroll {
    // Unused: the object's model, drawn with the scroll each frame its piece is visible.
    s32 model;    // offset 0x0
    // Unused: MList piece id the scroll waits on.
    s32 id;       // offset 0x4
    // Unused: "u_speed" of the object's track effect node, texture widths per second; 0 without one.
    f32 u;        // offset 0x8
    // Unused: "v_speed", as u.
    f32 v;        // offset 0xC
};

class ScrollList : public TrackInst {
public:
    // Unused track.grf scroll list. Starts empty until Add registers models and their texture speeds.
    ScrollList(void) { count = 0; }
    // Unused track.grf pass selector. Groups models with scrolling textures in pass 3.
    virtual int DrawPass(void) { return 3; }
    // Unused track.grf update. Draw computes texture offsets directly from world time.
    virtual void Update(MList* ctx) {}
    // FlushRenderQueue draws the visible pieces in this list. The texture
    // offsets wrap at unit intervals as world time advances.
    virtual void Draw(MList* ctx) {
        f32 uv[2];
        ValMatrix m;
        f32 t = GetWorldTime();
        m.Identity();
        for (int i = 0; i < count; i++) {
            if (IsMListPieceVisible(ctx, scrolls[i].id)) {
                f32 v = scrolls[i].v;
                uv[1] = v * t;
                f32 u = scrolls[i].u;
                uv[0] = u * t;
                f32 fv = fmod(uv[1], 1.0);
                DrawModelMasked(scrolls[i].model, &m,
                                (s32)mrCreateTextureScrollCommand(fmod(uv[0], 1.0), fv, 100000.0f), -1);
            }
        }
    }

    // Unused: 16 records, filled by ScrollingTMH::Add without a limit check.
    Scroll scrolls[16];  // offset 0x4
    s32 count;           // offset 0x104
};

class FacingTestInst : public TrackInst {
public:
    // Saves the matrix pointer and piece id. Update hides a visible piece if it faces away from the camera.
    FacingTestInst(const ValMatrix* d, s32 i) {
        data = d;
        id = i;
    }
    // Unused without track.grf. Would hide a visible piece if the facing test fails.
    virtual void Update(MList* ctx) {
        if (IsMListPieceVisible(ctx, id) && !IsFaceFacingCamera(data)) {
            HideMListPiece(ctx, id);
        }
    }

    // Unused: the matrix IsFaceFacingCamera tests.
    const ValMatrix* data;  // offset 0x4
    // Unused: MList piece hidden when the test fails.
    s32 id;                 // offset 0x8
};
}  // namespace

class GenericTMH : public TrackMod {
public:
    virtual ~GenericTMH(void);
    virtual void Draw(TObj* list);
};

class AxisFacingTMH : public TrackMod {
public:
    virtual ~AxisFacingTMH(void);
    virtual void Draw(TObj* list);
    virtual void DrawTree(TNode* tree);
};

class PointFacingTMH : public TrackMod {
public:
    virtual ~PointFacingTMH(void);
    virtual void Draw(TObj* list);
};

class MultiFacingTMH : public TrackMod {
public:
    // Unused track.grf setup. Requests turn.tex for the 32 views of a camera-facing quad.
    MultiFacingTMH(void) { tex = LoadTextureByName("turn.tex", 0); }
    virtual ~MultiFacingTMH(void);
    virtual void Draw(TObj* list);
    // One sprite, showing whichever of the atlas's 32 facings looks at the camera.
    void DrawFacing(TObj* track_obj) {
        ValMatrix* cam = GetCameraMatrix();
        RVec3 dir;
        const RVec3& pos = track_obj->pos;
        SubtractVec3(&dir, pos, cam->pos);
        NormalizeVec3(&dir);
        int seg = (int)(32.0f * (-TrackAtan2(dir.x, dir.z) / (2.0f * M_PI)));
        if (seg < 0) {
            seg += 32;
        }
        f32 u0 = 0.125f * (seg % 8);
        f32 u1 = 0.125f + u0;
        f32 v0 = 0.25f * (seg / 8);
        f32 v1 = 0.25f + v0;
        TVtx base;
        CopyVector3Components(&base.pos.x, RVec3(0.0f, 0.0f, 0.0f));
        base.u = u0;
        base.v = v0;
        base.color = PackRgba(0xFF, 0xFF, 0xFF, 0xFF);
        TVtx v[4];
        CopyTrackVertex(&v[0], &base);
        CopyTrackVertex(&v[1], &base);
        CopyTrackVertex(&v[2], &base);
        CopyTrackVertex(&v[3], &base);
        u16 idx[6] = {0, 1, 2, 2, 1, 3};
        v[3].u = u1;
        v[1].u = u1;
        v[3].v = v1;
        v[2].v = v1;
        ValMatrix m = *cam;
        m.pos = pos;
        TransformPointByMtx(&v[0].pos, RVec3(-0.5f, 1.0f, 0.0f), &m);
        TransformPointByMtx(&v[1].pos, RVec3(0.5f, 1.0f, 0.0f), &m);
        TransformPointByMtx(&v[2].pos, RVec3(-0.5f, -1.0f, 0.0f), &m);
        TransformPointByMtx(&v[3].pos, RVec3(0.5f, -1.0f, 0.0f), &m);
        BeginTexturedDrawWorld(tex);
        mrDrawIndexedColorTriangles(v, 4, idx, 6);
        EndTexturedDraw();
    }

    // Unused: turn.tex, the atlas of 32 facings.
    s32 tex;  // offset 0x4
};

class SkyTMH : public TrackMod {
public:
    // Starts the sky modifier with no object, identity rotation, zero position and mode 1.
    SkyTMH(void) {
        obj = 0;
        mtx.rot.Identity();
        mtx.pos.x = 0.0f;
        mtx.pos.y = 0.0f;
        mtx.pos.z = 0.0f;
        mode = 1;
    }
    virtual ~SkyTMH(void);
    virtual void Swap(TObj* track_obj);
    virtual void Init(TObj* track_obj);
    virtual void Draw(TObj* list);

    // Unused: cones in view at the last draw (mode is always 1, so never 32); nothing reads it.
    s32 visible;  // offset 0x4
    // Unused: 1 from the constructor and never changed; 0 would skip the sky draw.
    s32 mode;     // offset 0x8
    // Unused: the sky model's matrix: identity turn, moved to the camera each draw.
    ValMatrix mtx;     // offset 0xC
    // Unused: the sky object from Init; its params give the cone.
    TObj* obj;    // offset 0x3C
};

class SunTMH : public TrackMod {
public:
    // Unused track.grf sun setup. A zero color tells Apply to supply a default sun.
    SunTMH(void) { color = 0; }
    virtual ~SunTMH(void);
    virtual void Swap(TObj* track_obj);
    virtual void Init(TObj* track_obj);
    // SunTMH sets the sun colour and light direction, with separate values for rain.
    // It raises low sun angles to kMinSunElevation.
    virtual void Apply(void) {
        ValVec3 d;
        f32 ny;
        f32 h;
        Default();
        if (GetWeatherDef()->precip == 1) {
            color = 0x75889B;
            dir.x = 0.0f;
            dir.y = 100.0f;
            dir.z = 30.0f;
        }
        SetRenderLightColor(color);
        SetSunColor(color);
        ScaleVector(&d, dir, -1.0f);
        PSVECNormalize(&d, &d);
        h = sqrt(Sq(d.x) + Sq(d.z));
        f32 yy = d.y;
        ny = -yy;
        if ((f32)atan(ny / h) < kMinSunElevation) {
            DebugPrint("trackmod: bad sun direction (%.0f < %.0f degrees); adjusting",
                       180.0f * (f32)atan(ny / h) / M_PI, 180.0f * kMinSunElevation / M_PI);
            d.x *= (f32)cos(kMinSunElevation) / h;
            d.y = -(f32)sin(kMinSunElevation);
            d.z *= (f32)cos(kMinSunElevation) / h;
        }
        ny = -d.y;
        DebugPrint("suntmh: sun envmap coords are %.3f %.3f", 0.5f + (1.0f / 3.46f) * -d.x / (1.0f + ny),
                    0.5f + (1.0f / 3.46f) * -d.z / (1.0f + ny));
        SetRenderLightDirection(&d);
    }
    // Unused track.grf sun draw. Sends the stored sun direction to the flare renderer.
    virtual void Draw(TObj* list) { SetSunFlareDirection(&dir); }
    void Default(void);

    // Unused: toward the sun; 0, 250, -150 when the data has no sun colour, 0, 100, 30 in rain. The light gets -dir.
    ValVec3 dir;  // offset 0x4
    // Unused: RGB from the data; 0 gives 0xFDFEE7 (and the default dir), rain gives 0x75889B.
    u32 color;   // offset 0x10
};

// SunTMH::Apply fills in both sun color and direction when the
// color is zero, before checking the weather.
inline void SunTMH::Default(void) {
    if (color == 0) {
        color = 0xFDFEE7;
        dir.x = 0.0f;
        dir.y = 250.0f;
        dir.z = -150.0f;
        DebugPrint("trackmod: track has no sun, making one up.");
    }
}

class AmbientColorTMH : public TrackMod {
public:
    // Clears the color and flag. Init fills both, but Apply ignores them and selects ambient color by precipitation.
    AmbientColorTMH(void) {
        color = 0;
        set = 0;
    }
    // Unused track.grf cleanup. The ambient light handler has no resources to release.
    virtual ~AmbientColorTMH(void) {}
    // Unused without track.grf. Stores the first word as color. Apply would use the weather instead.
    virtual void Init(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        color = *(u32*)d;
        set = 1;
    }
    // Ignores the colour Init stores: the ambient is 0xFF646464 in rain, else 0xFF909090.
    virtual void Apply(void) {
        if (GetWeatherDef()->precip == 1) {
            SetRenderAmbientColor(0xFF646464);
        } else {
            SetRenderAmbientColor(0xFF909090);
        }
    }
    // Unused track.grf guard. Drawing the ambient light handler calls GamePanic.
    virtual void Draw(TObj* list) { GamePanic("AmbientColorTMH: shouldn't draw!"); }

    // Unused: set by Init; nothing reads it.
    u8 set;     // offset 0x4
    // Unused: from the object's data; never read: Apply sets a fixed grey (darker in rain).
    u32 color;  // offset 0x8
};

class ShadowColorTMH : public TrackMod {
public:
    // Unused: no course supplies track.grf. This would clear the stored shadow color and mark it absent.
    // When applied without a course color, this setting would draw shadows in black at about half opacity
    // (0x80000000).
    ShadowColorTMH(void) {
        color = 0;
        set = 0;
    }
    // Unused track.grf cleanup. The shadow handler holds its color by value.
    virtual ~ShadowColorTMH(void) {}
    // Unused without track.grf. Stores the first data word as the shadow color and sets the presence flag.
    virtual void Init(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        color = *(u32*)d;
        set = 1;
    }
    // Unused: would reverse the bytes in each of four 32-bit values before taking the shadow color from the first.
    // No course supplies track.grf.
    virtual void Swap(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        SwapWord(d);
        SwapWord(d + 4);
        SwapWord(d + 8);
        SwapWord(d + 12);
    }
    // Sets the shadow color to the loaded value or 0x80000000 if unset.
    virtual void Apply(void) {
        if (set) {
            SetShadowColor(color);
        } else {
            SetShadowColor(0x80000000);
        }
    }
    // Unused track.grf guard. Drawing the shadow color handler calls GamePanic.
    virtual void Draw(TObj* list) { GamePanic("ShadowColorTMH: shouldn't draw!"); }

    // Unused: 0 makes Apply use 0x80000000.
    u8 set;     // offset 0x4
    // Unused: the data's first word, from Init; Apply passes it to SetShadowColor when set.
    u32 color;  // offset 0x8
};

class SunIntensityTMH : public TrackMod {
public:
    // Starts with a zero intensity value and a clear set flag, leaving Apply to use the default intensity of 1.
    SunIntensityTMH(void) {
        value = 0.0f;
        set = 0;
    }
    // Unused track.grf cleanup. The flare intensity handler stores a number and a flag.
    virtual ~SunIntensityTMH(void) {}
    // Calls SwapWord on four words. Init uses the low byte of the first for intensity.
    virtual void Swap(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        SwapWord(d);
        SwapWord(d + 4);
        SwapWord(d + 8);
        SwapWord(d + 12);
    }
    // Unused without track.grf. Divides the first word's low byte by 255 for sun flare intensity and marks it set.
    virtual void Init(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        value = (u8)*(u32*)d / 255.0f;
        set = 1;
    }
    // Passes the loaded value or 1 if unset to SetSunFlareIntensity. Disabled sun flares skip the update.
    virtual void Apply(void) {
        if (set) {
            SetSunFlareIntensity(value);
        } else {
            SetSunFlareIntensity(1.0f);
        }
    }
    // Unused track.grf guard. Drawing the sun intensity handler calls GamePanic.
    virtual void Draw(TObj* list) { GamePanic("SunIntensityTMH: shouldn't draw!"); }

    // Unused: 0 makes Apply use intensity 1.
    u8 set;    // offset 0x4
    // Unused: the data's low byte / 255: sun flare intensity.
    f32 value; // offset 0x8
};

class FogColorTMH : public TrackMod {
public:
    // Clears the stored fog color and its set flag so Apply defaults to 0xC9C9EB.
    FogColorTMH(void) {
        color = 0;
        set = 0;
    }
    // Unused track.grf cleanup. The fog handler keeps its color and presence flag by value.
    virtual ~FogColorTMH(void) {}
    // Unused without track.grf. Stores the first data word as the fog color and sets the presence flag.
    virtual void Init(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        color = *(u32*)d;
        set = 1;
    }
    // Calls SwapWord on four words. Init reads only the first as the fog color.
    virtual void Swap(TObj* track_obj) {
        u8* d = GetTObjData(track_obj);
        SwapWord(d);
        SwapWord(d + 4);
        SwapWord(d + 8);
        SwapWord(d + 12);
    }
    // Applies the loaded fog color or uses 0xC9C9EB when unset.
    virtual void Apply(void) {
        if (set) {
            SetFogColor(color);
        } else {
            SetFogColor(0xC9C9EB);
        }
    }
    // Unused track.grf guard. Drawing the fog color handler calls GamePanic.
    virtual void Draw(TObj* list) { GamePanic("FogColorTMH: shouldn't draw!"); }

    // Unused: 0 makes Apply use fog colour 0xC9C9EB.
    u8 set;     // offset 0x4
    // Unused: the data's first word, from Init; Apply passes it to SetFogColor when set.
    u32 color;  // offset 0x8
};

class RotatorTMH : public TrackMod {
public:
    virtual ~RotatorTMH(void);
    // Unused track.grf setup. Leaves the rotator list null until the first rotating object is added.
    RotatorTMH(void) { list = 0; }
    // When swapping is enabled, reverses the bytes in each of nine words from piece1 and then in slot.
    virtual void Swap(TObj* track_obj) {
        SwapWords(&track_obj->piece1, 9);
        SwapWord(&track_obj->slot);
    }
    // Draws the model at the object's position with an extra Y rotation of param1 times world time.
    void DrawObject(TObj* track_obj) {
        f32 a = track_obj->param1 * GetWorldTime();
        ValMatrix m;
        Mat3RotY(&m.rot, a);
        Mat3Mul(&m.rot, &m.rot, &track_obj->rot);
        m.pos = track_obj->pos;
        DrawWholeModel(track_obj->model, &m);
    }
    // Unused draw override, with or without track.grf. Would rotate each model about Y by param1 times world time.
    virtual void Draw(TObj* list) {
        for (; list; list = list->next) {
            DrawObject(list);
        }
    }
    // TrackMod::Link adds a rotator here. The first one puts the rotation list
    // in the scene, and each entry records its matrix slot, pose and speed.
    virtual void Add(MList* scene, const TObj* o, s32 id) {
        RotList* l;
        f32 speed;
        s32 mtxSlot;
        Rot* r;
        if (!list) {
            RotList* nl = new ("mlro") RotList;
            list = nl;
            AddMListObject(scene, nl);
        }
        l = list;
        speed = o->param1;
        mtxSlot = o->param0;
        l->Check();
        r = &l->rots[l->count];
        r->mtxSlot = mtxSlot;
        r->pos.x = o->pos.x;
        r->pos.y = o->pos.y;
        r->pos.z = o->pos.z;
        r->rot = &o->rot;
        r->speed = speed;
        l->count++;
    }

    // Unused: made by the first Add and given to the scene; never deleted here.
    RotList* list;  // offset 0x4
};

class OptTerrainTMH : public TrackMod {
public:
    virtual ~OptTerrainTMH(void);
    // 0x30
    virtual void Unk30(void) {}
    // Byte-swaps param0 when enabled, then converts its one-based index to a bit mask even if swapping is off.
    virtual void Swap(TObj* track_obj) {
        SwapWord(&track_obj->param0);
        track_obj->param0 = 1 << (track_obj->param0 - 1);
    }
    // Unused track.grf draw hook. Optional terrain hides both pieces at link time and draws nothing here.
    virtual void Draw(TObj* list) {}
    // Hides piece0 in list0 and piece1 in list1.
    virtual void Link(TObj* o, MList* list0, s32 piece0, MList* list1, s32 piece1) {
        SetMListPieceVisible(list0, piece0, 0);
        SetMListPieceVisible(list1, piece1, 0);
    }
};

// The scene owns the fade list registered by AddMListObject. The handler leaves deletion to the scene.
static const bool kHandlerOwnsList = false;

// The layout XFaderTMH::Draw reads (0x18). faders is never set; only Draw, which never runs, reads it.
struct XFader {
    // Unused: nothing makes XFaders (faders is never set); only XFaderTMH::Draw reads these.
    ValVec3 pos;   // offset 0x0
    s32 model;    // offset 0xC
    f32 scale;    // offset 0x10
    f32 start;    // offset 0x14
};

class XFaderTMH : public TrackMod {
public:
    // Starts both pointers null. Add allocates list on demand. Only the unused Draw reads faders, which stays null.
    XFaderTMH(void) {
        faders = 0;
        list = 0;
    }
    // Unused without track.grf. Would leave the list to scene cleanup because kHandlerOwnsList is false.
    virtual ~XFaderTMH(void) {
        if (kHandlerOwnsList) {
            delete list;
        }
    }
    // Would byte-swap the two Cross Fader words starting at param0. No US track supplies the GRAF resource.
    virtual void Swap(TObj* track_obj) {
        SwapWords(&track_obj->param0, 2);
    }
    // Unused track.grf setup. Init does nothing. Link passes the model to Add to set its fade range.
    virtual void Init(TObj* o) {}
    // This handler scales model alpha by distance past the start point.
    // FlushRenderQueue uses a separate XFadeList for track cross-fades.
    virtual void Draw(TObj* list) {
        for (; list; list = list->next) {
            s32 i = list->slot;
            if (i >= 0 && i < 48) {
                XFader* f = &faders[i];
                f32 d = GetDistanceToCamera(&f->pos);
                if (d > f->start) {
                    SetDrawAlpha(Clamp(f->scale * (d - f->start), 0.0f, 1.0f));
                    mrModelDraw(f->model);
                    ResetTevAlpha();
                }
            }
        }
    }
    // TrackMod::Link adds a model fade here. The camera distance is measured
    // from the model box center offset by the object's position.
    virtual void Add(MList* scene, const TObj* o, s32 id) {
        XFadeList* l;
        XFade* f;
        f32 b[6];
        l = List(scene);
        if (l->count >= 48) {
            GamePanic("trackmod: exceeded xfader limit!");
        }
        f = &l->fades[l->count];
        GetModelBox(o->model, b);
        f->pos.x = o->pos.x + LerpSpanFirst(b[0], b[1], 0.5f);
        f->pos.y = o->pos.y + LerpSpanFirst(b[2], b[3], 0.5f);
        f->pos.z = o->pos.z + LerpSpanFirst(b[4], b[5], 0.5f);
        f->model = o->model;
        f->scale = 1.0f / (*(const f32*)o->Data() - o->param1);
        f->start = o->param1;
        l->fades[l->count].id = id;
        l->count++;
    }
    XFadeList* List(MList* scene);

    XFader* faders;   // offset 0x4: never set (0 from the constructor); only Draw reads it
    // Unused: made by the first List call and given to the scene; not deleted here (kHandlerOwnsList false).
    XFadeList* list;  // offset 0x8
};

// Creates and adds the fade list to the scene if absent, otherwise reuses it.
inline XFadeList* XFaderTMH::List(MList* scene) {
    if (!list) {
        XFadeList* nl = new ("xfaderMLO") XFadeList;
        list = nl;
        AddMListObject(scene, nl);
    }
    return list;
}

class FlareSourceTMH : public TrackMod {
public:
    virtual ~FlareSourceTMH(void);
    // Would byte-swap five Flare Source words from param0 on GRAF load. The shipped tracks have no such data.
    virtual void Swap(TObj* track_obj) {
        SwapWords(&track_obj->param0, 5);
    }
    // Unused track.grf guard. Initializing a local flare source calls GamePanic.
    virtual void Init(TObj* o) { GamePanic("trackmod: local flare sources not support"); }
    // Unused track.grf draw hook. The local flare handler emits no graphics.
    virtual void Draw(TObj* list) {}
};

class WaterTMH : public TrackMod {
public:
    virtual ~WaterTMH(void);
    // Reports unsupported water objects through GamePanic. The swap
    // loop that follows covers nine words starting at param0.
    virtual void Swap(TObj* track_obj) {
        u8* p;
        int i;
        GamePanic("Water objects not currently supported");
        p = (u8*)&track_obj->param0;
        for (i = 0; i < 3; i++, p += 12) {
            SwapWord(p);
            SwapWord(p + 4);
            SwapWord(p + 8);
        }
    }
    // Unused track.grf draw hook. The water object handler draws nothing.
    virtual void Draw(TObj* list) {}
};

class ScrollingTMH : public TrackMod {
public:
    // Unused track.grf setup. Defers the scroll list allocation until the first model is added.
    ScrollingTMH(void) { list = 0; }
    // Unused track.grf cleanup. The scene releases the scroll list separately from this handler.
    virtual ~ScrollingTMH(void) {}
    // Unused track.grf draw hook. The scene's scroll list applies timed texture offsets only to visible pieces.
    virtual void Draw(TObj* list) {}
    // TrackMod::Link registers a scrolling model and its piece here. The U and V
    // rates stay zero if the track effect is missing.
    virtual void Add(MList* scene, const TObj* o, s32 id) {
        ScrollList* l;
        Scroll* s;
        ValueNode* node;
        u8* data = (u8*)&o->param0;
        if (!list) {
            ScrollList* nl = new ("ScrollingMLO") ScrollList;
            list = nl;
            AddMListObject(scene, nl);
        }
        l = list;
        s = &l->scrolls[l->count];
        s->model = o->model;
        s->id = id;
        s->u = 0.0f;
        s->v = 0.0f;
        node = FindTrackEffectNode((const char*)data);
        if (node) {
            s->u = node->GetReal("u_speed");
            s->v = node->GetReal("v_speed");
        }
        l->count++;
    }

    // Unused: made by the first Add and given to the scene.
    ScrollList* list;  // offset 0x4
};

class PinkTriangleTMH : public TrackMod {
public:
    virtual ~PinkTriangleTMH(void);
    // Unused track.grf draw hook. The Animation and Unknown slots share this empty implementation.
    virtual void Draw(TObj* list) {}
};

class FacingTestTMH : public TrackMod {
public:
    virtual ~FacingTestTMH(void);
    // Draws only camera-facing models. Graf does not call this override.
    virtual void Draw(TObj* list) {
        for (; list; list = list->next) {
            s32 model = list->model;
            if (IsFaceFacingCamera((const ValMatrix*)list->Data())) {
                mrModelDraw(model);
            }
        }
    }
    // Adds a scene test that uses the object's matrix to hide the given piece when it faces away from the camera.
    virtual void Add(MList* scene, const TObj* o, s32 id) {
        const ValMatrix* data = (const ValMatrix*)o->Data();
        AddMListObject(scene, new ("mlfto") FacingTestInst(data, id));
    }
};

// Point z opposite the camera's z axis. Use world up crossed with z for a level x.
// If the squared length is at most 0.0001, use world x instead. Rebuild y from z
// crossed with x. Leave the caller's position untouched.
void CalculateBillboardFrame(ValMatrix* billboard_frame) {
    ValMatrix* cam = GetCameraMatrix();
    billboard_frame->rot.y.x = 0.0f;
    billboard_frame->rot.y.y = 1.0f;
    billboard_frame->rot.y.z = 0.0f;
    ScaleVector(&billboard_frame->rot.z, cam->rot.z, -1.0f);
    PSVECCrossProduct(&billboard_frame->rot.y, &billboard_frame->rot.z, &billboard_frame->rot.x);
    if (PSVECDotProduct(&billboard_frame->rot.x, &billboard_frame->rot.x) > 0.0001f) {
        PSVECNormalize(&billboard_frame->rot.x, &billboard_frame->rot.x);
    } else {
        billboard_frame->rot.x.x = 1.0f;
        billboard_frame->rot.x.y = 0.0f;
        billboard_frame->rot.x.z = 0.0f;
    }
    PSVECCrossProduct(&billboard_frame->rot.z, &billboard_frame->rot.x, &billboard_frame->rot.y);
}

// Unused track.grf helper. Returns a byte pointer to the object's first parameter.
u8* GetTObjData(TObj* track_obj) { return (u8*)&track_obj->param0; }

// Whether the frame's forward normal points toward the camera.
int IsFaceFacingCamera(const ValMatrix* face_frame) {
    ValVec3 v;
    ValMatrix* cam = GetCameraMatrix();
    f32 x = face_frame->pos.x;
    f32 y = face_frame->pos.y;
    f32 z = face_frame->pos.z;
    v.x = x - cam->pos.x;
    v.y = y - cam->pos.y;
    v.z = z - cam->pos.z;
    return PSVECDotProduct(&v, &face_frame->rot.z) < 0.0f;
}

// Unused track.grf factory. Creates the simple model handler for drawing a linked list in order.
TrackMod* CreateGenericTrackModifier(void) { return new ("Generic") GenericTMH; }

// Unused track.grf factory. Creates the point-facing handler, which sets billboard vectors before drawing.
TrackMod* CreatePointFacingHandler(void) { return new ("PointFacing") PointFacingTMH; }

// Unused track.grf factory. Creates the billboard handler for axis-facing model lists and trees.
TrackMod* CreateAxisFacingTrackModifier(void) { return new ("AxisFacing") AxisFacingTMH; }

// Unused track.grf factory. Creates the sky handler that centers the model on the camera and masks its parts.
TrackMod* CreateSkyTrackModifier(void) { return new ("Sky") SkyTMH; }

// Unused track.grf factory. Creates the sun handler for the scene light and flare direction.
TrackMod* CreateSunTMH(void) { return new ("Sun") SunTMH; }

// Unused track.grf factory. Creates the ambient light handler that chooses a color from the weather.
TrackMod* CreateAmbientColorModifier(void) { return new ("AmbientColor") AmbientColorTMH; }

// Unused track.grf factory. Creates the handler for a supplied shadow color or the default 0x80000000.
TrackMod* CreateShadowColorTrackModifier(void) { return new ("ShadowColor") ShadowColorTMH; }

// Unused track.grf factory. Creates the handler that converts a brightness byte to sun flare intensity.
TrackMod* CreateSunIntensityHandler(void) { return new ("SunIntensity") SunIntensityTMH; }

// Unused track.grf factory. Creates the fog color handler, which defaults to 0xC9C9EB.
TrackMod* CreateFogColorHandler(void) { return new ("FogColor") FogColorTMH; }

// Unused track.grf factory. Creates the rotator that registers matrix slots for Y rotation over time.
TrackMod* CreateRotatorTrackModifier(void) { return new ("Rotator") RotatorTMH; }

// Unused track.grf factory. Creates the handler that selects a view of an object from an 8 by 4 texture grid.
TrackMod* CreateMultiFacingTrackModifier(void) { return new ("MultiFacing") MultiFacingTMH; }

// Unused track.grf factory. Creates the optional terrain handler that hides a piece in each scene list.
TrackMod* CreateOptTerrain(void) { return new ("OptTerrain") OptTerrainTMH; }

// Unused track.grf factory. Creates the handler that varies model opacity with camera distance.
TrackMod* CreateXfaderTrackModifier(void) { return new ("XFader") XFaderTMH; }

// Unused track.grf factory. Creates the local flare handler whose Init rejects these objects.
TrackMod* CreateFlareSource(void) { return new ("FlareSource") FlareSourceTMH; }

// Unused track.grf factory. Creates a water handler that calls GamePanic on byte swap and draws nothing.
TrackMod* CreateWaterTrackModifier(void) { return new ("Water") WaterTMH; }

// Unused track.grf factory. Creates a placeholder for each of the Animation and Unknown slots.
TrackMod* CreatePinkTriangleManager(void) { return new ("PinkTriangle") PinkTriangleTMH; }

// Unused track.grf factory. Creates a test handler that hides visible pieces facing away or edge-on to the camera.
TrackMod* CreateFacingTestTrackModifier(void) { return new ("FacingTest") FacingTestTMH; }

// Unused track.grf factory. Creates the scroll handler, which leaves both speeds zero if the effect node is missing.
TrackMod* CreateScrollingTrackModifier(void) { return new ("Scrolling") ScrollingTMH; }

// Unused track.grf cleanup. The scene deletes each facing test that this handler registered.
FacingTestTMH::~FacingTestTMH(void) {}

// Unused track.grf cleanup. The Animation and Unknown placeholders have no extra state to release.
PinkTriangleTMH::~PinkTriangleTMH(void) {}

// Unused track.grf cleanup. The water object handler owns no model data.
WaterTMH::~WaterTMH(void) {}

// Unused track.grf cleanup. The local flare handler has no flare instances to free.
FlareSourceTMH::~FlareSourceTMH(void) {}

// Unused track.grf cleanup. Deleting the optional terrain handler does not restore piece visibility.
OptTerrainTMH::~OptTerrainTMH(void) {}

// Unused track.grf cleanup. The scene owns the rotator list and the list frees its array.
RotatorTMH::~RotatorTMH(void) {}

// Unused track.grf cleanup. The point-facing handler keeps no billboard frame to free.
PointFacingTMH::~PointFacingTMH(void) {}

// Unused track.grf cleanup. The axis-facing handler leaves the model list and tree with their callers.
AxisFacingTMH::~AxisFacingTMH(void) {}

// Unused track.grf cleanup. The simple model handler has no model list of its own to release.
GenericTMH::~GenericTMH(void) {}

// Unused: no track.grf ships. Draws the list's models in order through DrawModels.
void GenericTMH::Draw(TObj* list) { DrawModels(list); }

// Draws a non-null node between its left and right subtrees.
inline void DrawTrackModelTree(TNode* n) {
    if (n) {
        DrawTrackModelTree(n->left);
        mrModelDraw(n->obj->model);
        DrawTrackModelTree(n->right);
    }
}

// Sets billboard bone vectors from the camera-based frame, then draws the model tree in left, node, right order.
void AxisFacingTMH::DrawTree(TNode* tree) {
    ValMatrix f;
    CalculateBillboardFrame(&f);
    mrSetBillboardBoneVectors(&f);
    DrawTrackModelTree(tree);
}

// Sets the billboard bone vectors once and draws each model. Graf does not call this override.
void AxisFacingTMH::Draw(TObj* list) {
    ValMatrix f;
    CalculateBillboardFrame(&f);
    mrSetBillboardBoneVectors(&f);
    for (; list; list = list->next) {
        mrModelDraw(list->model);
    }
}

// Uses the same billboard setup and model loop as AxisFacingTMH. Graf does not call this override.
void PointFacingTMH::Draw(TObj* list) {
    ValMatrix f;
    CalculateBillboardFrame(&f);
    mrSetBillboardBoneVectors(&f);
    for (; list; list = list->next) {
        mrModelDraw(list->model);
    }
}

// Unused: no track.grf ships. Releases the turn.tex texture that the constructor loaded.
MultiFacingTMH::~MultiFacingTMH(void) { gxForgetTexture(tex); }

// Unused draw override. DrawFacing selects one of 32 sprite views per object from the camera direction.
void MultiFacingTMH::Draw(TObj* list) {
    for (; list; list = list->next) {
        DrawFacing(list);
    }
}

// Unused: no track.grf ships. Only clears the saved sky object pointer.
SkyTMH::~SkyTMH(void) { obj = 0; }

// Would byte-swap 128 words starting at the sky model's param0. No shipped GRAF invokes this hook.
void SkyTMH::Swap(TObj* track_obj) {
    SwapWords(&track_obj->param0, 128);
}

// Unused: no track.grf ships. Saves the sky object whose model and cones Draw uses.
void SkyTMH::Init(TObj* track_obj) { obj = track_obj; }

// With a sky object and a nonzero mode, centres mtx on the camera and draws the object's model masked: mode 1 draws
// element 0 and each element i whose cone i in param0 (32 of direction and angle) lies within half of 1.25 * the view
// fov plus that angle of the camera's z axis, counted in visible; other modes draw all (visible 32). Else visible is 0.
void SkyTMH::Draw(TObj* list) {
    ValMatrix* cam;
    f32* c;
    f32* cone;
    f32 d;
    visible = 0;
    if (obj && mode) {
        cam = GetCameraMatrix();
        u32 mask;
        mtx.pos.x = cam->pos.x;
        mtx.pos.y = cam->pos.y;
        mtx.pos.z = cam->pos.z;
        cone = (f32*)&obj->param0;
        if (mode == 1) {
            f32 half;
            u32 i;
            mask = 1;
            half = 0.5f * (1.25f * GetViewFov(-1));
            c = cone;
            for (i = 0; i < 32; i++, cone += 4, c += 4) {
                d = PSVECDotProduct(&cam->rot.z, (const ValVec3*)cone);
                if (d > (f32)cos(half + c[3])) {
                    mask |= 1 << i;
                    visible++;
                }
            }
        } else {
            visible = 32;
            mask = -1;
        }
        DrawModelMasked(obj->model, &mtx, -1, mask);
    }
}

// Calls SwapWord on the sun color and each of the three direction components.
void SunTMH::Swap(TObj* track_obj) {
    u8* d = GetTObjData(track_obj);
    SwapWord(d);
    SwapWord(d + 4);
    SwapWord(d + 8);
    SwapWord(d + 12);
}

// Unused: no track.grf ships. Sets the render light color to -1 (all bits set) through SetRenderLightColor.
SunTMH::~SunTMH(void) { SetRenderLightColor(-1); }

// Unused without track.grf. Reads a color word followed by a direction vector at byte offset 4.
void SunTMH::Init(TObj* track_obj) {
    u8* d = GetTObjData(track_obj);
    color = *(u32*)d;
    dir = *(ValVec3*)(d + 4);
}

