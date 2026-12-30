// Radar: draws the HUD radar - the background art, then a blip for each racing car (its own as the focus
// blip), positioned by its offset from the camera rotated into the camera's heading, scaled and faded by
// distance.
// Used by the crush mode. Talks to: mrender, ovlayout, phystask, world, crushmaster.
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









// Stripped by the linker.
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

// Draws the crush mode radar for car self: radar_bg_art, then inside radar_rect a blip for each racing car (focus_blip
// for self, other_blip for the rest) placed around self's camera heading, pulled in to range, pointing along the car's
// heading, and smaller and fainter farther off.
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
