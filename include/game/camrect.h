#ifndef GAME_CAMRECT_H
#define GAME_CAMRECT_H
// Per-viewport camera height-tracking floats (gCamRects in camfov.cpp). Names are guesses.

#include <types.h>

// Four camera height-tracking parameters for one viewport (camfov.cpp).
class CamRect {
public:
    CamRect(void) {
        f32 z = 0.0f;
        v[0] = z;
        v[1] = z;
        v[3] = z;
        v[2] = z;
    }
    f32 v[4];  // offset 0x0
};

#endif
