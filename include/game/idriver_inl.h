#ifndef GAME_IDRIVER_INL_H
#define GAME_IDRIVER_INL_H
// IDriver's default slots, for the units that derive drivers (aidriver, playcar, aicar).
#include "game/idriver.h"
#include "game/log.h"

// Does no controller shutdown itself. SpringCar stops its driver before deleting it.
inline IDriver::~IDriver(void) {}
// Calls GamePanic without storing the car. The controller swap that could reach this failure is never queued.
inline void IDriver::SetCar(CarBody* car) { GamePanic("idriver: SetCar not overridden"); }
// Contributes no driver flags, so the player bit test fails for a driver using this default.
inline u32 IDriver::Flags(void) { return 0; }
// Reports zero bytes without reading the packet on the unused physics replay path.
inline int IDriver::GetPacketSize(const u8* packet) { return 0; }
// Unused packet playback default. Ignores both packets and reports zero bytes consumed from each.
inline void IDriver::ApplyPackets(const u8* a, const u8* b, f32 t, int* size_a, int* size_b) {
    *size_b = 0;
    *size_a = 0;
}
// Writes nothing and advances the packet pointer by zero on the dormant packet recording path.
inline int IDriver::FillPacket(u8* packet) { return 0; }
// Performs no driver update after the spring car checks for a lost car.
inline void IDriver::Update(void) {}
// Leaves the hybrid's ParkDriver unchanged. AIDriver and PlayerDriver have their own resets.
inline void IDriver::Reset(void) {}
// Adds no driver work after the car body's post-race step.
inline void IDriver::PostRace(void) {}
// Ignores both ordinary hit reports and the spring wall notification with zero force.
inline void IDriver::OnHit(const RVec3* force, const RVec3* at, int kind, u8* other) {}
// Takes no action on the impulse or its contact point after the body receives it.
inline void IDriver::OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other) {}
// Records no lap information when the spring car forwards a lap crossing.
inline void IDriver::Lap(void) {}
// Leaves the driver unchanged on placement, before the spring car clears its walls.
inline void IDriver::OnPlaced(void) {}

#endif
