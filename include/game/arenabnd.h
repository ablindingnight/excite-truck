// Arena boundary loading and point or car tests.
#ifndef GAME_ARENABND_H
#define GAME_ARENABND_H

#include "game/common.h"
#include "game/v2.h"

struct Bound;
class CarBody;
struct EventInfo;

#ifdef __cplusplus
extern "C" {
#endif
Bound* ParseBoundPoints(ValueNode* node);
int IsCarInBound(CarBody* car, Bound* b);
int IsPointInBound(const Bound* b, f32 x, f32 y);
V2C CalculateBoundCenter(const Bound* b);
void LoadEventTable(EventInfo* ev);
void FreeArenaBounds(void);
#ifdef __cplusplus
}
#endif

#endif
