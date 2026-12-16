// Primitive-graphics event handler (0x801B64B4-0x801B664C): replays queued debug-draw events (lines, boxes,
// text at a projected point, ...) and returns each event's size. Names are guesses apart from the message.
// The handler is pgfx_handler; the events come from physics. Talks to: event, dbgdraw, mrender, dashhelper.
#include "game/event.h"
#include <string.h>
#include "game/common.h"
#include "game/dbgdraw.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"


struct PGfxEvent {
    u8 type;      // offset 0x0
    u8 pad1[3];
    ValVec3 pos;  // offset 0x4
    union {
        struct {
            ValVec3 to;  // offset 0x10
            f32 size;    // offset 0x1C
            s32 color;   // offset 0x20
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

extern "C" {
void DrawDebugArrow(const ValVec3* p, const ValVec3* q, f32 size, s32 color);
void DrawDebugBox(const ValVec3* p, const ValVec3* q, f32 size, s32 color, s32 extra);
void DrawCameraFacingTriangle(const ValVec3* p, f32 size, s32 color);
void TransformWorldToScreen(const ValVec3* world_point, ValVec3* out);
int IsScreenPointVisible(ValVec3* screen_point, f32 margin);
void DrawTextWithBackground(int x, int y, const char* text);
void RegisterEventHandler(EventHandler handler, u8 type);
void EventUnInstallHandler(EventHandler handler);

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

void InstallPgfxHandler(void) { RegisterEventHandler(pgfx_handler, 3); }

void UninstallPgfxHandler(void) { EventUnInstallHandler(pgfx_handler); }

}  // extern "C"
