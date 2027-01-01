// The Crush radar shows where trucks are relative to the camera and which way they face.
// The Crush display shows the radar while time remains and the truck the camera follows is still
// active. The same rules apply when a replay shows the Crush display. No shipped event requires
// the player to hold A for the radar.
// The background appears first. Blips appear only after the green flag and only if the camera
// has a horizontal heading. Each active truck gets a blip. The truck the camera follows has its own symbol.
// The camera is at the centre and forward is at the top. For a truck farther than 140 metres away,
// the game plots a point 140 metres along the line from camera to truck. A difference in height
// can therefore pull the blip inward.
// From 98 to 280 metres blips shrink to 60 percent size. From 280 to 840 metres they fade
// to 30 percent opacity. Both changes use the original distance from camera to truck, including height.
// Talks to: crushmaster, amaster, phystask, world, ovlayout, mrender.
#include "game/amaster.h"
#include "game/common.h"
#include "game/radar.h"
#include "game/layoutart.h"
#include "game/world.h"
#include "game/ovlayout.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/red2.h"
#include "game/carbody.h"
#include "game/textelem.h"
#include "game/ilayout.h"
#include "game/v2.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/nearzero.h"
#include <math.h>
#include "game/cartypes.h"
#include "game/vecmul.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"









// Unused: would limit a value to the range from zero to one.
f32 RadarClampStub(f32 t) { return Clamp(t, 0.0f, 1.0f); }

// A point around the camera (within range) to its place in the radar rectangle lo..hi; z runs up the screen.
static inline void RadarScreenPos(V2& out, const ValVec3& p, f32 range, const V2& lo, const V2& hi) {
    out.x = LerpRange(-range, range, lo.x, hi.x, p.x);
    out.y = LerpRange(range, -range, lo.y, hi.y, p.z);
}

// Adds one blip to the open strip draw: the "focus_blip" (focus set) or "other_blip" art as a quad centred on pos, its
// height along dir and its width across it, both times scale, white at the given alpha.
void DrawRadarBlip(ILayout* layout, V2* pos, V2* dir, int focus, f32 scale, f32 alpha) {
    ArtElem* art = layout->FindArt(focus ? "focus_blip" : "other_blip");
    f32 h = scale * art->h / 2;
    f32 w = scale * art->w / 2;
    V2 fwd;
    V2 side;
    fwd.x = dir->x * h;
    fwd.y = dir->y * h;
    side.x = dir->y * w;
    side.y = -(dir->x * w);
    if (art) {
        f32 x;
        f32 y;
        u32 color = AlphaRGB(alpha, 0xFFFFFF);
        LayoutToScreenPos(&x, &y, fwd.x + (pos->x - side.x), fwd.y + (pos->y - side.y), 0);
        AddStripDrawVertex(x, y, 0.0f, art->u0, art->v0, color, 0);
        LayoutToScreenPos(&x, &y, fwd.x + (pos->x + side.x), fwd.y + (pos->y + side.y), 0);
        AddStripDrawVertex(x, y, 0.0f, art->u1, art->v0, color, 0);
        LayoutToScreenPos(&x, &y, pos->x - side.x - fwd.x, pos->y - side.y - fwd.y, 0);
        AddStripDrawVertex(x, y, 0.0f, art->u0, art->v1, color, 1);
        LayoutToScreenPos(&x, &y, pos->x + side.x - fwd.x, pos->y + side.y - fwd.y, 0);
        AddStripDrawVertex(x, y, 0.0f, art->u1, art->v1, color, 1);
    }
}

// Returns the low two flag bits for a player car and zero for any other car.
int GetCarPlayerIndex(CarBody* car) {
    if (car->def.type == kCarPlayer) {
        return car->def.flags & 3;
    }
    return 0;
}

// Draw the Crush radar background. After the green flag, mark trucks still racing and highlight
// the truck the camera follows. Use the camera's horizontal heading for the map and each truck's
// heading for its blip. A camera pointing straight up or down leaves just the background.
// Use the full distance for size and opacity before limiting blip positions to radar range.
void DrawRadar(ILayout* layout, s32 tex, int self, f32 range) {
    ValMatrix m;
    ValVec3 v;
    ValVec3 p;
    ArtElem* bg;
    ValMatrix* cam;
    int i;
    CarBody* car;
    f32 len;
    f32 dist;
    f32 scale;
    f32 alpha;
    DrawArtElem(layout->FindArt("radar_bg_art"), -1, tex);
    bg = layout->FindArt("radar_rect");
    V2 origin = bg->pos;
    V2 corner;
    V2C h;
    V2C d;
    V2 screen;
    V2C size(bg->w, bg->h);
    AddVector2D(&corner, &origin, &size);
    // Build a horizontal camera basis in XZ for projecting car positions onto the radar.
    cam = GetViewCamera(GetCarPlayerIndex(GetRaceCarRec(self)));
    if (FAbs(cam->rot.z.x) <= FLT_EPSILON && FAbs(cam->rot.z.z) <= FLT_EPSILON) {
        return;
    }    h.SetXZ(cam->rot.z);

    len = 1.0f / (f32)sqrt(Len2(h.x, h.y));
    h.x *= len;
    h.y *= len;
    m.rot.z.y = 0.0f;
    m.rot.x.y = 0.0f;
    m.rot.z.x = h.x;
    m.rot.z.z = h.y;
    Perpendicular(&h);
    m.rot.x.x = h.x;
    m.rot.x.z = h.y;
    m.rot.y.x = 0.0f;
    m.rot.y.y = 1.0f;
    m.rot.y.z = 0.0f;
    m.pos = cam->pos;
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(0x20)) {
        // Project each racing car into radar space, clamping distant blips to the radar radius.
        for (i = gCarBodyCount - 1; i >= 0; i--) {
            car = GetRaceCarRec(i);
            if (!IsCarRacing(i)) {
                continue;
            }
            MulVecT(&v, &car->mtx.rot.z, &m.rot);
            d.SetXZ(v);
            d.y *= -1.0f;
            len = sqrt(Len2(d.x, d.y));
            if (0.01f > len) {
                len = 0.01f;
            }
            len = 1.0f / len;
            ScaleVector2f(&d, &d, len);
            InverseTransformPoint(&p, car->mtx.pos, &m);
            dist = PSVECMag(&p);
            scale = LerpRange(0.7f * range, 2.0f * range, 1.0f, 0.6f, dist);
            alpha = LerpRange(2.0f * range, 6.0f * range, 1.0f, 0.3f, dist);
            if (dist > range) {
                f32 mag = PSVECMag(&p);
                if (!(FAbs(mag) <= FLT_EPSILON)) {
                    f32 k = range / mag;
                    ScaleVector(&p, p, k);
                }
            }
            RadarScreenPos(screen, p, range, origin, corner);
            DrawRadarBlip(layout, &screen, &d, i == self, scale, alpha);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}
