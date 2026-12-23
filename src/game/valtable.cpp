// Value tables (0x80131588-0x80132E7C): 'VALT' resources of named nodes holding key/value string pairs,
// with parent inheritance, typed getters (int/float/bool/enum/scale/vector/point/matrix/real), '@'
// child links and checksums. Byte-swapped and pointer-relocated in place on load. Names are guesses.
// Nearly every tunable in the game is one of these .val files. Talks to: res, locale, base64.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/floatops.h"
#include "game/res.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/byteswap.h"

extern "C" {
int DecodeBase64String(void* out, s32 size, const char* in);  // base64 decode
void __register_global_object(void* obj, void* dtor, void* chain);
}

// One key and its value, both strings.
struct ValuePair {
    const char* key;
    const char* value;
};

class ValueFile;

// A named node of key/value pairs with an optional parent. Reads of a key missing here go to the parent chain; keys
// beginning with '@' name child nodes.
class ValueNodeImpl : public ValueNode {
public:
    ValuePair* OrInherited(ValuePair* pair, const char* key);
public:
    ValueNodeImpl(void) { parent = 0; }
    // The name, without the 6 character prefix when it starts with '$'.
    virtual const char* GetName(void) {
        const char* n = name;
        if (*n == '$') {
            n += 6;
        }
        return n;
    }
    virtual ~ValueNodeImpl(void) {}

    ValuePair* FindPair(const char* key) {
        // A search key that is filled in and never read: the game stores the name and a null value here
        // (and again in every pasted-in copy), and then compares with the parameter.
        ValuePair k = {key, 0};
        ValuePair* r = 0;
        int i;
        for (i = 0; i < count; i++) {
            if (!strcasecmp(key, Key(i))) {
                r = &pairs[i];
                break;
            }
        }
        return r;
    }
    virtual int Has(const char* key);
    ValuePair* FindPairInherited(const char* key);

    virtual int GetPair(int index, const char** key, const char** value) {
        if (index >= 0 && index < count) {
            ValuePair* p = pairs;
            *key = p[index].key;
            *value = p[index].value;
            return 1;
        }
        return 0;
    }
    virtual const char* GetValue(const char* key);
    virtual s32 GetIntValue(const char* key) { return atoi(GetValue(key)); }
    virtual f32 GetFloat(const char* key) { return atof(GetValue(key)); }
    // True for "yes" or "true", ignoring case.
    virtual s32 GetBoolValue(const char* key) {
        int r;
        const char* s = GetValue(key);
        r = !strcasecmp(s, "yes") || !strcasecmp(s, "true");
        return r;
    }
    // The position of the value among the names, a list of strings packed one after another; no match is a fatal
    // error.
    virtual int GetEnum(const char* key, const char* names) {
        const char* s = GetValue(key);
        int i;
        for (i = 0; *names; i++) {
            if (!strcasecmp(names, s)) {
                return i;
            }
            names += strlen(names) + 1;
        }
        GamePanic("Can't find enum value \"%s\" for \"%s\" in \"%s\"", s, key, GetName());
        return -1;
    }
    // Reads "a, b" and returns a blended toward b by t.
    virtual f32 GetScale(const char* key, f32 t) {
        f32 a;
        f32 b;
        const char* s = GetValue(key);
        if (sscanf(s, "%f, %f", &a, &b) != 2) {
            GamePanic("Bad scale value \"%s\" for \"%s\" in \"%s\"", s, key, GetName());
        }
        return Lerp(a, b, t);
    }
    virtual ValVec3 GetVec3(const char* key) {
        ValVec3 v;
        const char* s = GetValue(key);
        if (sscanf(s, "%f, %f, %f", &v.x, &v.y, &v.z) != 3) {
            GamePanic("Bad vector value \"%s\" for \"%s\" in \"%s\"", s, key, GetName());
        }
        return v;
    }
    virtual ValPoint GetPoint(const char* key) {
        ValPoint v;
        const char* s = GetValue(key);
        if (sscanf(s, "%f, %f", &v.x, &v.y) != 2) {
            GamePanic("Bad vector value \"%s\" for \"%s\" in \"%s\"", s, key, GetName());
        }
        return v;
    }
    // A base64 matrix if the value decodes as one, else built from the basis_x, basis_y, basis_z and origin keys.
    virtual ValMatrix GetMatrix(const char* key) {
        ValMatrix m;
        if (DecodeBase64String(&m, sizeof(m), GetValue(key))) {
            SwapWords(&m, sizeof(ValMatrix) / sizeof(u32));
        } else {
            m.rot.x = GetVec3("basis_x");
            m.rot.y = GetVec3("basis_y");
            m.rot.z = GetVec3("basis_z");
            m.pos = GetVec3("origin");
        }
        return m;
    }
    virtual f32 GetReal(const char* key) {
        f32 v;
        const char* s = GetValue(key);
        if (DecodeBase64String(&v, sizeof(v), s)) {
            SwapWord(&v);
        } else {
            GamePanic("Bad real64 value \"%s\" for \"%s\" in \"%s\"", s, key, GetName());
        }
        return v;
    }
    // The index-th child, counting the '@' keys of this node, then of its parent.
    virtual ValueNode* GetChildAt(int index) {
        int i;
        for (i = 0; i < count; i++) {
            if (Key(i)[0] == '@' && index-- == 0) {
                return file->FindChild(Value(i));
            }
        }
        if (parent) {
            return parent->GetChildAt(index);
        }
        return 0;
    }
    // The child named by the key "@child", looked up in the file; 0 if there is no such key.
    virtual ValueNode* FindChild(const char* child) {
        char buf[0x40];
        sprintf(buf, "@%s", child);
        if (Has(buf)) {
            return file->FindChild(GetValue(buf));
        }
        return 0;
    }
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def) { return Has(key) ? GetVec3(key) : def; }
    virtual ValPoint GetPointOr(const char* key, ValPoint def) {
        return Has(key) ? GetPoint(key) : def;
    }
    virtual ValMatrix GetMatrixOr(const char* key, const ValMatrix& def) {
        return Has(key) ? GetMatrix(key) : def;
    }
    virtual f32 GetRealOr(const char* key, f32 def) { return Has(key) ? GetReal(key) : def; }
    // Names unproven: const reads of pair i.
    const char* Key(int i) const { return pairs[i].key; }
    const char* Value(int i) const { return pairs[i].value; }
    const char* name;          // offset 0x4
    const char* parentName;    // offset 0x8
    s32 count;                 // offset 0xC
    ValuePair* pairs;          // offset 0x10
    ValueNodeImpl* parent;     // offset 0x14
    ValueTable* file;          // offset 0x18
};

/* Helper name unproven: falls back to the parent tables when this one has no entry. */
inline ValuePair* ValueNodeImpl::OrInherited(ValuePair* pair, const char* key) {
    if (!pair && parent) {
        pair = parent->FindPairInherited(key);
    }
    return pair;
}

inline const char* ValueNodeImpl::GetValue(const char* key) {
    ValuePair* p = FindPair(key);
    p = OrInherited(p, key);
    if (!p) {
        GamePanic("ValueTable: Can't find entry \"%s\" in \"%s\"", key, GetName());
    }
    return p->value;
}

class ValueFileNode : public ValueNodeImpl {
public:
    ValueFileNode(ValueFile* base);
    virtual ~ValueFileNode(void) {}
    virtual u32 Checksum(void) {
        u32 h = 0xBABBA;
        int i;
        for (i = 0; i < count; i++) {
            const char* s;
            for (s = Key(i); *s; s++) {
                h += *s;
                h += 0xBAF;
            }
            for (s = Value(i); *s; s++) {
                h += *s;
                h += 0xFABACAB;
            }
        }
        return h;
    }
};

class ValueNodeStatic : public ValueNodeImpl {
public:
    ValueNodeStatic(void) {
        name = "";
        parentName = "";
        count = 0;
        pairs = 0;
        parent = 0;
        file = 0;
    }
    virtual ~ValueNodeStatic(void) {}
};

class ValueFile : public ValueTable {
public:
    ValueFile(void) {
        nodes = (ValueFileNode*)data;
        SwapWord(&count);
        SwapWord(&child_count);
        ResolveParents();
    }
    virtual ValueNode* GetChild(int index) {
        if (index < child_count) {
            return &nodes[index];
        }
        return 0;
    }
    // Sets up each node and links it to its parent by name; a missing, ambiguous or self parent is a fatal error.
    void ResolveParents(void) {
        int i;
        for (i = 0; i < count; i++) {
            new (&nodes[i]) ValueFileNode(this);
            nodes[i].file = this;
        }
        for (i = 0; i < count; i++) {
            const char* pn = nodes[i].parentName;
            if (pn && *pn) {
                int found = 0;
                for (int j = 0; j < count; j++) {
                    if (!strcasecmp(pn, nodes[j].name)) {
                        if (i == j) {
                            GamePanic("valtab: table \"%s\" parented to self!", pn);
                        }
                        if (found) {
                            GamePanic("valtab: table \"%s\" has ambiguous parent \"%s\"", nodes[i].GetName(), pn);
                        }
                        found = 1;
                        nodes[i].parent = &nodes[j];
                    }
                }
                if (!found) {
                    GamePanic("valtab: table \"%s\" has missing parent \"%s\"", nodes[i].GetName(), pn);
                }
            }
        }
    }
    virtual ValueNode* FindChild(const char* name) {
        int i;
        for (i = 0; i < count; i++) {
            if (!strcasecmp(nodes[i].name, name)) {
                return &nodes[i];
            }
        }
        GamePanic("ValueTable \"%s\" not found in %d tables", name, count);
        return 0;
    }
    virtual int HasChild(const char* name) {
        int i;
        for (i = 0; i < count; i++) {
            if (!strcasecmp(nodes[i].name, name)) {
                return 1;
            }
        }
        return 0;
    }
    virtual u32 Checksum(void) {
        u32 h = 0xFEEDFACE;
        int i;
        for (i = 0; i < count; i++) {
            h += nodes[i].Checksum();
            h += 0x123B;
        }
        return h;
    }
    virtual ~ValueFile(void) {}


    s32 count;              // offset 0x4
    s32 child_count;
    ValueFileNode* nodes;   // offset 0xC
    u8 data[4];             // offset 0x10
};


extern "C" {

// Gets the 'VALT' resource and panics if its version is not 11; on the first fetch (ResourceGet's flag) it converts
// the file in place. A missing file is a fatal error unless quiet.
ValueTable* LoadValueTableFile(const char* name, int quiet) {
    u32 version;
    bool swap;
    ValueFile* f = (ValueFile*)ResourceGet(name, 'VALT', &version, 0, 0, &swap);
    if (f) {
        if (version == 11) {
            if (swap) {
                new (f) ValueFile;
            }
        } else {
            GamePanic("valtable: mismatched version on %s", name);
        }
    } else if (!quiet) {
        GamePanic("Can't get value file %s", name);
    }
    return f;
}

ValueTable* LoadValueTable(const char* name) { return LoadValueTableFile(name, 0); }

ValueTable* TryLoadValueTable(const char* name) { return LoadValueTableFile(name, 1); }

void FreeValueTable(ValueTable* table) { ReleaseResource(table); }

ValueTable* ValueFileLoadHumanReadable(const char* name, const char*, const char*) {
    DebugPrint("Attempt to call ValueFileLoadHumanReadable() from non-PC platform???");
    return 0;
}

ValueNode* GetEmptyValueNode(void) {
    static ValueNodeStatic s_empty;
    return &s_empty;
}

}  // extern "C"

// Swaps and relocates the node in place: stored offsets become pointers into the file. A value starting with '|' is
// replaced by the localized string of that name; one starting with '~' has that first byte changed to 1.
ValueFileNode::ValueFileNode(ValueFile* base) {
    SwapWord(&pairs);
    pairs = (ValuePair*)((u8*)pairs + (u32)base);
    SwapWord(&count);
    SwapWord(&name);
    SwapWord(&parentName);
    if (name) {
        name += (u32)base;
    }
    if (parentName) {
        parentName += (u32)base;
    }
    for (int i = 0; i < count; i++) {
        ValuePair* p = &pairs[i];
        SwapWord(&p->key);
        SwapWord(&p->value);
        p->key += (u32)base;
        p->value += (u32)base;
        if (*p->value == '|') {
            p->value = GetLocalizedString(p->value + 1);
        } else if (*p->value == '~') {
            *(char*)p->value = 1;
        }
    }
}

inline int ValueNodeImpl::Has(const char* key) {
    ValuePair* p = FindPair(key);
    return OrInherited(p, key) != 0;
}

// Searches this table, then the parents. The search is written out here rather than through FindPair so the recursion
// inlines one level deeper; defined after the class so its callers make a real call.
inline ValuePair* ValueNodeImpl::FindPairInherited(const char* key) {
    ValuePair k = {key, 0};  // filled in and never read, as in FindPair
    ValuePair* r = 0;
    int i;
    for (i = 0; i < count; i++) {
        if (!strcasecmp(key, pairs[i].key)) {
            r = &pairs[i];
            break;
        }
    }
    if (!r && parent) {
        r = parent->FindPairInherited(key);
    }
    return r;
}
