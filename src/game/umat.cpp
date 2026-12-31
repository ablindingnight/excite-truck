// Unified material sets: umat.val (with includes) defines per-track material
// sets with road textures and a sky model, plus a global_parameters node.
// Class "UMat". Talks to: gmat, objplace, model, texture, valtable.
#include "game/objplace.h"
#include "game/texture.h"
#include "game/res.h"
#include <string.h>
#include "game/common.h"
#include "game/modelinfo.h"

#include "game/umat.h"
#include "game/model.h"

#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/simplearray.h"
#include "game/gmat.h"


typedef s32 (*TexLoader)(const char* name);
typedef ValueTable* (*TableLoader)(const char* name);

void ForgetRoadTexture(s32* tex);

// One ground material has four road texture slots and an optional
// sky model. FreeUMats repeats this cleanup in its loop.
inline void UMat::Free(void) {
        int k;
        for (k = 0; k < 4; k++) {
            ForgetRoadTexture(&road[k].tex);
        }
        if (sky != -1) {
            mrModelUnload(sky);
        }
    }

ValueNode* gUMatGlobalParams;  // global_parameters
FixedSimpleArray<ValueTable*, 16> gUMatTables;
FixedSimpleArray<UMat, 16> gUMats;

// Loads an optional road texture (LoadOptionalTexture); InitUMatFromNode loads the four road textures with it.
s32 LoadUMatRoadTexture(const char* name) { return LoadOptionalTexture(name); }

// Forgets a road texture (ForgetOptionalTexture); FreeUMats calls it per road slot (UMat::Free has no caller).
void ForgetRoadTexture(s32* tex) { ForgetOptionalTexture(tex); }

// True for an "include" node; LoadMaterialTable tests each node. No shipped umat.val has one.
int IsIncludeDirective(ValueNode* node) { return !strcasecmp("include", node->GetName()); }

// True for the "global_parameters" node; LoadMaterialTable keeps the first as gUMatGlobalParams.
int IsGlobalParametersNode(ValueNode* node) { return !strcasecmp("global_parameters", node->GetName()); }

// True for an "unified_material_set" node; LoadUMats makes a material set from each.
int IsUnifiedMaterialSet(ValueNode* node) { return !strcasecmp("unified_material_set", node->GetName()); }


// Loads a table and keeps it; follows its "include" nodes and keeps the first global_parameters node. A table that
// cannot be loaded is a fatal error.
void LoadMaterialTable(const char* name) {
    ValueTable* table = LoadTableWithLoader(TryLoadValueTable, name);
    if (table) {
        ValueNode* node;
        gUMatTables.Push(table);
        for (int i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (IsIncludeDirective(node)) {
                LoadMaterialTable(node->GetValue("name"));
            } else if (IsGlobalParametersNode(node) && !gUMatGlobalParams) {
                gUMatGlobalParams = node;
            }
        }
    } else {
        GamePanic("UMat: Can't load %s", name);
    }
}

// Calls loader on name; LoadMaterialTable and LoadTreeClassData load their tables with TryLoadValueTable through it.
ValueTable* LoadTableWithLoader(TableLoader loader, const char* name) { return loader(name); }

// Fills one set from its node: name, ground material and set placer, four road textures (road_tex1 to road_tex4, each
// defaulting to road_tex) and the sky model (sky_model; -1 when there is none or it fails to load).
void InitUMatFromNode(UMat* material, ValueNode* node) {
    material->name = node->GetValue("name");
    CreateGMaterial(node, node->FindChild("ground_tex_params"));
    AddSetPlacer(node);
    material->material = FindGMatByName(material->name);
    material->set_placer = FindSetPlacerByName(material->name);
    const char* def = node->GetString("road_tex", "");
    for (int k = 0; k < 4; k++) {
        char key[32];
        SafeSprintf(key, sizeof(key), "road_tex%d", k + 1);
        material->road[k].name = node->GetString(key, def);
        material->road[k].tex = LoadTextureWithLoader(LoadUMatRoadTexture, material->road[k].name);
    }
    const char* sky = node->GetString("sky_model", 0);
    ModelInfo* model = sky ? LoadModelWithLoader(LoadModelInfo, sky) : 0;
    if (model) {
        material->sky = GetOrCreateModelInstance(sky, model, 0, 0);
    } else {
        material->sky = -1;
    }
}

// Loads umat.val and its includes; the global parameters default to an empty node.
void LoadUmat(void) {
    const char* name = "umat.val";
    WaitForAsyncResourceSet(name);
    LoadMaterialTable(name);
    if (!gUMatGlobalParams) {
        gUMatGlobalParams = GetEmptyValueNode();
    }
}

// Releases the road textures and sky models and frees the tables.
void FreeUMats(void) {
    int i;
    for (i = 0; i < gUMats.count; i++) {
        UMat& material = gUMats[i];
        for (int k = 0; k < 4; k++) {
            ForgetRoadTexture(&material.road[k].tex);
        }
        if (material.sky != -1) {
            mrModelUnload(material.sky);
        }
    }
    for (int i = 0; i < gUMatTables.count; i++) {
        FreeValueTable(gUMatTables[i]);
    }
    gUMatTables.count = 0;
    gUMats.count = 0;
    gUMatGlobalParams = 0;
}

// Makes a set from every unified_material_set node of the loaded tables.
void LoadUMats(void) {
    for (int i = 0; i < gUMatTables.count; i++) {
        ValueTable* table = gUMatTables[i];
        ValueNode* node;
        for (int j = 0; (node = table->GetChild(j)) != 0; j++) {
            if (IsUnifiedMaterialSet(node)) {
                InitUMatFromNode(gUMats.Add(), node);
            }
        }
    }
}

// Set i, wrapped by the number of sets.
UMat* GetUMat(u32 i) { return &gUMats[i % gUMats.count]; }

// The global_parameters node (an empty node when no umat.val has one); ground, crystal mode and road scale read it.
ValueNode* GetUMatGlobalParams(void) { return gUMatGlobalParams; }
