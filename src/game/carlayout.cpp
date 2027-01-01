// Truck damage layouts for Excite Race, Challenge, Versus and Tutorial. CarBody and CarModel share a layout by
// vehicle name, ignoring case. The first request keeps physics.val and reads bone.mvl from the truck's .car set.
// Numbered bones give dent centres and travel limits (inches converted to metres) and weakness. The 32 bounds
// are panel boxes indexed by part bit. The last release frees the physics table, links and layout.
// Unused: the bone.val fallback (all 40 sets have bone.mvl), bonemod overrides (no file), link and wheel node
// reads (none in the chosen tables). The four wheel entries are cleared but never read. Damage ignores dmg_dist.
// Also here: startup's PlayMovieFile runs but plays nothing. Returning 0 skips the random clip after the logo
// request. Unused: ShowOptionsCredits (only the uncalled RunOptionsScreen asks for it) and the bad-bone defaults.
// Talks to: res, valtable, carbody, carmodel, cardmg, app, uioptions.
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carres.h"
#include "game/units.h"
#include "game/carlayout.h"
#include "game/vec3_inl.h"



CarLayout* gCarLayouts;  // loaded layouts

// Copies the vector and scales the destination from inches to meters.
static inline void SetInches(ValVec3* dst, const ValVec3& v) {
    *dst = v;
    ScaleVector(dst, *dst, kInch);
}

// Always fails. Startup skips the random clip after the logo request. The unused kiosk would skip its next logos.
int PlayMovieFile(const char*) { return 0; }

// Unused: empty credits action in RunOptionsScreen. The active options menu calls ShowCredits separately.
void ShowOptionsCredits(void) {}

// Unused: HasChild stops the loop before a missing bone can reach FindChild.
void SetBoneDefaultBounds(LayoutBone* b) {
    f32 r = 10.0f;
    b->max.x = r;
    b->min.x = -r;
    b->min.y = -r;
    b->min.z = -r;
    b->max.y = r;
    b->max.z = r;
    b->center.Set(0.0f, 0.0f, 0.0f);
    b->weakness = 1.0f;
}

// Reads consecutive bone_1 through at most bone_161. The US tables leave is_welded false. The link scans find
// nothing and the wheel loop clears all four entries. Unused: the null table branch (LoadValueTable is required).
void ParseCarBoneLayout(CarLayout* l, ValueTable* boneTable, ValueTable* modTable, const char* car) {
    if (boneTable) {
        int w;
        int i;
        l->numBones = 0;
        l->bones[0].id = 0;
        // Unused: overrides would change travel and centre. Weld and damage settings come from the base bone.
        for (i = 1; i < 162; i++) {
            ValueNode* node;
            char key[0x20];
            LayoutBone* bone = &l->bones[i];
            bone->id = i;
            sprintf(key, "bone_%d", i);
            if (!boneTable->HasChild(key)) {
                break;
            }
            node = boneTable->FindChild(key);
            ValueNode* mod = node;
            l->numBones = i + 1;
            if (modTable && modTable->HasChild(key)) {
                mod = modTable->FindChild(key);
            }
            if (node) {
                SetInches(&bone->min, mod->GetVec3("travel_min"));
                SetInches(&bone->max, mod->GetVec3("travel_max"));
                SetInches(&bone->center, mod->GetVec3("link_center"));
                bone->welded = node->GetBool("is_welded", 0);
                bone->weakness = node->GetFloat("weakness");
                bone->dmgDist = node->GetFloat("dmg_dist", In(8.0f));
            } else {
                DebugPrint("layout: WARNING: Car \"%s\" using bad bone info for bone %d", car, i);
                SetBoneDefaultBounds(bone);
            }
        }
        // Count and allocate inter-bone deformation links, validating endpoint bone indices.
        ValueNode* child;
        l->numLinks = 0;
        int childIndex = 0;
        while ((child = boneTable->GetChild(childIndex++)) != NULL) {
            if (strcasecmp(child->GetName(), "link") == 0) {
                l->numLinks++;
            }
        }
        l->links = new ("layout: boneconn") LayoutLink[l->numLinks];
        int n = 0;
        l->numLinks = n;
        while ((child = boneTable->GetChild(n++)) != NULL) {
            if (strcasecmp(child->GetName(), "link") == 0) {
                LayoutLink* link = &l->links[l->numLinks++];
                link->i = child->GetIntValue("i");
                link->j = child->GetIntValue("j");
                link->linear = child->GetFloat("linear");
                link->planar = child->GetFloat("planar");
                link->pop = child->GetFloat("pop", 0.0f);
                if (link->i < 1 || link->i >= 162) {
                    GamePanic("layout: link: \"i\" out of range (%d)", link->i);
                }
                if (link->j < 1 || link->j >= 162) {
                    GamePanic("layout: link: \"i\" out of range (%d)", link->j);
                }
            }
        }
        // Read the four wheel bone mappings (lf, rf, lr, rr) and their per-axis scale factors.
        for (w = 0; w < 4; w++) {
            ValueNode* node;
            const char* names[4] = {"lf", "rf", "lr", "rr"};
            char key[0x20];
            sprintf(key, "wheel_%s", names[w]);
            if (boneTable->HasChild(key)) {
                node = boneTable->FindChild(key);
            } else {
                node = NULL;
            }
            LayoutWheel* wheel = &l->wheels[w];
            memset(wheel, 0, sizeof(LayoutWheel));
            if (node) {
                wheel->boneId = node->GetIntValue("bone_id");
                wheel->xScale = node->GetFloat("x_scale", 0.0f);
                wheel->yScale = node->GetFloat("y_scale", 0.0f);
                wheel->zScale = node->GetFloat("z_scale", 0.0f);
            }
        }
    } else {
        DebugPrint("layout: WARNING: No bone info for car \"%s\"", car);
        memset(l->bones, 0, sizeof(l->bones));
        l->numLinks = 0;
        memset(l->wheels, 0, sizeof(l->wheels));
    }
}

// Builds a layout with one reference. The bone table can go once the bones and 32 min_N/max_N pairs are copied.
CarLayout* LoadCarLayoutBounds(const char* car, int unused) {
    CarLayout* l;
    ValueTable* mods;
    char path[0x80];
    char modPath[0x80];
    // The bone.val fallback and bonemod.bvl load are unused (see top).
    l = new ("layout") CarLayout;
    sprintf(path, "%s.car/physics.val", car);
    char key[0x20];
    l->physicsTable = LoadValueTable(path);
    sprintf(path, "%s.car/bone.mvl", car);
    if (!ResourceExists(path)) {
        sprintf(path, "%s.car/bone.val", car);
    }
    ValueTable* bones = LoadValueTable(path);
    sprintf(modPath, "%s.car/bonemod.bvl", car);
    if (ResourceExists(modPath)) {
        mods = LoadValueTable(modPath);
    } else {
        mods = NULL;
    }
    ParseCarBoneLayout(l, bones, mods, car);
    memset(l->bounds, 0, sizeof(l->bounds));
    // Read the panel boxes. Unused: the missing-bounds branch, since every bone.mvl has the node.
    if (bones->HasChild("bounds")) {
        ValueNode* node = bones->FindChild("bounds");
        for (int i = 0; i < 32; i++) {
            sprintf(key, "min_%d", i);
            l->bounds[i].min = node->GetVec3(key);
            sprintf(key, "max_%d", i);
            l->bounds[i].max = node->GetVec3(key);
        }
    } else {
        DebugPrint("layout: %s has no bounds table", car);
    }
    FreeValueTable(bones);
    if (mods) {
        FreeValueTable(mods);
    }
    l->refs = 1;
    strncpy(l->name, car, sizeof(l->name));
    l->name[sizeof(l->name) - 1] = '\0';
    l->physics = l->physicsTable;
    l->next = gCarLayouts;
    gCarLayouts = l;
    return l;
}

// Returns car's layout from gCarLayouts (name matched case-insensitively) with one more reference, else loads it.
CarLayout* FindOrLoadCarLayout(const char* car, int unused) {
    CarLayout* l;
    for (l = gCarLayouts; l; l = l->next) {
        if (strcasecmp(l->name, car) == 0) {
            l->refs++;
            break;
        }
    }
    if (!l) {
        l = LoadCarLayoutBounds(car, unused);
    }
    return l;
}

// Shares a layout by vehicle name ignoring case. A hit adds a reference and a newly loaded layout starts with one.
CarLayout* GetCarLayout(const char* car) { return FindOrLoadCarLayout(car, 0); }

// Drops one reference to layout l; at zero, unlinks it from gCarLayouts and frees it (~CarBody and ~CarModel call it).
void DecrementLayoutReference(CarLayout* l) {
    if (--l->refs == 0) {
        CarLayout** layout_link = &gCarLayouts;
        while (*layout_link) {
            if (*layout_link == l) {
                *layout_link = (*layout_link)->next;
                break;
            }
            layout_link = &(*layout_link)->next;
        }
        FreeValueTable(l->physicsTable);
        delete[] l->links;
        delete l;
    }
}
