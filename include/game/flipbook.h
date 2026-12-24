#ifndef GAME_FLIPBOOK_H
#define GAME_FLIPBOOK_H
// Flip books (flipbook.cpp): its functions, as it defines them.
#include "game/common.h"

struct FlipBook;
class ValueNode;

extern "C" {
FlipBook* LoadFlipBookResource(const char* res, ValueNode* cfg);
void ForgetFlipBook(FlipBook* b);
int InterpolateFlipbookFrame(FlipBook* b, f32 t, const ValVec3* pos);
f32 GetFlipBookDuration(FlipBook* b);
}

#endif
