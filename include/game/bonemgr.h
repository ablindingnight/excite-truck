#ifndef GAME_BONEMGR_H
#define GAME_BONEMGR_H
// Builds bone commands and updates animated model poses.
#include "game/common.h"

struct BoneCmd;

extern "C" {
void InitializeBoneManager(void);
void FreeBoneMgr(void);
void ResetBoneMgr(void);
BoneCmd* NewBoneVectorCmdWithWords(int start, const ValVec3* v, int n, int wstart, const u32* w, int wn);
BoneCmd* NewBoneVectorCmd(int start, const ValVec3* v, int n);
BoneCmd* CreateCameraBoneCommand(int start, const ValMatrix* v, int n);
BoneCmd* NewTextureScrollCmd(f32 a, f32 b, f32 c);
void ApplyBoneCmd(BoneCmd* command);
void SetBillboardBoneVectors(const ValMatrix* frame);
void MarkBoneMgrDirty(void);
int BoneMgrUsesUnskinnedSurfaces(void);
}

extern ValMatrix gBoneMatrices[22];
extern u8 gBoneWordsChanged;
extern u32 gBoneWords[4];

#endif
