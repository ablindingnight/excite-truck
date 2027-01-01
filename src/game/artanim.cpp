// Moves models and text on race finish screens and record displays. Each screen supplies the values
// to show, such as text or the model group to draw, and keeps its own list of animations.
// 1. Each Add loads a fresh .val animation. A path names an element by index and lists frames, each with
//    a time written as a number or a name. The path's own start time is added to every frame. A relative
//    time counts from the previous frame, which already includes that start, so the start gets added again.
// 2. The manager measures elapsed physics time from Start. While paused it moves the start time forward
//    on each update, holding the animation in place. StopAll makes the entries inactive.
// 3. For each path, Update finds the pair of frames around the current time and writes the earlier
//    frame's signal to any bound destination. Draw finds the same pair and uses the earlier frame's curve
//    to blend position, size, rotation and opacity. A path with no such pair draws nothing.
// 4. Destroying the manager releases its animations. On the last release of an animation, the game frees
//    its keyframes and releases its models and fonts. Models and fonts still in use elsewhere stay loaded.
// Unused: the viewer can select loaded animations by index, but the game never switches to its screen.
// Talks to: awards, betarace, crushmaster, ringchal, zone, efxman, valtable, model, gtext.
#include "game/mem.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/artanim.h"

struct GTextFont;
#include "game/physics.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/gtext.h"
#include "game/vidsetup.h"
#include "game/kernel.h"
#include "game/uitext.h"
#include "game/timedkey.h"
#include "game/model.h"
#include "game/vecmul.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/v2.h"
#include "game/halfblack.h"
#include "game/plainvec.h"
#include "game/quat.h"
#include <revolution/MTX/vec.h>
#include "macros.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include <math.h>


// A name -> value mapping table entry, terminated by id 0.
#include "game/valuebinding.h"

// The shared end entry of a name -> value table (id 0); the game modes copy it as their tables' last row.
extern const ValueBinding gBindingEnd = {0, 0, 0};

struct ArtJustify {
    // Word looked for anywhere in the justify string (strstr).
    const char* name;  // offset 0x0
    // Justify bits ORed in when name is found.
    u32 flag;          // offset 0x4
    // Nonzero for a horizontal word: a match first clears bits 0-2; otherwise it keeps only those.
    u8 horiz;          // offset 0x8
};

#include "game/artplayer.h"

// One animated element ("animelem" allocations): a model (type 2) or a line of text (type 1).
struct AnimElem {
    s32 type;     // offset 0x0
    s32* dst;     // offset 0x4, receives each key's signal
    ArtXform* xform;  // offset 0x8, attach transform
    union {  // offset 0xC
        s32 modelHandle;
        GTextFont* fontHandle;
    };
    union {
        struct {
            // "scale", default 1, multiplied into the path key's scale when drawn.
            f32 scale;   // offset 0x10
            // "offset" plus "xy" (its y negated), rotated by the element's matrix when drawn.
            Vec off;       // offset 0x14
            // "group", default -1: the only group drawn, or the whole model when negative; mapped overrides it.
            s32 group;   // offset 0x20
            s32* mapped;  // offset 0x24, group override
        } model;
        struct {
            // Flags parsed from "justify", default "center_middle", passed to the text print.
            u32 justify;       // offset 0x10
            // Parsed from the "color" hex string; the top byte scales the alpha.
            u32 color;         // offset 0x14
            // "scale", default 1, times 11/15 when the font is "overlay.gtx" (drawn with "uifnt_o.gtx").
            f32 scale;         // offset 0x18
            // The "text" value; "#name" takes the string mapped to name, if there is one.
            const char* text;  // offset 0x1C
        } text;
    };
};

// One timed key of a path.
struct ArtKey : TimedKey {
    ArtKey(void);
    // "scale3", else "scale", else the previous key's, else 1; then global_transform scales it.
    ValVec3 scale;  // offset 0x4
    // "alpha", else the previous key's, else 1; then global_transform multiplies it.
    f32 alpha;     // offset 0x10
    // Screen-centred, y up. Uses xy or offset with path xy, else the previous position. Global offset applies last.
    ValVec3 pos;    // offset 0x14
    Quat q;      // offset 0x20, rotation quaternion
    s32 curve;     // offset 0x30: linear, hermite, start, stop
    // First matching interval writes this to dst through next time + 0.001. The final key cannot send a signal.
    s32 signal;    // offset 0x34
};

struct ArtPath {
    // Index into the ArtAnim's elems of the element this path moves ("elem_idx").
    s32 elem;     // offset 0x0
    // Number of keys: the path's "frame" entries.
    s32 nKeys;    // offset 0x4
    // The path's nKeys timed keys in file order; freed by ReleaseArtAnim.
    ArtKey* keys; // offset 0x8
};

struct ArtAnim {
    // Name truncated to 23 characters. Only the art animation viewer reads it, and no game route opens mode 16.
    char name[0x18];  // offset 0x0
    // Set to 1 by LoadArtAnim and never raised; ReleaseArtAnim frees the anim when it drops to 0.
    s32 refs;         // offset 0x18
    // Number of elems: the file's "elem" entries.
    s32 nElems;       // offset 0x1C
    // The models and texts that the paths move and DrawArtAnim draws.
    AnimElem* elems;   // offset 0x20
    // Number of paths: the file's "path" entries.
    s32 nPaths;       // offset 0x24
    // The nPaths paths, each the timed keys of one element.
    ArtPath* paths;   // offset 0x28
    // Largest last-key time across paths, starting at zero, unless __anim_end__ overrides it. Used by SkipToEnd.
    f32 length;       // offset 0x2C
};

struct ArtAnimEntry {
    // Name passed to Add; only written.
    char name[100];  // offset 0x0
    // The loaded animation, this entry's own copy; released by ~ArtAnimManager.
    ArtAnim* anim;   // offset 0x64
    // Set by Start or PauseAnim, cleared by Add and StopAll; only active entries write signals and draw.
    u8 active;       // offset 0x68
    // While set, Update holds its time. Set by PauseAnim; cleared by Add, Resume and Start of an inactive entry.
    u8 paused;       // offset 0x69
    // Start takes physics time when inactive. Pausing slides this origin forward. SkipToEnd sets it to t minus length.
    f32 start_time;          // offset 0x6C
    // While paused: the manager's t of the last pause or Update; Update adds the time since to start_time.
    f32 tp;          // offset 0x70
};

// A manager's animations. A class of its own: its delete has one more level than the shared array's.
struct ArtList : DynamicSimpleArray<ArtAnimEntry> {
    // Reserves the manager's animation slots, sixteen for record displays, two for Excite and one for each other event.
    ArtList(int n) : DynamicSimpleArray<ArtAnimEntry>(n) {}
};

#include "game/ease.h"
#include "game/round.h"
#include "game/getenum.h"





s32 gArtAnimCount;  // cached animation count
s32 gArtTimingSelection;  // debug selection
u32 gArtTimingStart;  // debug start time
u32 gArtTimingElapsed;
bool gArtTimingRunning;  // debug clock running
ArtAnim* gArtAnims[64];

// Returns tab's entry of type id named name (strcmp), or 0, also when tab is NULL; a table ends at type 0.
ValueBinding* FindArtMapEntry(ValueBinding* tab, const char* name, int id) {
    if (!tab) {
        return 0;
    }
    for (; tab->type; tab++) {
        if (tab->type == id && !strcmp(tab->name, name)) {
            return tab;
        }
    }
    return 0;
}

// LoadArtAnim reads a text colour in hexadecimal after a leading #, or -1 on failure.
int ParseHexColor(const char* text) {
    int color = 0;
    if (sscanf(text, "#%x", &color) == 1) {
        return color;
    }
    return -1;
}

// Turns a justify string such as "center_middle" into one horizontal and one vertical flag (the later word in the
// table wins), center and middle by default.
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

// Tests for a float key and copies its value only when given an output
// pointer. A missing key leaves the animation's computed length intact.
int ReadArtNodeFloat(ValueNode* n, const char* key, f32* out) {
    if (n && n->Has(key)) {
        if (out) {
            *out = n->GetFloat(key);
        }
        return 1;
    }
    return 0;
}

// Reads "t" by name or as a number. A leading '+' adds the base. Missing "t" returns the base (0 without one).
// LoadArtAnim adds path time t0 to every key. On the first key it relies on t at offset zero to pass a null
// base via &prev->t. On later keys, '+' or missing "t" uses the previous time, which already includes t0,
// so the path time is added again.
f32 GetArtNodeTime(ValueNode* n, ValueNode* named, const f32* base) {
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

// Resolves names or numbers before the path offset. A plus adds to the prior time and missing t reuses it.
f32 ArtGetKeyTime(ValueNode* n, ValueNode* named, const f32* base) { return GetArtNodeTime(n, named, base); }

// InitEfxSystems starts the art timer and clears elapsed time, selection and
// the animation count.
void ResetArtTiming(void) {
    gArtAnimCount = 0;
    gArtTimingStart = GetMilliseconds();
    gArtTimingElapsed = 0;
    gArtTimingSelection = 0;
    gArtTimingRunning = 1;
}

// Forgets the registered animation count at effects shutdown. Managers release their own animation references.
void ClearArtAnims(void) { gArtAnimCount = 0; }

// Quaternion from a rotation vector (angle = its length).
static inline void AxisQuat(Quat* q, const ValVec3& axis) {
    f32 d = PSVECDotProduct(&axis, &axis);
    if (!(FAbs(d) <= FLT_EPSILON)) {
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

// Loads an art animation (.val): "elem" entries (models and text) and "path" entries of timed "frame" keys, with
// optional "named_times" and a "global_transform"; integer/string placeholders are resolved through map. The new
// ArtAnim (one reference) is added to gArtAnims; its length is the last key time unless "__anim_end__" is named.
ArtAnim* LoadArtAnim(const char* name, ValueBinding* map) {
    ValueNode* elems[64];
    ValueNode* paths[64];
    ValueNode* frames[128];
    ValVec3 off;
    // Allocate ArtAnim, load its value table, and collect elem and path child nodes.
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
    // Parse each animation element (3D model or styled text) and resolve map bindings.
    for (int i = 0; i < nElems; i++) {
        node = elems[i];
        AnimElem* e = &a->elems[i];
        const char* type = node->GetValue("type");
        memset(e, 0, sizeof(AnimElem));
        if (!strcmp(type, "model")) {
            e->type = 2;
            const char* model = node->GetValue("model");
            ValueBinding* m = FindArtMapEntry(map, model, 4);
            if (m) {
                model = (const char*)m->ptr;
            }
            e->modelHandle = mrModelLoad(model, 0, 0);
            e->model.scale = node->GetFloat("scale", 1.0f);
            const ValVec3& off = node->GetVec3Or("offset", ValV3(0.0f, 0.0f, 0.0f));
            e->model.off.x = off.x;
            e->model.off.y = off.y;
            e->model.off.z = off.z;
            // The point objects are temporaries in statement order; each result is then copied into its named local.
            V2C xy = node->GetPointOr("xy", ValPoint(V2C(0.0f, 0.0f)));
            e->model.off.x = e->model.off.x + xy.x;
            e->model.off.y = e->model.off.y - xy.y;
            e->model.group = node->GetInt("group", -1);
            e->model.mapped = 0;
            const char* group_mapping = node->GetString("group_mapping", 0);
            if (group_mapping) {
                if ((m = FindArtMapEntry(map, group_mapping, 3)) != 0) {
                    e->dst = (s32*)m->ptr;
                }
                if ((m = FindArtMapEntry(map, group_mapping, 5)) != 0) {
                    e->xform = (ArtXform*)m->ptr;
                }
                if ((m = FindArtMapEntry(map, group_mapping, 2)) != 0) {
                    e->model.mapped = (s32*)m->ptr;
                } else {
                    DebugPrint("artanim: unmapped integer %s", group_mapping);
                }
            }
        } else if (!strcmp(type, "text")) {
            e->type = 1;
            if (strcmp("overlay.gtx", node->GetValue("font"))) {
                e->fontHandle = gTextGetFont(node->GetValue("font"));
                e->text.scale = node->GetFloat("scale", 1.0f);
            } else {
                e->fontHandle = gTextGetFont("uifnt_o.gtx");
                e->text.scale = 11.0f / 15.0f * node->GetFloat("scale", 1.0f);
            }
            e->text.color = ParseHexColor(node->GetString("color", ""));
            e->text.justify = ParseJustifyFlags(node->GetString("justify", "center_middle"));
            e->text.text = node->GetValue("text");
            if (e->text.text[0] == '#') {
                ValueBinding* m;
                if ((m = FindArtMapEntry(map, e->text.text + 1, 3)) != 0) {
                    e->dst = (s32*)m->ptr;
                }
                if ((m = FindArtMapEntry(map, e->text.text + 1, 5)) != 0) {
                    e->xform = (ArtXform*)m->ptr;
                }
                if ((m = FindArtMapEntry(map, e->text.text + 1, 1)) != 0) {
                    e->text.text = (const char*)m->ptr;
                } else {
                    DebugPrint("artanim: unmapped string %s", e->text.text + 1);
                }
            }
        } else {
            GamePanic("artanim: unknown elem type %s", type);
        }
    }
    // The path loops count with the local nPaths.
    for (int i = 0; i < nPaths; i++) {
        // Parse keyframe timing, rotation, position, scale, alpha, and curve for this path.
        ArtPath* path = &a->paths[i];
        int nFrames;
        ValueNode* path_node = paths[i];
        int k;
        path->elem = path_node->GetIntValue("elem_idx");
        const V2C pxy = path_node->GetPointOr("xy", ValPoint(V2C(0.0f, 0.0f)));
        f32 t0 = GetArtNodeTime(path_node, named, 0);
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
            key->t = t0 + ArtGetKeyTime(n, named, &prev->t);
            if (n->Has("spin")) {
                AxisQuat(&key->q, ValV3(0.0f, 0.0f, -DegToRad(n->GetFloat("spin", 0.0f))));
            } else {
                const char* q = n->GetString("q", "0,0,0,1");
                if (sscanf(q, "%f,%f,%f,%f", &key->q.x, &key->q.y, &key->q.z, &key->q.w) != 4) {
                    GamePanic("artanim: bad quaternion %s in %s", q, name);
                }
            }
            // Missing position, scale, alpha, curve and signal use the previous key, or defaults on the first key.
            if (n->Has("xy")) {
                V2C v = n->GetPoint("xy");
                AddVector2D(&v, &v, &pxy);
                key->pos.x = v.x - 320.0f;
                key->pos.y = 240.0f - v.y;
                key->pos.z = 0.0f;
            } else if (n->Has("offset")) {
                key->pos.Set(n->GetVec3("offset"));
                key->pos.x = key->pos.x + (pxy.x - 320.0f);
                key->pos.y = key->pos.y + (240.0f - pxy.y);
            } else {
                key->pos.Set(prev ? prev->pos : ValV3(0.0f, 0.0f, 0.0f));
            }
            if (n->Has("scale3")) {
                key->scale.Set(n->GetVec3("scale3"));
            } else if (n->Has("scale")) {
                f32 s = n->GetFloat("scale");
                key->scale.x = s;
                key->scale.y = s;
                key->scale.z = s;
            } else if (prev) {
                key->scale.x = prev->scale.x;
                key->scale.y = prev->scale.y;
                key->scale.z = prev->scale.z;
            } else {
                key->scale.x = 1.0f;
                key->scale.y = 1.0f;
                key->scale.z = 1.0f;
            }
            key->alpha = n->GetFloat("alpha", prev ? prev->alpha : 1.0f);
            key->curve = GetEnumOr(n, "curve", "linear\0hermite\0start\0stop\0", prev ? prev->curve : 0);
            key->signal = n->GetInt("signal", prev ? prev->signal : 0);
        }
    }
    // Apply optional global offset, scale, and alpha multiplier to every path keyframe.
    if (table->HasChild("global_transform")) {
        ValueNode* global_node = table->FindChild("global_transform");
        if (global_node->Has("xy")) {
            V2C v = global_node->GetPoint("xy");
            off.x = v.x;
            off.y = -v.y;
            off.z = 0.0f;
        } else if (global_node->Has("offset")) {
            off.Set(global_node->GetVec3("offset"));
        } else {
            off.x = 0.0f;
            off.y = 0.0f;
            off.z = 0.0f;
        }
        f32 scale = global_node->GetFloat("scale", 1.0f);
        f32 alpha = global_node->GetFloat("alpha", 1.0f);
        for (int i = 0; i < nPaths; i++) {
            ArtPath* path = &a->paths[i];
            for (int k = 0; k < path->nKeys; k++) {
                ArtKey* key = &path->keys[k];
                AddVec3(&key->pos, key->pos, off);
                ScaleVector(&key->scale, key->scale, scale);
                key->alpha = key->alpha * alpha;
            }
        }
    }
    // Compute total animation duration from the last keyframe and register the ArtAnim.
    a->length = 0.0f;
    for (int i = 0; i < a->nPaths; i++) {
        ArtPath* path = &a->paths[i];
        a->length = MaxF(a->length, path->keys[path->nKeys - 1].t);
    }
    ReadArtNodeFloat(named, "__anim_end__", &a->length);
    FreeValueTable(table);
    gArtAnims[gArtAnimCount++] = a;
    return a;
}

// The loader sets time and rotation. Spin takes priority over q. Without either, it uses the identity rotation.
ArtKey::ArtKey(void) {}

// Drops a reference to a; at the last, lowers gArtAnimCount (its gArtAnims slot stays), releases its fonts and
// models and frees it. ~ArtAnimManager calls it.
void ReleaseArtAnim(ArtAnim* a) {
    if (--a->refs > 0) {
        return;
    }
    gArtAnimCount--;
    int i;
    for (i = 0; i < a->nElems; i++) {
        AnimElem* elem = &a->elems[i];
        if (elem->type == 1) {
            ReleaseGTextFont(elem->fontHandle);
        } else if (elem->type == 2) {
            mrModelUnload(elem->modelHandle);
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

// For each path, writes the signal of the key t lies after (up to 0.001 past the next key) to its element's dst, if
// set. ArtAnimManager::Update runs it for each active animation.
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




// Draws each path's element at time t, under the parent transform if given, from the first pair of keys around t
// (allowing 0.001 seconds past the second). The first key's curve blends position, scale, alpha and rotation.
void DrawArtAnim(const ArtAnim* a, f32 t, ArtXform* parent) {
    ValMatrix m;
    Quat q;
    ValVec3 pos;
    ValVec3 scale;
    ValVec3 off;
    s32 save = SetFogEnabled(0);
    for (int i = 0; i < a->nPaths; i++) {
        ArtPath* path = &a->paths[i];
        // At a shared key, the earlier pair wins for another 0.001 past its end
        for (int k = 0; k < path->nKeys - 1; k++) {
            ArtKey* from_key = &path->keys[k];
            ArtKey* to_key = &path->keys[k + 1];
            if (t >= from_key->t && t <= 0.001f + to_key->t) {
                f32 u = LerpRange(from_key->t, to_key->t, 0.0f, 1.0f, t);
                if (from_key->curve == 1) {
                    u = Ease(u);
                } else if (from_key->curve == 2) {
                    u = Sq(u);
                } else if (from_key->curve == 3) {
                    u = 1.0f - (1.0f - u) * (1.0f - u);
                }
                QuatSlerp(&q, &from_key->q, &to_key->q, u);
                pos.Set(Lerp(from_key->pos.x, to_key->pos.x, u),
                        Lerp(from_key->pos.y, to_key->pos.y, u),
                        Lerp(from_key->pos.z, to_key->pos.z, u));
                f32 parent_scale = parent ? parent->scale : 1.0f;
                if (parent) {
                    AddVec3(&pos, pos, parent->pos);
                }
                WriteQuaternionMatrix(m.rot, &q);
                ScaleVector(&m.pos, pos, parent_scale);
                f32 alpha = Lerp(from_key->alpha, to_key->alpha, u);
                scale.Set(Lerp(from_key->scale.x, to_key->scale.x, u),
                          Lerp(from_key->scale.y, to_key->scale.y, u),
                          Lerp(from_key->scale.z, to_key->scale.z, u));
                AnimElem* e = &a->elems[path->elem];
                f32 elem_scale = 1.0f;
                if (e->xform) {
                    AddScaledVec3(&m.pos, m.pos, e->xform->pos, parent_scale);
                    elem_scale *= e->xform->scale;
                }
                // Rotate the model offset without scaling it, then scale the model axes
                if (e->type == 2) {
                    MulVecM(&off, &e->model.off, &m.rot);
                    AddVec3(&m.pos, m.pos, off);
                    f32 sx = elem_scale * (parent_scale * (scale.x * e->model.scale));
                    ScaleVector(&m.rot.x, m.rot.x, sx);
                    f32 sy = elem_scale * (parent_scale * (scale.y * e->model.scale));
                    ScaleVector(&m.rot.y, m.rot.y, sy);
                    f32 sz = elem_scale * (parent_scale * (scale.z * e->model.scale));
                    ScaleVector(&m.rot.z, m.rot.z, sz);
                    SetDrawAlpha(alpha);
                    s32 group = e->model.mapped ? *e->model.mapped : e->model.group;
                    if (group < 0) {
                        DrawWholeModel(e->modelHandle, &m);
                    } else {
                        DrawModelMasked(e->modelHandle, &m, -1, 1 << group);
                    }
                    ResetTevAlpha();
                } else if (e->type == 1) {
                    u32 text_color = e->text.color;
                    f32 av = alpha * (text_color >> 24);
                    int text_alpha = ClampByte(Round(av));
                    PrintfGTextXform(e->fontHandle, 0.0f, 0.0f, 0.0f,
                                ARGB(text_alpha, text_color >> 16, text_color >> 8, text_color),
                                e->text.justify, &m, elem_scale * (parent_scale * (scale.x * e->text.scale)), 1.0f,
                                "%s", e->text.text);
                }
                break;
            }
        }
    }
    SetFogEnabled(save);
}

// The art-anim viewer mode's draw (gGameModeTable, keys in HandleArtTimingKey): shows the selected gArtAnims entry's
// number, name and time t and draws it at t; t holds still while gArtTimingRunning is set.
void DrawArtAnimViewer(void) {
    u32 now = GetMilliseconds();
    if (gArtTimingRunning) {
        gArtTimingStart = now - gArtTimingElapsed;
    }
    f32 t = 0.001f * (s32)(now - gArtTimingStart);
    BeginUIText();
    DrawUIRect(0, 0, 300, 50, 0xC0000000);
    int valid = gArtTimingSelection >= 0 && gArtTimingSelection < gArtAnimCount;
    DrawUITextF(10, 10, 0xC0FFFFFF, "ANIM: %d      %s", gArtTimingSelection,
                valid ? gArtAnims[gArtTimingSelection]->name : "");
    DrawUITextF(10, 30, 0xC0FFFFFF, "t: %1.1f", t);
    EndUITextDraw();
    if (gArtTimingSelection >= 0 && gArtTimingSelection < gArtAnimCount) {
        DrawArtAnim(gArtAnims[gArtTimingSelection], t, 0);
    }
}

// Art-anim viewer keys: '[' and ']' select the previous or next anim, '"' restarts the clock and '\'' toggles
// gArtTimingRunning, which holds the viewer's time. Returns 1 for these keys, else 0.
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

// Allocates an ArtList sized for n entries and takes the current physics time as the starting time.
ArtAnimManager::ArtAnimManager(int n) {
    list = new ("anim_list") ArtList(n);
    t = gPhysicsTime;
}

// ZoneHud::Clear, FinishAnimation::Release, ChallengeResults::Unload and
// ClearAwardDisplayObjects release animations in reverse order, then delete the list.
ArtAnimManager::~ArtAnimManager(void) {
    for (int i = list->Count(); i-- > 0;) {
        ReleaseArtAnim(list->At(i)->anim);
    }
    list->Clear();
    delete list;
}

// Loads name with the bindings in map (LoadArtAnim, a fresh copy each call) and adds it unstarted; returns its index
// for Start, PauseAnim and Resume (never -1: LoadArtAnim does not return 0).
int ArtAnimManager::Add(const char* name, ValueBinding* map) {
    ArtAnim* anim = LoadArtAnim(name, map);
    if (anim) {
        ArtAnimEntry* item = list->Add();
        SafeStrCopy(item->name, name, 100);
        item->anim = anim;
        item->active = 0;
        item->paused = 0;
        return list->count - 1;
    }
    return -1;
}

// Starts an inactive animation entry at gPhysicsTime with paused
// cleared; does nothing if entry i is already active.
void ArtAnimManager::Start(int i) {
    ArtAnimEntry* item = &list->data[i];
    if (!item->active) {
        item->active = 1;
        item->paused = 0;
        item->start_time = gPhysicsTime;
    }
}

// Pauses animation i unless already paused. An inactive animation starts at the manager's t first.
// Update advances start_time while paused to hold the animation time.
void ArtAnimManager::PauseAnim(int i) {
    ArtAnimEntry* item = &list->data[i];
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

// Clears the animation's pause flag without changing its active flag or timing fields.
void ArtAnimManager::Resume(int i) {
    ArtAnimEntry* item = &list->data[i];
    if (item->paused) {
        item->paused = 0;
    }
}

// Marks every listed animation inactive without removing entries or advancing them to the end.
void ArtAnimManager::StopAll(void) {
    for (int i = 0; i < list->count; i++) {
        list->data[i].active = 0;
    }
}

// ZoneMaster::HandleKey and ChallengeResults::SkipTimeBonus set the start
// of each active animation to t minus its length.
void ArtAnimManager::SkipToEnd(void) {
    for (int i = 0; i < list->count; i++) {
        if (list->data[i].active) {
            list->data[i].start_time = t - list->data[i].anim->length;
        }
    }
}

// Moves the manager's t to gPhysicsTime, holding paused entries' time, and writes the active ones' key signals.
void ArtAnimManager::Update(void) {
    t = gPhysicsTime;
    for (int i = 0; i < list->count; i++) {
        ArtAnimEntry* item = &list->data[i];
        if (item->paused) {
            item->start_time += t - item->tp;
            item->tp = t;
        }
        if (item->active) {
            UpdateArtAnimSignals(item->anim, t - item->start_time);
        }
    }
}

// Draws every active animation in list at elapsed time t - start_time
// with transform xf for DrawAwardResults and BetaCar::SetResultsView.
void ArtAnimManager::Draw(ArtXform* xf) {
    for (int i = 0; i < list->count; i++) {
        ArtAnimEntry* item = &list->data[i];
        if (item->active) {
            DrawArtAnim(item->anim, t - item->start_time, xf);
        }
    }
}
