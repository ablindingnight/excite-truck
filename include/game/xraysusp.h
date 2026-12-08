#ifndef GAME_XRAYSUSP_H
#define GAME_XRAYSUSP_H

// The car's x-ray suspension view (xraysusp.cpp; carmodel's "xray_model"). Names unproven.
struct XrayContext;

struct XraySusp {
    XraySusp(const char* model);
    ~XraySusp(void);

    XrayContext* ctx;  // offset 0x0
};

#endif
