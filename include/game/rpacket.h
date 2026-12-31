#ifndef GAME_RPACKET_H
#define GAME_RPACKET_H

#include "game/common.h"
#include "game/rvec.h"

// A body's state record in the physics packet stream: CollVolume::FillPacket writes the packed rotation and position
// (CollVolume::GetPacketSize returns 0x14), and RigidBody adds its velocity after it.
struct RPacket {
    // Unused: packet playback never runs. The rotation vector packed per axis to 0-65535 over -2 pi to 2 pi.
    u16 rot[3];  // offset 0x0
    u8 pad6[2];
    // Unused packet position. FillPacket would store the body's position and playback would blend two poses.
    RVec3 pos;   // offset 0x8
    RVec3 vel;   // offset 0x14 (RigidBody)
};

// Unused packet replay format. SpringCar starts its packet with this quantized CarBody state.
struct CbPacket : RPacket {
    // Unused packet playback. Engine RPM maps from -2000 to 12000 onto 16 bits for blending between packets.
    u16 rpm;       // 0x20
    // Unused packet playback. Stores steerAmount from -1.2 to 1.2 as a byte for the steering blend.
    u8 steer;      // 0x22
    // Unused packet playback. Encodes drive_throttle from 0 to 1 as a byte for blending with the previous sample.
    u8 throttle;   // 0x23
    // Unused packet playback. The brake input spans 0 to 255 in storage and 0 to 1 in the two decoded samples.
    u8 brake;      // 0x24
    // Unused packet playback. The current packet's gear would replace both the gear and its request without blending.
    s8 gear;       // 0x25
    u8 wheel[4][5]; // 0x26 per wheel: angle, angular speed, suspension travel, compression, flags
    // Unused packet flags. Would OR both words and take boost from current bit 8 and teleport from previous bit 9.
    u16 flags;     // 0x3A
    // Packing starts from a fixed boost of 1 and writes 255. Playback only decodes it into a local variable.
    u8 boost;      // 0x3C
    u8 pad3D[3];
    // Unused packet position. Packing would save absolute line progress and playback would take the current sample.
    s32 ilpos;       // 0x40
};

#endif
