#ifndef GAME_VIEWPORT_H
#define GAME_VIEWPORT_H

// Scoped GX viewport and perspective setters (mrender.cpp defines the constructors/destructors): construct to set,
// destroy to restore.
struct Viewport {
    // Saves the previous left edge before switching views. Restoring it passes X unchanged to GX.
    int x;  // offset 0x0
    // Saves Y before GX scales screen output from 480 lines to 448. Texture targets skip that conversion.
    int y;  // offset 0x4
    // Restoring the old width recomputes the aspect ratio and texture scale after a temporary view.
    int w;  // offset 0x8
    // GX scales the restored height by 448/480 for the screen and leaves it unchanged for texture targets.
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
    // Leaving the temporary perspective restores the near plane for both projection and fog.
    float near;  // offset 0x0
    // The map view can set its far plane just beyond the map and restore the previous fog and camera limit on exit.
    float far;   // offset 0x4
    // Saves the requested angle in radians before widescreen adjustment so restoring the view applies it only once.
    float fov;   // offset 0x8
};

#endif
