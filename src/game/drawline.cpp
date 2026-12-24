// Line-drawing texture: loads and frees "efx_line.tex". Names are guesses apart from
// the strings.
// The texture line-style effects draw with. Called from: efxman.
#include "game/common.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/drawline.h"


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
