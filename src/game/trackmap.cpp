// The round map on the racing display. Each player gets a separate map. Every playable course has trackmap.val.
// Unused: without that file, only the first player's display would show a progress bar instead.
// 1. At setup draw the racing lines from above into a 256 by 256 pixel texture. Draw all lines
//    with the first line texture, then again with the second, preserving the first pass's opacity.
//    Reuse the result as the truck moves. OnTrackMapFrame runs but does nothing.
// 2. Center the disc on the viewed truck. Turn it with the camera and flip the horizontal axis in Mirror Mode.
//    The radius grows with ground speed from 250 world units at 50 mph to 350 at 140 mph. The outer half fades
//    to the rim. Unused: looking back would reverse the heading, but neither look-back control has a button.
// 3. Other trucks shrink toward the edge and disappear there. Ring Challenge pins its ring marker to
//    the edge if it would lie outside. Draw the viewed truck in the center, then the start/finish
//    marker if inside the disc, fading it toward the edge.
// Excite Race, Versus, Tutorial and the Gate and Ring events request the map. Crush does not, though
// setup still builds it. The map disappears during the crash orbit and for a human-controlled truck wrecked
// while racing in Versus. Replay uses a separate display.
// Talks to: racing, ringchal, ilresmgr, sfline, idealline, mrender, texture, gart and world.
#include "game/cammgr.h"
#include "game/mem.h"
#include "game/matrixutil.h"
#include "game/rvec.h"
#include <string.h>

#include <math.h>
#include "game/common.h"
#include "game/round.h"
#include "game/sfline.h"
#include "game/vidsetup.h"
#include "game/res.h"
#include "game/uidraw.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/rotvec.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/pathset.h"
#include "game/gart.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/carbody.h"
#include "game/camrec.h"
#include "game/carinfo.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/ease.h"
#include "game/vecmul.h"
#include "game/viewport.h"
#include "game/gx.h"
#include "game/uivertex.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/units.h"
#include "game/trackmap.h"

// Start/finish marker shared by all maps.

class SFMarker {
public:
    // Loads the map marker at the start line. Its angle comes from the
    // line direction turned a quarter turn from (x, y) to (y, -x).
    SFMarker(void) {
        V2 dir;
        f32 t;
        art = gArtGet("mapsf.art");
        GetStartLine(&pos, &dir);
        t = dir.x;
        dir.x = dir.y;
        dir.y = -t;
        lap = 0;
        camera_angle_offset = 0.0f;
        angle = Atan2F(dir.y, dir.x);
    }
    // Releases the shared start and finish marker art when the last track map reference goes away.
    ~SFMarker(void) { gArtForget(art); }

    // mapsf.art; its picture 0 is the marker.
    gArtSet* art;     // offset 0x0
    // The viewed car's lap, set each map draw; never read.
    s32 lap;     // offset 0x4
    // The start line's point from GetStartLine.
    V2 pos;    // offset 0x8
    // The view camera's heading, Atan2F(rot.z.x, rot.z.z), set each draw and added to angle.
    f32 camera_angle_offset;   // offset 0x10
    // The start line's direction turned a quarter turn, as an angle.
    f32 angle;   // offset 0x14
};

// Truck icons of one map.
class TruckDraw {
public:
    // Requests mapgems.art, zeroes the icon array and count, and sets self to -1.
    TruckDraw(void) {
        art = gArtGet("mapgems.art");
        memset(icons, 0, sizeof(icons));
        count = 0;
        self = -1;
    }
    // Releases the truck icon art when a player's track map deletes its icon renderer.
    ~TruckDraw(void) { gArtForget(art); }
    void DrawIcon(int i, f32 x, f32 y, f32 scale);

    // mapgems.art: picture 1 for the viewed truck, 3 for the others.
    gArtSet* art;  // offset 0x0
    struct {
        // The driver's colour, written each map draw; never read (DrawIcon uses pictures, colour -1).
        s32 color;
        // The icon's turn: truck heading minus the view camera's (the truck's taken as 0 with no draw record).
        f32 angle;
    // One per car slot, zeroed and refilled before each map draw.
    } icons[kRaceCarSlots];  // offset 0x4
    // GetRealCarSlotCount at the last draw.
    s32 count;   // offset 0x44
    // The viewed car, drawn with picture 1; -1 until the first draw.
    s32 self;    // offset 0x48
};

class MapMarker {
public:
    // Starts a map marker inactive with no art and a picture index of -1.
    MapMarker(void) { Reset(); }
    // Leaves the marker art with its owner. The marker stores just the supplied pointer.
    ~MapMarker(void) {}

    // Marks the marker inactive, clears its art and resets the picture index to -1 without changing position.
    void Reset(void) {
        active = 0;
        art = 0;
        part = -1;
    }
    // Fills a free marker with the supplied position, art and picture.
    // An active marker stays untouched so AddTrackMapIcon can try the next.
    int Set(const V2* position, gArtSet* marker_art, int picture) {
        if (!active) {
            art = marker_art;
            part = picture;
            pos = *position;
            active = 1;
            return 1;
        }
        return 0;
    }

    // Picture set of the icon; 0 when free. Only ringchal.cpp adds icons (picture 2).
    gArtSet* art;     // offset 0x0
    // Picture in art; -1 when free.
    int part;    // offset 0x4
    // Position on the map plane; drawn at the disc's edge when outside it.
    V2 pos;    // offset 0x8
    u8 active;   // offset 0x10
};

class TrackMap {
public:
    // Starts all six texture and target fields at -2, as CreateTrackMap does for the selected player.
    TrackMap(void) {
        tex = -2;
        target = -2;
        line2Tex = -2;
        lineTex = -2;
        backTex = -2;
        frontTex = -2;
    }

    // Never loaded: stays -2; DrawTrackMap falls back to it only when target is -2.
    s32 tex;              // offset 0x0
    // Render texture, texSize square, that RenderTrackMapTexture draws the racing lines into once.
    s32 target;           // offset 0x4
    // mapline2.tex, for the lines' second pass (alpha update off).
    s32 line2Tex;         // offset 0x8
    // mapline.tex, for the lines' first pass.
    s32 lineTex;          // offset 0xC
    TruckDraw* trucks;    // offset 0x10
    // mapback.tex: loaded and released, never drawn.
    s32 backTex;          // offset 0x14
    // mapfront.tex: loaded and released, never drawn.
    s32 frontTex;         // offset 0x18
    // "tex_size", 256 in every shipped trackmap.val: the render texture's side in pixels.
    f32 texSize;          // offset 0x1C
    // "origin" minus half texSize: the texture coordinate offset of the world origin.
    V2 origin;          // offset 0x20
    // "width": world span drawn into the texture (2000 or 2048 on disc); also gives the default min/max_wid.
    f32 width;            // offset 0x28
    // "min_speed" in mph (default 70, 50 on disc): at or below it the disc's world radius is minWidth.
    f32 minSpeed;         // offset 0x2C
    // "max_speed" in mph (default 120, 140 on disc): at or above it the radius is maxWidth.
    f32 maxSpeed;         // offset 0x30
    // "min_wid" (default width / 4.5, 250 on disc): the map disc's world radius at low speed.
    f32 minWidth;         // offset 0x34
    // "max_wid" (default width / 3.5, 350 on disc): the radius at high speed.
    f32 maxWidth;         // offset 0x38
    // "line_wid" (default 50; no shipped file sets it): racing line width drawn into the texture.
    f32 lineWidth;        // offset 0x3C
    // "icon_scale" (default 1; no shipped file sets it); never read.
    f32 iconScale;        // offset 0x40
    // Player this map is for: picks the view car and camera.
    s32 player;           // offset 0x44

    // Returns the icon renderer for nearby trucks and the view car at the center of the map.
    TruckDraw* Trucks(void) { return trucks; }
};

RVec3 gTrackMapCircle[21];
MapMarker gTrackMapMarkers[16];
TrackMap gTrackMaps[4];
SFMarker* gStartFinishMarker;
s32 gTrackMapRefCount;

void RenderTrackMapTexture(TrackMap* map);

// Fills gTrackMapCircle: points 0 to 19 at (cos a, sin a, 0) for a stepping 2 * pi / 20 from 0, and point 20 at
// (0, 0, 0).
void InitTrackMapCircle(void) {
    f32 a = 0.0f;
    for (int i = 0; i < 20; i++) {
        gTrackMapCircle[i].x = cos(a);
        gTrackMapCircle[i].y = sin(a);
        gTrackMapCircle[i].z = 0.0f;
        a += 2.0f * M_PI / 20.0f;
    }
    gTrackMapCircle[20].x = 0.0f;
    gTrackMapCircle[20].y = 0.0f;
    gTrackMapCircle[20].z = 0.0f;
}

// Stripped from ET; only its constants remain.
void GetMapDefaults(f32* half, f32* scale) {
    *half = 0.5f;
    *scale = 1.0f;
}

// Fills gTrackMapCircle and takes a reference (the first makes the shared start/finish marker). If "trackmap.val"
// exists, sets up gTrackMaps[player] from its "TrackMap" node (origin moved back by half of tex_size), makes the render
// target, loads the textures, renders the map texture once and makes the truck icons; otherwise returns 0.
TrackMap* CreateTrackMap(int player) {
    const char* name;
    ValueTable* table;
    TrackMap* map;
    ValueNode* node;

    InitTrackMapCircle();
    if (gTrackMapRefCount == 0) {
        gStartFinishMarker = new ("sfmarker") SFMarker;
        gTrackMapRefCount++;
    } else {
        gTrackMapRefCount++;
    }
    name = "trackmap.val";
    if (ResourceExists(name)) {
        map = &gTrackMaps[player];
        map->tex = -2;
        map->target = -2;
        map->line2Tex = -2;
        map->lineTex = -2;
        map->backTex = -2;
        map->frontTex = -2;
        table = LoadValueTable(name);
        node = table->FindChild("TrackMap");
        if (node) {
            map->width = node->GetFloat("width");
            map->texSize = node->GetFloat("tex_size");
            ValPoint origin = node->GetPoint("origin");
            map->origin = origin;
            map->origin.x = map->origin.x - map->texSize / 2;
            map->origin.y = map->origin.y - map->texSize / 2;
            map->minSpeed = node->GetFloat("min_speed", 70.0f);
            map->maxSpeed = node->GetFloat("max_speed", 120.0f);
            map->minWidth = node->GetFloat("min_wid", map->width / 4.5f);
            map->maxWidth = node->GetFloat("max_wid", map->width / 3.5f);
            map->lineWidth = node->GetFloat("line_wid", 50.0f);
            map->iconScale = node->GetFloat("icon_scale", 1.0f);
        }
        FreeValueTable(table);
        map->target = CreateRenderTargetTexture(map->texSize, map->texSize, 0, 0x21);
        map->lineTex = LoadTextureByName("mapline.tex", 0);
        map->line2Tex = LoadTextureByName("mapline2.tex", 0);
        BeginRenderFrame();
        RenderTrackMapTexture(map);
        FinishRenderFrame();
        map->trucks = new ("truckdraw") TruckDraw;
        map->backTex = LoadTextureByName("mapback.tex", 0);
        map->frontTex = LoadTextureByName("mapfront.tex", 0);
        map->player = player;
        return map;
    }
    return 0;
}

// Drops a reference (the last deletes the shared start/finish marker) and resets all 16 placed markers; with a map,
// forgets its textures, destroys its render target and deletes its truck icons, setting each back to -2 or 0.
void FreeTrackMap(TrackMap* map) {
    int i;
    if (--gTrackMapRefCount == 0) {
        delete gStartFinishMarker;
        gStartFinishMarker = 0;
    }
    for (i = 0; i < sizeof(gTrackMapMarkers) / sizeof(gTrackMapMarkers[0]); i++) {
        gTrackMapMarkers[i].Reset();
    }
    if (map) {
        if (map->frontTex != -2) {
            gxForgetTexture(map->frontTex);
            map->frontTex = -2;
        }
        if (map->backTex != -2) {
            gxForgetTexture(map->backTex);
            map->backTex = -2;
        }
        if (map->tex != -2) {
            gxForgetTexture(map->tex);
            map->tex = -2;
        }
        if (map->line2Tex != -2) {
            gxForgetTexture(map->line2Tex);
            map->line2Tex = -2;
        }
        if (map->lineTex != -2) {
            gxForgetTexture(map->lineTex);
            map->lineTex = -2;
        }
        if (map->target != -2) {
            DestroyTextureEntry(map->target);
            map->target = -2;
        }
        if (map->trucks) {
            delete map->trucks;
            map->trucks = 0;
        }
    }
}

// Does nothing on the world frame tick. The race display draws the track map separately.
void OnTrackMapFrame(void) {}


// Computes texture V as 0.5 minus halfScale times Y, plus the map origin's Y coordinate divided by texture size.
static inline f32 MapTextureV(const V2& origin, f32 size, f32 y, f32 halfScale) {
    return 1.0f - (0.5f + halfScale * y) + origin.y / size;
}

// Prepares the actual truck-icon output, including relative heading.
static inline void PrepareTruckIcons(TruckDraw* draw, int me, int view) {
    int i;
    memset(draw->icons, 0, sizeof(draw->icons));
    draw->count = GetRealCarSlotCount();
    for (i = 0; i < draw->count; i++) {
        CarInfo* r = GetCarInfo(i);
        // never read: DrawIcon picks picture 1 for the viewed truck and 3 for the others
        draw->icons[i].color = FindDriver(r->setup.driver)->color;
        if (r->draw) {
            draw->icons[i].angle = -Atan2F(r->draw->pose.rot.z.x, r->draw->pose.rot.z.z);
        }
    }
    ValMatrix m = *GetViewCamera(me);
    f32 rot = -Atan2F(m.rot.z.x, m.rot.z.z);
    for (int heading = 0; heading < draw->count; heading++) {
        draw->icons[heading].angle -= rot;
    }
    draw->self = view;
}

// Draws one placed marker, kept inside the edge of the round map.
static inline void DrawPlacedMarker(const MapMarker& marker, ValMatrix* basis, f32 x, f32 y, f32 w, f32 h, f32 radius) {
    V2 c;
    c.x = x + w / 2.0f;
    c.y = y - h / 2.0f;
    if (marker.active) {
        ValVec3 rel;
        f32 size;
        rel.Set(marker.pos.x, marker.pos.y, 0.0f);
        rel -= basis->pos;
        MulVecT(&rel, &rel, &basis->rot);
        f32 s = w / 2.0f / radius;
        ScaleVector(&rel, rel, s);
        if (PSVECDotProduct(&rel, &rel) > (w / 2.0f) * (w / 2.0f)) {
            PSVECNormalize(&rel, &rel);
            ScaleVector(&rel, rel, w / 2.0f);
        }
        size = GetPictureWidth(marker.art, marker.part);
        f32 halfSize = size / 2.0f;
        DrawArtPictureRect(marker.art, c.x + rel.x - halfSize, size * 0.5f + (c.y + rel.y), 0.0f, size, size,
                           marker.part, -1);
    }
}

// Draws the start/finish marker, fading out towards the edge of the round map. tp: where the viewed truck is.
static inline void DrawFinalMarker(SFMarker* marker, ValMatrix* basis, const V2& tp, f32 x, f32 y, f32 w, f32 h,
                                   f32 radius) {
    V2 delta;
    V2 c;
    ValVec3 rel;
    c.x = x + w / 2.0f;
    c.y = y - h / 2.0f;
    rel.Set(marker->pos.x, marker->pos.y, 0.0f);
    rel -= basis->pos;
    MulVecT(&rel, &rel, &basis->rot);
    f32 s = w / 2.0f / radius;
    ScaleVector(&rel, rel, s);
    if (PSVECDotProduct(&rel, &rel) < (w / 2.0f) * (w / 2.0f)) {
        f32 size;
        f32 fade;
        f32 a;
        CalculateVectorDifference(&delta, &tp, &marker->pos);
        size = GetPictureWidth(marker->art, 0);
        fade = Ease(1.0f - PSVECDotProduct(&rel, &rel) / ((w / 2.0f) * (w / 2.0f)));
        a = 255.0f * fade;
        DrawRotatedPicture(marker->art, 0, ARGB(Round(a), 0xFF, 0xFF, 0xFF),
                    c.x + rel.x, c.y + rel.y, 0.0f, size, size, marker->angle + marker->camera_angle_offset);
    }
}

// Draws truck i with its heading; the viewing truck has its own picture.
inline void TruckDraw::DrawIcon(int i, f32 x, f32 y, f32 scale) {
    int part = i == self ? 1 : 3;
    f32 size = scale * GetPictureWidth(art, part);
    DrawRotatedPicture(art, part, -1, x, y, 0.0f, size, size, icons[i].angle);
}

// Draw the disc around the viewed truck with the camera's heading, adjusted for looking back and mirroring.
// Draw other trucks inside it, then placed markers, the viewed truck and finally the start/finish marker.
void DrawTrackMap(TrackMap* map, f32 x, f32 y, f32 w, f32 h) {
    SFMarker* m;
    TVtx verts[41] ALIGN(16);
    u16 idx[180];
    ValMatrix basis;
    V2C dir;
    V2 tpos;
    SFMarker* sf;
    TruckDraw* draw;
    int view;
    int i;
    f32 scale;

    if (!map) {
        return;
    }
    view = GetViewCar(map->player);
    int cameraPlayer = map->player;
    sf = gStartFinishMarker;
    ValMatrix camera = *GetViewCamera(cameraPlayer);
    sf->camera_angle_offset = Atan2F(camera.rot.z.x, camera.rot.z.z);
    sf->lap = GetCarInfo(view)->params.lap;
    draw = map->trucks;
    PrepareTruckIcons(draw, map->player, view);
    f32 dist = GetCarInfo(view)->draw->lapDist;
    scale = 1.0f / (map->width / 2.0f);
    f32 radius = LerpRange(map->minSpeed, map->maxSpeed, map->minWidth, map->maxWidth,
                           GetCarInfo(view)->draw->speedXZ / Mph(1.0f));
    ILPos path = GetUtilCenterline()->convert_meters_to_ilpos(dist);  // unused
    CarBody* tr = GetRaceCarRec(view);
    // Look-back reverses the heading. Mirror mode then flips only the right axis.
    CamRec* cam = GetCameraRec(map->player);
    dir.SetXZ(cam->pose.rot.z);
    if (cam->car->look_back) {
        dir.x *= -1.0f;
        dir.y *= -1.0f;
    }
    tpos.x = tr->mtx.pos.x;
    tpos.y = tr->mtx.pos.z;
    ValVec3& right = basis.rot.x;
    right.Set(1.0f, 0.0f, 0.0f);
    basis.rot.z.x = 0.0f;
    basis.rot.z.y = 0.0f;
    basis.rot.z.z = 1.0f;
    basis.pos.x = tpos.x;
    basis.pos.y = tpos.y;
    basis.pos.z = 0.0f;
    SetVec(&basis.rot.y, dir.x, dir.y, 0.0f);
    PSVECNormalize(&basis.rot.y, &basis.rot.y);
    basis.rot.z.x = 0.0f;
    basis.rot.z.y = 0.0f;
    basis.rot.z.z = 1.0f;
    PSVECCrossProduct(&basis.rot.y, &basis.rot.z, &basis.rot.x);
    if (GetWorldRaceOpts()->flags & 2) {
        ScaleVector(&basis.rot.x, basis.rot.x, -1.0f);
    }
    // Build a half-radius disc around vertex 20 and fade the outer ring to zero alpha
    u32 color = ApplyTopUIAlpha(-1);
    f32 zero = 0.0f;
    for (i = 0; i < 21; i++) {
        ValVec3 c = gTrackMapCircle[i];
        ValVec3 v;
        v.x = c.x * (0.5f * radius);
        v.y = c.y * (0.5f * radius);
        v.z = c.z * (0.5f * radius);
        MulVecM(&v, &v, &basis.rot);
        AddVec3(&v, v, basis.pos);
        f32 pu = 0.5f + 0.5f * scale * v.x;
        f32 tu = pu + map->origin.x / map->texSize;
        SetUIVertex(&verts[i], color, x + w * (1.0f + 0.5f * c.x) / 2.0f, y + h * (0.5f * c.y - 1.0f) / 2.0f, zero, tu,
                    MapTextureV(map->origin, map->texSize, v.y, 0.5f * scale));
        if (i < 20) {
            ScaleVector(&v, c, radius);
            MulVecM(&v, &v, &basis.rot);
            AddVec3(&v, v, basis.pos);
            f32 du = map->origin.x / map->texSize;
            f32 pu = 0.5f + 0.5f * scale * v.x;
            f32 tu = pu + du;
            SetUIVertex(&verts[i + 21], color & 0xFFFFFF, x + (1.0f + c.x) * w / 2.0f, y + (c.y - 1.0f) * h / 2.0f,
                        zero, tu, MapTextureV(map->origin, map->texSize, v.y, 0.5f * scale));
        }
    }
    int k = 0;
    for (i = 0; i < 20; i++) {
        idx[k++] = 20;
        idx[k++] = i;
        idx[k++] = (i + 1) % 20;
        idx[k++] = i;
        idx[k++] = (i + 1) % 20;
        idx[k++] = i + 21;
        idx[k++] = (i + 1) % 20;
        idx[k++] = i + 21;
        idx[k++] = (i + 1) % 20 + 21;
    }
    if (map->target != -2) {
        BeginTexturedDrawWorld(map->target);
    } else {
        BeginTexturedDrawWorld(map->tex);
    }
    mrDrawIndexedColorTriangles(verts, 41, idx, 180);
    EndTexturedDraw();
    GetCarInfo(view);
    for (int truck = 0; truck < GetRealCarSlotCount(); truck++) {
        bool self = truck == GetViewCar(map->player);
        if (self) {
            continue;
        }
        GetCarInfo(truck);
        ValVec3 rel = GetRaceCarRec(truck)->mtx.pos;
        rel.y = rel.z;
        rel.z = 0.0f;
        MulVecT(&rel, &(rel -= basis.pos), &basis.rot);
        f32 s = w / 2.0f / radius;
        ScaleVector(&rel, rel, s);
        if (!(PSVECDotProduct(&rel, &rel) < (w / 2.0f) * (w / 2.0f))) {
            continue;
        }
        f32 fade = Ease(1.0f - PSVECDotProduct(&rel, &rel) / ((w / 2.0f) * (w / 2.0f)));
        map->Trucks()->DrawIcon(truck, rel.x + (x + w / 2.0f), rel.y + (y - h / 2.0f), fade);
    }
    for (int j = 0; j < sizeof(gTrackMapMarkers) / sizeof(gTrackMapMarkers[0]); j++) {
        DrawPlacedMarker(gTrackMapMarkers[j], &basis, x, y, w, h, radius);
    }
    map->Trucks()->DrawIcon(view, x + w / 2.0f, y - h / 2.0f, 1.0f);
    tr = GetRaceCarRec(GetViewCar(map->player));
    m = gStartFinishMarker;
    ValVec3 p = tr->mtx.pos;
    V2C tp(p.x, p.z);
    DrawFinalMarker(m, &basis, tp, x, y, w, h, radius);
}

// ShowSetGems takes the first free map marker for a ring position.
// The slot index is -1 when all sixteen markers are busy.
int AddTrackMapIcon(const V2* pos, gArtSet* art, int part) {
    int i;
    for (i = 0; i < 16; i++) {
        if (gTrackMapMarkers[i].Set(pos, art, part)) {
            return i;
        }
    }
    return -1;
}

// Frees a map marker slot by clearing its active flag and art and setting its picture index to -1.
void ResetTrackMapMarker(int index) { gTrackMapMarkers[index].Reset(); }


// Interpolate position and direction from this point to its successor. The line strip samples at t = 0.
static inline void NodeAt(const IdealPoint* segment, f32 t, V2* position, V2* direction) {
    position->x = Lerp(segment->pos.x, segment->next->pos.x, t);
    position->y = Lerp(segment->pos.y, segment->next->pos.y, t);
    direction->x = Lerp(segment->dir.x, segment->next->dir.x, t);
    direction->y = Lerp(segment->dir.y, segment->next->dir.y, t);
}

// Draws line as a strip width wide through every 4th point of its loop, the texture repeating about once per width
// along it. Returns at once if the line cannot be followed. DrawRacingLinesOnMap calls it for each racing line.
void DrawIdealLineStrip(IdealLineRes* line, f32 width) {
    CenterLine it;
    V2 p;
    V2 d;
    V2 v;
    IdealLineRes* path;
    f32 len;
    f32 n;
    int segs;
    f32 vscale;
    IdealPoint* node;
    int count;
    IdealPoint* q;
    int flag;
    f32 prev;
    int i;

    if (!it.SetLine(line)) {
        return;
    }
    // Round the texture repeat count to the nearest integer, rounding a half down.
    path = it.line;
    len = path->len[0];
    n = len / width;
    segs = n;
    if (n - segs > 0.5f) {
        segs++;
    }
    node = path->points;
    count = 1;
    vscale = segs / len;
    for (q = node->next; q != node; q = q->next) {
        count++;
    }
    if (count % 4 > 0) {
        count += 4 - count % 4;
    }
    BeginStripDraw(count / 4 * 2 + 2);
    count++;
    prev = -1.0f;
    flag = 0;
    for (i = 0; i < count; i++, node = node->next) {
        if (i % 4 == 0) {
            f32 t;
            NodeAt(node, 0.0f, &p, &d);
            f32 inv = 1.0f / (f32)sqrt(Len2(d.x, d.y));
            f32 dx;
            ScaleVector2f(&d, &d, inv);
            dx = d.x;
            d.x = d.y;
            d.y = -dx;
            if (node->dist < prev) {
                t = vscale * (node->dist + len);
            } else {
                t = node->dist * vscale;
            }
            prev = node->dist;
            v.x = p.x + d.x * (-width / 2);
            v.y = p.y + d.y * (-width / 2);
            AddStripDrawVertex(v.x, 0.0f, v.y, 0.0f, t, -1, flag);
            v.x = p.x + d.x * (width / 2);
            v.y = p.y + d.y * (width / 2);
            AddStripDrawVertex(v.x, 0.0f, v.y, 1.0f, t, -1, flag);
            flag = 1;
        }
    }
    EndStripDraw();
}

// Draws racing lines as strips of the supplied width, stopping at the first null line.
void DrawRacingLinesOnMap(f32 width) {
    int i;
    IdealLineRes* line;
    for (i = 0; (line = GetRacingLines()->GetRacingLine(i)) != 0; i++) {
        DrawIdealLineStrip(line, width);
    }
}

// Turns alpha writes off for the second racing line texture and back on afterward.
void SetTrackMapAlphaUpdate(int on) { SetGxAlphaUpdate(on); }

// Renders the racing lines (lineWidth wide) into the map's render target, cleared to 0xFFFFFF with fog off, looking
// straight down on the world origin from the height at which a 20 degree view spans width: once with lineTex, then
// again with line2Tex with alpha updates off.
void RenderTrackMapTexture(TrackMap* map) {
    ValMatrix cam;
    f32 fov;
    f32 dist;
    int old;

    BeginRenderTarget(map->target);
    SetRenderToTexture(map->target, 0);
    fov = DegToRad(20.0f);
    f32 t = tan(fov / 2);
    dist = 0.5f * map->width / t;
    Perspective proj(dist - 1.0f, 1.0f + dist, fov);
    Viewport vp(0, 0, map->texSize, map->texSize);
    mrClearColorAndDepth(0xFFFFFF);
    old = SetFogEnabled(0);
    cam.pos.x = 0.0f;
    cam.pos.y = dist;
    cam.pos.z = 0.0f;
    SetOverheadBasis(cam.rot);
    SetRenderCamera(&cam);
    BeginTexturedDrawWorld(map->lineTex);
    DrawRacingLinesOnMap(map->lineWidth);
    EndTexturedDraw();
    SetTrackMapAlphaUpdate(0);
    BeginTexturedDrawWorld(map->line2Tex);
    DrawRacingLinesOnMap(map->lineWidth);
    EndTexturedDraw();
    SetTrackMapAlphaUpdate(1);
    SetFogEnabled(old);
    SetRenderToTexture(-2, 0);
}
