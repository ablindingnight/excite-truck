#ifndef GAME_CAMRECT_H
#define GAME_CAMRECT_H
// Per-viewport camera height-tracking floats (gCamRects in camfov.cpp).

#include <types.h>

// Four camera height-tracking parameters for one viewport (camfov.cpp).
class CamRect {
public:
    // Zeros all four height-tracking values for the camera view.
    CamRect(void) {
        v[2] = v[3] = v[1] = v[0] = 0.0f;
    }
    f32 v[4];  // offset 0x0
};

#endif
