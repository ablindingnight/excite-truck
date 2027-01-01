// Unused: physics debug drawings would appear in the current view. Physics never requests them.
// The game starts listening for drawing requests when physics starts and stops listening when physics shuts down.
// A request would draw an arrow, box, sphere, label, camera-facing triangle or set of axes.
// Talks to: physics, event, dbgdraw, mrender, dashhelper.
#include "game/event.h"
#include <string.h>
#include "game/common.h"
#include "game/pgfx.h"
#include "game/dbgdraw.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/dashhelper.h"
#include "game/mrender.h"
#include "game/physmsg.h"


struct PGfxEvent {
    // Debug draw: 0 arrow, 1 box, 2 sphere, 3 text, 4 triangle, 5 axes. Nothing queues these.
    u8 type;      // offset 0x0
    u8 pad1[3];
    ValVec3 pos;  // offset 0x4
    union {
        struct {
            ValVec3 to;  // offset 0x10
            f32 size;    // offset 0x1C
            s32 color;   // offset 0x20
            // The box's second colour (color is its first).
            s32 extra;   // offset 0x24
        } a;
        struct {
            f32 size;   // offset 0x10
            s32 color;  // offset 0x14
        } b;
        char text[0x24];  // offset 0x10
    };
};


// Type 5 carries a complete frame followed by the axis length.
struct PGfxAxisEvent {
    u8 type;
    ValMatrix frame;  // offset 0x4
    f32 axis_length;  // offset 0x34
};

// Unused: a drawing request would select an arrow (0), box (1), sphere (2), label (3),
// camera-facing triangle (4) or set of axes (5). Any other choice would stop the game.
// A label would appear only if the point it marks fell inside the current view and between the camera's
// near and far limits. Even for a hidden label the game would return the drawing request's length in bytes,
// excluding the byte that identifies the request as a physics drawing.
int pgfx_handler(const void* event_data) {
    const PGfxEvent* ev = (const PGfxEvent*)event_data;
    switch (ev->type) {
    case 0:
        DrawDebugArrow(&ev->pos, &ev->a.to, ev->a.size, ev->a.color);
        return 0x24;
    case 1:
        DrawDebugBox(&ev->pos, &ev->a.to, ev->a.size, ev->a.color, ev->a.extra);
        return 0x28;
    case 2:
        DrawDebugSphere(&ev->pos, ev->b.size, ev->b.color);
        return 0x18;
    case 3: {
        ValVec3 p;
        TransformWorldToScreen(&ev->pos, &p);
        if (IsScreenPointVisible(&p, 0.0f)) {
            DrawTextWithBackground(p.x, p.y, ev->text);
        }
        return strlen(ev->text) + 0x11;
    }
    case 4:
        DrawCameraFacingTriangle(&ev->pos, ev->b.size, ev->b.color);
        return 0x18;
    case 5: {
        const PGfxAxisEvent* axis = (const PGfxAxisEvent*)ev;
        DrawAxisIndicator(&axis->frame, axis->axis_length, 0.1f);
        return 0x38;
    }
    default:
        GamePanic("pgfx_handler: Unrecognized event type %d", ev->type);
        return 0;
    }
}

// Registers pgfx_handler for queued events whose leading type byte is 3 (the payload has its own pgfx type).
void InstallPgfxHandler(void) { RegisterEventHandler(pgfx_handler, kPhysMsgPgfx); }

// Removes the physics graphics handler at shutdown. A missing handler triggers a panic.
void UninstallPgfxHandler(void) { EventUnInstallHandler(pgfx_handler); }
