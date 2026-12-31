#ifndef GAME_LOGOMOVER_H
#define GAME_LOGOMOVER_H
// Header-only LogoMotion and LogoMover UI control for easing menu groups between screen coordinates.
// Calls UI group helpers from uiapi.cpp; used by evpath.cpp and popwarn.cpp.

#include "game/ease.h"
#include "game/floatops.h"
#include "game/menustate.h"

// A LogoMover's motion state (from 0x18): eases from (fromX, fromY) to (toX, toY).
struct LogoMotion {
    // Sets the reciprocal duration and easing, starts at the end of the motion and resets pending requests.
    LogoMotion(f32 time, s32 easing = 2) {
        rate = 1.0f / time;
        ease = easing;
        t = 1.0f;
        Reset(2);
    }
    // Tests whether motion time has reached one. The only call is gated by hide_when_done, which stays clear.
    bool Done(void) const { return t >= 1.0f; }
    // Clears pending jumps, moves and hiding, keeping t, and requests show, which Update applies only if n is not 0.
    void Reset(s32 n) {
        active = 0;
        jumpOn = 0;
        moveOn = 0;
        lastVis = n;
        vis = 0;
        hide_when_done = 0;
    }

    // Set by Enter and cleared by Exit and resets; nothing tests it.
    u8 active;     // offset 0x18
    s32 idx;       // offset 0x1C: this item's index in the menu
    // Zero requests show, nonzero requests hide. Update changes group visibility only when vis differs from lastVis.
    s32 vis;       // offset 0x20
    // Visibility last applied: Reset sets n (2 from the constructor, so the first Update shows); Update copies vis.
    s32 lastVis;   // offset 0x24
    // Ease start x: a jump sets it to jumpX, a move to the current x; Update lerps from it to toX.
    s32 fromX;     // offset 0x28
    // Ease start y: a jump sets it to jumpY, a move to the current y; Update lerps from it to toY.
    s32 fromY;     // offset 0x2C
    // Ease end x: the jump or move target; Update lerps to it, so after a jump the group stays at jumpX.
    s32 toX;       // offset 0x30
    // Ease end y: the jump or move target; Update lerps to it, so after a jump the group stays at jumpY.
    s32 toY;       // offset 0x34
    // 1 / duration, per s (4 for the cup bars, 5 for the event bars); Update adds rate x frame time to t.
    f32 rate;      // offset 0x38
    // Motion progress, done at 1 or more (1 at first); a move sets 0, a jump 1.1; Update adds rate x frame time.
    f32 t;         // offset 0x3C
    s32 ease;      // offset 0x40: 1 = quadratic, 2 = smooth, else linear
    // Always 0: only ever cleared (Reset, MoveTo, the destructor), so Update never hides the group at the end.
    bool hide_when_done;        // offset 0x44
    // Jump target x (JumpTo: the cup and event bars, the thank-you logo); Update puts the group there at once.
    s32 jumpX;     // offset 0x48
    // Jump target y (JumpTo); Update puts the group there at once.
    s32 jumpY;     // offset 0x4C
    // Jump pending: JumpTo sets it; Update puts the group at jumpX, jumpY at once, then clears it.
    u8 jumpOn;     // offset 0x50
    // Move target x from MoveTo (only the unused E3 thank-you screen calls it); Update eases toward it.
    s32 moveX;     // offset 0x54
    // Move target y from MoveTo (only the unused E3 thank-you screen); Update eases toward it.
    s32 moveY;     // offset 0x58
    // Move pending: only MoveTo (the unused E3 thank-you screen) sets it; Update then eases from the current spot.
    u8 moveOn;     // offset 0x5C
};

void UIHideGroup(s32 group);
void UIShowGroup(s32 group);
void UIMoveGroup(s32 group, s32 dx, s32 dy);
f32 GetUIFrameTime(void);

// A menu widget that eases into place over `time` seconds (0x60 bytes): the thank-you screen's logo
// (popwarn.cpp), the event path's cup markers (evpath.cpp).
class LogoMover : public UICustomControl {
public:
    // Starts with motion complete and inactive, using the supplied duration and smooth easing by default.
    LogoMover(f32 time, s32 easing = 2) : m(time, easing) {}
    // Resets the motion state: the same stores as LogoMotion::Reset(1).
    virtual ~LogoMover(void) {
        m.active = 0;
        m.jumpOn = 0;
        m.moveOn = 0;
        m.lastVis = 1;
        m.vis = 0;
        m.hide_when_done = 0;
    }
    // Queues a jump to the given x and y for the group update.
    void JumpTo(s32 px, s32 py) {
        m.jumpOn = 1;
        m.jumpX = px;
        m.jumpY = py;
    }
    // Queues a move and clears the hide flag. Only the unused E3 thank-you screen calls this method.
    void MoveTo(s32 px, s32 py) {
        m.moveOn = 1;
        m.moveX = px;
        m.moveY = py;
        m.hide_when_done = 0;
    }
    s32 GetX(void) const { return x; }
    s32 GetY(void) const { return y; }
    // Sets the unused active flag and saves the widget's group index. GetGroup panics unless one bit is set.
    virtual void Enter(void) {
        m.active = 1;
        m.idx = GetGroup();
    }
    // Clears only the active flag on exit, leaving queued jumps, moves and visibility requests intact.
    virtual void Exit(void) { m.active = 0; }
    // One frame of motion: shows/hides the menu item, applies a pending jump or move, eases toward the target.
    virtual void Update(void) {
        if (m.vis != m.lastVis) {
            if (m.vis == 0) {
                UIShowGroup(m.idx);
            } else {
                UIHideGroup(m.idx);
            }
            m.lastVis = m.vis;
        }
        if (m.jumpOn) {
            m.fromX = m.toX = m.jumpX;
            m.fromY = m.toY = m.jumpY;
            UIMoveGroup(m.idx, m.jumpX - x, m.jumpY - y);
            m.jumpOn = 0;
            m.t = 1.1f;
        }
        if (m.moveOn) {
            m.fromX = x;
            m.fromY = y;
            m.toX = m.moveX;
            m.toY = m.moveY;
            m.t = 0.0f;
            m.moveOn = 0;
        }
        m.t += m.rate * GetUIFrameTime();
        f32 k;
        switch (m.ease) {
        case 1: {
            f32 v = m.t < 1.0f ? m.t : 1.0f;
            k = v * v;
            break;
        }
        case 2: {
            f32 v = m.t < 1.0f ? m.t : 1.0f;
            k = Ease(v);
            break;
        }
        default:
            k = m.t < 1.0f ? m.t : 1.0f;
            break;
        }
        int nx = (int)Lerp((f32)m.fromX, (f32)m.toX, k);
        int ny = (int)Lerp((f32)m.fromY, (f32)m.toY, k);
        UIMoveGroup(m.idx, nx - x, ny - y);
        if (m.hide_when_done && m.Done()) {
            m.hide_when_done = 0;
            m.vis = 1;
        }
    }

    // Pending visibility and motion for the group. Update handles a jump before starting a queued move.
    LogoMotion m;  // offset 0x18
};

#endif
