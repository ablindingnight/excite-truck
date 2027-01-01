// Unused: the SW2 movie widget. No US layout asks for kind 52 and no SWF2 resource ships. This player
// stays idle in menus, Excite Race, Challenge, Versus, Tutorial and replays.
// 1. UISW2Movie would load the animation named by the widget, starting at frame zero with looping on.
// 2. Update would advance at most one frame per call, discarding time beyond the frame interval.
// 3. Draw would place textured triangles and quads in frame order, with a colour transform per item.
//    The widget would unload even a borrowed animation, deleting only one it created.
// Talks to: uiapi, widgets, res, texture, mrender.
#include "game/uicontext.h"
#include "game/common.h"
#include "game/res.h"
#include "game/kernel.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/byteswap.h"
#include "game/uivertex.h"


struct Sw2Texture {
    // Unused: from name: -1 if it has none, -2 once unloaded.
    s32 handle;     // offset 0x0
    char name[16];  // offset 0x4
};

struct Sw2Shape {
    // Unused: index into the file's textures.
    u16 tex;        // offset 0x0
    // Unused: 4 draws a quad, anything else a triangle.
    u8 numPts;      // offset 0x2
    u8 pad;         // offset 0x3
    // Unused: ARGB, then put through the item's colour transform.
    u32 color;      // offset 0x4
    // Unused: corner x, y before the item's matrix; all 4 are byte-swapped, the first numPts drawn.
    f32 pts[4][2];  // offset 0x8
};

struct Sw2Cxform {
    // Unused: R, G, B, A multipliers; 127 keeps a channel about as it was (channel * mul * 2 / 255).
    s8 mul[4];  // offset 0x0
    // Unused: R, G, B, A offsets, added doubled after the multiply, then clamped to a byte.
    s8 add[4];  // offset 0x4
};

struct Sw2Item {
    // Unused: index into the file's shapes.
    u16 shape;  // offset 0x0
    // Unused: index into the file's colour transforms.
    u16 cxform; // offset 0x2
    // Unused: 2x3 matrix: x' = x*m[0] + y*m[2] + m[4], y' = x*m[1] + y*m[3] + m[5], in 640x480 space, y down.
    f32 m[6];   // offset 0x4
};

// Unused: a frame of count items, drawn in order; LoadFile rebases items, and extra when nonzero; nothing reads extra.
struct Sw2Frame {
    u16 count;      // offset 0x0
    void* extra;    // offset 0x4
    Sw2Item* items; // offset 0x8
};

struct Sw2 {
    // Unused: frames per second; Update steps a frame once 1000 / fps ms (integer) have passed.
    u32 fps;                // offset 0x0
    // Unused: DrawFrame wraps the frame number by it; Load sets last to numFrames - 1.
    u32 numFrames;          // offset 0x4
    // Unused: entries in textures; Load fills their handles and Unload forgets them.
    u32 numTextures;        // offset 0x8
    // Unused: entries in shapes; only LoadFile's byte swap reads it.
    u32 numShapes;          // offset 0xC
    // Unused: byte-swapped at load; nothing reads it.
    u32 unk10;              // offset 0x10
    // Unused: like unk10, only byte-swapped at load.
    u32 unk14;              // offset 0x14
    // Unused: the texture, shape, colour transform and frame tables; LoadFile rebases each from a file offset.
    Sw2Texture* textures;   // offset 0x18
    Sw2Shape* shapes;       // offset 0x1C
    Sw2Cxform* cxforms;     // offset 0x20
    Sw2Frame* frames;       // offset 0x24
};

#include "game/swfanim.h"


// Unused: transform the shape's points, centre on (320,240), turn y up and apply the top UI matrix.
// Clamp each colour channel after multiplying by twice the signed multiplier over 255 and adding twice the offset.
void SwfAnim::DrawItem(const Sw2Item* item) {
    ValVec3 pts[4];
    TVtx v[4] ALIGN(16);
    Sw2Shape* sh = &data->shapes[item->shape];
    const Sw2Cxform* cx = &data->cxforms[item->cxform];
    for (int i = 0; i < sh->numPts; i++) {
        f32 x = sh->pts[i][0];
        f32 y = sh->pts[i][1];
        pts[i].x = x * item->m[0] + y * item->m[2] + item->m[4];
        pts[i].y = x * item->m[1] + y * item->m[3] + item->m[5];
        pts[i].z = 0.0f;
        pts[i].x -= 320.0f;
        pts[i].y = -(pts[i].y - 240.0f);
    }
    u32 c = sh->color;
    int ca = (u8)(c >> 24);
    int cr = (u8)(c >> 16);
    int cg = (u8)(c >> 8);
    int cb = (u8)c;
    int a = ClampByte(cx->mul[3] * (ca << 1) / 255 + cx->add[3] * 2);
    int r = ClampByte(cx->mul[0] * (cr << 1) / 255 + cx->add[0] * 2);
    int g = ClampByte(cx->mul[1] * (cg << 1) / 255 + cx->add[1] * 2);
    int b = ClampByte(cx->mul[2] * (cb << 1) / 255 + cx->add[2] * 2);
    u32 color = ARGB(a, r, g, b);
    UIContext* ctx = GetTopUIContext();
    SetUIVertex(&v[0], color, pts[0].x, pts[0].y, 0.0f, 0.0f, 0.0f);
    SetUIVertex(&v[1], color, pts[1].x, pts[1].y, 0.0f, 1.0f, 0.0f);
    SetUIVertex(&v[2], color, pts[2].x, pts[2].y, 0.0f, 0.0f, 1.0f);
    if (sh->numPts == 4) {
        SetUIVertex(&v[3], color, pts[3].x, pts[3].y, 0.0f, 1.0f, 1.0f);
    }
    u16 quad[6] = {0, 1, 3, 0, 3, 2};
    u16 tri[3] = {0, 1, 2};
    BeginTexturedDrawWithMatrix(data->textures[sh->tex].handle, &ctx->xf);
    if (sh->numPts == 4) {
        mrDrawIndexedColorTriangles(v, 4, quad, 6);
    } else {
        mrDrawIndexedColorTriangles(v, 3, tri, 3);
    }
    EndTexturedDraw();
}

// Wraps the frame index by numFrames and draws the selected frame's items in order.
void SwfAnim::DrawFrame(u32 frame) {
    frame %= data->numFrames;
    Sw2Frame* f = &data->frames[frame];
    for (int i = 0; i < f->count; i++) {
        DrawItem(&f->items[i]);
    }
}

// Clears the data pointer and zeros the current, first and last frames.
// Enables playback and looping and sets lastTime to GetMilliseconds().
void SwfAnim::Reset() {
    data = 0;
    this->frame = 0;
    playing = 1;
    loop = 1;
    lastTime = GetMilliseconds();
    last = 0;
    first = 0;
}


// Unused: request SWF2 version 1. A missing resource leaves data null and the debug print is silent.
// On first use, swap the header and rebase the tables. Frame item offsets and nonzero extra offsets get
// the base added directly. Swap the frame counts, item fields, texture handles and shape data.
void SwfAnim::LoadFile(const char* name) {
    s32 size = 0;
    bool firstLoad = 0;
    bool swapped = 0;
    u32 ver = 1;
    Sw2* res = (Sw2*)ResourceGet(name, 'SWF2', &ver, &size, &firstLoad, &swapped);
    data = res;
    if (!res) {
        DebugPrint("SWF: ERROR! Could not load SW2 animation %s!", name);
        return;
    }
    if (ver != 1) {
        GamePanic("SWF: Wrong sw2 version! Expected %u, got %u", 1, ver);
    }
    if (!swapped) {
        return;
    }
    u8* base = (u8*)data;
    SwapWordLocal(&data->fps);
    SwapWordLocal(&data->numFrames);
    SwapWordLocal(&data->numTextures);
    SwapWordLocal(&data->numShapes);
    SwapWordLocal(&data->unk10);
    SwapWordLocal(&data->unk14);
    SwapWordLocal(&data->textures);
    SwapWordLocal(&data->shapes);
    SwapWordLocal(&data->cxforms);
    SwapWordLocal(&data->frames);
    // Rebase the four tables and every frame's item array. Leave zero extra offsets alone.
    data->textures = (Sw2Texture*)(base + (u32)data->textures);
    data->shapes = (Sw2Shape*)(base + (u32)data->shapes);
    data->cxforms = (Sw2Cxform*)(base + (u32)data->cxforms);
    data->frames = (Sw2Frame*)(base + (u32)data->frames);
    for (u32 n = 0; n < data->numFrames; n++) {
        data->frames[n].items = (Sw2Item*)(base + (u32)data->frames[n].items);
        if (data->frames[n].extra) {
            data->frames[n].extra = base + (u32)data->frames[n].extra;
        }
    }
    for (u32 n = 0; n < data->numTextures; n++) {
        SwapWord(&data->textures[n].handle);
    }
    u32 i = 0;
    if (data->numShapes != 0) {
        while (i < data->numShapes) {
            SwapHalf(&data->shapes[i].tex);
            SwapWord(&data->shapes[i].color);
            for (int j = 0; j < 4; j++) {
                SwapWord(&data->shapes[i].pts[j][0]);
                SwapWord(&data->shapes[i].pts[j][1]);
            }
            i++;
        }
    }
    // Swap each frame count before walking its items, which each have two indices and six matrix words.
    for (u32 n = 0; n < data->numFrames; n++) {
        Sw2Frame* f = &data->frames[n];
        SwapHalf(&f->count);
        for (int j = 0; j < f->count; j++) {
            Sw2Item* it = &f->items[j];
            SwapHalf(&it->shape);
            SwapHalf(&it->cxform);
            SwapWords(it->m, 6);
        }
    }
}

// Unused: start empty with playback and looping enabled.
SwfAnim::SwfAnim() { Reset(); }

// Unused: the widget would call Unload before deleting its own animation.
SwfAnim::~SwfAnim() {}

// Unused: after 1000 / fps whole milliseconds, take one step and set lastTime to now. Past last, wrap
// to first when looping or hold at last otherwise.
void SwfAnim::Update() {
    if (data && playing) {
        u32 now = GetMilliseconds();
        if (now - lastTime >= 1000 / data->fps) {
            frame++;
            if (frame > last) {
                if (loop) {
                    frame = first;
                } else {
                    frame = last;
                }
            } else if (frame < first) {
                frame = first;
            }
            lastTime = now;
        }
    }
}

// Unused: draw the current frame without advancing it.
void SwfAnim::Draw() {
    if (data) {
        DrawFrame(frame);
    }
}

// Unused: reset before loading. Give unnamed textures handle -1 and load the rest by name.
void SwfAnim::Load(const char* name) {
    Reset();
    LoadFile(name);
    if (!data) {
        DebugPrint("SWF: Error loading SW2 animation %s!", name);
        return;
    }
    first = 0;
    last = data->numFrames - 1;
    for (u32 i = 0; i < data->numTextures; i++) {
        if (data->textures[i].name[0]) {
            data->textures[i].handle = LoadTextureByName(data->textures[i].name, 0);
        } else {
            data->textures[i].handle = -1;
        }
    }
}

// Unused: pass handles other than -2 to gxForgetTexture, mark them -2 and release the resource.
void SwfAnim::Unload() {
    if (data) {
        for (u32 i = 0; i < data->numTextures; i++) {
            if (data->textures[i].handle != -2) {
                gxForgetTexture(data->textures[i].handle);
                data->textures[i].handle = -2;
            }
        }
        ReleaseResource(data);
        data = 0;
    }
}
