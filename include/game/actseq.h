// Action sequences, triggers, and rumble.
#ifndef GAME_ACTSEQ_H
#define GAME_ACTSEQ_H

#include "game/common.h"

class ActionSequence;

extern "C" {
void InitializeRumbleSound(void);
void ActSeqResetAll(void);
void UpdateActionSequencesAndRumble(void);
void StopActionSequencesAndRumble(void);
void ShutdownActionSequences(void);
ActionSequence* LoadActionSequence(const char* name);
void StartActionSequenceWithRumble(ActionSequence* s, int forward, int rumble, const ValVec3* pos);
f32 ActSeqGetResetTime(ActionSequence* s);
int ActSeqTriggerResets(ActionSequence* s);
int ActSeqIsRunning(ActionSequence* s);
int ActSeqCanStart(ActionSequence* s);
int ActSeqOutsideActiveLaps(ActionSequence* s);
int ActSeqFindHandle(ActionSequence* s, const int* ids, int n);
void DrawActionText(void);
}

#endif
