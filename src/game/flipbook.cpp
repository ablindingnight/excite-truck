// Flip books: animated billboards read from a .val resource - a "default" block and
// a list of "frame" blocks (duration t, uv rectangle, colour as "0x..." plus alpha/red/green/blue bytes,
// texture, size, offset and which parts blend into the next frame). Loaded books are shared by name and
// reference counted. Drawing picks the frame at time t, eases towards the next one and draws a camera-facing
// quad, cross-fading the two textures when "tex" blends.
// Talks to: valtable, texture; used by the effects.
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/tvtx.h"
#include "game/res.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include <ctype.h>
#include "game/moduletag.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/ease.h"
#include "game/vec3_inl.h"
#include "game/flipbook.h"

// One frame (0x30).
struct FlipFrame {
    // Seconds this frame lasts. Never loaded: no shipped sequence has a flipbook.
    f32 t;         // offset 0x0
    // Unused: texture rectangle u1..u2 by v1..v2; by default the whole texture.
    f32 u1;        // offset 0x4
    f32 u2;        // offset 0x8
    f32 v1;        // offset 0xC
    f32 v2;        // offset 0x10
    // Unused: ARGB, alpha in the high byte; opaque white by default.
    u32 color;     // offset 0x14
    // Unused: texture id of "tex"; -1 for none, -2 once forgotten.
    s32 tex;       // offset 0x18
    // Unused: the "size" value / 2 / 1.414.
    f32 size;      // offset 0x1C
    // Unused: added to the position the flipbook is drawn at.
    RVec3 offset;   // offset 0x20
    // Unused: what blends from the frame before into this one: 1 uv, 2 color, 4 tex, 8 size and offset.
    u32 blend;     // offset 0x2C
};

struct FlipBook {
    // Unused: resource name, to share a loaded book; empty when loaded with a config node, so never shared.
    char name[0x20];    // offset 0x0
    // Unused: next loaded book in gFlipBooks.
    FlipBook* next;     // offset 0x20
    FlipFrame* frames;  // offset 0x24
    // Unused: users; the last ReleaseFlipBook deletes the book.
    s32 refs;           // offset 0x28
    s32 count;          // offset 0x2C
};

struct BlendFlag {
    // Unused: the bit set when name appears in the "blend" text.
    u32 flag;
    const char* name;
};

FlipBook* gFlipBooks;

// Unused: expseq.val ships with no entries, so no flipbook draws. Adds vectors for a quad corner or frame offset.
static inline void FlipCornerAdd(ValVec3* o, const ValVec3* a, const ValVec3* b) {
    o->x = a->x + b->x;
    o->y = a->y + b->y;
    o->z = a->z + b->z;
}

// Draws a camera-facing quad at center, reaching size along the camera's x and y axes, in color with tex (u1-u2
// across, v1-v2 top to bottom).
void DrawFlipbookQuad(const ValVec3* center, u32 color, s32 tex, f32 size, f32 u1, f32 u2, f32 v1, f32 v2) {
    ValVec3 d;
    f32 uv[8];
    const ValMatrix* m = GetCameraMatrix();
    TVtx vertices[4];
    ScaleVector(&d, m->rot.x, -size);
    AddScaledVec3(&d, d, m->rot.y, size);
    FlipCornerAdd(&vertices[0].pos, center, &d);
    AddScaledVec3(&vertices[2].pos, *center, d, -1.0f);
    AddScaledVec3(&d, d, m->rot.x, 2.0f * size);
    FlipCornerAdd(&vertices[1].pos, center, &d);
    AddScaledVec3(&vertices[3].pos, *center, d, -1.0f);
    uv[0] = u1;
    uv[1] = v1;
    uv[2] = u2;
    uv[3] = v1;
    uv[4] = u2;
    uv[5] = v2;
    uv[6] = u1;
    uv[7] = v2;
    for (int i = 0; i < ARRAY_SIZE(vertices); i++) {
        vertices[i].color = color;
        vertices[i].u = uv[i * 2];
        vertices[i].v = uv[i * 2 + 1];
    }
    BeginTexturedDrawWorld(tex);
    u16 idx[6] = {0, 1, 2, 2, 0, 3};
    mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    EndTexturedDraw();
}

// Unused flipbook loader test. Matches frame names without regard to case for counting and parsing.
int IsFlipBookFrameNode(ValueNode* node) { return strcasecmp(node->GetName(), "frame") == 0; }

// Unused without flipbook elements. Recognizes a default node by name regardless of case.
int IsFlipBookDefaultNode(ValueNode* node) { return strcasecmp(node->GetName(), "default") == 0; }

// Returns node's key read as hex when its text starts with "0x" or "0X", else def (ParseFlipFrameData's "color").
u32 ParseHexValueFromNode(ValueNode* node, const char* key, u32 def) {
    u32 v;
    const char* text = node->GetString(key, "");
    if (text[0] == '0' && tolower(text[1]) == 'x') {
        sscanf(text + 2, "%x", &v);
    } else {
        v = def;
    }
    return v;
}

// Returns the flags named anywhere in node's "blend" text ("uv" 1, "color" 2, "tex" 4, "pos" 8); def without "blend".
u32 ParseBlendFlags(ValueNode* node, u32 def) {
    u32 r = def;
    if (node->Has("blend")) {
        BlendFlag flags[4] = {{1, "uv"}, {2, "color"}, {4, "tex"}, {8, "pos"}};
        const char* text = node->GetValue("blend");
        r = 0;
        for (u32 i = 0; i < 4; i++) {
            if (strstr(text, flags[i].name)) {
                r |= flags[i].flag;
            }
        }
    }
    return r;
}

// Fills flipbook frame f from node's keys (t, uvs, colour, "tex", "size", offset, blend), taking each missing one
// from def; returns 1.
int ParseFlipFrameData(FlipFrame* f, ValueNode* node, const FlipFrame* def) {
    f->t = node->GetFloat("t", def->t);
    f->u1 = node->GetFloat("u1", def->u1);
    f->u2 = node->GetFloat("u2", def->u2);
    f->v1 = node->GetFloat("v1", def->v1);
    f->v2 = node->GetFloat("v2", def->v2);
    f->color = ParseHexValueFromNode(node, "color", def->color);
    if (node->Has("alpha")) {
        f->color &= 0x00FFFFFF;
        f->color |= node->GetIntValue("alpha") << 24;
    }
    if (node->Has("red")) {
        f->color &= 0xFF00FFFF;
        f->color |= node->GetIntValue("red") << 16;
    }
    if (node->Has("green")) {
        f->color &= 0xFFFF00FF;
        f->color |= node->GetIntValue("green") << 8;
    }
    if (node->Has("blue")) {
        f->color &= 0xFFFFFF00;
        f->color |= node->GetIntValue("blue");
    }
    if (node->Has("tex")) {
        f->tex = LoadTextureByName(node->GetValue("tex"), 0);
    } else {
        f->tex = def->tex;
    }
    if (node->Has("size")) {
        f->size = node->GetFloat("size") / 2.0f / 1.414f;
    } else {
        f->size = def->size;
    }
    f->offset = node->GetVec3Or("offset", def->offset);
    f->blend = ParseBlendFlags(node, def->blend);
    return 1;
}

// Deletes book b (nothing for 0): forgets its frames' loaded textures, then frees the frames and b itself.
void FreeFlipBookFrames(FlipBook* b) {
    if (b) {
        if (b->frames) {
            for (int i = 0; i < b->count; i++) {
                FlipFrame* frame = &b->frames[i];
                if (frame->tex != -1 && frame->tex != -2) {
                    gxForgetTexture(frame->tex);
                    frame->tex = -2;
                }
            }
            delete[] b->frames;
            b->frames = 0;
        }
        delete b;
    }
}

// Increments refs. If the old count was zero, links the book at the head of gFlipBooks.
void AddFlipBookRef(FlipBook* b) {
    if (b->refs++ == 0) {
        b->next = gFlipBooks;
        gFlipBooks = b;
    }
}

// Drops a reference to book b; the last one unlinks it from gFlipBooks and deletes it (ForgetFlipBook calls it).
void ReleaseFlipBook(FlipBook* b) {
    if (--b->refs == 0) {
        for (FlipBook** p = &gFlipBooks; *p; p = &(*p)->next) {
            if (*p == b) {
                *p = b->next;
                break;
            }
        }
        FreeFlipBookFrames(b);
    }
}

// Finds the first loaded flipbook with a matching name for LoadFlipBookResource, ignoring case.
FlipBook* FindFlipBookByName(const char* name) {
    for (FlipBook* b = gFlipBooks; b; b = b->next) {
        if (strcasecmp(name, b->name) == 0) {
            return b;
        }
    }
    return 0;
}

// Unused byte interpolation for flipbook colors and the alpha split between two frames.
u8 LerpByte(u8 a, u8 b, f32 t) { return a + t * ((f32)b - (f32)a); }

// Unused because expseq.val has no sequences. Would interpolate the four ARGB channels separately.
u32 LerpColorBytes(u32 c0, u32 c1, f32 t) {
    return ARGB(LerpByte(c0 >> 24, c1 >> 24, t), LerpByte(c0 >> 16, c1 >> 16, t),
                LerpByte(c0 >> 8, c1 >> 8, t), LerpByte(c0, c1, t));
}

// Sets f to the frame defaults LoadFlipBookResource starts from, such as uv 0 to 1, opaque white, blend color and pos.
void InitializeFlipFrame(FlipFrame* f) {
    memset(f, 0, sizeof(FlipFrame));
    f->v2 = 1.0f;
    f->u2 = 1.0f;
    f->t = 0.1f;
    f->size = 1.0f / 1.414f;
    f->tex = -1;
    f->blend = 10;
    f->color = 0xFFFFFFFF;
}

// Returns the flip book named res, loading it if needed: the "default" blocks and then cfg give the frame defaults,
// and each "frame" block becomes a frame (a book loaded with cfg gets no name, so later lookups do not find it).
// Returns 0 when res is missing, has no frames or a frame fails to parse; otherwise the book gains a reference.
FlipBook* LoadFlipBookResource(const char* res, ValueNode* cfg) {
    int frames;
    FlipBook* b = FindFlipBookByName(res);
    if (!b) {
        int ok = 0;
        if (ResourceExists(res)) {
            ValueTable* table = LoadValueTable(res);
            FlipFrame def;
            // Collect defaults from the whole table before parsing even the first frame.
            frames = 0;
            InitializeFlipFrame(&def);
            int other = 0;
            for (;;) {
                ValueNode* n = table->GetChild(frames + other);
                if (!n) {
                    break;
                }
                if (IsFlipBookFrameNode(n)) {
                    frames++;
                    continue;
                }
                if (IsFlipBookDefaultNode(n)) {
                    ParseFlipFrameData(&def, n, &def);
                }
                other++;
            }
            if (cfg) {
                ParseFlipFrameData(&def, cfg, &def);
            }
            if (frames) {
                ok = 1;
                b = new ("FlipBook") FlipBook;
                b->frames = new ("FlipBookFrame") FlipFrame[frames];
                b->count = frames;
                b->refs = 0;
                if (cfg) {
                    b->name[0] = 0;
                } else {
                    strncpy(b->name, res, sizeof(b->name));
                }
                // Subtract the number of skipped children to pack the frame array.
                other = 0;
                for (int i = 0; ok; i++) {
                    ValueNode* n = table->GetChild(i);
                    if (!n) {
                        break;
                    }
                    if (IsFlipBookFrameNode(n)) {
                        if (!ParseFlipFrameData(&b->frames[i] - other, n, &def)) {
                            ok = 0;
                        }
                    } else {
                        other++;
                    }
                }
            }
            FreeValueTable(table);
        }
        if (!ok) {
            FreeFlipBookFrames(b);
            b = 0;
        }
    }
    if (b) {
        AddFlipBookRef(b);
    }
    return b;
}

// Unused flipbook release hook. Drops one reference and frees the frames only when the count reaches zero.
void ForgetFlipBook(FlipBook* b) { ReleaseFlipBook(b); }



// Finds the frame that time t falls in (each frame lasts its own t; returns 0 when t is past the end) and draws it at
// pos. With s = (start of the frame - t) / its length (0 at the start of the frame, falling to -1 at its end) and k =
// Ease(s), the next frame's (the last one stays) blend flags choose what moves toward it by k: the texture coordinates
// (flag 1), the color (flag 2) and the size and offset (flag 8). With flag 4 two quads are drawn: the first frame's
// texture with alpha * (1 - k), which rises from alpha to 2 * alpha (kept in a byte), and the second frame's with alpha
// minus that (0 or less, so it wraps in the byte). Returns 1.
int InterpolateFlipbookFrame(FlipBook* b, f32 t, const ValVec3* pos) {
    FlipFrame* fr[2] = {0, 0};
    f32 start = 0.0f;
    for (int i = 0; i < b->count; i++) {
        FlipFrame* f = &b->frames[i];
        if (t < start + f->t) {
            fr[0] = f;
            break;
        }
        start += f->t;
    }
    if (fr[0]) {
    fr[1] = (fr[0] == b->frames + b->count - 1) ? fr[0] : fr[0] + 1;
    FlipFrame* from_frame = fr[0];
    FlipFrame* n = fr[1];
    f32 s = (start - t) / from_frame->t;
    u32 flags = n->blend;
    f32 k = Ease(s);
    f32 u1 = (flags & 1) ? Lerp(from_frame->u1, n->u1, k) : from_frame->u1;
    f32 u2 = (flags & 1) ? Lerp(from_frame->u2, n->u2, k) : from_frame->u2;
    f32 v1 = (flags & 1) ? Lerp(from_frame->v1, n->v1, k) : from_frame->v1;
    f32 v2 = (flags & 1) ? Lerp(from_frame->v2, n->v2, k) : from_frame->v2;
    u32 color = (flags & 2) ? LerpColorBytes(from_frame->color, n->color, k) : from_frame->color;
    f32 size = (flags & 8) ? Lerp(fr[0]->size, fr[1]->size, k) : fr[0]->size;
    RVec3 frame_offset = (flags & 8) ? ValV3(Lerp(fr[0]->offset.x, fr[1]->offset.x, k),
                                                   Lerp(fr[0]->offset.y, fr[1]->offset.y, k),
                                                   Lerp(fr[0]->offset.z, fr[1]->offset.z, k))
                                           : fr[0]->offset;
    ValVec3 d = frame_offset;
    ValVec3 p;
    FlipCornerAdd(&p, &d, pos);
    if (flags & 4) {
        u32 rgb;
        u32 alpha = color >> 24;
        u32 draw_alpha = LerpByte(alpha, 0, k);
        rgb = color & 0xFFFFFF;
        DrawFlipbookQuad(&p, (draw_alpha << 24) | rgb, fr[0]->tex, size, u1, u2, v1, v2);
        DrawFlipbookQuad(&p, ((alpha - draw_alpha) << 24) | rgb, fr[1]->tex, size, u1, u2, v1, v2);
    } else {
        DrawFlipbookQuad(&p, color, fr[0]->tex, size, u1, u2, v1, v2);
    }
    return 1;
    }
    return 0;
}

// FlipBookElem::GetLength sums the frame times here. An empty book gives zero.
f32 GetFlipBookDuration(FlipBook* b) {
    f32 total = 0.0f;
    for (int i = 0; i < b->count; i++) {
        total += b->frames[i].t;
    }
    return total;
}
