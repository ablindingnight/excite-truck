// Car lights (0x80294970-0x80296058): head, tail and accessory light glows read from each car
// model's light nodes, drawn as camera-facing flares and car-aligned glow quads. Names are guesses
// apart from the node names and value keys.
// Light nodes are named like "left headlight"; textures lights.tex and glowz.tex.
// Talks to: efxman, mrender, texture, weather (night and rain).
#include "game/common.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/texture.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/plainvec.h"
#include "game/vecmatrix.h"
#include "game/carlights.h"
#include "game/weather.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include "game/vecmul.h"

struct EfxInfo;

// LightFrame: vecmatrix.h's VecMatrix.
struct LightCar {
    Vec axes[3];  // offset 0x0
    Vec pos;      // offset 0x24
    u8 pad30[0x68 - 0x30];
    u32 flags;  // offset 0x68
};


struct LightVtx {
    Vec pos;    // offset 0x0
    u32 color;  // offset 0xC
    f32 s;      // offset 0x10
    f32 t;      // offset 0x14
};

struct QuadIdx {
    u16 i[6];
};

extern "C" {
// WeatherDef: game/weather.h.
LightCar* GetEfxCar(s32 i);
int CheckEffectKeyExists(EfxInfo* model, const char* name);
ValueNode* FindEffectNode(EfxInfo* model, const char* name);
int FindEfxCarJoint(EfxInfo* model, const char* name, const VecMatrix** frame);
EfxInfo* GetEffectInfo(s32 i);
const VecMatrix* GetCameraMatrix(void);
f32 GetSquaredDistanceToCamera(const Vec* p);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
void mrDrawIndexedColorTriangles(void* v, int nv, u16* idx, int ni);
}




// PROVISIONAL helper name/matrix-input API and local declaration grouping; actual geometry unchanged.
static inline void Rotate(Vec* out, const Vec* axes, f32 x, f32 y, f32 z) {
    Vec v;
    SetVec(&v, x, y, z);
    MulVec(out, &v, axes);
}



static const QuadIdx gCarLightQuadIndices = {{0, 1, 2, 1, 2, 3}};

s32 gCarLightsTexture = -1;  // flare texture
s32 gCarGlowTexture = -1;  // glow texture
LightSet gCarLightSets[8];

extern "C" {

void AddCarEfxLight(LightSet* s, EfxInfo* model, const char* name, ValVec3 color, int unused, Vec off, f32 rad);

void InitializeCarLights(void) {
    LightSet* light_set = gCarLightSets;
    int i;
    for (i = 0; i < GetEfxCarCount(); light_set++, i++) {
        light_set->count = 0;
    }
    gCarLightsTexture = LoadTextureByName("lights.tex", 0);
    gCarGlowTexture = LoadTextureByName("glowz.tex", 0);
    if (GetWeatherDef()->night || GetWeatherDef()->precip == 1) {
        EfxInfo* model;
        LightSet* lightSet = gCarLightSets;
        for (i = 0; i < GetEfxCarCount(); lightSet++, i++) {
            ValVec3 white;
            SetVec(&white, 1.0f, 1.0f, 1.0f);
            ValVec3 red;
            SetVec(&red, 1.0f, 0.0f, 0.0f);
            ValVec3 acc;
            SetVec(&acc, 1.0f, 1.0f, 1.0f);
            Vec front;
            SetVec(&front, 0.0f, 0.0f, 1.0f);
            Vec back;
            SetVec(&back, 0.0f, 0.0f, -1.0f);
            Vec up;
            SetVec(&up, 0.0f, 0.0f, 1.0f);
            model = GetEffectInfo(i);
            LightSet* currentSet = lightSet;
            AddCarEfxLight(currentSet, model, "left headlight", white, 0, front, 0.35f);
            AddCarEfxLight(currentSet, model, "right headlight", white, 0, front, 0.35f);
            AddCarEfxLight(currentSet, model, "left taillight", red, 0, back, 0.15f);
            AddCarEfxLight(currentSet, model, "right taillight", red, 0, back, 0.15f);
            const char* accFmt = "acc light %d";
            for (int j = 0; j < 8; j++) {
                char buf[0x40];
                SafeSprintf(buf, 0x40, accFmt, j + 1);
                AddCarEfxLight(currentSet, model, buf, acc, 0, up, 0.15f);
            }
        }
    }
}

void FreeCarLights(void) {
    gxForgetTexture(gCarLightsTexture);
    gxForgetTexture(gCarGlowTexture);
    gCarLightsTexture = -1;
    gCarGlowTexture = -1;
    for (int i = 0; i < GetEfxCarCount(); i++) {
    }
}

void ResetCarLights(void) {}

void UpdateCarLights(void) {}

void DrawCarLights(void);

void DrawCarLightEffects(int) { DrawCarLights(); }

void DrawCarLightQuad(const Vec* center, const Vec* right, const Vec* up, f32 w, f32 h, u32 color, s32 type) {
    QuadIdx idx = gCarLightQuadIndices;
    LightVtx vertices[4];
    // PROVISIONAL coupled source reconstruction; every scalar and seed is consumed.
    f32 negativeHeight;
    f32 lowerRightZ;
    f32 lowerRightY;
    f32 lowerOffsetZ;
    f32 rightAxisY;
    f32 lowerRightX;
    f32 rightAxisX;
    f32 lowerLeftZ;
    f32 rightScaledZ;
    f32 lowerLeftY;
    f32 lowerOffsetY;
    f32 leftScaledZ;
    f32 lowerLeftX;
    f32 centerZ;
    f32 upAxisZ;
    f32 lowerOffsetX;
    f32 upperRightZ;
    f32 upAxisY;
    f32 upperRightY;
    f32 upAxisX;
    f32 upperRightX;
    f32 rightEdgeZ;
    f32 upperOffsetY;
    f32 rightEdgeY;
    f32 centerY;
    f32 leftScaledY;
    f32 leftEdgeZ;
    f32 rightEdgeX;
    f32 upperLeftZ;
    f32 centerX;
    f32 upperLeftY;
    f32 upperLeftX;
    f32 upperOffsetX;
    f32 leftEdgeY;
    f32 rightAxisZ;
    f32 upperOffsetZ;
    f32 leftScaledX;
    f32 negativeWidth;
    f32 leftEdgeX;
    negativeWidth = -w;
    rightAxisX = right->x;
    rightAxisY = right->y;
    leftScaledX = rightAxisX * negativeWidth;
    leftScaledY = rightAxisY * negativeWidth;
    rightAxisZ = right->z;
    centerZ = center->z;
    rightAxisX *= w;
    leftScaledZ = rightAxisZ * negativeWidth;
    leftEdgeZ = centerZ + leftScaledZ;
    vertices[0].pos.z = leftEdgeZ;
    rightAxisY *= w;
    rightScaledZ = rightAxisZ * w;
    rightEdgeZ = centerZ + rightScaledZ;
    negativeHeight = -h;
    upAxisY = up->y;
    centerX = center->x;
    leftEdgeX = centerX + leftScaledX;
    centerY = center->y;
    leftEdgeY = centerY + leftScaledY;
    vertices[0].pos.y = leftEdgeY;
    vertices[0].pos.x = leftEdgeX;
    upAxisX = up->x;
    rightEdgeX = centerX + rightAxisX;
    upperOffsetY = upAxisY * h;
    vertices[1].pos.x = rightEdgeX;
    upAxisZ = up->z;
    rightEdgeY = centerY + rightAxisY;
    upperOffsetZ = upAxisZ * h;
    upperLeftZ = vertices[0].pos.z + upperOffsetZ;
    upperOffsetX = upAxisX * h;
    upperRightX = vertices[1].pos.x + upperOffsetX;
    lowerOffsetX = upAxisX * negativeHeight;
    lowerOffsetY = upAxisY * negativeHeight;
    lowerOffsetZ = upAxisZ * negativeHeight;
    vertices[1].pos.y = rightEdgeY;
    upperRightY = vertices[1].pos.y + upperOffsetY;
    vertices[1].pos.z = rightEdgeZ;
    vertices[2].pos.x = vertices[0].pos.x;
    lowerLeftX = vertices[2].pos.x + lowerOffsetX;
    upperLeftX = vertices[0].pos.x + upperOffsetX;
    upperLeftY = vertices[0].pos.y + upperOffsetY;
    upperRightZ = vertices[1].pos.z + upperOffsetZ;
    vertices[2].pos.y = vertices[0].pos.y;
    lowerLeftY = vertices[2].pos.y + lowerOffsetY;
    vertices[2].pos.z = vertices[0].pos.z;
    lowerLeftZ = vertices[2].pos.z + lowerOffsetZ;
    vertices[3].pos.x = vertices[1].pos.x;
    lowerRightX = vertices[3].pos.x + lowerOffsetX;
    vertices[3].pos.y = vertices[1].pos.y;
    lowerRightY = vertices[3].pos.y + lowerOffsetY;
    vertices[3].pos.z = vertices[1].pos.z;
    lowerRightZ = vertices[3].pos.z + lowerOffsetZ;
    vertices[0].pos.x = upperLeftX;
    vertices[0].pos.y = upperLeftY;
    vertices[0].pos.z = upperLeftZ;
    vertices[1].pos.x = upperRightX;
    vertices[1].pos.y = upperRightY;
    vertices[1].pos.z = upperRightZ;
    vertices[2].pos.x = lowerLeftX;
    vertices[2].pos.y = lowerLeftY;
    vertices[2].pos.z = lowerLeftZ;
    vertices[3].pos.x = lowerRightX;
    vertices[3].pos.y = lowerRightY;
    vertices[3].pos.z = lowerRightZ;
    vertices[3].color = color;
    vertices[2].color = color;
    vertices[1].color = color;
    vertices[0].color = color;
    if (type >= 0) {
        f32 s0 = (type % 2) / 2.0f;
        f32 t0 = type / 2;
        vertices[0].s = vertices[2].s = s0;
        vertices[1].s = vertices[3].s = 0.5f + s0;
        vertices[0].t = vertices[1].t = t0;
        vertices[2].t = vertices[3].t = 1.0f + t0;
    } else {
        vertices[0].s = vertices[2].s = 0.0f;
        vertices[1].s = vertices[3].s = 1.0f;
        vertices[0].t = vertices[1].t = 0.0f;
        vertices[2].t = vertices[3].t = 1.0f;
    }
    mrDrawIndexedColorTriangles(vertices, 4, idx.i, 6);
}

void DrawCarLights(void) {
    f32 maxDist = 40000.0f;
    const VecMatrix* cam = GetCameraMatrix();
    Vec right = cam->basis[0];
    Vec up = cam->basis[1];
    LightSet* light_set;
    LightCar* car;
    int i;
    BeginTexturedDrawWorld(gCarLightsTexture);
    for (i = 0; i < GetEfxCarCount(); i++) {
        light_set = &gCarLightSets[i];
        car = GetEfxCar(i);
        if (GetSquaredDistanceToCamera(&car->pos) * GetViewAspectScale(-1) > maxDist || (car->flags & 8)) {
            continue;
        }
        const Vec* axes = car->axes;
        for (int j = 0; j < light_set->count; j++) {
            CarLight* light = &light_set->lights[j];
            Vec position;
            MulVec(&position, &light->frame->origin, axes);
            position.x = position.x + car->pos.x;
            position.y = position.y + car->pos.y;
            position.z = position.z + car->pos.z;
            Vec d;
            const Vec& eye = cam->origin;
            d.x = position.x - eye.x;
            d.y = position.y - eye.y;
            d.z = position.z - eye.z;
            if (PSVECDotProduct(&d, &d) > 0.1f) {
                PSVECNormalize(&d, &d);
                Vec dir;
                MulVec(&dir, &light->off, axes);
                f32 t = PSVECDotProduct(&d, &dir);
                t = MIN(1.0f, t);
                t = MAX(t, 0.0f);
                f32 k = 1.0f - t;
                Vec a;
                Rotate(&a, axes, 0.0f, 0.0f, 1.0f);
                Vec b;
                Rotate(&b, axes, 1.0f, 0.0f, 0.0f);
                int a1 = ClampByte(196.0f * (f32)__fabs(PSVECDotProduct(&d, &a)));
                int a2 = ClampByte(196.0f * (f32)__fabs(PSVECDotProduct(&d, &b)));
                u32 c1 = ARGB(a1, light->r, light->g, light->b);
                u32 c2 = ARGB(a2, light->r, light->g, light->b);
                Vec e;
                Vec g;
                Vec f;
                Rotate(&e, axes, 1.0f, 0.0f, 0.0f);
                Rotate(&f, axes, 0.0f, 0.0f, 1.0f);
                Rotate(&g, axes, 0.0f, 1.0f, 0.0f);
                DrawCarLightQuad(&position, &e, &g, (light->w + k * light->w) / 2.0f, (light->h + k * light->w) / 2.0f, c1, light->type);
                DrawCarLightQuad(&position, &f, &g, (light->w + k * light->w) / 2.0f, (light->h + k * light->w) / 2.0f, c2, light->type);
            }
        }
    }
    EndTexturedDraw();
    BeginTexturedDrawWorld(gCarGlowTexture);
    for (i = 0; i < GetEfxCarCount(); i++) {
        light_set = &gCarLightSets[i];
        LightCar* car = GetEfxCar(i);
        if (GetSquaredDistanceToCamera(&car->pos) * GetViewAspectScale(-1) > maxDist || (car->flags & 8)) {
            continue;
        }
        const Vec* axes = car->axes;
        for (int j = 0; j < light_set->count; j++) {
            CarLight* light = &light_set->lights[j];
            Vec position;
            MulVec(&position, &light->frame->origin, axes);
            position.x = position.x + car->pos.x;
            position.y = position.y + car->pos.y;
            position.z = position.z + car->pos.z;
            Vec d;
            const Vec& eye = cam->origin;
            d.x = position.x - eye.x;
            d.y = position.y - eye.y;
            d.z = position.z - eye.z;
            if (PSVECDotProduct(&d, &d) > 0.1f) {
                PSVECNormalize(&d, &d);
                Vec dir;
                MulVec(&dir, &light->off, axes);
                f32 t = PSVECDotProduct(&d, &dir);
                t = MIN(1.0f, t);
                t = MAX(t, 0.0f);
                f32 k = 1.0f - t;
                DrawCarLightQuad(&position, &right, &up, (light->w + k * light->w) / 2.0f, (light->h + k * light->h) / 2.0f,
                            0x80000000 | light->r << 16 | light->g << 8 | light->b, -1);
            }
        }
    }
    EndTexturedDraw();
}

void AddCarLight(LightSet* s, const VecMatrix* frame, const Vec* off, f32 w, f32 h, u32 color, s32 type) {
    CarLight* light = &s->lights[s->count];
    light->frame = frame;
    light->off = *off;
    light->h = h;
    light->w = w;
    light->r = color >> 16;
    light->g = color >> 8;
    light->b = color;
    light->type = type;
    s->count++;
}

// PROVISIONAL private default-colour value name/copy API; all three RGB fields are consumed.
struct LightDefaultColor : ValVec3 {
    LightDefaultColor(const ValVec3& v) : ValVec3(v) {}
};

void AddCarEfxLight(LightSet* s, EfxInfo* model, const char* name, ValVec3 color, int unused, Vec off, f32 rad) {
    const VecMatrix* frame;
    const LightDefaultColor def(color);
    // Start with the real width default; the property path updates it below.
    f32 w = rad;
    if (FindEfxCarJoint(model, name, &frame)) {
        ValueNode* node;
        f32 radius;
        u32 packed_color;
        f32 h;
        s32 type;
        if (CheckEffectKeyExists(model, name)) {
            node = FindEffectNode(model, name);
            const ValVec3& rgb = node->GetVec3Or("color", def);
            packed_color = ARGB(0xFF, ClampByte(255.0f * rgb.x), ClampByte(255.0f * rgb.y), ClampByte(255.0f * rgb.z));
            radius = node->GetFloat("rad", rad);
            w = node->GetFloat("width", -1.0f);
            h = node->GetFloat("height", -1.0f);
            if (w <= 0.0f || h <= 0.0f) {
                h = radius;
                w = radius;
            }
            type = node->GetInt("light_type", 0);
        } else {
            packed_color = ARGB(0xFF, ClampByte(255.0f * def.x), ClampByte(255.0f * def.y), ClampByte(255.0f * def.z));
            h = rad;
            type = 0;
        }
        AddCarLight(s, frame, &off, w, h, packed_color, type);
    }
}

}  // extern "C"
