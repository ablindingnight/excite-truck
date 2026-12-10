// Car layouts (0x80278A1C-0x80279370): each car's damage bones, bone links, wheel bones and
// bounds from its .car directory, shared by name and reference counted. Names are guesses apart
// from the keys and messages.
// Also holds PlayMovieFile, the full-screen movie call, a stub returning 0 on retail.
// Talks to: res; used by cardmg and carmodel.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carlayout.h"
#include "game/units.h"

extern "C" {
int sprintf(char* buf, const char* fmt, ...);
void* memset(void* dst, int c, size_t n);
char* strncpy(char* dst, const char* src, size_t n);
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int ResourceExists(const char* name);       // resource exists
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

CarLayout* gCarLayouts;  // loaded layouts

static inline void SetInches(ValVec3* dst, const ValVec3& v) {
    *dst = v;
    dst->x *= 0.0254f;
    dst->y *= 0.0254f;
    dst->z *= 0.0254f;
}

extern "C" {

int PlayMovieFile(const char*) { return 0; }

void fn_80278A24(void) {}

// Fallback for a bone missing from the table.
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

void ParseCarBoneLayout(CarLayout* l, ValueTable* boneTable, ValueTable* modTable, const char* car) {
    if (boneTable) {
        int w;
        int i;
        l->numBones = 0;
        l->bones[0].id = 0;
        for (i = 1; i < 162; i++) {
            ValueNode* node;
            char key[0x20];
            LayoutBone* b = &l->bones[i];
            b->id = i;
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
                SetInches(&b->min, mod->GetVec3("travel_min"));
                SetInches(&b->max, mod->GetVec3("travel_max"));
                SetInches(&b->center, mod->GetVec3("link_center"));
                b->welded = node->GetBool("is_welded", 0);
                b->weakness = node->GetFloat("weakness");
                b->dmgDist = node->GetFloat("dmg_dist", In(8.0f));
            } else {
                DebugPrint("layout: WARNING: Car \"%s\" using bad bone info for bone %d", car, i);
                SetBoneDefaultBounds(b);
            }
        }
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
            LayoutWheel* wh = &l->wheels[w];
            memset(wh, 0, sizeof(LayoutWheel));
            if (node) {
                wh->boneId = node->GetIntValue("bone_id");
                wh->xScale = node->GetFloat("x_scale", 0.0f);
                wh->yScale = node->GetFloat("y_scale", 0.0f);
                wh->zScale = node->GetFloat("z_scale", 0.0f);
            }
        }
    } else {
        DebugPrint("layout: WARNING: No bone info for car \"%s\"", car);
        memset(l->bones, 0, sizeof(l->bones));
        l->numLinks = 0;
        memset(l->wheels, 0, sizeof(l->wheels));
    }
}

CarLayout* LoadCarLayoutBounds(const char* car, int unused) {
    CarLayout* l;
    ValueTable* mods;
    char path[0x80];
    char modPath[0x80];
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

CarLayout* GetCarLayout(const char* car) { return FindOrLoadCarLayout(car, 0); }

void DecrementLayoutReference(CarLayout* l) {
    if (--l->refs == 0) {
        CarLayout** pp = &gCarLayouts;
        while (*pp) {
            if (*pp == l) {
                *pp = (*pp)->next;
                break;
            }
            pp = &(*pp)->next;
        }
        FreeValueTable(l->physicsTable);
        delete[] l->links;
        delete l;
    }
}

}  // extern "C"
