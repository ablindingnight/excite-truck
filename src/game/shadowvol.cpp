// Truck and wheel shadows. After drawing the terrain, each view asks registered models to mark where to darken.
// Versus runs this pass for both views. A truck needs a shadow model for its distance from the camera.
// If the camera hides its target's shadow, the truck also skips the shadows for its attached wheels.
// Loose wheels register separately. They need a live pose, a suitable model and ground below the wheel.
// The first 64 registrations fit. A world reset keeps the list, and effects shutdown clears it.
// The game also reserves 128 slots for fixed scenery shadows. They stay empty because the course
// object descriptions supply no shadow models for them.
// Talks to: groundvis, carmodel, wheelmod, mrender, model, efxman, world.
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
    // Unused: a mask of the shadow model's groups to draw.
    u32 groupMask;   // offset 0x4
    ValMatrix mtx;   // offset 0x8
    // Unused: the shadow length ("extend_dist"), shortened past cutoffDist.
    f32 extendDist;  // offset 0x38
    // Unused: "cutoff_dist": past this camera distance the length shrinks to 0 over 5 units.
    f32 cutoffDist;  // offset 0x3C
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
void StoreStaticShadow(const char* model, const ValMatrix* mtx, u32 groupMask, f32 extendDist, f32 cutoffDist);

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

// Match the course's mirror setting, visit the empty scenery list, then ask each caster to mark its shadow.
// EndShadowAlphaDraw blends the shadow color over those marks. The failure message never runs because
// BeginShadowAlphaPass always succeeds.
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

// Unused: no shipped object description has a "shadow" node, so the StaticOb constructor never calls this. Would
// add a static shadow (model, transform, group mask, extend and cutoff distances) while fewer than 128 are stored.
void AddStaticShadow(const char* model, const ValMatrix* mtx, u32 groupMask, f32 extendDist, f32 cutoffDist) {
    StoreStaticShadow(model, mtx, groupMask, extendDist, cutoffDist);
}

// Unused: the track graph that could override the shadow color is absent. Shadows keep the default
// black with alpha 80 out of 255 (0x50000000).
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

// The loop runs over an empty list. With entries it would shorten each volume to zero over the five units
// past its cutoff, measuring camera distance with the view's aspect scale.
void DrawStaticShadows(void) {
    ValVec3 camPos = GetCameraMatrix()->pos;
    for (int i = 0; i < gStaticShadowCount; i++) {
        StaticShadow* s = &gStaticShadows[i];
        f32 scale = GetViewAspectScale(-1);
        scale *= scale;
        f32 d2 = PSVECSquareDistance(&camPos, &s->mtx.pos);
        d2 *= scale;
        f32 extendDist;
        if (d2 > Sq(s->cutoffDist)) {
            f32 dist = sqrt(d2);
            extendDist = LerpRange(0.0f, 5.0f, s->extendDist, 0.0f, dist - s->cutoffDist);
        } else {
            extendDist = s->extendDist;
        }
        if (!(FAbs(extendDist) <= FLT_EPSILON)) {
            DrawModelShadowVolume(s->inst, &s->mtx, s->groupMask, extendDist);
        }
    }
}

// Unused: while fewer than 128 are stored, loads model with mrModelLoad and keeps it with a copy of mtx, groupMask,
// extendDist and cutoffDist as the next entry of gStaticShadows; otherwise does nothing.
void StoreStaticShadow(const char* model, const ValMatrix* mtx, u32 groupMask, f32 extendDist, f32 cutoffDist) {
    if (gStaticShadowCount < 128) {
        StaticShadow* s = &gStaticShadows[gStaticShadowCount];
        s->inst = mrModelLoad(model, 0, 0);
        s->groupMask = groupMask;
        s->mtx = *mtx;
        s->extendDist = extendDist;
        s->cutoffDist = cutoffDist;
        gStaticShadowCount++;
    }
}

