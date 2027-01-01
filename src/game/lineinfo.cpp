// Each ideal line loaded by idealres.cpp takes a reference to its AI steering settings. The eight cache
// slots use up to 63 bytes of the requested name, including path and extension. Case matters here.
// On a cache miss the name loses everything through its first slash, if any, and its last extension, if any.
// That key is looked up in lineinfo.val ignoring case. A missing table or entry gives defaults and no exceptions.
// The shipped lookahead settings hold only the times min_t and max_t. AI samples curvature 60 m ahead
// and sets an initial aim distance of at least 13 m. Exception ranges can change the driver's tuning along the line.
// A race reset keeps the cache. The last release deletes the record and fills its slot from the end.
// The two load hooks run but do nothing. Unused: FindLineInfoExitPath (stripped) and the extra buffer free.
// Talks to: idealres, ilresmgr, valtable, pushpass, aicar.
#include <string.h>
#include "game/common.h"
#include "game/lineinfo.h"
#include "game/mem.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/strcopy.h"



#include "game/aiexc.h"

struct Name64 {
    char s[64];
};

struct LineCacheEntry {
    LineInfo* info;  // offset 0x0
    Name64 name;     // offset 0x4
    s32 refs;        // offset 0x44
};

struct LineCache {
    // Starts the shared eight-entry line info cache empty. CacheAdd increases the count on insertion.
    LineCache(void) { count = 0; }
    LineCacheEntry e[8];
    s32 count;  // offset 0x240
};

// Tests the two stored line names for exact case-sensitive equality after the lookup name is copied to 64 bytes.
static inline bool StrEq(const char* a, const char* b) { return strcmp(a, b) == 0; }

LineCache gLineInfoCache;

// Copies src into buf, then drops everything up to the first '/' and the extension (from the last '.'); returns where
// the result starts in buf.
char* ExtractFilenameFromPath(char* buf, s32 n, const char* src) {
    char* p = buf;
    SafeStrCopy(buf, src, n);
    if (strchr(p, '/')) {
        p = strchr(p, '/') + 1;
    }
    char* dot = strrchr(p, '.');
    if (dot) {
        *dot = 0;
    }
    return p;
}

// Defaults: minT 0.5, maxT 1.5, minDist 13, curvDist 60, curvT 0.
void InitializeLineParams(LineParams* params) {
    params->minT = 0.5f;
    params->maxT = 1.5f;
    params->minDist = 13.0f;
    params->curvDist = 60.0f;
    params->curvT = 0.0f;
}

// Starts from the defaults and takes min_t, max_t, min_dist, curv_dist and curv_t from the node's "lookahead" child
// when it has one.
void ParseLookaheadParams(LineParams* params, ValueNode* node) {
    ValueNode* lookahead;
    InitializeLineParams(params);
    lookahead = node->FindChild("lookahead");
    if (lookahead) {
        params->minT = lookahead->GetFloat("min_t", params->minT);
        params->maxT = lookahead->GetFloat("max_t", params->maxT);
        params->minDist = lookahead->GetFloat("min_dist", params->minDist);
        params->curvDist = lookahead->GetFloat("curv_dist", params->curvDist);
        params->curvT = lookahead->GetFloat("curv_t", params->curvT);
    }
}

// Unused: the linker stripped this lookup but kept its strings.
ValueNode* FindLineInfoExitPath(ValueNode* node) {
    ValueNode* n = node->FindChild("lineinfo");
    return n ? n->FindChild("exit_path") : 0;
}

// Makes a line info from a node: its "exceptions" child and its lookahead values.
LineInfo* CreateLineInfo(ValueNode* node, const char* name) {
    LineInfo* li = new ("LineInfo") LineInfo;
    SafeStrCopy(li->name, name, 64);
    li->exc.Load(node->FindChild("exceptions"));
    ParseLookaheadParams(&li->params, node);
    li->extra = 0;
    return li;
}

// Sets the five lookahead defaults for a new line info record when lineinfo.val is absent.
void LineParamsReset(LineParams* params) { InitializeLineParams(params); }

// Makes a line info with the default values and no exceptions.
LineInfo* CreateLineInfoStruct(const char* name) {
    LineInfo* li = new ("LineInfo") LineInfo;
    SafeStrCopy(li->name, name, 64);
    LineParamsReset(&li->params);
    li->extra = 0;
    return li;
}

// C name: still address names (fn_XXXXXXXX); they can switch once they have real names.
extern "C" {
// First empty hook after loading or creating line info. It leaves the record untouched for fn_8013BFE4.
void fn_8013BFE0(LineInfo* li) {}

// Second empty hook. LoadLineInfo returns the same record for caching after this call.
void fn_8013BFE4(LineInfo* li) {}
}

// GetLineInfoByName appends the line and name here with zero references, then takes the first.
static inline LineCacheEntry* CacheAdd(LineInfo* line_info, Name64 name) {
    LineCacheEntry* entry = &gLineInfoCache.e[gLineInfoCache.count++];
    entry->info = line_info;
    entry->name = name;
    entry->refs = 0;
    return entry;
}

/* Builds a track's line info from lineinfo.val, or the default one. */
static inline LineInfo* LoadLineInfo(const char* name) {
    LineInfo* li = 0;
    ValueTable* table = TryLoadValueTable("lineinfo.val");
    if (table) {
        char buf[0x80];
        char* key = ExtractFilenameFromPath(buf, 0x80, name);
        ValueNode* node = table->HasChild(key) ? table->FindChild(key) : 0;
        if (node) {
            DebugPrint("lineinfo: using table %s", key);
        } else {
            node = GetEmptyValueNode();
        }
        li = CreateLineInfo(node, name);
        FreeValueTable(table);
    }
    if (!li) {
        li = CreateLineInfoStruct(name);
    }
    if (li) {
        fn_8013BFE0(li);
        fn_8013BFE4(li);
    }
    return li;
}

// The cached line info for the name (its first 63 characters), loaded on first use; each call counts a reference. The
// cache holds 8 entries.
LineInfo* GetLineInfoByName(const char* full) {
    Name64 name;
    SafeStrCopy(name.s, full, 64);
    int n = gLineInfoCache.count;
    LineCacheEntry* found = 0;
    for (int i = 0; i < n; i++) {
        if (StrEq(name.s, gLineInfoCache.e[i].name.s)) {
            found = &gLineInfoCache.e[i];
            break;
        }
    }
    if (!found) {
        LineInfo* li = LoadLineInfo(name.s);
        if (li) {
            found = CacheAdd(li, name);
        }
    }
    if (found) {
        found->refs++;
        return found->info;
    }
    return 0;
}

// FreeLineInfo's body (see there); a line_info not in gLineInfoCache is left alone.
static inline void ReleaseLine(LineInfo* line_info) {
    int i;
    for (i = 0; i < gLineInfoCache.count; i++) {
        if (gLineInfoCache.e[i].info == line_info) {
            if (--gLineInfoCache.e[i].refs == 0) {
                // Unused: both creation paths leave extra null and the load hooks do nothing.
                if (line_info->extra) {
                    MemFreeType1(line_info->extra);
                }
                delete line_info;
                gLineInfoCache.e[i] = gLineInfoCache.e[--gLineInfoCache.count];
            }
            return;
        }
    }
}

// Drops a reference; the last one frees the line info and its cache entry.
void FreeLineInfo(LineInfo* line_info) {
    ReleaseLine(line_info);
}
