// Shadow volumes: the static shadow list, faded out with distance from the
// camera, and the registered shadow casters drawn each frame.
// Talks to: model, mrender, world.
#include "game/shadowvol.h"
#include "game/mem.h"

struct RaceSetup;
#include "game/common.h"
#include "game/mrender.h"
#include "game/model.h"
#include "game/world.h"
#include "game/animobj.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/sunelev.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>



class StaticShadow {
public:
    // Constructs a static shadow slot without filling it. The draw loop visits entries below the active count.
    StaticShadow(void) {}
    // Unused: the mrModelLoad handle of the shadow model.
    s32 inst;        // offset 0x0
    // Unused: despite the name, a mask of the shadow model's groups to draw.
    u32 color;       // offset 0x4
    ValMatrix mtx;   // offset 0x8
    // Unused: despite the name, the shadow length ("extend_dist"), shortened past radius.
    f32 alpha;       // offset 0x38
    // Unused: "cutoff_dist": past this camera distance the length shrinks to 0 over 5 units.
    f32 radius;      // offset 0x3C
};


int gShadowCasterCount;            // caster count
StaticShadow* gStaticShadows;  // static shadows
int gStaticShadowCount;            // static shadow count
u32 gShadowColor;            // shadow colour
u8 gShadowVolumesFailed;             // failure reported
AnimObj* gShadowCasters[64];

void ClearShadowVolumes(void);
void InitializeStaticShadows(void);
void FreeStaticShadows(void);
void DrawStaticShadows(void);
void DrawShadowCasters(void);
void AddShadowCaster(AnimObj* c);
void StoreStaticShadow(const char* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius);

// Clears the caster count, initializes storage for 128 static shadows and sets the shadow color to 0x50000000.
void InitShadowVolumes(RaceSetup*) {
    ClearShadowVolumes();
    InitializeStaticShadows();
    gShadowColor = 0x50000000;
}

// Frees the static shadows and resets the shadow caster count to zero.
void FreeShadowVolumes(void) {
    FreeStaticShadows();
    gShadowCasterCount = 0;
}

// If BeginShadowAlphaDraw(gShadowColor) succeeds, sets model mirroring from bit 1 of the world race flags, draws the
// static shadows and the shadow casters, then EndShadowAlphaDraw; if not, prints
// "shadow: shadow volumes failed!" once.
void DrawShadowVolumePass(int) {
    if (BeginShadowAlphaDraw(gShadowColor)) {
        SetModelMirrored((GetWorldRaceOpts()->flags >> 1) & 1);
        DrawStaticShadows();
        DrawShadowCasters();
        EndShadowAlphaDraw();
    } else if (!gShadowVolumesFailed) {
        gShadowVolumesFailed = 1;
        DebugPrint("%s", "shadow: shadow volumes failed!");
    }
}

// Empty effects update hook. The shadow pass calls each registered caster to draw its shadow.
void UpdateShadowVolumes(void) {}

// Empty world reset hook. The registered caster count survives this call.
void ResetShadowVolumes(void) {}

// Adds a caster to the shadow draw list if it has fewer than 64 entries. Further registrations are ignored.
void RegisterShadowCaster(AnimObj* caster) { AddShadowCaster(caster); }

// Adds a static shadow with the supplied model, transform, color, alpha and radius if fewer than 128 are stored.
void AddStaticShadow(const char* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius) {
    StoreStaticShadow(model, mtx, color, alpha, radius);
}

// Unused track.grf override. Replaces the shadow pass color with the track value or 0x80000000.
void SetShadowColor(u32 color) { gShadowColor = color; }

// Starts shadow setup with an empty caster list by resetting the count.
void ClearShadowVolumes(void) { gShadowCasterCount = 0; }

// Draws the registered shadow casters (the static shadows are drawn by DrawStaticShadows).
void DrawShadowCasters(void) {
    for (int i = 0; i < gShadowCasterCount; i++) {
        gShadowCasters[i]->DrawShadow();
    }
}

// Appends c to gShadowCasters while gShadowCasterCount is below 64, ignoring further entries.
void AddShadowCaster(AnimObj* c) {
    if (gShadowCasterCount < 64) {
        gShadowCasters[gShadowCasterCount] = c;
        gShadowCasterCount++;
    }
}

// Allocates space for 128 static shadows and starts the count at zero.
void InitializeStaticShadows(void) {
    gStaticShadows = new ("static shadows") StaticShadow[128];
    gStaticShadowCount = 0;
}

// Frees the static shadows: unloads each one's model, then the list.
void FreeStaticShadows(void) {
    for (int i = 0; i < gStaticShadowCount; i++) {
        mrModelUnload(gStaticShadows[i].inst);
    }
    delete[] gStaticShadows;
    gStaticShadows = NULL;
    gStaticShadowCount = 0;
}

// Draws each static shadow volume: its alpha is its own within its radius of the camera (distance scaled by the view
// aspect) and fades to 0 over the next 5; nothing is drawn at 0.
void DrawStaticShadows(void) {
    ValVec3 camPos = GetCameraMatrix()->pos;
    for (int i = 0; i < gStaticShadowCount; i++) {
        StaticShadow* s = &gStaticShadows[i];
        f32 scale = GetViewAspectScale(-1);
        scale *= scale;
        f32 d2 = PSVECSquareDistance(&camPos, &s->mtx.pos);
        d2 *= scale;
        f32 alpha;
        if (d2 > Sq(s->radius)) {
            f32 dist = sqrt(d2);
            alpha = LerpRange(0.0f, 5.0f, s->alpha, 0.0f, dist - s->radius);
        } else {
            alpha = s->alpha;
        }
        if (!(FAbs(alpha) <= FLT_EPSILON)) {
            DrawModelShadowVolume(s->inst, &s->mtx, s->color, alpha);
        }
    }
}

// While fewer than 128 are stored, loads model with mrModelLoad and keeps it with a copy of mtx, color, alpha and
// radius as the next entry of gStaticShadows; otherwise does nothing.
void StoreStaticShadow(const char* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius) {
    if (gStaticShadowCount < 128) {
        StaticShadow* s = &gStaticShadows[gStaticShadowCount];
        s->inst = mrModelLoad(model, 0, 0);
        s->color = color;
        s->mtx = *mtx;
        s->alpha = alpha;
        s->radius = radius;
        gStaticShadowCount++;
    }
}

