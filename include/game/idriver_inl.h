#ifndef GAME_IDRIVER_INL_H
#define GAME_IDRIVER_INL_H
// IDriver's default slots, for the units that derive drivers (aidriver, playcar, aicar).
#include "game/idriver.h"
#include "game/log.h"

inline IDriver::~IDriver(void) {}
inline void IDriver::SetCar(CarBody* car) { GamePanic("idriver: SetCar not overridden"); }
inline u32 IDriver::Flags(void) { return 0; }
inline int IDriver::GetPacketSize(const u8* packet) { return 0; }
inline void IDriver::ApplyPackets(const u8* a, const u8* b, f32 t, int* size_a, int* size_b) {
    *size_b = 0;
    *size_a = 0;
}
inline int IDriver::FillPacket(u8* packet) { return 0; }
inline void IDriver::Update(void) {}
inline void IDriver::Reset(void) {}
inline void IDriver::PostRace(void) {}
inline void IDriver::OnHit(const RVec3* dir, const RVec3* b, int kind, u8* other) {}
inline void IDriver::OnImpulse(const RVec3* pt, const RVec3* imp, int a, u8* other) {}
inline void IDriver::vf40(void) {}
inline void IDriver::OnPlaced(void) {}

#endif
