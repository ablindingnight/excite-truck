#ifndef GAME_CARLIGHTS_H
#define GAME_CARLIGHTS_H
// The car light sets (carlights.cpp; the constructor sits in stub12.cpp).
#include "game/common.h"

// One light glow of a car: its joint frame, facing direction, size, colour and type.
struct CarLight {
    // Both light passes read the frame position through this pointer and transform it by the effects car's pose.
    const ValMatrix* frame;  // offset 0x0
    // Local direction copied at setup. Its world dot product with the eye-to-light direction controls quad size.
    ValVec3 dir;                  // offset 0x4
    // Base light height. The crossed quads add k times width to it, while the camera-facing quad adds k times height.
    f32 h;                    // offset 0x10
    // Base light width (AddCarLight); each quad is (w + k x w) / 2 wide, k set by the viewing angle.
    f32 w;                    // offset 0x14
    // Red, 0-255: the effect node's "color" x 255 (else the default colour); the light and glow quads use r, g, b.
    u8 r;                     // offset 0x18
    // Green, from the same colour (y x 255).
    u8 g;                     // offset 0x19
    // Blue, from the same colour (z x 255).
    u8 b;                     // offset 0x1A
    // Selects texture coordinates for the two crossed light quads. The glow pass always uses -1 for the full texture.
    s32 type;                 // offset 0x1C
};

// Twelve light slots per car and the count used by DrawCarLights.
class LightSet {
public:
    LightSet(void);
    // Both the light and glow passes use the first count slots. Initialization resets the count without clearing them.
    CarLight lights[12];  // offset 0x0
    // Lights added since InitializeCarLights (AddCarLight, unchecked against 12); both draw passes use them.
    s32 count;            // offset 0x180
};

void InitializeCarLights(void);
void FreeCarLights(void);
void ResetCarLights(void);
void UpdateCarLights(void);
void DrawCarLightEffects(int );

#endif
