#ifndef GAME_XRAYSUSP_H
#define GAME_XRAYSUSP_H

struct CarDrawState;
struct WheelMod;

// The car's x-ray suspension view (xraysusp.cpp; carmodel's "xray_model").
struct XrayContext;

// CarModel owns this display. Its models and joints load even though the draw path is unused (see xraysusp.cpp).
struct XraySusp {
    XraySusp(const char* model);
    ~XraySusp(void);
    void Draw(const CarDrawState* car, WheelMod* const* wheels);

    // Models and joints, loaded with every car; no camera sets view flag 2, so Draw never runs and none is drawn.
    XrayContext* ctx;  // offset 0x0
};

#endif
