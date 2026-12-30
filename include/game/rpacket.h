#ifndef GAME_RPACKET_H
#define GAME_RPACKET_H

#include "game/common.h"
#include "game/rvec.h"

// A body's state record in the physics packet stream: CollVolume::FillPacket writes the packed rotation and position
// (CollVolume::GetPacketSize returns 0x14), and RigidBody adds its velocity after it.
struct RPacket {
    u16 rot[3];  // offset 0x0
    u8 pad6[2];
    // 12-byte position for pose interpolation. The previous X/Z ground query clears the hint and discards height.
    RVec3 pos;   // offset 0x8
    RVec3 vel;   // offset 0x14 (RigidBody)
};

// CarBody's network/replay state packet (quantized; carbody.cpp packs and unpacks it). SpringCar's packet starts with one.
struct CbPacket : RPacket {
    u16 rpm;       // 0x20
    u8 steer;      // 0x22
    u8 throttle;   // 0x23
    u8 brake;      // 0x24
    s8 gear;       // 0x25
    u8 wheel[4][5]; // 0x26 per wheel: angle, angular speed, suspension travel, compression, flags
    // Playback ORs both words. Boost uses current bit 8, teleport uses previous bit 9. FillPacket copies packet_flags.
    u16 flags;     // 0x3A
    // Packing starts from a fixed boost of 1 and writes 255. Playback only decodes it into a local variable.
    u8 boost;      // 0x3C
    u8 pad3D[3];
    s32 ilpos;       // 0x40
};

#endif
