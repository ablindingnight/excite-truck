// Truck lights in Excite Race, Challenge, Versus, Tutorial and replays. Rain turns them on. Snow alone does
// not. The code also accepts night, but the playable courses leave that flag off.
// 1. Effects setup loads lights.tex and glowz.tex in any weather. In rain, each truck gets lights at the
//    matching joints of its second detail model. Its efx.val can change their colour, size and texture half.
// 2. ResetCarLights and UpdateCarLights run but do nothing. The sets last through race resets. Drawing uses
//    the current truck pose to place two crossed flares and a camera-facing glow at each joint.
// 3. FreeCarLights releases both textures. The next setup clears the counts before adding lights.
// Talks to: efxman, weather, carmodel, mrender, world, texture.
#include "game/argb.h"
#include "game/raceopts.h"
#include "game/common.h"
#include "game/vec3_inl.h"
#include "game/tvtx.h"
#include "game/efxcar.h"
#include "game/mrender.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/texture.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/plainvec.h"
#include "game/rvec.h"
#include "game/carlights.h"
#include "game/weather.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include "game/vecmul.h"

struct EfxInfo;

// A corner of a light's quad.
struct LightVtx : TVtx {
    // Places a light vertex at the center plus w times the right vector and h times the up vector.
    void SetPosition(const ValVec3* center, const ValVec3* right, const ValVec3* up, f32 w, f32 h) {
        AddScaledVec3(&pos, *center, *right, w);
        pos.AddScaled(*up, h);
    }
};

struct QuadIdx {
    // The quad's two triangles: vertices 0 1 2 and 1 2 3.
    u16 i[6];
};

// WeatherDef: game/weather.h.




// Rotates a local vector (x, y, z) by the car's 3x3 orientation matrix.
static inline void Rotate(ValVec3* out, const Mat3* axes, f32 x, f32 y, f32 z) {
    ValVec3 v;
    SetVec(&v, x, y, z);
    MulVecM(out, &v, axes);
}




s32 gCarLightsTexture = -1;  // lights.tex: the crossed flare quads
s32 gCarGlowTexture = -1;  // glowz.tex: the camera-facing glow
LightSet gCarLightSets[kRaceCarSlots];

void AddCarEfxLight(LightSet* s, EfxInfo* model, const char* name, ValVec3 color, int unused, ValVec3 dir, f32 rad);

// Empties the cars' light sets and loads lights.tex and glowz.tex; at night or in rain (precip 1) it adds the head,
// tail and "acc light 1".."acc light 8" lights that each car's model has a joint for.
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
            ValVec3 front;
            SetVec(&front, 0.0f, 0.0f, 1.0f);
            ValVec3 back;
            SetVec(&back, 0.0f, 0.0f, -1.0f);
            ValVec3 accDir;
            SetVec(&accDir, 0.0f, 0.0f, 1.0f);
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
                AddCarEfxLight(currentSet, model, buf, acc, 0, accDir, 0.15f);
            }
        }
    }
}

// Forgets lights.tex and glowz.tex. The loop over the cars is empty in the game.
void FreeCarLights(void) {
    gxForgetTexture(gCarLightsTexture);
    gxForgetTexture(gCarGlowTexture);
    gCarLightsTexture = -1;
    gCarGlowTexture = -1;
    for (int i = 0; i < GetEfxCarCount(); i++) {
    }
}

// Runs but does nothing. The lights and textures survive the reset.
void ResetCarLights(void) {}

// Runs but does nothing. Drawing reads the truck's current pose.
void UpdateCarLights(void) {}

void DrawCarLights(void);

// Ignore the effects pass number. Even with empty sets, DrawCarLights starts both textured passes.
void DrawCarLightEffects(int) { DrawCarLights(); }

// DrawCarLights uses half the texture width and a full height for nonnegative light types.
// A negative type maps the whole texture onto the glow quad.
void DrawCarLightQuad(const ValVec3* center, const ValVec3* right, const ValVec3* up, f32 w, f32 h, u32 color,
                      s32 type) {
    QuadIdx idx = {{0, 1, 2, 1, 2, 3}};
    LightVtx vertices[4];
    vertices[0].SetPosition(center, right, up, -w, h);
    vertices[1].SetPosition(center, right, up, w, h);
    vertices[2].SetPosition(center, right, up, -w, -h);
    vertices[3].SetPosition(center, right, up, w, -h);
    vertices[3].color = color;
    vertices[2].color = color;
    vertices[1].color = color;
    vertices[0].color = color;
    if (type >= 0) {
        f32 s0 = (type % 2) / 2.0f;
        f32 t0 = type / 2;
        vertices[0].u = vertices[2].u = s0;
        vertices[1].u = vertices[3].u = 0.5f + s0;
        vertices[0].v = vertices[1].v = t0;
        vertices[2].v = vertices[3].v = 1.0f + t0;
    } else {
        vertices[0].u = vertices[2].u = 0.0f;
        vertices[1].u = vertices[3].u = 1.0f;
        vertices[0].v = vertices[1].v = 0.0f;
        vertices[2].v = vertices[3].v = 1.0f;
    }
    mrDrawIndexedColorTriangles(vertices, 4, idx.i, 6);
}

// Both passes skip flag 8 and trucks whose squared camera distance times the view scale exceeds 40000.
// Skip a light within squared distance 0.1 of the camera too. Looking along its beam reduces k from 1 to 0.
// The crossed flares use the absolute view dot products with truck z and x for alpha. Their half-height
// is (h + k*w)/2. The glow uses (h + k*h)/2 and constant alpha 128.
void DrawCarLights(void) {
    f32 maxDist = 40000.0f;
    const ValMatrix* cam = GetCameraMatrix();
    ValVec3 right = cam->rot.x;
    ValVec3 up = cam->rot.y;
    LightSet* light_set;
    EfxCar* car;
    int i;
    // First pass: draw two crossed light quads per car light, skipping hidden or distant cars.
    BeginTexturedDrawWorld(gCarLightsTexture);
    for (i = 0; i < GetEfxCarCount(); i++) {
        light_set = &gCarLightSets[i];
        car = GetEfxCar(i);
        if (GetSquaredDistanceToCamera(&car->m.pos) * GetViewAspectScale(-1) > maxDist || (car->flags & 8)) {
            continue;
        }
        const Mat3* axes = &car->m.rot;
        for (int j = 0; j < light_set->count; j++) {
            CarLight* light = &light_set->lights[j];
            ValVec3 position;
            MulVecM(&position, &light->frame->pos, axes);
            AddVec3(&position, position, car->m.pos);
            ValVec3 d;
            const ValVec3& eye = cam->pos;
            SubtractVec3(&d, position, eye);
            if (GetVec3SquaredLength(d) > 0.1f) {
                PSVECNormalize(&d, &d);
                ValVec3 worldDir;
                MulVecM(&worldDir, &light->dir, axes);
                f32 t = PSVECDotProduct(&d, &worldDir);
                t = Clamp(t, 0.0f, 1.0f);
                f32 k = 1.0f - t;
                ValVec3 a;
                Rotate(&a, axes, 0.0f, 0.0f, 1.0f);
                ValVec3 b;
                Rotate(&b, axes, 1.0f, 0.0f, 0.0f);
                int a1 = ClampByte(196.0f * FAbs(PSVECDotProduct(&d, &a)));
                int a2 = ClampByte(196.0f * FAbs(PSVECDotProduct(&d, &b)));
                u32 c1 = ARGB(a1, light->r, light->g, light->b);
                u32 c2 = ARGB(a2, light->r, light->g, light->b);
                ValVec3 e;
                ValVec3 g;
                ValVec3 f;
                Rotate(&e, axes, 1.0f, 0.0f, 0.0f);
                Rotate(&f, axes, 0.0f, 0.0f, 1.0f);
                Rotate(&g, axes, 0.0f, 1.0f, 0.0f);
                DrawCarLightQuad(&position, &e, &g, (light->w + k * light->w) / 2.0f, (light->h + k * light->w) / 2.0f,
                                 c1, light->type);
                DrawCarLightQuad(&position, &f, &g, (light->w + k * light->w) / 2.0f, (light->h + k * light->w) / 2.0f,
                                 c2, light->type);
            }
        }
    }
    EndTexturedDraw();
    // Second pass: draw a camera-facing glow billboard over each visible light.
    BeginTexturedDrawWorld(gCarGlowTexture);
    for (i = 0; i < GetEfxCarCount(); i++) {
        light_set = &gCarLightSets[i];
        EfxCar* car = GetEfxCar(i);
        if (GetSquaredDistanceToCamera(&car->m.pos) * GetViewAspectScale(-1) > maxDist || (car->flags & 8)) {
            continue;
        }
        const Mat3* axes = &car->m.rot;
        for (int j = 0; j < light_set->count; j++) {
            CarLight* light = &light_set->lights[j];
            ValVec3 position;
            MulVecM(&position, &light->frame->pos, axes);
            AddVec3(&position, position, car->m.pos);
            ValVec3 d;
            const ValVec3& eye = cam->pos;
            SubtractVec3(&d, position, eye);
            if (GetVec3SquaredLength(d) > 0.1f) {
                PSVECNormalize(&d, &d);
                ValVec3 worldDir;
                MulVecM(&worldDir, &light->dir, axes);
                f32 t = PSVECDotProduct(&d, &worldDir);
                t = Clamp(t, 0.0f, 1.0f);
                f32 k = 1.0f - t;
                DrawCarLightQuad(&position, &right, &up, (light->w + k * light->w) / 2.0f,
                                 (light->h + k * light->h) / 2.0f,
                                 ARGB(0x80, light->r, light->g, light->b), -1);
            }
        }
    }
    EndTexturedDraw();
}

// Appends a light to s, storing color as its red, green and blue bytes (AddCarEfxLight calls it).
void AddCarLight(LightSet* s, const ValMatrix* frame, const ValVec3* dir, f32 w, f32 h, u32 color, s32 type) {
    CarLight* light = &s->lights[s->count];
    light->frame = frame;
    light->dir = *dir;
    light->h = h;
    light->w = w;
    light->r = color >> 16;
    light->g = color >> 8;
    light->b = color;
    light->type = type;
    s->count++;
}

// At night or with precip 1, InitializeCarLights tries each light name. Only a matching joint adds a light to s.
// An effect node can override the colour, size and light_type.
void AddCarEfxLight(LightSet* s, EfxInfo* model, const char* name, ValVec3 color, int unused, ValVec3 dir, f32 rad) {
    ValMatrix* frame;
    const RVec3 def(color);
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
        AddCarLight(s, frame, &dir, w, h, packed_color, type);
    }
}
