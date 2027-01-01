// Unused: drifting, spinning pictures behind the menus ("gBack"). Only the startup step runs: app startup
// checks that the background list is empty and clears the saved texture name.
// 1. Unused: app shutdown would count the entries. The main menu loops instead of returning to shutdown.
//    Leaving the menus to race and coming back does not repeat either background check.
// 2. Unused: BackWidget would create a background on opening. No US layout uses that widget (kind 34).
// 3. Each draw would spin and drift the picture using menu frame time. The menu could change its opacity
//    without changing its colours. Closing the background would save its position, angle and motion, release
//    the texture and remove the entry. Reopening a background would restore that state only if the texture name
//    exactly matched the last one saved, including case. Menu drawing setup clears the saved name.
// Talks to: uidraw, uiapi, widgets, res, texture, random, mrender.
#include "game/mem.h"
#include <string.h>
#include "game/valmatrix_mul.h"
#include "game/common.h"
#include "game/mrender.h"
#include "game/uicontext.h"
#include "game/uiapi.h"
#include "game/random.h"
#include "game/res.h"
#include "game/uidraw.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/uivertex.h"
#include "game/vec3_inl.h"
#include "game/gback.h"




struct Background {
    // Unused: position and turn of the quad in camera space; spin and drift move it.
    ValMatrix mtx;         // offset 0x0
    // Unused: texture id; -1 when the texture was not found.
    s32 tex;          // offset 0x30
    // Unused: set to 0xFF000000, saved and restored, never drawn with (tint is).
    u32 color;        // offset 0x34
    // Unused: colour of the quad (-1 is white), faded by the top UI alpha.
    s32 tint;         // offset 0x38
    // Unused: texture name; FindBackgroundNodeByName and the saved state match on it.
    char name[0x40];  // offset 0x3C
    // Unused: depth of the quad; 30 from its only caller.
    f32 dist;         // offset 0x7C
    // Unused: times the texture repeats across the quad; 0 when the texture is missing.
    s32 texScale;     // offset 0x80
    // Unused: half width and half height of the quad, always 720 and 480.
    s32 width;        // offset 0x84
    s32 height;       // offset 0x88
    // Unused: turn about z per second.
    f32 spin;         // offset 0x8C
    // Never set or used, only saved and restored.
    f32 reserved90;
    // Unused: drift speed in x and y, per second.
    f32 vx;           // offset 0x94
    f32 vy;           // offset 0x98
    // Unused: nonzero: the quad turns and its spin wanders (1 from its only caller).
    u8 spins;         // offset 0x9C
    // Unused: nonzero: the quad drifts and its speed wanders (1 from its only caller).
    u8 drifts;        // offset 0x9D
    f32 driftLimit;   // offset 0xA0: turns the drift back beyond this
    // Unused: largest random change of spin per update.
    f32 spinJitter;   // offset 0xA4
    // Unused: spin stays within +-spinMax.
    f32 spinMax;      // offset 0xA8
    // Unused: largest random change of vx and vy per update, and the push back past driftLimit.
    f32 driftJitter;  // offset 0xAC
    // Unused: vx and vy stay within +-driftMax.
    f32 driftMax;     // offset 0xB0
};

struct BackNode {
    Background* bg;   // offset 0x0
    // Unused: 1, then 0 when removed; never read.
    s32 refs;         // offset 0x4
    BackNode* next;   // offset 0x8
};

BackNode* gBackgroundTrackerList;     // the backgrounds
Background gSavedBackground;    // the state of the last freed background

int CountBackNodes(void);
void InitializeBackgroundMatrix(Background* bg);

// Calls GamePanic if the background tracker list is already set. Otherwise clears the saved background name.
void InitializeBackgroundSystem(void) {
    if (gBackgroundTrackerList) {
        GamePanic("gBack system started twice.  Next time just call gBackBegin once.");
    }
    strcpy(gSavedBackground.name, "");
}

// Unused: app shutdown would find an empty list. With entries, the loop would free the first one,
// read its next pointer after deletion and stop.
void DeallocateBackgrounds(void) {
    if (CountBackNodes()) {
        DebugPrint("gBack: Some backgrounds still set, deallocating now:");
        BackNode* t = gBackgroundTrackerList;
        BackNode* n = t;
        while (t) {
            FreeBackground(n->bg);
            n = n->next;
            t = 0;
            gBackgroundTrackerList = n;
        }
    }
}

// Unused: finds the first tracked background by name, ignoring case.
// CreateBackgroundWithTexture discards the result.
BackNode* FindBackgroundNodeByName(const char* name) {
    for (BackNode* n = gBackgroundTrackerList; n; n = n->next) {
        if (!strcasecmp(n->bg->name, name)) {
            return n;
        }
    }
    return 0;
}

// Unused: adds the background to the end of the tracker list with 1 reference (NULL does nothing).
void InitializeBackgroundTracker(Background* bg) {
    if (bg) {
        BackNode* n = gBackgroundTrackerList;
        if (!n) {
            gBackgroundTrackerList = new ("gBack tracker") BackNode;
            gBackgroundTrackerList->bg = bg;
            gBackgroundTrackerList->refs = 1;
            gBackgroundTrackerList->next = 0;
            return;
        }
        while (n->next) {
            n = n->next;
        }
        BackNode* new_node = new ("gBack tracker") BackNode;
        n->next = new_node;
        new_node->bg = bg;
        new_node->refs = 1;
        new_node->next = 0;
    }
}

// Unused: remembers bg's state.
void SaveBackgroundState(Background* bg) {
    gSavedBackground.mtx = bg->mtx;
    gSavedBackground.tex = -1;
    gSavedBackground.color = bg->color;
    gSavedBackground.tint = bg->tint;
    strcpy(gSavedBackground.name, bg->name);
    gSavedBackground.dist = bg->dist;
    gSavedBackground.texScale = bg->texScale;
    gSavedBackground.width = bg->width;
    gSavedBackground.height = bg->height;
    gSavedBackground.spin = bg->spin;
    gSavedBackground.reserved90 = bg->reserved90;
    gSavedBackground.vx = bg->vx;
    gSavedBackground.vy = bg->vy;
    gSavedBackground.spins = bg->spins;
    gSavedBackground.drifts = bg->drifts;
    gSavedBackground.driftLimit = bg->driftLimit;
    gSavedBackground.spinJitter = bg->spinJitter;
    gSavedBackground.spinMax = bg->spinMax;
    gSavedBackground.driftJitter = bg->driftJitter;
    gSavedBackground.driftMax = bg->driftMax;
}

// Unused: restores the remembered state into bg.
void RestoreBackgroundState(Background* bg) {
    const Background* saved = &gSavedBackground;
    bg->mtx = saved->mtx;
    bg->color = saved->color;
    bg->tint = saved->tint;
    bg->dist = saved->dist;
    bg->texScale = saved->texScale;
    bg->width = saved->width;
    bg->height = saved->height;
    bg->spin = saved->spin;
    bg->reserved90 = saved->reserved90;
    bg->vx = saved->vx;
    bg->vy = saved->vy;
    bg->spins = saved->spins;
    bg->drifts = saved->drifts;
    bg->driftLimit = saved->driftLimit;
    bg->spinJitter = saved->spinJitter;
    bg->spinMax = saved->spinMax;
    bg->driftJitter = saved->driftJitter;
    bg->driftMax = saved->driftMax;
}

// Unused: a null name returns no background. Otherwise make a new entry even if a tracked name matches.
// A missing texture gets handle -1. An exact match with the saved name restores the pose, motion and
// texture scale while keeping the new handle. Fresh settings use 720 and 480 as half-width and half-height.
Background* CreateBackgroundWithTexture(const char* tex, u8 spins, u8 drifts, s32 texScale, f32 dist) {
    if (!tex) {
        return 0;
    }
    FindBackgroundNodeByName(tex);
    Background* bg = new ("gBack") Background;
    if (ResourceExists(tex)) {
        bg->tex = LoadTextureByName(tex, 0);
        bg->texScale = texScale;
    } else {
        bg->tex = -1;
        DebugPrint("gBack: Texture %s not found for background.", tex);
        bg->texScale = 0;
    }
    strcpy(bg->name, tex);
    if (strcmp(tex, gSavedBackground.name)) {
        InitializeBackgroundMatrix(bg);
        bg->drifts = drifts;
        bg->spins = spins;
        bg->driftLimit = 30.0f;
        bg->dist = dist;
        bg->driftJitter = 0.18f;
        bg->driftMax = 4.5f;
        bg->spinJitter = 0.0015f;
        bg->spinMax = 0.035f;
        bg->width = 720;
        bg->height = 480;
    } else {
        RestoreBackgroundState(bg);
    }
    InitializeBackgroundTracker(bg);
    return bg;
}

// Unused: takes the background's node out of the tracker list and deletes it.
void RemoveBackgroundNode(Background* bg) {
    BackNode* prev = 0;
    BackNode* n = gBackgroundTrackerList;
    // Original game bug: n->bg is read before n is tested, so the panic below cannot be reached.
    while (n->bg != bg) {
        if (!n) {
            GamePanic("Asked to forget background %s that I don't remeber.", bg->name);
        }
        prev = n;
        n = n->next;
    }
    if (!prev) {
        gBackgroundTrackerList = n->next;
    } else {
        prev->next = n->next;
    }
    n->refs = 0;
    n->next = 0;
    n->bg = 0;
    delete n;
}

// Unused: saves the background's state, forgets its texture, takes it out of the tracker list and deletes it.
void FreeBackground(Background* bg) {
    SaveBackgroundState(bg);
    gxForgetTexture(bg->tex);
    RemoveBackgroundNode(bg);
    delete bg;
}

// Unused: m in camera space.
void TransformCameraSpaceMatrix(ValMatrix* out, ValMatrix m) {
    MulRigidMtx(out, m, &GetTopUIContext()->xf);
}


// Unused: draws bg as a textured, tinted quad at depth dist, placed by its mtx in camera space (BackWidget::Draw).
void DrawBackgroundLayer(Background* bg) {
    f32 scale = bg->texScale;
    f32 dist = bg->dist;
    u32 color = ApplyTopUIAlpha(bg->tint);
    f32 w = bg->width;
    f32 h = bg->height;
    TVtx verts[4] ALIGN(16);
    verts[0] = CreateUIVertex(color, -w, h, dist, 0.0f, 0.0f);
    verts[1] = CreateUIVertex(color, w, h, dist, scale, 0.0f);
    verts[2] = CreateUIVertex(color, -w, -h, dist, 0.0f, scale);
    verts[3] = CreateUIVertex(color, w, -h, dist, scale, scale);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    ValMatrix camera_matrix;
    TransformCameraSpaceMatrix(&camera_matrix, bg->mtx);
    BeginTexturedDrawWithMatrix(bg->tex, &camera_matrix);
    mrDrawIndexedColorTriangles(verts, 4, idx, 6);
    EndTexturedDraw();
}

// Unused: returns jitter in steps of 0.0000001 from random stream 2, including both scaled endpoints.
static inline f32 Jitter(f32 amount) {
    f32 scale = 10000000.0f;
    int n = amount * scale;
    return RandomIntInRange(2, -n, n + 1) / scale;
}

// Unused: random-walks a spinning background's spin within +-spinMax and a drifting one's vx/vy within
// +-driftMax, pushed back while its position is past +-driftLimit.
void UpdateBackgroundMotion(Background* bg) {
    if (bg->spins) {
        bg->spin += Jitter(bg->spinJitter);
        if (bg->spin > bg->spinMax) {
            bg->spin = bg->spinMax;
        } else if (bg->spin < -bg->spinMax) {
            bg->spin = -bg->spinMax;
        }
    }
    if (bg->drifts) {
        if (bg->mtx.pos.x > bg->driftLimit) {
            bg->vx -= bg->driftJitter;
        } else if (bg->mtx.pos.x < -bg->driftLimit) {
            bg->vx += bg->driftJitter;
        }
        if (bg->mtx.pos.y > bg->driftLimit) {
            bg->vy -= bg->driftJitter;
        } else if (bg->mtx.pos.y < -bg->driftLimit) {
            bg->vy += bg->driftJitter;
        }
        bg->vx += Jitter(bg->driftJitter);
        if (bg->vx > bg->driftMax) {
            bg->vx = bg->driftMax;
        } else if (bg->vx < -bg->driftMax) {
            bg->vx = -bg->driftMax;
        }
        bg->vy += Jitter(bg->driftJitter);
        if (bg->vy > bg->driftMax) {
            bg->vy = bg->driftMax;
        } else if (bg->vy < -bg->driftMax) {
            bg->vy = -bg->driftMax;
        }
    }
}

// Unused: moves bg by dt: turns it about z by spin * dt when it spins, moves it by (vx, vy) * dt when it drifts,
// then re-orthonormalises its rotation.
void UpdateBackgroundMatrix(Background* bg, f32 dt) {
    ValVec3 turn;
    turn.x = 0.0f;
    turn.y = 0.0f;
    turn.z = bg->spin * dt;
    if (bg->spins) {
        TurnOuter(&bg->mtx.rot, turn);
    }
    ValVec3 drift;
    drift.x = bg->vx * dt;
    drift.y = bg->vy * dt;
    drift.z = 0.0f;
    if (bg->drifts) {
        AddVec3(&bg->mtx.pos, bg->mtx.pos, drift);
    }
    // Make the turned rows square and one long again.
    ValVec3 z;
    ValVec3 y;
    ValVec3 x;
    x.Set(bg->mtx.rot.x.x, bg->mtx.rot.x.y, bg->mtx.rot.x.z);
    z.Set(bg->mtx.rot.z.x, bg->mtx.rot.z.y, bg->mtx.rot.z.z);
    PSVECCrossProduct(&z, &x, &y);
    PSVECNormalize(&x, &x);
    PSVECNormalize(&y, &y);
    PSVECCrossProduct(&x, &y, &z);
    bg->mtx.rot.x = x;
    bg->mtx.rot.y = y;
    bg->mtx.rot.z = z;
}

// Unused: CreateBackgroundWithTexture would reset the transform, colour, tint and motion
// when the name differs from the saved background.
void InitializeBackgroundMatrix(Background* bg) {
    bg->mtx.Identity();
    bg->color = 0xFF000000;
    bg->tint = -1;
    bg->spin = 0.0f;
    bg->vx = 0.0f;
    bg->vy = 0.0f;
}

// Unused: updates motion, applies enabled spin and drift using UI frame time, then orthonormalizes the axes.
void UpdateBackgroundWidgets(Background* bg) {
    UpdateBackgroundMotion(bg);
    UpdateBackgroundMatrix(bg, GetUIFrameTime());
}

// Unused: count the tracked backgrounds for app shutdown.
int CountBackNodes(void) {
    int n = 0;
    for (BackNode* p = gBackgroundTrackerList; p; p = p->next) {
        n++;
    }
    return n;
}
