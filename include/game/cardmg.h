// Car damage, hinged parts, wipers, and damage state.
#ifndef GAME_CARDMG_H
#define GAME_CARDMG_H

#include "game/common.h"

class CarBody;
struct CarDesc;
struct CarDrawState;
struct CarState;

extern "C" {
void CarDamageBegin(void);
void CarDamageEnd(void);
void InitializeCarDamage(CarBody* car, CarDesc* desc);
void UpdateHingedParts(CarBody* car);
void UpdateCarDamageModel(CarBody* car, CarDrawState* draw_state);
void CrashCar(CarBody* car);
void RestoreDamageState(CarBody* car, const CarState* q);
void SaveDamageState(CarBody* car, CarState* q);
void StartCarWipers(CarBody* car);
void DetachWheelFromCar(CarBody* car, int wheel_index);
void BreakOffDetachedParts(CarBody* car);
int ShedPanel(CarBody* car, s32 part, const ValVec3* off, const ValVec3* lo, const ValVec3* hi, int n, const s32* ids);
}

#endif
