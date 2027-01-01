// Reads settings such as menu layouts, truck physics and race events. A VALT file (.val, .va0 or .mvl)
// holds named nodes, each with key/value pairs.
// 1. LoadValueTable requires the file. TryLoadValueTable returns null on a miss. Both require version 11.
//    On the first fetch of the data, turn offsets into pointers in place and resolve parent names.
//    In a value, a leading '|' asks for the translation of the remaining text. A leading '~' changes
//    to byte 1, leaving the rest of the value in place.
// 2. To find a key, search the node's own pairs first, then its parents, ignoring case. GetPair by index
//    sees just the local pairs. GetValue stops the game on a miss. Has lets callers test before reading.
// 3. To find a child on a node, look up an '@' key. Its value names a node in the file. GetChildAt
//    counts local links before inherited links. At file level, FindChild searches the full node array,
//    while GetChild by index stops at child_count.
// FreeValueTable drops a resource reference. The resource manager decides when to free the storage.
// Talks to: res manages the bytes, locale supplies text and base64 decodes matrices and floats.
// eve, carsetup and ovlayout are among the readers.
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
#include "game/base64.h"

// One key and its value, both strings.
struct ValuePair {
    const char* key;
    // Value text; at load a "|" value becomes the localized string and a leading "~" becomes byte 1.
    const char* value;
};

class ValueFile;

// A named node of key/value pairs with an optional parent. Reads of a key missing here go to the parent chain; keys
// beginning with '@' name child nodes.
class ValueNodeImpl : public ValueNode {
public:
public:
    // Clears parent; the base constructor of the file nodes and the static empty node.
    ValueNodeImpl(void) { parent = 0; }
    // The name, without the 6 character prefix when it starts with '$'.
    virtual const char* GetName(void) {
        const char* n = name;
        if (*n == '$') {
            n += 6;
        }
        return n;
    }
    // Does nothing; base destructor of the file nodes and the static empty node.
    virtual ~ValueNodeImpl(void) {}

    // Searches this table, then the parents.
    ValuePair* FindPairInherited(const char* key) {
        ValuePair k = {key, 0};  // a search key the game fills in and never reads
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
    virtual int Has(const char* key);

    // ParseTrack walks chassis entries by index. An invalid index
    // ends the search without writing either output pointer.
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
    // atoi of the key's value (a missing key is fatal); GetInt and 62 direct calls read ints with it.
    virtual s32 GetIntValue(const char* key) { return atoi(GetValue(key)); }
    // atof of the key's value (a missing key is fatal); the defaulted GetFloat and over 200 direct calls use it.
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
    // Reads three comma-separated floats into a vector. Calls GamePanic if fewer than three convert.
    virtual ValVec3 GetVec3(const char* key) {
        ValVec3 v;
        const char* s = GetValue(key);
        if (sscanf(s, "%f, %f, %f", &v.x, &v.y, &v.z) != 3) {
            GamePanic("Bad vector value \"%s\" for \"%s\" in \"%s\"", s, key, GetName());
        }
        return v;
    }
    // Reads a point from two comma-separated floats. Calls GamePanic unless both convert.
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
    // Decodes the named value into a single float and swaps its byte
    // order. A failed decode calls GamePanic.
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
    // The key's vector if the node or a parent has it, else def; 23 calls read vectors with defaults through it.
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def) { return Has(key) ? GetVec3(key) : def; }
    // Reads a local or inherited point, using the caller's default only when the key is absent.
    virtual ValPoint GetPointOr(const char* key, ValPoint def) {
        return Has(key) ? GetPoint(key) : def;
    }
    // Unused matrix reader that returns the supplied default when the key is absent throughout the parent chain.
    virtual ValMatrix GetMatrixOr(const char* key, const ValMatrix& def) {
        return Has(key) ? GetMatrix(key) : def;
    }
    // Unused: nothing calls it. The key's base64 float if present, else def.
    virtual f32 GetRealOr(const char* key, f32 def) { return Has(key) ? GetReal(key) : def; }
    // Const reads of pair i.
    const char* Key(int i) const { return pairs[i].key; }
    // Pair i's value; GetChildAt and the file node checksum read it.
    const char* Value(int i) const { return pairs[i].value; }
    // Node name from the file; GetName drops the 6-char "$NNNN$" prefix of a name starting with "$".
    const char* name;          // offset 0x4
    // Name of the node it inherits from, or empty; ResolveParents panics if it is missing or ambiguous.
    const char* parentName;    // offset 0x8
    s32 count;                 // offset 0xC
    // The node's own key/value pairs in the file; "@" keys name its children.
    ValuePair* pairs;          // offset 0x10
    // The parentName node; keys and children it lacks are looked up there.
    ValueNodeImpl* parent;     // offset 0x14
    // The file holding the node; child names are looked up in it.
    ValueTable* file;          // offset 0x18
};


// The value for the key, looking in the parent tables too; a missing key is fatal.
inline const char* ValueNodeImpl::GetValue(const char* key) {
    ValuePair* p = FindPairInherited(key);
    if (!p) {
        GamePanic("ValueTable: Can't find entry \"%s\" in \"%s\"", key, GetName());
    }
    return p->value;
}

class ValueFileNode : public ValueNodeImpl {
public:
    ValueFileNode(ValueFile* base);
    // Unused: nothing deletes a file node; they sit in the file data, which FreeValueTable releases. Does nothing.
    virtual ~ValueFileNode(void) {}
    // ValueFile includes this node in its checksum. Each character contributes
    // its value plus one constant for keys or another for values.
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
    // Initializes the shared empty value node with empty names, no pairs, no parent and no file.
    ValueNodeStatic(void) {
        name = "";
        parentName = "";
        count = 0;
        pairs = 0;
        parent = 0;
        file = 0;
    }
    // Does nothing; the destructor of GetEmptyValueNode's static empty node.
    virtual ~ValueNodeStatic(void) {}
};

class ValueFile : public ValueTable {
public:
    // Uses the file data as the node array, swaps both counts and resolves parent links.
    ValueFile(void) {
        nodes = (ValueFileNode*)data;
        SwapWord(&count);
        SwapWord(&child_count);
        ResolveParents();
    }
    // Returns the node at the supplied index if it is below child_count, otherwise null. Assumes a nonnegative index.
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
    // Finds the first node whose name matches without regard to case.
    // A missing name triggers GamePanic.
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
    // The name check used by LoadArtAnim searches all nodes, ignoring
    // case. Only the indexed GetChild lookup uses child_count.
    virtual int HasChild(const char* name) {
        int i;
        for (i = 0; i < count; i++) {
            if (!strcasecmp(nodes[i].name, name)) {
                return 1;
            }
        }
        return 0;
    }
    // Each node contributes its checksum plus a fixed amount to the
    // file total. The order of the nodes makes no difference.
    virtual u32 Checksum(void) {
        u32 h = 0xFEEDFACE;
        int i;
        for (i = 0; i < count; i++) {
            h += nodes[i].Checksum();
            h += 0x123B;
        }
        return h;
    }
    // Unused: nothing deletes a value file; FreeValueTable releases its resource memory instead. Does nothing.
    virtual ~ValueFile(void) {}


    // GetChild enumerates the first child_count nodes. Name lookups can reach any of the count nodes
    // and stop at the first match. The file checksum includes all count nodes. The array starts at data.
    s32 count;              // offset 0x4
    s32 child_count;
    ValueFileNode* nodes;   // offset 0xC
    u8 data[4];             // offset 0x10
};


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

// Requires a version 11 value table. A missing resource is fatal.
ValueTable* LoadValueTable(const char* name) { return LoadValueTableFile(name, 0); }

// A missing resource returns null. A version mismatch is still fatal.
ValueTable* TryLoadValueTable(const char* name) { return LoadValueTableFile(name, 1); }

// Drops the table's resource reference. Other users can still hold references.
void FreeValueTable(ValueTable* table) { ReleaseResource(table); }

// Always returns a null table. The non-PC warning goes to DebugPrint, which produces no output here.
ValueTable* ValueFileLoadHumanReadable(const char* name, const char*, const char*) {
    DebugPrint("Attempt to call ValueFileLoadHumanReadable() from non-PC platform???");
    return 0;
}

// Returns the shared empty value node, constructed on first use.
ValueNode* GetEmptyValueNode(void) {
    static ValueNodeStatic s_empty;
    return &s_empty;
}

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

// Tests for a key on this node or its parent chain without converting the associated value.
inline int ValueNodeImpl::Has(const char* key) {
    return FindPairInherited(key) != 0;
}

