#ifndef GAME_UMAT_H
#define GAME_UMAT_H
// umat.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct UMatTex {
    const char* name;  // offset 0x0
    s32 tex;           // offset 0x4
};

struct GMat;
struct SetPlacer;
struct UMat {
    void Free(void);

    const char* name;  // offset 0x0
    GMat* material;            // offset 0x4
    SetPlacer* set_placer;            // offset 0x8
    UMatTex road[4];   // offset 0xC
    s32 sky;           // offset 0x2C
};

#ifdef __cplusplus
extern "C" {
#endif

ValueNode*GetUMatGlobalParams(void);

ValueTable* LoadTableWithLoader(ValueTable* (*loader)(const char*), const char* name);
UMat* GetUMat(u32 i);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void FreeUMats(void);
void LoadUMats(void);
void LoadUmat(void);
#ifdef __cplusplus
}
#endif

#endif
