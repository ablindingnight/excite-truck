#ifndef GAME_MLIST_H
#define GAME_MLIST_H
// mlist.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class MList;  // the batched render list
class TrackInst;

extern "C" {
void SortAndInitializeRenderBatches(MList* list);
void ReleaseMList(MList* list);
void AddMListObject(MList* m, TrackInst* o);
void SetMListPieceVisible(MList* list, int piece_index, int on);
void CalcMList(MList* list, int unused, const ValMatrix* mats, int n, f32 a, f32 b);
void ClearDrawnMList(void);
void UpdateMatrixSlot(MList* m, int i, const ValMatrix* mtx);
void HideMListPiece(MList* list, int piece_index);
int IsMListPieceVisible(MList* list, int piece_index);
void FlushRenderQueue(int pri);
void SwapAndRelocateMList(MList* list, u32 base);
}

#endif
