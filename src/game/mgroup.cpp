// One terrain action can move several regions together. A group's position controls both their heights
// and the models drawn into the overhead ground map.
// 1. Race physics loads named groups from mmorph.val and looks up their region indices in mregion.val.
//    Groups go to the front of the list, so index 0 in wlmodels.val refers to the last group read.
// 2. An action sequence can select a group by name and set its position over time. For each region in
//    the group, interpolate from its start_t weight at position zero to its stop_t weight at position one.
//    Physics reset sets group positions to zero. Some starting weights are nonzero.
// 3. Draw wlmap.mod first. A group with a positive position marks its overlay lists. Draw each marked list
//    once. It follows one or two groups and blends two or four models by their positions.
// 4. Physics cleanup releases the base model, groups, regions and overlay models.
// Talks to: phystask, actseq, valtable, swlmap, model.
#include "game/strcopy.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/mgroup.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/simplearray.h"
#include "game/mathutil.h"
#include "game/phystask.h"
#include "game/floatops.h"


namespace {
// One terrain region moved by a morph group.
struct MorphRegion {
    // Read the two endpoint weights and look up the region index. A missing region triggers GamePanic.
    MorphRegion(ValueNode* node, ValueTable* regions) {
        start = node->GetFloat("start_t");
        stop = node->GetFloat("stop_t");
        const char* name = node->GetValue("terr_region");
        if (!regions->HasChild(name)) {
            GamePanic("mgroup: mmorph.txt refers to nonexistent region \"%s\"", name);
        }
        index = regions->FindChild(name)->GetIntValue("index");
        next = NULL;
    }
    // "start_t" and "stop_t": the region's morph weight at group t 0 and 1.
    f32 start;          // offset 0x0
    f32 stop;           // offset 0x4
    // The world morph region's "index".
    int index;          // offset 0x8
    MorphRegion* next;  // offset 0xC
};
struct OmlList;
}  // namespace


struct MorphGroup;

void AddMorphRegions(MorphRegion** head, ValueNode* node, const char* key, ValueTable* regions);
void ClearMorphRegions(MorphRegion** head);

struct MorphGroup {
    // Copies the name and adds regions from the node. Starts with no next group and t at zero.
    MorphGroup(ValueNode* node, ValueTable* regionTable) {
        SafeStrCopy(name, node->GetValue("name"), sizeof(name));
        regions = NULL;
        AddMorphRegions(&regions, node, "morph_region", regionTable);
        next = NULL;
        t = 0.0f;
    }
    // Deletes this morph group's linked list of regions.
    ~MorphGroup(void) { ClearMorphRegions(&regions); }

    char name[0x20];       // offset 0x0
    // Morph position, 0 to 1; above 0 its overlay models are drawn.
    f32 t;                 // offset 0x20
    MorphRegion* regions;  // offset 0x24
    // The overlay model lists that use this group.
    FixedSimpleArray<OmlList*, 8> lists; // offset 0x28
    MorphGroup* next;      // offset 0x54
};

MorphGroup* GetMorphGroup(int i);

namespace {
// Models blended by the states of up to two morph groups.
struct OmlList {
    // LoadOmlLists reads the morph groups here, then loads one model per group
    // combination up to the model array's capacity.
    OmlList(ValueNode* node) {
        char groupKey[0x20];
        char modelKey[0x20];
        for (int k = 0; k < groups.cap; k++) {
            SafeSprintf(groupKey, sizeof(groupKey), "gidx%d", k);
            int g = node->GetInt(groupKey, -1);
            if (g < 0) {
                break;
            }
            MorphGroup* gp = GetMorphGroup(g);
            groups.Push(gp);
        }
        int n = MinI(1 << groups.count, models.cap);
        for (int k = 0; k < n; k++) {
            SafeSprintf(modelKey, sizeof(modelKey), "model%d", k);
            s32 m = mrModelLoad(node->GetValue(modelKey), 0, 0);
            models.Push(m);
        }
        dirty = 0;
    }
    // Unloads every model stored in this overlay list node, in array order.
    ~OmlList(void) {
        for (int i = 0; i < models.count; i++) {
            mrModelUnload(models[i]);
        }
    }
    // The morph groups numbered "gidx0" and "gidx1".
    FixedSimpleArray<MorphGroup*, 2> groups;  // offset 0x0
    // "model0" upward: one per on/off mix of the groups, blended by their t.
    FixedSimpleArray<s32, 4> models;  // offset 0x14
    // Set each frame a group of this list has t above 0; the list is drawn and it is cleared.
    u8 dirty;          // offset 0x30
    OmlList* next;     // offset 0x34
};
}  // namespace

s32 gWlMapModel;                // wlmap.mod
OmlList* gOverlayModelLists;       // overlay model lists
u8 gMGroupsLocked;             // groups locked; nothing sets it, it is only cleared
MorphGroup* gMorphGroups;    // morph groups

// The game keeps these strings from the morph-group debug commands.
static char kLockedMessage[] = "mgroups are maxed and locked.";
static char kUnlockedMessage[] = "mgroups are zeroed and unlocked.";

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

// Cross-links every morph group to each overlay model list that
// references it during morph and region loading.
void LinkGroupsToLists(void) {
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        for (OmlList* l = gOverlayModelLists; l; l = l->next) {
            if (l->groups.Find(g) != -1) {
                g->lists.Push(l);
            }
        }
    }
}

// Walks the morph group list by zero-based index, returning null if the list ends first.
MorphGroup* GetMorphGroup(int i) {
    MorphGroup* g;
    for (g = gMorphGroups; g && --i >= 0; g = g->next) {
    }
    return g;
}

void CreateMorphGroupFromKey(MorphGroup** head, ValueNode* node, const char* key, ValueTable* regions);
void LoadOmlLists(OmlList** head, ValueNode* node, const char* key, int unused);

// Look for regions first, then groups, then overlay lists. Load the base map model even if a table is missing.
void LoadMorphAndRegionData(void) {
    gMorphGroups = NULL;
    ValueTable* regions = TryLoadValueTable("mregion.val");
    if (regions) {
        ValueTable* morph = TryLoadValueTable("mmorph.val");
        if (morph) {
            CreateMorphGroupFromKey(&gMorphGroups, morph->FindChild("morph_groups"), "morph_group", regions);
            ValueTable* table = TryLoadValueTable("wlmodels.val");
            if (table) {
                LoadOmlLists(&gOverlayModelLists, table->FindChild("oml_lists"), "oml", 0);
                LinkGroupsToLists();
                FreeValueTable(table);
            }
            FreeValueTable(morph);
        }
        FreeValueTable(regions);
    }
    gWlMapModel = mrModelLoad("wlmap.mod", 0, 0);
    gMGroupsLocked = 0;
}

// Makes a MorphGroup from each child of node named key, pushed on the front of *head, so the list (and GetMorphGroup's
// index) runs in reverse child order. LoadMorphAndRegionData passes mmorph.val's "morph_groups" and "morph_group".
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

// Pushes a MorphRegion onto *head for each child of node named key (the MorphGroup constructor passes "morph_region").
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

// Adds an OmlList for each child of node named key to the front of *head; the last argument is unused.
// LoadMorphAndRegionData passes wlmodels.val's "oml_lists" and "oml".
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

void DeleteMorphGroups(MorphGroup** head);
void ClearOmlList(OmlList** head);

// Unloads wlmap.mod, then deletes the morph groups and overlay model lists and clears both list heads.
void UnloadMorphGroups(void) {
    mrModelUnload(gWlMapModel);
    DeleteMorphGroups(&gMorphGroups);
    ClearOmlList(&gOverlayModelLists);
}

// Deletes every MorphGroup in the singly linked list and clears the
// caller's head pointer.
void DeleteMorphGroups(MorphGroup** head) {
    MorphGroup* g = *head;
    while (g) {
        MorphGroup* next = g->next;
        delete g;
        g = next;
    }
    *head = NULL;
}

// Deletes every MorphRegion in the singly linked list and clears the
// caller's head pointer.
void ClearMorphRegions(MorphRegion** head) {
    MorphRegion* r = *head;
    while (r) {
        MorphRegion* next = r->next;
        delete r;
        r = next;
    }
    *head = NULL;
}

// Deletes every OmlList entry in the singly linked list and clears the
// caller's head pointer.
void ClearOmlList(OmlList** head) {
    OmlList* l = *head;
    while (l) {
        OmlList* next = l->next;
        delete l;
        l = next;
    }
    *head = NULL;
}


// Set each group to its starting position. The lock is only ever written with zero.
void ResetAllMorphGroups(void) {
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        SetMorphGroupPosition(g, 0.0f);
    }
    gMGroupsLocked = 0;
}

// Finds the first exactly named morph group for WorldMorph_ASE::Load, or null if none matches.
MorphGroup* FindMorphGroupByName(const char* name) {
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        if (strcmp(name, g->name) == 0) {
            return g;
        }
    }
    return NULL;
}

// When unlocked, stores the position from WorldMorph_ASE::Set or ResetAllMorphGroups
// and interpolates each region's weight between its endpoints.
void SetMorphGroupPosition(MorphGroup* group, f32 t) {
    if (!gMGroupsLocked) {
        group->t = t;
        for (MorphRegion* r = group->regions; r; r = r->next) {
            SetWorldMorphWeight(r->index, Lerp(r->start, r->stop, t));
        }
    }
}

// Checks a grouped WorldMorph_ASE region by index for Handles.
int CheckRegionExists(MorphGroup* group, int region) {
    for (MorphRegion* r = group->regions; r; r = r->next) {
        if (r->index == region) {
            return 1;
        }
    }
    return 0;
}

// Draw the base model. Mark the lists of groups with positive positions, then draw each marked list once.
// The first model gets at least 1/255 alpha. The others take their computed weights directly.
void DrawMorphGroups(void) {
    mrModelDraw(gWlMapModel);
    for (MorphGroup* g = gMorphGroups; g; g = g->next) {
        if (g->t > 0.0f) {
            for (int i = 0; i < g->lists.count; i++) {
                g->lists[i]->dirty = 1;
            }
        }
    }
    for (OmlList* l = gOverlayModelLists; l; l = l->next) {
        if (l->dirty) {
            f32 w[2];
            f32 out[4];
            for (int i = 0; i < l->groups.count; i++) {
                w[i] = l->groups[i]->t;
            }
            SplitMorphWeights(out, w, l->groups.count, 1.0f);
            SetDrawAlpha((1.0f / 255.0f > out[0]) ? 1.0f / 255.0f : out[0]);
            mrModelDraw(l->models[0]);
            for (int i = 1; i < l->models.count; i++) {
                SetDrawAlpha(out[i]);
                mrModelDraw(l->models[i]);
            }
            l->dirty = 0;
        }
    }
    ResetTevAlpha();
}
