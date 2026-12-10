// Line-drawing texture (0x8029EF70-0x8029F03C): loads and frees "efx_line.tex". Names are guesses apart from
// the strings.
// The texture line-style effects draw with. Called from: efxman.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
s32 LoadTextureByName(const char* name, int a);  // load texture
void gxForgetTexture(s32 tex);
}

s32 gEfxLineTexture = -1;

extern "C" {

int IsValidTextureIndex(s32 tex);

void LoadLineTexture(void) {
    gEfxLineTexture = LoadTextureByName("efx_line.tex", 0);
    if (!IsValidTextureIndex(gEfxLineTexture)) {
        DebugPrint("drawline: Couldn't get the line texture");
    }
}

void ForgetLineTexture(void) {
    if (IsValidTextureIndex(gEfxLineTexture)) {
        gxForgetTexture(gEfxLineTexture);
    }
}

int IsValidTextureIndex(s32 tex) {
    if (!(tex != -1 && tex != -2)) {
        return 0;
    }
    return 1;
}

}  // extern "C"
