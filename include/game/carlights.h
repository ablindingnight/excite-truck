#ifndef GAME_CARLIGHTS_H
#define GAME_CARLIGHTS_H
// The car light sets (carlights.cpp; the constructor sits in stub12.cpp).
#include "game/common.h"

// One light glow of a car: its joint frame, facing direction, size, colour and type.
struct CarLight {
    const ValMatrix* frame;  // offset 0x0
    ValVec3 dir;                  // offset 0x4
    // Base light height. The crossed quads add k times width to it, while the camera-facing quad adds k times height.
    f32 h;                    // offset 0x10
    f32 w;                    // offset 0x14
    u8 r;                     // offset 0x18
    u8 g;                     // offset 0x19
    u8 b;                     // offset 0x1A
    s32 type;                 // offset 0x1C
};

// Twelve light slots per car and the count used by DrawCarLights.
class LightSet {
public:
    LightSet(void);
    CarLight lights[12];  // offset 0x0
    s32 count;            // offset 0x180
};

void InitializeCarLights(void);
void FreeCarLights(void);
void ResetCarLights(void);
void UpdateCarLights(void);
void DrawCarLightEffects(int );

#endif
