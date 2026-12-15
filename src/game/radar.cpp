// Radar (0x801390B0-0x8013990C): draws the HUD radar - the background art, then a blip for every other
// car, positioned by its offset from the camera rotated into the camera's heading, scaled and faded by
// distance. Names are guesses apart from the art names.
// Used by the crush mode. Talks to: mrender, ovlayout, phystask, world, crushmaster.
#include "game/common.h"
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

extern "C" {
RaceCarRec* GetRaceCarRec(int i);
int IsCarRacing(int i);
}

extern f32 __float_epsilon[];  // FLT_EPSILON (MSL)
extern s32 gCarBodyCount;    // car count

extern "C" void DrawArtElem(const ArtElem* art, u32 color, s32 tex);






// Stripped by the linker; its constants come first in the pool.
f32 RadarClampStub(f32 t) { return Clamp01(t); }

/* Helper name unproven */
static inline f32 Remap(f32 x, f32 inLo, f32 inHi, f32 outLo, f32 outHi) {
    f32 hi = outHi;
    f32 lo = outLo;
    f32 t = Clamp01((x - inLo) / (inHi - inLo));
    return lo + t * (hi - lo);
}

extern "C" {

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

int GetCarPlayerIndex(RaceCarRec* car) {
    if (car->car_type == kCarPlayer) {
        return car->ident.player_slot_flags & 3;
    }
    return 0;
}

}  // extern "C"

static inline void MulVec(const ValMatrix& m, const V3& src, V3* dst) {
    if (dst == &src) {
        f32 x = Dot3(src.x, m.rot.x.x, src.y, m.rot.x.y, src.z, m.rot.x.z);
        f32 y = Dot3(src.x, m.rot.y.x, src.y, m.rot.y.y, src.z, m.rot.y.z);
        f32 z = Dot3(src.x, m.rot.z.x, src.y, m.rot.z.y, src.z, m.rot.z.z);
        dst->x = x;
        dst->y = y;
        dst->z = z;
    } else {
        dst->x = Dot3(src.x, m.rot.x.x, src.y, m.rot.x.y, src.z, m.rot.x.z);
        dst->y = Dot3(src.x, m.rot.y.x, src.y, m.rot.y.y, src.z, m.rot.y.z);
        dst->z = Dot3(src.x, m.rot.z.x, src.y, m.rot.z.y, src.z, m.rot.z.z);
    }
}

extern "C" {


void DrawRadar(ILayout* layout, s32 tex, int self, f32 range) {
    ValMatrix m;
    V3 v;
    V3 p;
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
    V2 h;
    V2 d;
    V2 screen;
    V2C size(bg->w, bg->h);
    corner.x = origin.x + size.x;
    corner.y = origin.y + size.y;
    cam = GetViewCamera(GetCarPlayerIndex(GetRaceCarRec(self)));
    if (FAbs(cam->rot.z.x) <= __float_epsilon[0] && FAbs(cam->rot.z.z) <= __float_epsilon[0]) {
        return;
    }
    h.x = cam->rot.z.x;
    h.y = cam->rot.z.z;
    len = 1.0f / (f32)sqrt(h.x * h.x + h.y * h.y);
    h.x *= len;
    h.y *= len;
    m.rot.z.y = 0.0f;
    m.rot.x.y = 0.0f;
    m.rot.z.x = h.x;
    m.rot.z.z = h.y;
    {
        f32 t = h.x;
        h.x = h.y;
        h.y = -t;
    }
    m.rot.x.x = h.x;
    m.rot.x.z = h.y;
    m.rot.y.x = 0.0f;
    m.rot.y.y = 1.0f;
    m.rot.y.z = 0.0f;
    m.pos = cam->pos;
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(0x20)) {
        for (i = gCarBodyCount - 1; i >= 0; i--) {
            car = GetRaceCarRec(i);
            if (!IsCarRacing(i)) {
                continue;
            }
            MulVec(m, car->mtx.rot.z, &v);
            d.x = v.x;
            d.y = v.z;
            d.y *= -1.0f;
            len = sqrt(d.x * d.x + d.y * d.y);
            if (0.01f > len) {
                len = 0.01f;
            }
            len = 1.0f / len;
            d.x *= len;
            d.y *= len;
            p.x = car->mtx.pos.x - m.pos.x;
            p.y = car->mtx.pos.y - m.pos.y;
            p.z = car->mtx.pos.z - m.pos.z;
            MulVec(m, p, &p);
            dist = PSVECMag(&p);
            scale = LerpRange(0.7f * range, 2.0f * range, 1.0f, 0.6f, dist);
            alpha = LerpRange(2.0f * range, 6.0f * range, 1.0f, 0.3f, dist);
            if (dist > range) {
                f32 mag = PSVECMag(&p);
                if (!((f32)__fabs(mag) <= __float_epsilon[0])) {
                    f32 k = range / mag;
                    p.x *= k;
                    p.y *= k;
                    p.z *= k;
                }
            }
            screen.x = Remap(p.x, -range, range, origin.x, corner.x);
            screen.y = Remap(p.z, range, -range, origin.y, corner.y);
            DrawRadarBlip(layout, &screen, &d, i == self, scale, alpha);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

}  // extern "C"
