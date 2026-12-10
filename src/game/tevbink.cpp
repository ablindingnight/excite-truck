// TEV presets and Bink movies (0x802DEAC4-0x802E1728): the fixed texture-environment setups (and their
// cleanups) that the GX state code picks per surface mode - envmaps, lightmaps, specular, indirect
// warps, the ground layers - followed by the Bink movie player on its own SimpleHeap: open/close,
// per-frame decode, and drawing the frame as a YUV quad. Names are guesses apart from the strings.
// The movie player opens any name as "video/<name>.bik"; the TEV setups also cover the glare pass.
// Talks to: gx, kernel (DrawVideoFrame), file, movieinfo; the Bink library is in the unk_8011*.c units.
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXBump.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTexture.h>
#include "game/strcopy.h"
#include "game/strcat.h"

// GXColor: the SDK's.

// GXColorS10: the SDK's.

extern "C" {
GXTexObj* GetAmbientMapTexObj(void);
GXTexObj* GetEnvMapTexObj(void);
GXTexObj* fn_802D30FC(void);
GXTexObj* fn_802D3100(void);
GXTexObj* fn_802D312C(void);
GXTexObj* fn_802D3130(void);
GXTexObj* fn_802D3134(void);
GXTexObj* fn_802D3138(void);
void ApplyGxBlendMode(void);
void ResetGxState(void);
void SetGxTevAlpha(f32 a);
void Begin2DDraw(int a);
void fn_802C8DB8(void* verts, int nverts, const u16* idx, int n);
void EndTexturedDraw(void);
void GamePanic(const char* fmt, ...);  // fatal
void DebugPrint(const char* fmt, ...);  // warning print
int GetMilliseconds(void);                   // milliseconds
int SafeSprintf(char* dst, int n, const char* fmt, ...);
char* strrchr(const char* s, int c);
void SetMemAlignment(int align);
void UseMem2ForNextAlloc(void);
int LoadFileWithName(const char* path);  // open
void ReadFileBuffer(int fd, void* buf, u32 n);
void FileClose(int* fd);
void* BinkOpen(const char* name, u32 flags);  // BinkOpen
void BinkGetFrameBuffersInfo(void* bink, void* info);
void BinkRegisterFrameBuffers(void* bink, void* info);
void BinkClose(void* bink);  // BinkClose
void BinkDoFrame(void* bink);  // BinkDoFrame
void BinkNextFrame(void* bink);  // BinkNextFrame
int IsHomeButtonActive(void);
void BinkSetMemory(void* (*alloc)(u32), void (*free)(void*));
void BinkSetSoundSystem(void* fn, void* arg);
struct StreamAllocator;
void* BinkOpenAX(StreamAllocator *allocator);
void FreeVideoMemory(void* tex);
int AllocateVideoFrames(void* tex);
void ClearNextVideoBusy(void* tex);
void FlushVideoLumaPlane(void* tex);
void DrawVideoFrame(void* tex, u32 w, u32 h, f32 x, f32 y, f32 sx, f32 sy, f32 a);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

extern "C" {

void SetupTextureGeneration(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, 33, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)0, 36, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)2, (GXTexGenType)1, (GXTexGenSrc)0, 39, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)3, (GXTexGenType)1, (GXTexGenSrc)0, 30, (GXBool)0, 125);
    GXSetNumTexGens(4);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)3, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)2, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)2, (GXTexCoordID)0, (GXTexMapID)3, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)3, (GXTexCoordID)2, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)4, (GXTexCoordID)1, (GXTexMapID)4, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)3, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)4, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)1);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)2, (GXTevColorArg)0, (GXTevColorArg)2, (GXTevColorArg)9, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)3, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)3, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)4, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)4, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)4, (GXTevAlphaArg)4, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)4, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(5);
}

void ResetTevSwapModes(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)3, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)4, (GXTevSwapSel)0, (GXTevSwapSel)0);
}

void SetupTextureStage0(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)4);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)5, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(1);
    GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)0);
}

void EndGlareTev(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    ApplyGxBlendMode();
}

void SetupTextureAndTevStages(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)0, (GXTexGenSrc)1, 42, (GXBool)1, 76);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)1, 33, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetIndTexOrder((GXIndTexStageID)0, (GXTexCoordID)0, (GXTexMapID)5);
    GXSetNumIndStages(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)7, (GXChannelID)4);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)255, (GXTexMapID)6, (GXChannelID)255);
    GXSetTevSwapModeTable((GXTevSwapSel)1, (GXTevColorChan)2, (GXTevColorChan)2, (GXTevColorChan)2, (GXTevColorChan)0);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)1);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)10, (GXTevColorArg)6, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)4, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)9, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevIndirect((GXTevStageID)1, (GXIndTexStageID)0, (GXIndTexFormat)0, (GXIndTexBiasSel)0, (GXIndTexMtxID)1, (GXIndTexWrap)6, (GXIndTexWrap)6, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
    GXSetNumTevStages(2);
    GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)0, (GXLogicOp)0);
    GXLoadTexObj(fn_802D312C(), (GXTexMapID)5);
    GXLoadTexObj(GetAmbientMapTexObj(), (GXTexMapID)7);
    GXLoadTexObj(GetEnvMapTexObj(), (GXTexMapID)6);
}

void ResetTevSwapTableAndIndirect(void) {
    GXSetTevSwapModeTable((GXTevSwapSel)1, (GXTevColorChan)0, (GXTevColorChan)0, (GXTevColorChan)0, (GXTevColorChan)3);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    ApplyGxBlendMode();
    GXSetNumIndStages(0);
    GXSetTevDirect((GXTevStageID)1);
}

void ConfigureTextureStage0(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)1, 42, (GXBool)0, 125);
    GXSetNumTexGens(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)4);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)10, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)1, (GXTevScale)1, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(1);
}

void ResetTevSwap0(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
}

void SetupTevEnvA(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, 45, (GXBool)0, 125);
    GXSetNumTexGens(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)255, (GXTexMapID)255, (GXChannelID)4);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)7, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)10, (GXTevColorArg)6, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)1, (GXTevScale)1, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)9, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
    GXLoadTexObj(fn_802D3138(), (GXTexMapID)7);
}

void ResetTevSwap01(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
}

void ConfigureTextureAndTevStages(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)0, (GXTexGenSrc)1, 42, (GXBool)1, 76);
    GXSetNumTexGens(2);
    GXSetIndTexOrder((GXIndTexStageID)0, (GXTexCoordID)1, (GXTexMapID)5);
    GXSetNumIndStages(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)4);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)255, (GXTexMapID)6, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)10, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)1, (GXTevScale)1, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)9, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevIndirect((GXTevStageID)1, (GXIndTexStageID)0, (GXIndTexFormat)0, (GXIndTexBiasSel)0, (GXIndTexMtxID)1, (GXIndTexWrap)6, (GXIndTexWrap)6, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
    GXSetNumTevStages(2);
    GXLoadTexObj(fn_802D3130(), (GXTexMapID)5);
    GXLoadTexObj(fn_802D3100(), (GXTexMapID)6);
}

void ResetTevSwapAndIndirect(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetNumIndStages(0);
    GXSetTevDirect((GXTevStageID)1);
}

void ConfigureRenderPipeline(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)0, (GXTexGenSrc)1, 42, (GXBool)1, 76);
    GXSetNumTexGens(2);
    GXSetIndTexOrder((GXIndTexStageID)0, (GXTexCoordID)1, (GXTexMapID)5);
    GXSetNumIndStages(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)4);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)255, (GXTexMapID)6, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)2, (GXTexCoordID)0, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)10, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)9, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevIndirect((GXTevStageID)1, (GXIndTexStageID)0, (GXIndTexFormat)0, (GXIndTexBiasSel)0, (GXIndTexMtxID)1, (GXIndTexWrap)6, (GXIndTexWrap)6, (GXBool)0, (GXBool)0, (GXIndTexAlphaSel)0);
    GXSetTevColorIn((GXTevStageID)2, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)4, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(3);
    GXLoadTexObj(fn_802D3134(), (GXTexMapID)5);
    GXLoadTexObj(fn_802D30FC(), (GXTexMapID)6);
}

void ResetTevSwap012AndIndirect(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetNumIndStages(0);
    GXSetTevDirect((GXTevStageID)1);
}

void SetupTevNormalTexGen(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)4);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)255, (GXTexMapID)255, (GXChannelID)5);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)10, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)1, (GXTevScale)1, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)10, (GXTevColorArg)5, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
}

void SetupTevSwapModes(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
}

void SetupOceanTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, 30, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)0, 30, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
    GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)0);
}

void EndOceanTev(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    ApplyGxBlendMode();
}

void SetupGroundTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, 30, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevKAlphaSel((GXTevStageID)0, (GXTevKAlphaSel)29);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)6, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
}

void SetupGroundAlphaTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, 30, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)2, (GXTexCoordID)1, (GXTexMapID)2, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)2, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevKAlphaSel((GXTevStageID)2, (GXTevKAlphaSel)29);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)6, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(3);
}

void SetupGroundBatchTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)5, 60, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)1, (GXChannelID)4);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)5, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
}

void SetupGroundBatchAlphaTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)5, 60, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)2, (GXTexCoordID)1, (GXTexMapID)2, (GXChannelID)4);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)2, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)5, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(3);
}

void SetupTextureStage(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevKColorSel((GXTevStageID)0, (GXTevKColorSel)13);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)14, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevKAlphaSel((GXTevStageID)0, (GXTevKAlphaSel)29);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)6, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(1);
}

void SetupGroundCpuLitAlphaTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetNumTexGens(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)2, (GXChannelID)255);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevKColorSel((GXTevStageID)0, (GXTevKColorSel)13);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)14, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevKAlphaSel((GXTevStageID)1, (GXTevKAlphaSel)29);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)6, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
}

void SetupGroundLayersTev(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)0, 33, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)0, 30, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)2, (GXTexGenType)1, (GXTexGenSrc)0, 39, (GXBool)0, 125);
    GXSetNumTexGens(3);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)1, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)3, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)2, (GXTexCoordID)0, (GXTexMapID)4, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)3, (GXTexCoordID)2, (GXTexMapID)0, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)4, (GXTexCoordID)1, (GXTexMapID)2, (GXChannelID)255);
    GXSetTevSwapModeTable((GXTevSwapSel)1, (GXTevColorChan)3, (GXTevColorChan)3, (GXTevColorChan)3, (GXTevColorChan)3);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)1);
    GXSetTevSwapMode((GXTevStageID)3, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)4, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)8, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)1);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)2, (GXTevColorArg)0, (GXTevColorArg)2, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)2, (GXTevAlphaArg)4, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)2, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)1);
    GXSetTevColorIn((GXTevStageID)3, (GXTevColorArg)15, (GXTevColorArg)0, (GXTevColorArg)8, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)3, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)3, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)4, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)15, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)4, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)4, (GXTevAlphaArg)7, (GXTevAlphaArg)4, (GXTevAlphaArg)1, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)4, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(5);
    GXSetBlendMode((GXBlendMode)1, (GXBlendFactor)4, (GXBlendFactor)5, (GXLogicOp)0);
}

void fn_802E09EC(void) {
    GXSetTexCoordGen2((GXTexCoordID)0, (GXTexGenType)1, (GXTexGenSrc)4, 60, (GXBool)0, 125);
    GXSetTexCoordGen2((GXTexCoordID)1, (GXTexGenType)1, (GXTexGenSrc)1, 42, (GXBool)0, 125);
    GXSetNumTexGens(2);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)1, (GXTexMapID)2, (GXChannelID)255);
    GXSetTevOrder((GXTevStageID)1, (GXTexCoordID)0, (GXTexMapID)0, (GXChannelID)4);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorIn((GXTevStageID)0, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)5, (GXTevColorArg)15);
    GXSetTevColorOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)0, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7);
    GXSetTevAlphaOp((GXTevStageID)0, (GXTevOp)0, (GXTevBias)1, (GXTevScale)1, (GXBool)1, (GXTevRegID)0);
    GXSetTevColorIn((GXTevStageID)1, (GXTevColorArg)15, (GXTevColorArg)8, (GXTevColorArg)10, (GXTevColorArg)0);
    GXSetTevColorOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetTevAlphaIn((GXTevStageID)1, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)7, (GXTevAlphaArg)0);
    GXSetTevAlphaOp((GXTevStageID)1, (GXTevOp)0, (GXTevBias)0, (GXTevScale)0, (GXBool)1, (GXTevRegID)0);
    GXSetNumTevStages(2);
}

void fn_802E0B68(void) {
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
}

}  // extern "C"

struct HeapBlock {
    u32 magic;        // offset 0x0
    s32 size;         // offset 0x4
    HeapBlock* next;  // offset 0x8
    void* heap;       // offset 0xC
};

struct SimpleHeap {
    SimpleHeap(void* mem, s32 size, u32 alignment) {
        used = 0;
        align = alignment - 1;
        HeapBlock* b = (HeapBlock*)mem;
        b->magic = 0xABCFEED0;
        b->next = 0;
        b->size = size - ((align + 0x10) & ~align);
        b->heap = this;
        free = b;
        active = 1;
    }
    ~SimpleHeap(void) {
        if (used) {
            Dump("~SimpleHeap");
            GamePanic("SimpleHeap Destroyed with pending allocations");
        }
    }
    static void ReportAllocationFailure(s32 size) {
        GamePanic("SimpleHeap: out of memory for %d byte allocation.", size);
    }
    void* Alloc(u32 size) {
        s32 n = (size + align) & ~align;
        HeapBlock* split;
        HeapBlock** best = 0;
        s32 bestSize = 0x7FFFFFFF;
        void* res = 0;
        for (HeapBlock** l = &free; *l; l = &(*l)->next) {
            HeapBlock* b = *l;
            if (b->size >= n && bestSize > b->size) {
                best = l;
                bestSize = b->size;
            }
        }
        if (best) {
            split = 0;
            HeapBlock* b = *best;
            bestSize = b->size - n;
            HeapBlock* next = b->next;
            s32 hdr = (align + 0x10) & ~align;
            if (bestSize > hdr + 0x20) {
                HeapBlock* s = (HeapBlock*)((u8*)b + align + (n + 1));
                s->magic = 0xABCFEED0;
                s->next = 0;
                s->size = bestSize - ((align + 0x10) & ~align);
                s->heap = this;
                b->size = n;
                split = s;
            }
            if (split) {
                split->next = next;
                *best = split;
            } else {
                *best = next;
            }
            b->next = used;
            used = b;
            res = (u8*)b + align + 1;
        }
        if (!res && active) {
            ReportAllocationFailure(n);
        }
        return res;
    }
    void Dump(const char* who) {
        DebugPrint("SimpleHeap dump: %s", who);
        DebugPrint("Allocated:");
        u32 total = 0;
        for (HeapBlock* b = used; b; b = b->next) {
            DebugPrint("	user ptr %8.8p: %d", b + 1, b->size);
            total += b->size;
        }
        DebugPrint("	%dK total", total >> 10);
        u32 nfree = 0;
        DebugPrint("Free:");
        for (HeapBlock* b = free; b; b = b->next) {
            DebugPrint("	user ptr %8.8p: %d", b + 1, b->size);
            nfree += b->size;
        }
        DebugPrint("	%dK total", nfree >> 10);
    }
    u8 active;        // offset 0x0
    u32 align;        // offset 0x4
    HeapBlock* free;  // offset 0x8
    HeapBlock* used;  // offset 0xC
};

struct BinkMovie {
    u32 magic;        // offset 0x0
    u32* bink;        // offset 0x4
    char name[0x40];  // offset 0x8
    u8 loop;          // offset 0x48
    u8 pad49[3];
    s32 time;         // offset 0x4C
    u8 tex[0x100];    // offset 0x50
    u8 info[0xD8];    // offset 0x150
};

SimpleHeap* gBinkHeap;
u8* gBinkMemory;

extern "C" {

BinkMovie* fn_802E0BA4(BinkMovie* m) { return m; }

BinkMovie* CreateBinkMovie(void) {
    BinkMovie* m = new ("BinkMovie") BinkMovie;
    m->magic = 0x10011001;
    return m;
}

void DeleteBinkMovie(BinkMovie* m) { operator delete(fn_802E0BA4(m)); }

void* AllocateMemory(u32 size) { return gBinkHeap->Alloc(size); }

void FreeHeapBlock(void* p) {
    SimpleHeap* h = gBinkHeap;
    HeapBlock* b = (HeapBlock*)((u8*)p - (h->align + 1));
    int merged;
    HeapBlock** m;
    int adj;
    HeapBlock* c;
    HeapBlock* a;
    for (HeapBlock** used = &h->used; *used; used = &(*used)->next) {
        if (*used == b) {
            *used = b->next;
            break;
        }
    }
    HeapBlock** seed = &h->free;
    b->next = *seed;
    *seed = b;
    HeapBlock** l = seed;
    do {
        merged = 0;
        for (m = &h->free; (c = *m) != 0; m = &c->next) {
            a = *l;
            u32 al = h->align;
            adj = 1;
            if ((u8*)a + al + 1 + a->size != (u8*)c && (u8*)c + al + 1 + c->size != (u8*)a) {
                adj = 0;
            }
            if (adj) {
                HeapBlock** dst = l;
                if ((u8*)c + al + 1 + c->size == (u8*)a) {
                    dst = m;
                    m = l;
                }
                (*dst)->size = (*dst)->size + (*m)->size + ((al + 0x10) & ~al);
                *m = (*m)->next;
                l = dst;
                merged = 1;
                break;
            }
        }
    } while (merged);
}

void CloseBinkMovie(BinkMovie* m) {
    if (m->bink) {
        FreeVideoMemory(m->tex);
        BinkClose(m->bink);
        m->bink = 0;
    }
}

void LoadBinkMovie(BinkMovie* m) {
    CloseBinkMovie(m);
    int fd = LoadFileWithName(m->name);
    if (fd != -1) {
        u8 hdr[0x20];
        ReadFileBuffer(fd, hdr, 0x20);
        FileClose(&fd);
    }
    m->bink = (u32*)BinkOpen(m->name, 0x100400);
    if (m->bink) {
        DebugPrint("bink: opened %s", m->name);
        BinkGetFrameBuffersInfo(m->bink, m->info);
        BinkGetFrameBuffersInfo(m->bink, m->info);
        if (!AllocateVideoFrames(m->tex)) {
            GamePanic("bmovie: can't create bink texture set");
        }
        BinkRegisterFrameBuffers(m->bink, m->info);
        m->time = GetMilliseconds();
    } else {
        DebugPrint("bink: can't open %s", m->name);
    }
}

void* gBinkAudioMemoryFuncs[2] = {(void*)AllocateMemory, (void*)FreeHeapBlock};

void InitializeBinkAudioMemory(void) {
    BinkSetMemory(AllocateMemory, FreeHeapBlock);
    BinkSetSoundSystem((void*)BinkOpenAX, gBinkAudioMemoryFuncs);
    SetMemAlignment(0x80);
    UseMem2ForNextAlloc();
    gBinkMemory = new ("bmemory") u8[0x600000];
    gBinkHeap = new ("bheap") SimpleHeap(gBinkMemory, 0x600000, 0x20);
}

void FreeBinkMemory(void) {
    delete gBinkHeap;
    gBinkHeap = 0;
    delete[] gBinkMemory;
    gBinkMemory = 0;
}

/* Bounded copy and append (n = buffer size), the same pair as carmodel's. */

BinkMovie* OpenBinkMovie(const char* name, u8 loop) {
    BinkMovie* r = CreateBinkMovie();
    BinkMovie* m = fn_802E0BA4(r);
    m->bink = 0;
    m->loop = loop;
    SafeSprintf(m->name, 0x40, "video/%s", name);
    char* dot = strrchr(m->name, '.');
    if (dot) {
        *dot = 0;
    }
    StrNCat(m->name, ".bik", 0x40);
    LoadBinkMovie(m);
    return r;
}

void UnloadBinkMovie(BinkMovie* m) {
    DebugPrint("drMovieUnload");
    CloseBinkMovie(fn_802E0BA4(m));
    DeleteBinkMovie(m);
}

void UpdateBinkMovie(BinkMovie* r) {
    BinkMovie* m = fn_802E0BA4(r);
    if (m->bink && m->bink[7]) {
        DebugPrint("bmovie: movie has error");
        CloseBinkMovie(m);
    }
    if (!m->bink) {
        LoadBinkMovie(m);
    }
    if (m->bink) {
        ClearNextVideoBusy(m->tex);
        BinkDoFrame(m->bink);
        int now = GetMilliseconds();
        if (now - m->time > 0x96) {
            DebugPrint("bmovie: resyncing timer");
            m->time = now - 0x20;
        }
        if (now - m->time > 0x1E) {
            if (!IsHomeButtonActive()) {
                BinkNextFrame(m->bink);
            }
            m->time += 0x20;
        }
        FlushVideoLumaPlane(m->tex);
    }
}

struct MVtx {
    f32 x, y, z;
    u32 c;
    f32 u, v;
};

const GXColorS10 gBinkZeroTevColor = {0, 0, 0, 0};

void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h) {
    BinkMovie* m = fn_802E0BA4(r);
    ResetGxState();
    if (!m->bink) {
        return;
    }
    Begin2DDraw(-1);
    MVtx v[4];
    for (int i = 0; i < 4; i++) {
        v[i].x = i & 1 ? 60.0f : 0.0f;
        v[i].y = i & 2 ? 40.0f : 0.0f;
        v[i].z = 0.0f;
        v[i].u = i & 1 ? 1.0f : 0.0f;
        v[i].v = i & 2 ? 1.0f : 0.0f;
        v[i].c = -1;
    }
    u16 ix[6] = {0, 1, 2, 2, 1, 3};
    fn_802C8DB8(v, 4, ix, 6);
    EndTexturedDraw();
    u32* b = m->bink;
    x = 320.0f + x;
    y = 240.0f + -y;
    f32 sx = w / (f32)b[0];
    f32 sy = h / (f32)b[1];
    GXSetZMode((GXBool)0, (GXCompare)7, (GXBool)0);
    GXSetColorUpdate((GXBool)1);
    GXSetAlphaCompare((GXCompare)7, 0, (GXAlphaOp)1, (GXCompare)0, 0);
    DrawVideoFrame(m->tex, m->bink[0], m->bink[1], x, y, sx, sy, 1.0f);
    SetGxTevAlpha(1.0f);
    GXSetTevSwapMode((GXTevStageID)0, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)1, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)2, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevSwapMode((GXTevStageID)3, (GXTevSwapSel)0, (GXTevSwapSel)0);
    GXSetTevColorS10((GXTevRegID)1, (GXColorS10)gBinkZeroTevColor);
    GXColor k = {0xFF, 0xFF, 0xFF, 0xFF};
    GXSetTevKColor((GXTevKColorID)0, (GXColor)k);
    GXSetTevKColor((GXTevKColorID)1, (GXColor)k);
    GXSetTevKColor((GXTevKColorID)2, (GXColor)k);
    GXSetTevSwapModeTable((GXTevSwapSel)0, (GXTevColorChan)0, (GXTevColorChan)1, (GXTevColorChan)2, (GXTevColorChan)3);
    ResetGxState();
    GetMilliseconds();
}

int fn_802E1718(s32) { return 0; }

}  // extern "C"
