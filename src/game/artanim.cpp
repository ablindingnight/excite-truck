// Art animations (0x802AC0E8-0x802AE2E0): keyframed UI art animations loaded from .val files
// (elements with paths of timed keys), the loaded-animation cache, the per-screen player list
// and a debug viewer. Names are guesses apart from the allocation tags, value keys and messages.
// The element player (DrawArtAnim) finds each path's current key pair, eases and interpolates
// between them and draws the element; the loader defines the element/key layouts.
// ArtAnimManager is the per-screen player list.
// Talks to: valtable, model, gtext/uitext; used by awards, crushmaster and other HUD and menu code.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/kernel.h"
#include "game/uitext.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/plainvec.h"
#include "game/quat.h"
#include <revolution/MTX/vec.h>
#include "macros.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include <math.h>

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

class ArtNode {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
    virtual const char* GetString(const char* key, const char* def);
    virtual s32 GetIntValue(const char* key);
    virtual s32 GetInt(const char* key, s32 def);
    virtual f32 GetFloat(const char* key);
};

// A name -> value mapping table entry, terminated by id 0.
struct ArtMap {
    s32 id;            // offset 0x0
    const char* name;  // offset 0x4
    s32 value;         // offset 0x8
};

// The shared end entry of a name -> value table (id 0); the game modes copy it as their tables' last row.
extern const ArtMap gBindingEnd = {0, 0, 0};

struct ArtJustify {
    const char* name;  // offset 0x0
    u32 flag;          // offset 0x4
    u8 horiz;          // offset 0x8
};

// A parent/attach transform: uniform scale and an offset.
struct ArtXform {
    f32 scale;   // offset 0x0
    f32 pos[3];  // offset 0x4
};

// One animated element ("animelem" allocations): a model (type 2) or a line of text (type 1).
struct AnimElem {
    s32 type;     // offset 0x0
    s32* dst;     // offset 0x4, receives each key's signal
    ArtXform* xform;  // offset 0x8, attach transform
    s32 handle;   // offset 0xC, model or font
    union {
        struct {
            f32 scale;   // offset 0x10
            f32 off[3];  // offset 0x14
            s32 group;   // offset 0x20
            s32* mapped;  // offset 0x24, group override
        } model;
        struct {
            u32 justify;       // offset 0x10
            u32 color;         // offset 0x14
            f32 scale;         // offset 0x18
            const char* text;  // offset 0x1C
        } text;
    };
};

// One timed key of a path.
struct ArtKey {
    ArtKey(void);
    f32 t;         // offset 0x0
    f32 scale[3];  // offset 0x4
    f32 alpha;     // offset 0x10
    f32 pos[3];    // offset 0x14
    Quat q;      // offset 0x20, rotation quaternion
    s32 curve;     // offset 0x30: linear, hermite, start, stop
    s32 signal;    // offset 0x34
};

struct ArtPath {
    s32 elem;     // offset 0x0
    s32 nKeys;    // offset 0x4
    ArtKey* keys; // offset 0x8
};

struct ArtAnim {
    char name[0x18];  // offset 0x0
    s32 refs;         // offset 0x18
    s32 nElems;       // offset 0x1C
    AnimElem* elems;   // offset 0x20
    s32 nPaths;       // offset 0x24
    ArtPath* paths;   // offset 0x28
    f32 length;       // offset 0x2C
};

struct ArtAnimEntry {
    char name[100];  // offset 0x0
    ArtAnim* anim;   // offset 0x64
    u8 active;       // offset 0x68
    u8 paused;       // offset 0x69
    f32 start_time;          // offset 0x6C
    f32 tp;          // offset 0x70
};

struct ArtListBase {
    ~ArtListBase(void) {
        items = 0;
        count = 0;
        max = 0;
    }
    int Count(void) const { return count; }
    ArtAnimEntry* At(int i) { return &items[i]; }
    ArtAnimEntry* items;  // offset 0x0
    s32 count;       // offset 0x4
    s32 max;         // offset 0x8
};

struct ArtList : public ArtListBase {
    ArtList(int n) {
        items = new ("dsa_buf") ArtAnimEntry[n];
        max = n;
        count = 0;
        buf = items;
    }
    ~ArtList(void) { delete[] buf; }
    ArtAnimEntry* buf;  // offset 0xC
};

#include "game/artplayer.h"
#include "game/ease.h"
#include "game/round.h"

extern f32 __float_epsilon[];  // FLT_EPSILON

extern "C" {
s32 SetFogEnabled(s32 mode);
void DrawWholeModel(s32 model, f32 frame[4][3]);
void DrawModelMasked(s32 model, f32 mtx[4][3], s32 a, u32 mask);
// PROVISIONAL-GTEXT-CROSSCLASS-SOURCE-ORDER: actual callee whole-equal; original relative class order unproven.
void PrintfGTextXform(s32 font, f32 x, f32 y, f32 z, u32 color, u32 justify, f32 xform[4][3], const char* fmt, f32 scale,
                 f32 xs, ...);
s32 gTextGetFont(const char* name);
void ReleaseGTextFont(s32 font);
void DrawUITextF(int x, int y, u32 color, const char* fmt, ...);
}


extern f32 gPhysicsTime;  // race clock

// Copies at most n - 1 characters and always terminates.

s32 gArtAnimCount;  // cached animation count
s32 gArtTimingSelection;  // debug selection
u32 gArtTimingStart;  // debug start time
u32 gArtTimingElapsed;
bool gArtTimingRunning;  // debug clock running
ArtAnim* gArtAnims[64];

extern "C" {

ArtMap* FindArtMapEntry(ArtMap* tab, const char* name, int id) {
    if (!tab) {
        return 0;
    }
    for (; tab->id; tab++) {
        if (tab->id == id && !strcmp(tab->name, name)) {
            return tab;
        }
    }
    return 0;
}

int ParseHexColor(const char* text) {
    int color = 0;
    if (sscanf(text, "#%x", &color) == 1) {
        return color;
    }
    return -1;
}

u32 ParseJustifyFlags(const char* text) {
    u32 flags = 0;
    int hasH = 0;
    int hasV = 0;
    ArtJustify table[8] = {
        {"left", 1, 1},   {"right", 2, 1},       {"center", 4, 1},  {"top", 8, 0},
        {"middle", 0x10, 0}, {"baseline", 0x20, 0}, {"bottom", 0x40, 0}, {0, 0, 0},
    };
    for (ArtJustify* entry = table; entry->name; entry++) {
        if (strstr(text, entry->name)) {
            flags = (entry->horiz ? flags & ~7 : flags & 7);
            flags |= entry->flag;
            hasH = hasH || entry->horiz;
            hasV = hasV || !entry->horiz;
        }
    }
    if (!hasH) {
        flags |= 4;
    }
    if (!hasV) {
        flags |= 0x10;
    }
    return flags;
}

int ReadArtNodeFloat(ArtNode* n, const char* key, f32* out) {
    if (n && n->Has(key)) {
        if (out) {
            *out = n->GetFloat(key);
        }
        return 1;
    }
    return 0;
}

f32 GetArtNodeTime(ArtNode* n, ArtNode* named, const f32* base) {
    f32 base_time = base ? *base : 0.0f;
    if (n->Has("t")) {
        const char* time_text = n->GetValue("t");
        f32 t = 0.0f;
        if (time_text[0] == '+') {
            t = base_time;
            time_text++;
        }
        if (named && named->Has(time_text)) {
            t += named->GetFloat(time_text);
        } else {
            t += (f32)atof(time_text);
        }
        return t;
    }
    return base_time;
}

f32 fn_802AC454(ArtNode* n, ArtNode* named, const f32* base) { return GetArtNodeTime(n, named, base); }

void ResetArtTiming(void) {
    gArtAnimCount = 0;
    gArtTimingStart = GetMilliseconds();
    gArtTimingElapsed = 0;
    gArtTimingSelection = 0;
    gArtTimingRunning = 1;
}

void ClearArtAnims(void) { gArtAnimCount = 0; }

// A point built in place by a constructor (as XP in interlude): the default of a GetPointOr call. Name unproven.
struct ArtXY : ValPoint {
    ArtXY(f32 x_, f32 y_) {
        x = x_;
        y = y_;
    }
};

// Loads an art animation (.val): "elem" entries (models and text) and "path" entries of timed "frame" keys, with
// optional "named_times" and a "global_transform"; integer/string placeholders are resolved through map.
// Three floats from a vector. Name unproven.
static inline void CopyF3(f32* d, const ValVec3& v) {
    d[0] = v.x;
    d[1] = v.y;
    d[2] = v.z;
}

// Quaternion from a rotation vector (angle = its length). Name unproven.
static inline void AxisQuat(Quat* q, const ValVec3& axis) {
    f32 d = PSVECDotProduct(&axis, &axis);
    if (!((f32)__fabs(d) <= __float_epsilon[0])) {
        f32 len = sqrt(d);
        f32 half = 0.5f * len;
        d = sin(half);
        f32 w = cos(half);
        f32 k2 = d / len;
        q->x = axis.x * k2;
        q->y = axis.y * k2;
        q->z = axis.z * k2;
        q->w = w;
    } else {
        q->x = 0.0f;
        q->y = 0.0f;
        q->z = 0.0f;
        q->w = 1.0f;
    }
}

#include "game/getenum.h"

ArtAnim* LoadArtAnim(const char* name, ArtMap* map) {
    ValueNode* elems[64];
    ValueNode* paths[64];
    ValueNode* frames[128];
    f32 off[3];
    ArtAnim* a = new ("artanim") ArtAnim;
    memset(a, 0, sizeof(ArtAnim));
    a->refs = 1;
    SafeStrCopy(a->name, name, 0x18);
    ValueTable* table = LoadValueTable(name);
    ValueNode* named = table->HasChild("named_times") ? table->FindChild("named_times") : 0;
    ValueNode* node;
    int nPaths;
    ValueNode* n;
    int nElems = 0;
    nPaths = 0;
    int i;
    for (i = 0; (n = table->GetChild(i)) != 0; i++) {
        if (!strcmp(n->GetName(), "elem")) {
            elems[nElems++] = n;
        } else if (!strcmp(n->GetName(), "path")) {
            paths[nPaths++] = n;
        }
    }
    a->nElems = nElems;
    a->elems = new ("animelem") AnimElem[nElems];
    a->nPaths = nPaths;
    a->paths = new ("animpath") ArtPath[nPaths];
    for (int i = 0; i < nElems; i++) {
        node = elems[i];
        AnimElem* e = &a->elems[i];
        const char* type = node->GetValue("type");
        memset(e, 0, sizeof(AnimElem));
        if (!strcmp(type, "model")) {
            e->type = 2;
            const char* model = node->GetValue("model");
            ArtMap* m = FindArtMapEntry(map, model, 4);
            if (m) {
                model = (const char*)m->value;
            }
            e->handle = mrModelLoad(model, 0, 0);
            e->model.scale = node->GetFloat("scale", 1.0f);
            const ValVec3& off = node->GetVec3Or("offset", ValV3(0.0f, 0.0f, 0.0f));
            e->model.off[0] = off.x;
            e->model.off[1] = off.y;
            e->model.off[2] = off.z;
            // The point objects are temporaries in statement order (retail stack: the default built in place, its
            // by-value copy, the result); each result is then copied into its named local.
            ValPoint xy = CopyValPoint(node->GetPointOr("xy", ValPoint(ArtXY(0.0f, 0.0f))));
            e->model.off[0] = e->model.off[0] + xy.x;
            e->model.off[1] = e->model.off[1] - xy.y;
            e->model.group = node->GetInt("group", -1);
            e->model.mapped = 0;
            const char* group_mapping = node->GetString("group_mapping", 0);
            if (group_mapping) {
                if ((m = FindArtMapEntry(map, group_mapping, 3)) != 0) {
                    e->dst = (s32*)m->value;
                }
                if ((m = FindArtMapEntry(map, group_mapping, 5)) != 0) {
                    e->xform = (ArtXform*)m->value;
                }
                if ((m = FindArtMapEntry(map, group_mapping, 2)) != 0) {
                    e->model.mapped = (s32*)m->value;
                } else {
                    DebugPrint("artanim: unmapped integer %s", group_mapping);
                }
            }
        } else if (!strcmp(type, "text")) {
            e->type = 1;
            if (strcmp("overlay.gtx", node->GetValue("font"))) {
                e->handle = gTextGetFont(node->GetValue("font"));
                e->text.scale = node->GetFloat("scale", 1.0f);
            } else {
                e->handle = gTextGetFont("uifnt_o.gtx");
                e->text.scale = 0.73333335f * node->GetFloat("scale", 1.0f);
            }
            e->text.color = ParseHexColor(node->GetString("color", ""));
            e->text.justify = ParseJustifyFlags(node->GetString("justify", "center_middle"));
            e->text.text = node->GetValue("text");
            if (e->text.text[0] == '#') {
                ArtMap* m;
                if ((m = FindArtMapEntry(map, e->text.text + 1, 3)) != 0) {
                    e->dst = (s32*)m->value;
                }
                if ((m = FindArtMapEntry(map, e->text.text + 1, 5)) != 0) {
                    e->xform = (ArtXform*)m->value;
                }
                if ((m = FindArtMapEntry(map, e->text.text + 1, 1)) != 0) {
                    e->text.text = (const char*)m->value;
                } else {
                    DebugPrint("artanim: unmapped string %s", e->text.text + 1);
                }
            }
        } else {
            GamePanic("artanim: unknown elem type %s", type);
        }
    }
    // The path loops count with the local nPaths (retail CTR loop); possible once the 12-byte vectors became
    // helper temporaries (77f163d8c) and freed the register the earlier form spilled.
    for (int i = 0; i < nPaths; i++) {
        ArtPath* path = &a->paths[i];
        int nFrames;
        ValueNode* path_node = paths[i];
        int k;
        path->elem = path_node->GetIntValue("elem_idx");
        const ValPoint pxy = CopyValPoint(path_node->GetPointOr("xy", ValPoint(ArtXY(0.0f, 0.0f))));
        f32 t0 = GetArtNodeTime((ArtNode*)path_node, (ArtNode*)named, 0);
        nFrames = 0;
        ValueNode* c;
        for (int j = 0; (c = path_node->GetChildAt(j)) != 0; j++) {
            if (!strcmp(c->GetName(), "frame")) {
                frames[nFrames++] = c;
            }
        }
        path->nKeys = nFrames;
        path->keys = new ("artframe") ArtKey[nFrames];
        for (k = 0; k < nFrames; k++) {
            
            ArtKey* key = &path->keys[k];
            ArtKey* prev = k > 0 ? &path->keys[k - 1] : 0;
            n = frames[k];
            key->t = t0 + fn_802AC454((ArtNode*)n, (ArtNode*)named, &prev->t);
            if (n->Has("spin")) {
                AxisQuat(&key->q, ValV3(0.0f, 0.0f, -(0.017453292f * n->GetFloat("spin", 0.0f))));
            } else {
                const char* q = n->GetString("q", "0,0,0,1");
                if (sscanf(q, "%f,%f,%f,%f", &key->q.x, &key->q.y, &key->q.z, &key->q.w) != 4) {
                    GamePanic("artanim: bad quaternion %s in %s", q, name);
                }
            }
            if (n->Has("xy")) {
                ValPoint v = CopyValPoint(n->GetPoint("xy"));
                v.x = v.x + pxy.x;
                v.y = v.y + pxy.y;
                key->pos[0] = v.x - 320.0f;
                key->pos[1] = 240.0f - v.y;
                key->pos[2] = 0.0f;
            } else if (n->Has("offset")) {
                CopyF3(key->pos, n->GetVec3("offset"));
                key->pos[0] = key->pos[0] + (pxy.x - 320.0f);
                key->pos[1] = key->pos[1] + (240.0f - pxy.y);
            } else {
                CopyF3(key->pos, prev ? *(const ValVec3*)prev->pos : ValV3(0.0f, 0.0f, 0.0f));
            }
            if (n->Has("scale3")) {
                CopyF3(key->scale, n->GetVec3("scale3"));
            } else if (n->Has("scale")) {
                f32 s = n->GetFloat("scale");
                key->scale[0] = s;
                key->scale[1] = s;
                key->scale[2] = s;
            } else if (prev) {
                key->scale[0] = prev->scale[0];
                key->scale[1] = prev->scale[1];
                key->scale[2] = prev->scale[2];
            } else {
                key->scale[0] = 1.0f;
                key->scale[1] = 1.0f;
                key->scale[2] = 1.0f;
            }
            key->alpha = n->GetFloat("alpha", prev ? prev->alpha : 1.0f);
            key->curve = GetEnumOr(n, "curve", "linear\0hermite\0start\0stop\0", prev ? prev->curve : 0);
            key->signal = n->GetInt("signal", prev ? prev->signal : 0);
        }
    }
    if (table->HasChild("global_transform")) {
        ValueNode* global_node = table->FindChild("global_transform");
        if (global_node->Has("xy")) {
            ValPoint v = CopyValPoint(global_node->GetPoint("xy"));
            off[0] = v.x;
            off[1] = -v.y;
            off[2] = 0.0f;
        } else if (global_node->Has("offset")) {
            CopyF3(off, global_node->GetVec3("offset"));
        } else {
            off[0] = 0.0f;
            off[1] = 0.0f;
            off[2] = 0.0f;
        }
        f32 scale = global_node->GetFloat("scale", 1.0f);
        f32 alpha = global_node->GetFloat("alpha", 1.0f);
        for (int i = 0; i < nPaths; i++) {
            ArtPath* path = &a->paths[i];
            for (int k = 0; k < path->nKeys; k++) {
                ArtKey* key = &path->keys[k];
                key->pos[0] = key->pos[0] + off[0];
                key->pos[1] = key->pos[1] + off[1];
                key->pos[2] = key->pos[2] + off[2];
                key->scale[0] = key->scale[0] * scale;
                key->scale[1] = key->scale[1] * scale;
                key->scale[2] = key->scale[2] * scale;
                key->alpha = key->alpha * alpha;
            }
        }
    }
    a->length = 0.0f;
    for (int i = 0; i < a->nPaths; i++) {
        ArtPath* path = &a->paths[i];
        f32 last = path->keys[path->nKeys - 1].t;
        f32 lengthv = a->length;
        a->length = lengthv > last ? lengthv : last;
    }
    ReadArtNodeFloat((ArtNode*)named, "__anim_end__", &a->length);
    FreeValueTable(table);
    gArtAnims[gArtAnimCount++] = a;
    return a;
}

}  // extern "C"

ArtKey::ArtKey(void) {}

extern "C" {

void ReleaseArtAnim(ArtAnim* a) {
    if (--a->refs > 0) {
        return;
    }
    gArtAnimCount--;
    int i;
    for (i = 0; i < a->nElems; i++) {
        AnimElem* elem = &a->elems[i];
        if (elem->type == 1) {
            ReleaseGTextFont(elem->handle);
        } else if (elem->type == 2) {
            mrModelUnload(elem->handle);
        }
    }
    for (i = 0; i < a->nPaths; i++) {
        delete[] a->paths[i].keys;
    }
    if (a->elems) {
        delete[] a->elems;
    }
    if (a->paths) {
        delete[] a->paths;
    }
    delete a;
}

void UpdateArtAnimSignals(ArtAnim* a, f32 t) {
    int i;
    s32* dst;
    ArtPath* path;
    int k;
    for (i = 0; i < a->nPaths; i++) {
        path = &a->paths[i];
        for (k = 0; k < path->nKeys - 1; k++) {
            ArtKey* key = &path->keys[k];
            ArtKey* next = &path->keys[k + 1];
            if (t >= key->t && t <= 0.001f + next->t) {
                dst = a->elems[path->elem].dst;
                if (dst) {
                    *dst = key->signal;
                }
                break;
            }
        }
    }
}



// out = in * m (row vector; m's first three rows), safe when out aliases in.
static inline void MulVec(f32* out, const f32* in, f32 m[4][3]) {
    if (out == in) {
        f32 x = Dot3(in[0], m[0][0], in[1], m[1][0], in[2], m[2][0]);
        f32 y = Dot3(in[0], m[0][1], in[1], m[1][1], in[2], m[2][1]);
        f32 z = Dot3(in[0], m[0][2], in[1], m[1][2], in[2], m[2][2]);
        out[0] = x;
        out[1] = y;
        out[2] = z;
    } else {
        out[0] = Dot3(in[0], m[0][0], in[1], m[1][0], in[2], m[2][0]);
        out[1] = Dot3(in[0], m[0][1], in[1], m[1][1], in[2], m[2][1]);
        out[2] = Dot3(in[0], m[0][2], in[1], m[1][2], in[2], m[2][2]);
    }
}

// Draws every path's element at time t: the two keys around t are blended along the key's curve (position, scale
// and alpha linearly, rotation by slerp) into a matrix, under the optional parent transform.
void DrawArtAnim(const ArtAnim* a, f32 t, ArtXform* parent) {
    f32 m[4][3];
    Quat q;
    ValVec3 pos;
    ValVec3 scale;
    f32 off[3];
    s32 save = SetFogEnabled(0);
    for (int i = 0; i < a->nPaths; i++) {
        ArtPath* path = &a->paths[i];
        for (int k = 0; k < path->nKeys - 1; k++) {
            ArtKey* from_key = &path->keys[k];
            ArtKey* to_key = &path->keys[k + 1];
            if (t >= from_key->t && t <= 0.001f + to_key->t) {
                f32 u = LerpRange(from_key->t, to_key->t, 0.0f, 1.0f, t);
                if (from_key->curve == 1) {
                    u = Ease(u);
                } else if (from_key->curve == 2) {
                    u = u * u;
                } else if (from_key->curve == 3) {
                    u = 1.0f - (1.0f - u) * (1.0f - u);
                }
                QuatSlerp(&q, &from_key->q, &to_key->q, u);
                // Existing complete Vec3 interpolation installation, as exact Path LerpPos.
                pos.Set(Lerp(from_key->pos[0], to_key->pos[0], u),
                        Lerp(from_key->pos[1], to_key->pos[1], u),
                        Lerp(from_key->pos[2], to_key->pos[2], u));
                f32 parent_scale = parent ? parent->scale : 1.0f;
                if (parent) {
                    pos.x = pos.x + parent->pos[0];
                    pos.y = pos.y + parent->pos[1];
                    pos.z = pos.z + parent->pos[2];
                }
                WriteQuaternionMatrix(&m[0][0], &q);
                m[3][0] = pos.x * parent_scale;
                m[3][1] = pos.y * parent_scale;
                m[3][2] = pos.z * parent_scale;
                f32 alpha = Lerp(from_key->alpha, to_key->alpha, u);
                scale.Set(Lerp(from_key->scale[0], to_key->scale[0], u),
                          Lerp(from_key->scale[1], to_key->scale[1], u),
                          Lerp(from_key->scale[2], to_key->scale[2], u));
                AnimElem* e = &a->elems[path->elem];
                f32 elem_scale = 1.0f;
                if (e->xform) {
                    ArtXform* elem_xform = e->xform;
                    m[3][0] = m[3][0] + elem_xform->pos[0] * parent_scale;
                    m[3][1] = m[3][1] + elem_xform->pos[1] * parent_scale;
                    m[3][2] = m[3][2] + elem_xform->pos[2] * parent_scale;
                    elem_scale *= e->xform->scale;
                }
                if (e->type == 2) {
                    MulVec(off, e->model.off, m);
                    m[3][0] = m[3][0] + off[0];
                    m[3][1] = m[3][1] + off[1];
                    m[3][2] = m[3][2] + off[2];
                    f32 sx = elem_scale * (parent_scale * (scale.x * e->model.scale));
                    m[0][0] = m[0][0] * sx;
                    m[0][1] = m[0][1] * sx;
                    m[0][2] = m[0][2] * sx;
                    f32 sy = elem_scale * (parent_scale * (scale.y * e->model.scale));
                    m[1][0] = m[1][0] * sy;
                    m[1][1] = m[1][1] * sy;
                    m[1][2] = m[1][2] * sy;
                    f32 sz = elem_scale * (parent_scale * (scale.z * e->model.scale));
                    m[2][0] = m[2][0] * sz;
                    m[2][1] = m[2][1] * sz;
                    m[2][2] = m[2][2] * sz;
                    SetDrawAlpha(alpha);
                    s32 group = e->model.mapped ? *e->model.mapped : e->model.group;
                    if (group < 0) {
                        DrawWholeModel(e->handle, m);
                    } else {
                        DrawModelMasked(e->handle, m, -1, 1 << group);
                    }
                    ResetTevAlpha();
                } else if (e->type == 1) {
                    u32 text_color = e->text.color;
                    f32 av = alpha * (f32)(text_color >> 24);
                    int text_alpha = ClampByte(Round(av));
                    PrintfGTextXform(e->handle, 0.0f, 0.0f, 0.0f,
                                ARGB(text_alpha, text_color >> 16, text_color >> 8, text_color),
                                e->text.justify, m, "%s", elem_scale * (parent_scale * (scale.x * e->text.scale)), 1.0f,
                                e->text.text);
                }
                break;
            }
        }
    }
    SetFogEnabled(save);
}

void DrawArtAnimViewer(void) {
    u32 now = GetMilliseconds();
    if (gArtTimingRunning) {
        gArtTimingStart = now - gArtTimingElapsed;
    }
    f32 t = 0.001f * (s32)(now - gArtTimingStart);
    BeginUIText();
    DrawUIRect(0, 0, 300, 50, 0xC0000000);
    int valid = 0;
    if (gArtTimingSelection >= 0 && gArtTimingSelection < gArtAnimCount) {
        valid = 1;
    }
    DrawUITextF(10, 10, 0xC0FFFFFF, "ANIM: %d      %s", gArtTimingSelection,
                valid ? gArtAnims[gArtTimingSelection]->name : "");
    DrawUITextF(10, 30, 0xC0FFFFFF, "t: %1.1f", t);
    EndUITextDraw();
    if (gArtTimingSelection >= 0 && gArtTimingSelection < gArtAnimCount) {
        DrawArtAnim(gArtAnims[gArtTimingSelection], t, 0);
    }
}

int HandleArtTimingKey(int key) {
    switch (key) {
    case '[': {
        int i = gArtTimingSelection - 1;
        gArtTimingSelection = i < -1 ? -1 : i;
        return 1;
    }
    case ']': {
        int last = gArtAnimCount - 1;
        gArtTimingSelection = MIN(last, gArtTimingSelection + 1);
        return 1;
    }
    case '"':
        gArtTimingStart = GetMilliseconds();
        gArtTimingElapsed = 0;
        return 1;
    case '\'':
        gArtTimingRunning = !gArtTimingRunning;
        if (gArtTimingRunning) {
            gArtTimingElapsed = GetMilliseconds() - gArtTimingStart;
        }
        return 1;
    }
    return 0;
}

}  // extern "C"

ArtAnimManager::ArtAnimManager(int n) {
    list = new ("anim_list") ArtList(n);
    t = gPhysicsTime;
}

// Releases the animations, last entry first, and empties the list. It has to be an inline with the count read
// through the list's accessor: that keeps the counter an object of its own, numbered above the loop's offset walker
// (helper and accessor names unproven).
inline void ArtAnimManager::FreeAnims(void) {
    for (int i = list->Count(); i-- > 0;) {
        ReleaseArtAnim(list->At(i)->anim);
    }
    list->count = 0;
}

ArtAnimManager::~ArtAnimManager(void) {
    FreeAnims();
    ArtList* l = list;
    if (l) {
        l->~ArtList();
        operator delete(l);
    }
}

int ArtAnimManager::Add(const char* name, int map) {
    ArtAnim* anim = LoadArtAnim(name, (ArtMap*)map);
    if (anim) {
        int k;
        char* dst_name;
        ArtAnimEntry* item;
        item = &list->items[list->count++];
        dst_name = item->name;
        k = 100;
        while ((*dst_name++ = *name++) != 0) {
            if (--k <= 0) {
                dst_name[-1] = 0;
                break;
            }
        }
        item->anim = anim;
        item->active = 0;
        item->paused = 0;
        return list->count - 1;
    }
    return -1;
}

void ArtAnimManager::Start(int i) {
    ArtAnimEntry* item = &list->items[i];
    if (!item->active) {
        item->active = 1;
        item->paused = 0;
        item->start_time = gPhysicsTime;
    }
}

void ArtAnimManager::PauseAnim(int i) {
    ArtAnimEntry* item = &list->items[i];
    if (!item->paused) {
        if (!item->active) {
            DebugPrint("ArtAnimManager: PauseAnim(%d) called, but %d is not running!", i, i);
            item->active = 1;
            item->start_time = t;
        }
        item->paused = 1;
        item->tp = t;
    }
}

void ArtAnimManager::Resume(int i) {
    ArtAnimEntry* item = &list->items[i];
    if (item->paused) {
        item->paused = 0;
    }
}

void ArtAnimManager::StopAll(void) {
    for (int i = 0; i < list->count; i++) {
        list->items[i].active = 0;
    }
}

void ArtAnimManager::SkipToEnd(void) {
    for (int i = 0; i < list->count; i++) {
        if (list->items[i].active) {
            list->items[i].start_time = t - list->items[i].anim->length;
        }
    }
}

void ArtAnimManager::Update(void) {
    t = gPhysicsTime;
    for (int i = 0; i < list->count; i++) {
        ArtAnimEntry* item = &list->items[i];
        if (item->paused) {
            item->start_time += t - item->tp;
            item->tp = t;
        }
        if (item->active) {
            UpdateArtAnimSignals(item->anim, t - item->start_time);
        }
    }
}

void ArtAnimManager::Draw(ArtXform* xf) {
    for (int i = 0; i < list->count; i++) {
        ArtAnimEntry* item = &list->items[i];
        if (item->active) {
            DrawArtAnim(item->anim, t - item->start_time, xf);
        }
    }
}
