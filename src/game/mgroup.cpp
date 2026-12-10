// Morph groups (0x801D9120-0x801D9CC4): terrain morph groups from mmorph.val (each moving a set of
// terrain regions over its time window) and the water/lava overlay model lists that blend between
// the groups' states. Names are guesses apart from the file names, keys and messages.
// Time windows are start_t / stop_t. Talks to: phystask (morph weights in the packet), model, eve.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/arrayref.h"
#include "game/mathutil.h"

namespace {
extern char kOverlay[];
extern char kStartTime[];
extern char kStopTime[];
extern char kRegionIndex[];
extern char kGroupIndexFmt[];
extern char kModelNameFmt[];
extern char kGroupName[];
extern char kTerrainRegion[];
extern char kMissingRegion[];
extern char kMorphRegion[];
}

extern "C" {
int strcmp(const char* a, const char* b);
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* TryLoadValueTable(const char* name);  // load value file, quiet
void FreeValueTable(ValueTable* table);
s32 mrModelLoad(const char* name, int a, int b);
void mrModelUnload(s32 inst);
void mrModelDraw(s32 inst);
void SetDrawAlpha(f32 alpha);
void ResetTevAlpha(void);
void SetWorldMorphWeight(int region, f32 t);
}

void* operator new(size_t size, const char* tag);

void GamePanic(const char* fmt, ...);

// One terrain region moved by a morph group.
struct MorphRegion {
    MorphRegion(ValueNode* node, ValueTable* regions) {
        start = node->GetFloat(kStartTime);
        stop = node->GetFloat(kStopTime);
        const char* name = node->GetValue(kTerrainRegion);
        if (!regions->HasChild(name)) {
            GamePanic(kMissingRegion, name);
        }
        index = regions->FindChild(name)->GetIntValue(kRegionIndex);
        next = NULL;
    }
    f32 start;          // offset 0x0
    f32 stop;           // offset 0x4
    int index;          // offset 0x8
    MorphRegion* next;  // offset 0xC
};

struct OmlList;

struct OmlListRefs : ArrayRef<OmlList*> {
    OmlListRefs(void) : ArrayRef<OmlList*>(storage, 8) {}
    OmlList* storage[8];
};

struct MorphGroup;

struct GroupRefs : ArrayRef<MorphGroup*> {
    GroupRefs(void) : ArrayRef<MorphGroup*>(storage, 2) {}
    int Find(MorphGroup* v) const {
        int i;
        for (i = 0; i < count; i++) {
            if (data[i] == v) {
                return i;
            }
        }
        return -1;
    }
    MorphGroup* storage[2];
};

struct ModelRefs : ArrayRef<s32> {
    ModelRefs(void) : ArrayRef<s32>(storage, 4) {}
    s32 storage[4];
};

extern "C" void AddMorphRegions(MorphRegion** head, ValueNode* node, const char* key, ValueTable* regions);
extern "C" void ClearMorphRegions(MorphRegion** head);

struct MorphGroup {
    MorphGroup(ValueNode* node, ValueTable* regionTable) {
        const char* s = node->GetValue(kGroupName);
        char* d = name;
        int n = sizeof(name);
        while ((*d++ = *s++) != '\0') {
            if (--n <= 0) {
                d[-1] = '\0';
                break;
            }
        }
        regions = NULL;
        AddMorphRegions(&regions, node, kMorphRegion, regionTable);
        next = NULL;
        t = 0.0f;
    }
    ~MorphGroup(void) { ClearMorphRegions(&regions); }

    char name[0x20];       // offset 0x0
    f32 t;                 // offset 0x20
    MorphRegion* regions;  // offset 0x24
    OmlListRefs lists;     // offset 0x28
    MorphGroup* next;      // offset 0x54
};

extern "C" MorphGroup* GetMorphGroup(int i);


// Models blended by the states of up to two morph groups.
struct OmlList {
    OmlList(ValueNode* node) {
        char groupKey[0x20];
        char modelKey[0x20];
        for (int k = 0; k < groups.cap; k++) {
            SafeSprintf(groupKey, sizeof(groupKey), kGroupIndexFmt, k);
            int g = node->GetInt(groupKey, -1);
            if (g < 0) {
                break;
            }
            MorphGroup* gp = GetMorphGroup(g);
            *groups.Next() = gp;
        }
        int n = MinI(1 << groups.count, models.cap);
        for (int k = 0; k < n; k++) {
            SafeSprintf(modelKey, sizeof(modelKey), kModelNameFmt, k);
            s32 m = mrModelLoad(node->GetValue(modelKey), 0, 0);
            *models.Next() = m;
        }
        dirty = 0;
    }
    ~OmlList(void) {
        for (int i = 0; i < models.count; i++) {
            mrModelUnload(models.data[i]);
        }
    }
    GroupRefs groups;  // offset 0x0
    ModelRefs models;  // offset 0x14
    u8 dirty;          // offset 0x30
    OmlList* next;     // offset 0x34
};

s32 gWeightMapModel;            // wlmap model
OmlList* gOverlayModelLists;       // overlay model lists
u8 gMGroupsLocked;             // groups locked
MorphGroup* gMorphGroups;    // morph groups

namespace {
char kOverlay[] = "oml";
char kStartTime[] = "start_t";
char kStopTime[] = "stop_t";
char kRegionIndex[] = "index";
char kGroupIndexFmt[] = "gidx%d";
char kModelNameFmt[] = "model%d";
char kGroupName[] = "name";
}

// The retail image retains these strings from the morph-group debug commands.
static char kLockedMessage[] = "mgroups are maxed and locked.";
static char kUnlockedMessage[] = "mgroups are zeroed and unlocked.";

extern "C" {

// Splits scale over the 2^n combinations of n group weights.
void SplitMorphWeights(f32* out, const f32* w, int n, f32 scale) {
    f32 last = w[n - 1];
    if (n == 1) {
        f32 rest = 1.0f - last;
        out[1] = scale * last;
        out[0] = scale * rest;
    } else {
        SplitMorphWeights(out, w, n - 1, scale * (1.0f - last));
        SplitMorphWeights(out + (1 << (n - 1)), w, n - 1, scale * last);
    }
}

void LinkGroupsToLists(void) {
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        for (OmlList* l = gOverlayModelLists; l; l = l->next) {
            if (l->groups.Find(g) != -1) {
                *g->lists.Next() = l;
            }
        }
    }
}

MorphGroup* GetMorphGroup(int i) {
    MorphGroup* g;
    for (g = gMorphGroups; g && --i >= 0; g = g->next) {
    }
    return g;
}

void CreateMorphGroupFromKey(MorphGroup** head, ValueNode* node, const char* key, ValueTable* regions);
void LoadOmlLists(OmlList** head, ValueNode* node, const char* key, int unused);

void LoadMorphAndRegionData(void) {
    gMorphGroups = NULL;
    ValueTable* regions = TryLoadValueTable("mregion.val");
    if (regions) {
        ValueTable* morph = TryLoadValueTable("mmorph.val");
        if (morph) {
            CreateMorphGroupFromKey(&gMorphGroups, morph->FindChild("morph_groups"), "morph_group", regions);
            ValueTable* wl = TryLoadValueTable("wlmodels.val");
            if (wl) {
                LoadOmlLists(&gOverlayModelLists, wl->FindChild("oml_lists"), kOverlay, 0);
                LinkGroupsToLists();
                FreeValueTable(wl);
            }
            FreeValueTable(morph);
        }
        FreeValueTable(regions);
    }
    gWeightMapModel = mrModelLoad("wlmap.mod", 0, 0);
    gMGroupsLocked = 0;
}

void CreateMorphGroupFromKey(MorphGroup** head, ValueNode* node, const char* key, ValueTable* regions) {
    ValueNode* child;
    for (int i = 0; (child = node->GetChildAt(i)) != NULL; i++) {
        if (strcmp(child->GetName(), key) == 0) {
            MorphGroup* g = new (key) MorphGroup(child, regions);
            g->next = *head;
            *head = g;
        }
    }
}

void AddMorphRegions(MorphRegion** head, ValueNode* node, const char* key, ValueTable* regions) {
    ValueNode* child;
    for (int i = 0; (child = node->GetChildAt(i)) != NULL; i++) {
        if (strcmp(child->GetName(), key) == 0) {
            MorphRegion* r = new (key) MorphRegion(child, regions);
            r->next = *head;
            *head = r;
        }
    }
}

void LoadOmlLists(OmlList** head, ValueNode* node, const char* key, int unused) {
    ValueNode* child;
    for (int i = 0; (child = node->GetChildAt(i)) != NULL; i++) {
        if (strcmp(child->GetName(), key) == 0) {
            OmlList* l = new (key) OmlList(child);
            l->next = *head;
            *head = l;
        }
    }
}


}  // extern "C"

namespace {
char kTerrainRegion[] = "terr_region";
char kMissingRegion[] = "mgroup: mmorph.txt refers to nonexistent region \"%s\"";
char kMorphRegion[] = "morph_region";
}

extern "C" {

void DeleteMorphGroups(MorphGroup** head);
void ClearOmlList(OmlList** head);

void UnloadMorphGroups(void) {
    mrModelUnload(gWeightMapModel);
    DeleteMorphGroups(&gMorphGroups);
    ClearOmlList(&gOverlayModelLists);
}

void DeleteMorphGroups(MorphGroup** head) {
    MorphGroup* g = *head;
    while (g) {
        MorphGroup* next = g->next;
        delete g;
        g = next;
    }
    *head = NULL;
}

void ClearMorphRegions(MorphRegion** head) {
    MorphRegion* r = *head;
    while (r) {
        MorphRegion* next = r->next;
        delete r;
        r = next;
    }
    *head = NULL;
}

void ClearOmlList(OmlList** head) {
    OmlList* l = *head;
    while (l) {
        OmlList* next = l->next;
        delete l;
        l = next;
    }
    *head = NULL;
}

void SetMorphGroupPosition(MorphGroup* g, f32 t);

void ResetAllMorphGroups(void) {
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        SetMorphGroupPosition(g, 0.0f);
    }
    gMGroupsLocked = 0;
}

MorphGroup* FindMorphGroupByName(const char* name) {
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        if (strcmp(name, g->name) == 0) {
            return g;
        }
    }
    return NULL;
}

void SetMorphGroupPosition(MorphGroup* g, f32 t) {
    if (!gMGroupsLocked) {
        g->t = t;
        for (MorphRegion* r = g->regions; r; r = r->next) {
            SetWorldMorphWeight(r->index, r->start + t * (r->stop - r->start));
        }
    }
}

int CheckRegionExists(MorphGroup* g, int region) {
    for (MorphRegion* r = g->regions; r; r = r->next) {
        if (r->index == region) {
            return 1;
        }
    }
    return 0;
}

void DrawMorphGroups(void) {
    mrModelDraw(gWeightMapModel);
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        if (g->t > 0.0f) {
            for (int i = 0; i < g->lists.count; i++) {
                g->lists.data[i]->dirty = 1;
            }
        }
    }
    for (OmlList* l = gOverlayModelLists; l; l = l->next) {
        if (l->dirty) {
            f32 w[2];
            f32 out[4];
            for (int i = 0; i < l->groups.count; i++) {
                w[i] = l->groups.data[i]->t;
            }
            SplitMorphWeights(out, w, l->groups.count, 1.0f);
            SetDrawAlpha((1.0f / 255.0f > out[0]) ? 1.0f / 255.0f : out[0]);
            mrModelDraw(l->models.data[0]);
            for (int i = 1; i < l->models.count; i++) {
                SetDrawAlpha(out[i]);
                mrModelDraw(l->models.data[i]);
            }
            l->dirty = 0;
        }
    }
    ResetTevAlpha();
}

}  // extern "C"

// Every function matches (2026-11-14 audit); not linked yet - run flipcheck.py before flipping it to Matching.
