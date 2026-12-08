// Debug LOD page (0x801E45CC-0x801E4A2C): a debug-menu page showing the LOD factor, the selected car
// and wheel, the wireframe and cache flags, with key handlers for them. Names are guesses.
#include "game/common.h"
#include "game/blendpair.h"

extern "C" {
int sprintf(char* buf, const char* fmt, ...);
void DebugPrint(const char* fmt, ...);  // debug print
void BeginUIText(void);
void fn_802389E4(void);
void fn_80238A74(int x, int y, const char* s, u32 color);
void fn_80238B44(int x, int y, int w, int h, u32 color);
int IsTextureCacheEnabled(void);
int HasFreeMipLoads(void);
int IsPhysicsPaused(void);
void GetCarLighting(void);
void fn_801EC204(void);
void fn_802E4CDC(void);
}

#include "game/unkstatics16.h"
#include "game/makeilpos.h"

struct DbgLog {
    char text[0x80];
    int count;  // offset 0x80
};

// DUMP_DATA lbl_80339930 u8
static u8 lbl_80339930[] = {
#include "dumpdata/lbl_80339930.inc"
};

int lbl_8055AEC0 = 0x41;
f32 gLodFactor = 1.0f;  // LOD factor
int gDebugLodCar = -1;    // selected car
int gDebugLodWheel = -1;    // selected wheel
const char* gLodCarName = "";
const char* gLodWheelName = "";
bool lbl_8055AEDC = true;

ModuleTag lbl_8055EA70;
extern const u32 lbl_8055EA78 = MakeILPos(0xFFFF, 0);
static const u16 lbl_8055EA7C = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055EA7E = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055EA80 = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
u32 lbl_8055EA84 = MakeILPos(0x7F00, 0);
const char* lbl_8055EA88;
bool lbl_8055EA8C;
bool lbl_8055EA8D;
bool lbl_8055EA8E;
bool lbl_8055EA8F;  // show log
bool gDebugWireframe;  // wireframe
DbgLog lbl_804874F0;

extern "C" {

// The DMA test progress line: never called in this build (the compiler drops it but keeps its string).
static void DmaTestStatus(char* buf, int i, int n, f32 lon, f32 lat) {  /* Helper name unproven */
    sprintf(buf, "test %d of %d from lon %8.1f / %.1f", i, n, lon, lat);
}

void DrawLodDebugInfo(void) {
    char buf[80];
    BeginUIText();
    fn_80238B44(10, 10, 230, 84, 0x80000000);
    sprintf(buf, "LOD Factor:  %4.1f", gLodFactor);
    fn_80238A74(15, 15, buf, -1);
    fn_80238A74(15, 27, "[=down ]=up '=1.0", -1);
    sprintf(buf, "Car:%2d:%s", gDebugLodCar, gLodCarName);
    fn_80238A74(10, 39, buf, -1);
    sprintf(buf, "Wheel:%2d:%s", gDebugLodWheel, gLodWheelName);
    fn_80238A74(10, 51, buf, -1);
    fn_80238A74(10, 63, "WIRE", gDebugWireframe ? 0xFF2DC82D : 0xFF202020);
    if (!IsTextureCacheEnabled()) {
        fn_80238A74(50, 63, "NO CACHE", 0xFF2D2DC8);
    } else if (!HasFreeMipLoads()) {
        fn_80238A74(50, 63, "CACHING", 0xFF2DC82D);
    }
    if (lbl_8055EA88) {
        fn_80238A74(150, 63, lbl_8055EA88, 0xFF2DC82D);
    }
    if (lbl_8055EA8F) {
        int y = 100;
        fn_80238B44(20, 100, 320, 112, 0x60000000);
        for (int i = 0; i < lbl_804874F0.count; i++) {
            fn_80238A74(20, y, lbl_804874F0.text, -1);
            y -= 12;
        }
    }
    fn_802389E4();
}

int HandleDebugInput(int key) {
    int handled = 1;
    switch (key) {
    case 't':
        if (IsPhysicsPaused()) {
            if (lbl_8055AEC0 == 0x41) {
                lbl_8055AEC0 = 0;
            } else {
                lbl_8055AEC0 = 0x41;
            }
        } else {
            DebugPrint("physics must be paused to perform dma test.");
        }
        break;
    case 'f':
        if (!IsPhysicsPaused()) {
            DebugPrint("physics must be paused to perform dma test.");
        }
        break;
    case '[':
        gLodFactor -= 0.2f;
        break;
    case '\'':
        gLodFactor = 1.0f;
        break;
    case ']':
        gLodFactor += 0.2f;
        break;
    case 'n':
        lbl_8055EA8C = !lbl_8055EA8C;
        break;
    case 'c':
        lbl_8055AEDC = !lbl_8055AEDC;
        break;
    case 'm':
        lbl_8055EA8E = true;
        break;
    case 'l':
        lbl_8055EA8F = !lbl_8055EA8F;
        break;
    case 'w':
        gDebugWireframe = !gDebugWireframe;
        break;
    case 'E':
        lbl_8055EA8D = !lbl_8055EA8D;
        break;
    case 11:
        GetCarLighting();
        fn_802E4CDC();
        break;
    case 4:
        fn_801EC204();
        fn_802E4CDC();
        break;
    case 9:
        break;
    default:
        handled = 0;
        break;
    }
    if (gLodFactor > 20.0f) {
        gLodFactor = 20.0f;
    }
    if (gLodFactor < 0.2f) {
        gLodFactor = 0.2f;
    }
    return handled;
}

}  // extern "C"

// Every function matches (2026-11-14 audit); not linked yet - run flipcheck.py before flipping it to Matching.
