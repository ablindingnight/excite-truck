// Car damage, hinged parts, wipers, and damage state.
#ifndef GAME_CARDMG_H
#define GAME_CARDMG_H

#include "game/common.h"

class CarBody;
struct CarDesc;
struct CarDrawState;
struct CarState;

#ifdef __cplusplus
extern "C" {
#endif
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
#ifdef __cplusplus
}
#endif

#endif
