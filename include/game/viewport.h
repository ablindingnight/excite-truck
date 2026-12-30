#ifndef GAME_VIEWPORT_H
#define GAME_VIEWPORT_H

// Scoped GX viewport and perspective setters (mrender.cpp defines the constructors/destructors): construct to set,
// destroy to restore.
struct Viewport {
    int x;  // offset 0x0
    int y;  // offset 0x4
    int w;  // offset 0x8
    int h;  // offset 0xC
    Viewport(int x, int y, int w, int h);
    ~Viewport(void);
};

// With near, far and field of view supplied, saves and replaces the camera projection
// until destruction. The default constructor saves nothing.
struct Perspective {
    // Unused default constructor. Saves no projection and leaves near, far and field of view unset.
    Perspective(void) {}
    Perspective(float near, float far, float fov);
    ~Perspective(void);
    float near;  // offset 0x0
    float far;   // offset 0x4
    float fov;   // offset 0x8
};

#endif
