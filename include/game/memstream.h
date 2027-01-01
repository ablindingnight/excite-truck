#ifndef GAME_MEMSTREAM_H
#define GAME_MEMSTREAM_H
// Race setup and physics use separate read and write positions over the same object descriptions.
#include "game/common.h"

class MemBuffer;
class MemStream;

MemBuffer* CreateMemBuffer(s32 size);
void DeleteMemoryBuffer(MemBuffer* buffer);
MemStream* CreateMemStream(MemBuffer* buffer);
void DeleteMemStream(MemStream* stream);
void ResetMemStreamPosition(MemStream* stream);
void SetMemoryStreamPosition(MemStream* stream, s32 pos);
s32 GetStreamPosition(MemStream* stream);
void WriteValueToStream(MemStream* stream, s32 v);
void MemStreamWrite(MemStream* stream, const void* src, s32 bytes);
void MemStreamReadS32(MemStream* stream, s32* out);
void MemStreamMap(MemStream* stream, void** out, s32 bytes);

#endif
