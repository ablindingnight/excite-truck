#ifndef GAME_FLIPBOOK_H
#define GAME_FLIPBOOK_H
// Unused: the sequence player would load, time, draw and release a book of camera-facing pictures.
#include "game/common.h"

struct FlipBook;
class ValueNode;

FlipBook* LoadFlipBookResource(const char* res, ValueNode* cfg);
void ForgetFlipBook(FlipBook* b);
int InterpolateFlipbookFrame(FlipBook* b, f32 t, const ValVec3* pos);
f32 GetFlipBookDuration(FlipBook* b);

#endif
