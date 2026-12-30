#ifndef GAME_GLOW_H
#define GAME_GLOW_H

#include "game/common.h"

// A point of a gate or trigger zone.
struct ZoneVec3 : ValVec3 {
    // Leaves the point's coordinates unset until the gate or zone code fills them.
    ZoneVec3(void) {}
    // Builds a zone vector from the supplied x, y and z coordinates.
    ZoneVec3(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    // Replaces all three coordinates of this zone vector.
    void Set(f32 x, f32 y, f32 z) {
        this->x = x;
        this->y = y;
        this->z = z;
    }
    // Forms a new point by adding corresponding coordinates. No game code uses this overload.
    ZoneVec3 operator+(const ZoneVec3& b) const { return ZoneVec3(x + b.x, y + b.y, z + b.z); }
    // Unused subtraction operator. Forms a new point by subtracting b from this point one coordinate at a time.
    ZoneVec3 operator-(const ZoneVec3& b) const { return ZoneVec3(x - b.x, y - b.y, z - b.z); }
    // Scales all three coordinates into a new point. Gate scaling uses interpolation and never calls this operator.
    ZoneVec3 operator*(f32 s) const { return ZoneVec3(x * s, y * s, z * s); }
};

// The gate and trigger-zone outline renderer.
class Glow {
public:
    Glow(void);
    ~Glow(void);
    void Draw(ZoneVec3* pts, int n, int color);
    // zonelite.tex supplies the first light wall pass, with scrolling V coordinates based on world time.
    s32 lite;  // offset 0x0
    // zoneglow.tex supplies the optional second wall pass. A zero handle skips it and points must be nearer than 225.
    s32 glow;  // offset 0x4
};

#endif
