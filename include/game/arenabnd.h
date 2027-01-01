// Polygon tests use world X,Z. See bound.h for sets and tableref.h for the separate event table lookup.
#ifndef GAME_ARENABND_H
#define GAME_ARENABND_H

#include "game/common.h"
#include "game/v2.h"

struct Bound;
class CarBody;
struct EventInfo;

Bound* ParseBoundPoints(ValueNode* node);
int IsCarInBound(CarBody* car, Bound* b);
int IsPointInBound(const Bound* b, f32 x, f32 y);
V2C CalculateBoundCenter(const Bound* b);
void LoadEventTable(EventInfo* ev);
void FreeArenaBounds(void);

#endif
