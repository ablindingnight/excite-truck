// Flip books (0x802960A0-0x802971B0): animated billboards read from a .val resource - a "default" block and
// a list of "frame" blocks (duration t, uv rectangle, colour as "0x..." plus alpha/red/green/blue bytes,
// texture, size, offset and which parts blend into the next frame). Loaded books are shared by name and
// reference counted. Drawing picks the frame at time t, eases towards the next one and draws a camera-facing
// quad, cross-fading the two textures when "tex" blends. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/ease.h"

extern "C" {
void* memset(void* p, int c, u32 n);
char* strncpy(char* d, const char* s, u32 n);
char* strstr(const char* s, const char* sub);
int strcasecmp(const char* a, const char* b);
int sscanf(const char* s, const char* fmt, ...);
int ResourceExists(const char* name);  // resource exists
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
s32 LoadTextureByName(const char* name, int a);  // texture handle
void gxForgetTexture(s32 tex);
void BeginTexturedDrawWorld(s32 tex);
void fn_802C8DB8(void* verts, int n, const u16* idx, int ni);
void EndTexturedDraw(void);
}

struct CtypeTables {
    u8 pad0[0x10];
    const u8* lower;  // offset 0x10
};

struct Locale {
    u8 pad0[0x38];
    CtypeTables* ctype;  // offset 0x38
};

extern "C" Locale _current_locale;

static inline int ToLower(int c) { return (c < 0 || c >= 256) ? c : (int)_current_locale.ctype->lower[c]; }

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

// Camera: common.h's PlainValMatrix.
extern "C" const PlainValMatrix* GetCameraMatrix(void);

struct FlipVert {
    V3 pos;     // offset 0x0
    u32 color;  // offset 0xC
    f32 u;      // offset 0x10
    f32 v;      // offset 0x14
};

struct FVec : public ValVec3 {
    FVec(void) {}
    FVec(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

// One frame (0x30).
struct FlipFrame {
    f32 t;         // offset 0x0
    f32 u1;        // offset 0x4
    f32 u2;        // offset 0x8
    f32 v1;        // offset 0xC
    f32 v2;        // offset 0x10
    u32 color;     // offset 0x14
    s32 tex;       // offset 0x18
    f32 size;      // offset 0x1C
    FVec offset;   // offset 0x20
    u32 blend;     // offset 0x2C
};

struct FlipBook {
    char name[0x20];    // offset 0x0
    FlipBook* next;     // offset 0x20
    FlipFrame* frames;  // offset 0x24
    s32 refs;           // offset 0x28
    s32 count;          // offset 0x2C
};

struct BlendFlag {
    u32 flag;
    const char* name;
};

ModuleTag lbl_8055F780;
FlipBook* lbl_8055F788;

extern "C" {

// Billboard corner maths (names and forms unproven).
static inline void FlipDirectionAddScaled(ValVec3* o, const ValVec3* a, f32 s) {
    o->x += a->x * s;
    o->y += a->y * s;
    o->z += a->z * s;
}
static inline void FlipCornerAdd(ValVec3* o, const ValVec3* a, const ValVec3* b) {
    o->x = a->x + b->x;
    o->y = a->y + b->y;
    o->z = a->z + b->z;
}
static inline void FlipCornerMad(ValVec3* o, const ValVec3* a, const ValVec3* b, f32 s) {
    o->x = a->x + b->x * s;
    o->y = a->y + b->y * s;
    o->z = a->z + b->z * s;
}

void DrawFlipbookQuad(const V3* p, u32 color, s32 tex, f32 size, f32 u1, f32 u2, f32 v1, f32 v2) {
    V3 d;
    f32 uv[8];
    const PlainValMatrix* m = GetCameraMatrix();
    FlipVert v[4];
    d.x = m->basis[0].x * -size;
    d.y = m->basis[0].y * -size;
    d.z = m->basis[0].z * -size;
    FlipDirectionAddScaled(&d, &m->basis[1], size);
    FlipCornerAdd(&v[0].pos, p, &d);
    FlipCornerMad(&v[2].pos, p, &d, -1.0f);
    FlipDirectionAddScaled(&d, &m->basis[0], 2.0f * size);
    FlipCornerAdd(&v[1].pos, p, &d);
    FlipCornerMad(&v[3].pos, p, &d, -1.0f);
    uv[0] = u1;
    uv[1] = v1;
    uv[2] = u2;
    uv[3] = v1;
    uv[4] = u2;
    uv[5] = v2;
    uv[6] = u1;
    uv[7] = v2;
    for (int i = 0; i < ARRAY_SIZE(v); i++) {
        v[i].color = color;
        v[i].u = uv[i * 2];
        v[i].v = uv[i * 2 + 1];
    }
    BeginTexturedDrawWorld(tex);
    u16 idx[6] = {0, 1, 2, 2, 0, 3};
    fn_802C8DB8(v, 4, idx, 6);
    EndTexturedDraw();
}

int IsFlipBookFrameNode(ValueNode* n) { return strcasecmp(n->GetName(), "frame") == 0; }

int IsFlipBookDefaultNode(ValueNode* n) { return strcasecmp(n->GetName(), "default") == 0; }

u32 ParseHexValueFromNode(ValueNode* n, const char* key, u32 def) {
    u32 v;
    const char* s = n->GetString(key, "");
    if (s[0] == '0' && ToLower(s[1]) == 'x') {
        sscanf(s + 2, "%x", &v);
    } else {
        v = def;
    }
    return v;
}

u32 ParseBlendFlags(ValueNode* n, u32 def) {
    u32 r = def;
    if (n->Has("blend")) {
        BlendFlag flags[4] = {{1, "uv"}, {2, "color"}, {4, "tex"}, {8, "pos"}};
        const char* s = n->GetValue("blend");
        r = 0;
        for (u32 i = 0; i < 4; i++) {
            if (strstr(s, flags[i].name)) {
                r |= flags[i].flag;
            }
        }
    }
    return r;
}

int ParseFlipFrameData(FlipFrame* f, ValueNode* n, const FlipFrame* def) {
    f->t = n->GetFloat("t", def->t);
    f->u1 = n->GetFloat("u1", def->u1);
    f->u2 = n->GetFloat("u2", def->u2);
    f->v1 = n->GetFloat("v1", def->v1);
    f->v2 = n->GetFloat("v2", def->v2);
    f->color = ParseHexValueFromNode(n, "color", def->color);
    if (n->Has("alpha")) {
        f->color &= 0x00FFFFFF;
        f->color |= n->GetIntValue("alpha") << 24;
    }
    if (n->Has("red")) {
        f->color &= 0xFF00FFFF;
        f->color |= n->GetIntValue("red") << 16;
    }
    if (n->Has("green")) {
        f->color &= 0xFFFF00FF;
        f->color |= n->GetIntValue("green") << 8;
    }
    if (n->Has("blue")) {
        f->color &= 0xFFFFFF00;
        f->color |= n->GetIntValue("blue");
    }
    if (n->Has("tex")) {
        f->tex = LoadTextureByName(n->GetValue("tex"), 0);
    } else {
        f->tex = def->tex;
    }
    if (n->Has("size")) {
        f->size = n->GetFloat("size") / 2.0f / 1.414f;
    } else {
        f->size = def->size;
    }
    (ValVec3&)f->offset = n->GetVec3Or("offset", def->offset);
    f->blend = ParseBlendFlags(n, def->blend);
    return 1;
}

void FreeFlipBookFrames(FlipBook* b) {
    if (b) {
        if (b->frames) {
            for (int i = 0; i < b->count; i++) {
                FlipFrame* f = &b->frames[i];
                if (f->tex != -1 && f->tex != -2) {
                    gxForgetTexture(f->tex);
                    f->tex = -2;
                }
            }
            delete[] b->frames;
            b->frames = 0;
        }
        delete b;
    }
}

void AddFlipBookRef(FlipBook* b) {
    if (b->refs++ == 0) {
        b->next = lbl_8055F788;
        lbl_8055F788 = b;
    }
}

void ReleaseFlipBook(FlipBook* b) {
    if (--b->refs == 0) {
        for (FlipBook** p = &lbl_8055F788; *p; p = &(*p)->next) {
            if (*p == b) {
                *p = b->next;
                break;
            }
        }
        FreeFlipBookFrames(b);
    }
}

FlipBook* FindFlipBookByName(const char* name) {
    for (FlipBook* b = lbl_8055F788; b; b = b->next) {
        if (strcasecmp(name, b->name) == 0) {
            return b;
        }
    }
    return 0;
}

int LerpByte(u8 a, u8 b, f32 t) { return (f32)a + t * ((f32)b - (f32)a); }

u32 LerpColorBytes(u32 c0, u32 c1, f32 t) {
    int b = LerpByte(c0, c1, t);
    int g = LerpByte(c0 >> 8, c1 >> 8, t);
    int r = LerpByte(c0 >> 16, c1 >> 16, t);
    int a = LerpByte(c0 >> 24, c1 >> 24, t);
    return ARGB(a, r, g, b);
}

void InitializeFlipFrame(FlipFrame* f) {
    memset(f, 0, sizeof(FlipFrame));
    f->v2 = 1.0f;
    f->u2 = 1.0f;
    f->t = 0.1f;
    f->size = 0.7072136f;
    f->tex = -1;
    f->blend = 10;
    f->color = 0xFFFFFFFF;
}

FlipBook* LoadFlipBookResource(const char* res, ValueNode* cfg) {
    int frames;
    FlipBook* b = FindFlipBookByName(res);
    if (!b) {
        int ok = 0;
        if (ResourceExists(res)) {
            ValueTable* t = LoadValueTable(res);
            FlipFrame def;
            frames = 0;
            InitializeFlipFrame(&def);
            int other = 0;
            for (;;) {
                ValueNode* n = t->GetChild(frames + other);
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
                other = 0;
                for (int i = 0; ok; i++) {
                    ValueNode* n = t->GetChild(i);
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
            FreeValueTable(t);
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

void fn_80296D28(FlipBook* b) { ReleaseFlipBook(b); }



static inline const ValVec3* FrameOffset(u32 flags, FlipFrame** fr, f32 k) {
    const ValVec3*o;
    if (flags & 8) {
        FVec off(Lerp(fr[0]->offset.x, fr[1]->offset.x, k), Lerp(fr[0]->offset.y, fr[1]->offset.y, k),
                 Lerp(fr[0]->offset.z, fr[1]->offset.z, k));
        o = &off;
    } else {
        o = &fr[0]->offset;
    }
    return o;
}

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
    FlipFrame* a = fr[0];
    FlipFrame* n = fr[1];
    f32 s = (start - t) / a->t;
    u32 flags = n->blend;
    f32 k = Ease(s);
    f32 u1 = (flags & 1) ? Lerp(a->u1, n->u1, k) : a->u1;
    f32 u2 = (flags & 1) ? Lerp(a->u2, n->u2, k) : a->u2;
    f32 v1 = (flags & 1) ? Lerp(a->v1, n->v1, k) : a->v1;
    f32 v2 = (flags & 1) ? Lerp(a->v2, n->v2, k) : a->v2;
    u32 color = (flags & 2) ? LerpColorBytes(a->color, n->color, k) : a->color;
    f32 size = (flags & 8) ? Lerp(fr[0]->size, fr[1]->size, k) : fr[0]->size;
    const ValVec3* o = FrameOffset(flags, fr, k);
    ValVec3 d = *o;
    V3 p;
    p.x = d.x + pos->x;
    p.y = d.y + pos->y;
    p.z = d.z + pos->z;
    if (flags & 4) {
        u32 rgb;
        u32 alpha = color >> 24;
        u8 a0 = LerpByte(alpha, 0, k);
        rgb = color & 0xFFFFFF;
        DrawFlipbookQuad(&p, (a0 << 24) | rgb, fr[0]->tex, size, u1, u2, v1, v2);
        DrawFlipbookQuad(&p, ((alpha - a0) << 24) | rgb, fr[1]->tex, size, u1, u2, v1, v2);
    } else {
        DrawFlipbookQuad(&p, color, fr[0]->tex, size, u1, u2, v1, v2);
    }
    return 1;
    }
    return 0;
}

f32 GetFlipBookDuration(FlipBook* b) {
    f32 total = 0.0f;
    for (int i = 0; i < b->count; i++) {
        total += b->frames[i].t;
    }
    return total;
}

}  // extern "C"
