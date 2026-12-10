// Unified material sets (0x802B539C-0x802B5B18): umat.val (with includes) defines per-track material
// sets with road textures and a sky model, plus a global_parameters node. Names are guesses apart
// from the keys and messages.
// Class "UMat". Talks to: gmat, objplace, model, texture, valtable.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/arrayref.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
int ResourceExists(const char* name);
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
ValueTable* TryLoadValueTable(const char* name);  // load value file, quiet
void FreeValueTable(ValueTable* t);
void WaitForAsyncResourceSet(const char* name);
ValueNode* GetEmptyValueNode(void);  // empty value node
void CreateGMaterial(ValueNode* n, ValueNode* ground);
void AddSetPlacer(ValueNode* n);
s32 FindGMatByName(const char* name);
s32 FindSetPlacerByName(const char* name);
void* LoadModelInfo(const char* name);
s32 GetOrCreateModelInstance(const char* name, void* model, int a, int b);
void mrModelUnload(s32 inst);
}

typedef s32 (*TexLoader)(const char* name);
typedef void* (*ModelLoader)(const char* name);
typedef ValueTable* (*TableLoader)(const char* name);

extern "C" {
void ForgetRoadTexture(s32* tex);
s32 fn_802B110C(TexLoader f, const char* name);
void* fn_802B2C34(ModelLoader f, const char* name);
}

struct UMatTex {
    const char* name;  // offset 0x0
    s32 tex;           // offset 0x4
};

struct UMat {
    void Free(void) {
        int k;
        for (k = 0; k < 4; k++) {
            ForgetRoadTexture(&road[k].tex);
        }
        if (sky != -1) {
            mrModelUnload(sky);
        }
    }
    const char* name;  // offset 0x0
    s32 x4;            // offset 0x4
    s32 x8;            // offset 0x8
    UMatTex road[4];   // offset 0xC
    s32 sky;           // offset 0x2C
};

struct UMatTableList : ArrayRef<ValueTable*> {
    UMatTableList(void) : ArrayRef<ValueTable*>(storage, 16) {}
    ValueTable* storage[16];
};

struct UMatList : ArrayRef<UMat> {
    UMatList(void) : ArrayRef<UMat>(storage, 16) {}
    UMat storage[16];
};

ValueNode* gUMatGlobalParams;  // global_parameters
UMatTableList gUMatTables;
UMatList gUMats;

extern "C" {

s32 LoadUMatRoadTexture(const char* name) {
    int ok = name && ResourceExists(name);
    if (ok) {
        return LoadTextureByName(name, 0);
    }
    return -2;
}

void ForgetRoadTexture(s32* tex) {
    if (*tex != -2) {
        gxForgetTexture(*tex);
        *tex = -2;
    }
}

int IsIncludeDirective(ValueNode* n) { return !strcasecmp("include", n->GetName()); }

int IsGlobalParametersNode(ValueNode* n) { return !strcasecmp("global_parameters", n->GetName()); }

int IsUnifiedMaterialSet(ValueNode* n) { return !strcasecmp("unified_material_set", n->GetName()); }

ValueTable* fn_802B561C(TableLoader f, const char* name);

void LoadMaterialTable(const char* name) {
    ValueTable* t = fn_802B561C(TryLoadValueTable, name);
    if (t) {
        ValueNode* n;
        *gUMatTables.Next() = t;
        for (int i = 0; (n = t->GetChild(i)) != 0; i++) {
            if (IsIncludeDirective(n)) {
                LoadMaterialTable(n->GetValue("name"));
            } else if (IsGlobalParametersNode(n) && !gUMatGlobalParams) {
                gUMatGlobalParams = n;
            }
        }
    } else {
        GamePanic("UMat: Can't load %s", name);
    }
}

ValueTable* fn_802B561C(TableLoader f, const char* name) { return f(name); }

void InitUMatFromNode(UMat* m, ValueNode* n) {
    m->name = n->GetValue("name");
    CreateGMaterial(n, n->FindChild("ground_tex_params"));
    AddSetPlacer(n);
    m->x4 = FindGMatByName(m->name);
    m->x8 = FindSetPlacerByName(m->name);
    const char* def = n->GetString("road_tex", "");
    for (int k = 0; k < 4; k++) {
        char key[32];
        SafeSprintf(key, sizeof(key), "road_tex%d", k + 1);
        m->road[k].name = n->GetString(key, def);
        m->road[k].tex = fn_802B110C(LoadUMatRoadTexture, m->road[k].name);
    }
    const char* sky = n->GetString("sky_model", 0);
    void* model = sky ? fn_802B2C34(LoadModelInfo, sky) : 0;
    if (model) {
        m->sky = GetOrCreateModelInstance(sky, model, 0, 0);
    } else {
        m->sky = -1;
    }
}

void LoadUmat(void) {
    const char* name = "umat.val";
    WaitForAsyncResourceSet(name);
    LoadMaterialTable(name);
    if (!gUMatGlobalParams) {
        gUMatGlobalParams = GetEmptyValueNode();
    }
}

void FreeUMats(void) {
    {
        int i;
        struct {
            UMat* material;
        } item;
        for (i = 0; i < gUMats.count; i++) {
            item.material = &gUMats.data[i];
            UMat& material = *item.material;
            for (int k = 0; k < 4; k++) {
                ForgetRoadTexture(&material.road[k].tex);
            }
            if (material.sky != -1) {
                mrModelUnload(material.sky);
            }
        }
    }
    for (int i = 0; i < gUMatTables.count; i++) {
        FreeValueTable(gUMatTables.data[i]);
    }
    gUMatTables.count = 0;
    gUMats.count = 0;
    gUMatGlobalParams = 0;
}

void LoadUMats(void) {
    for (int i = 0; i < gUMatTables.count; i++) {
        ValueTable* t = gUMatTables.data[i];
        ValueNode* n;
        for (int j = 0; (n = t->GetChild(j)) != 0; j++) {
            if (IsUnifiedMaterialSet(n)) {
                InitUMatFromNode(gUMats.Next(), n);
            }
        }
    }
}

UMat* GetUMat(u32 i) { return &gUMats.data[i % gUMats.count]; }

ValueNode* GetUMatGlobalParams(void) { return gUMatGlobalParams; }

}  // extern "C"
