// Unused: no menu or Wii Remote button opens the model detail page. The game cannot read its keyboard shortcuts.
// The page would show a detail factor with no truck or wheel selected. The left and right bracket keys would
// lower and raise the factor by 0.2, keeping it between 0.2 and 20. The apostrophe key would reset it to 1.
// Only the displayed number would change. The wireframe switch would likewise change just a label's color.
// The page could also report on texture loading. Opening its log would show an empty box.
// Talks to: gameloop, uitext, texture, physics, carmodel.
#include <stdio.h>
#include "game/texture.h"
#include "game/carmodel.h"
#include "game/dbglod.h"

struct CarTint;
#include "game/common.h"
#include "game/physics.h"
#include "game/uitext.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/blendpair.h"
#include "game/halfblack.h"

void OnDebugCarLightRead(void);


struct DbgLog {
    // Nothing writes text or count, so this log draws no lines; the loop would repeat this one string.
    char text[0x80];
    int count;  // offset 0x80
};

// 38 PC keyboard scan codes followed by 0xFF. The first three match the LOD hint below.
// DrawLodDebugInfo uses this address as a base for strings farther along in the data.
// DUMP_DATA gDebugLodKeys u8
static u8 gDebugLodKeys[] = {
#include "dumpdata/gDebugLodKeys.inc"
};

int gDmaTest = 0x41;
f32 gLodFactor = 1.0f;  // LOD factor
int gDebugLodCar = -1;    // selected car
int gDebugLodWheel = -1;    // selected wheel
const char* gLodCarName = "";
const char* gLodWheelName = "";
bool gDebugToggleC = true;

const char* gLodDebugText;
bool gDebugToggleN;
bool gDebugToggleE;
bool gDebugRequestM;
bool gShowDebugLog;  // show log
bool gDebugWireframe;  // wireframe
DbgLog gDbgLog;

// Unused DMA test progress line. The linker strips the code and the object retains the string.
static void DmaTestStatus(char* buf, int i, int n, f32 lon, f32 lat) {
    sprintf(buf, "test %d of %d from lon %8.1f / %.1f", i, n, lon, lat);
}

// Unused: would show the detail setting, a wireframe indicator and -1 for both truck and wheel (none selected).
// The game enables texture caching before drawing race overlays, so the warning for disabled caching would
// stay hidden. The loading label would appear only when two high-detail texture loads are pending at once.
// No extra message is set. Turning on the log would add a box without any text.
void DrawLodDebugInfo(void) {
    char buf[80];
    BeginUIText();
    DrawUIRect(10, 10, 230, 84, 0x80000000);
    sprintf(buf, "LOD Factor:  %4.1f", gLodFactor);
    DrawUIText(15, 15, buf, -1);
    DrawUIText(15, 27, "[=down ]=up '=1.0", -1);
    sprintf(buf, "Car:%2d:%s", gDebugLodCar, gLodCarName);
    DrawUIText(10, 39, buf, -1);
    sprintf(buf, "Wheel:%2d:%s", gDebugLodWheel, gLodWheelName);
    DrawUIText(10, 51, buf, -1);
    DrawUIText(10, 63, "WIRE", gDebugWireframe ? 0xFF2DC82D : 0xFF202020);
    if (!IsTextureCacheEnabled()) {
        DrawUIText(50, 63, "NO CACHE", 0xFF2D2DC8);
    } else if (!HasFreeMipLoads()) {
        DrawUIText(50, 63, "CACHING", 0xFF2DC82D);
    }
    if (gLodDebugText) {
        DrawUIText(150, 63, gLodDebugText, 0xFF2DC82D);
    }
    if (gShowDebugLog) {
        int y = 100;
        DrawUIRect(20, 100, 320, 112, 0x60000000);
        for (int i = 0; i < gDbgLog.count; i++) {
            DrawUIText(20, y, gDbgLog.text, -1);
            y -= 12;
        }
    }
    EndUITextDraw();
}

// LOD key handler for HandleGameKey. The detail factor ranges from 0.2 to 20.
int HandleDebugInput(int key) {
    int handled = 1;
    // Dispatch developer keyboard shortcuts for DMA testing, LOD scaling, and debug draw toggles.
    switch (key) {
    case 't':
        if (IsPhysicsPaused()) {
            if (gDmaTest == 0x41) {
                gDmaTest = 0;
            } else {
                gDmaTest = 0x41;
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
        gDebugToggleN = !gDebugToggleN;
        break;
    case 'c':
        gDebugToggleC = !gDebugToggleC;
        break;
    case 'm':
        gDebugRequestM = true;
        break;
    case 'l':
        gShowDebugLog = !gShowDebugLog;
        break;
    case 'w':
        gDebugWireframe = !gDebugWireframe;
        break;
    case 'E':
        gDebugToggleE = !gDebugToggleE;
        break;
    case 11:
        GetCarLighting();
        OnDebugCarLightRead();
        break;
    case 4:
        GetCarDiffuseLightColor();
        OnDebugCarLightRead();
        break;
    case 9:
        break;
    default:
        handled = 0;
        break;
    }
    // Clamp the adjusted LOD scale factor to [0.2, 20.0].
    if (gLodFactor > 20.0f) {
        gLodFactor = 20.0f;
    }
    if (gLodFactor < 0.2f) {
        gLodFactor = 0.2f;
    }
    return handled;
}
