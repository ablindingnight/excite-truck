// Line-drawing texture: loads and frees "efx_line.tex".
// The texture line-style effects draw with. Called from: efxman.
#include "game/common.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/drawline.h"


s32 gEfxLineTexture = -1;

int IsValidTextureIndex(s32 tex);

// Stores the texture index returned for efx_line.tex and calls DebugPrint if it is -1 or -2.
void LoadLineTexture(void) {
    gEfxLineTexture = LoadTextureByName("efx_line.tex", 0);
    if (!IsValidTextureIndex(gEfxLineTexture)) {
        DebugPrint("drawline: Couldn't get the line texture");
    }
}

// Releases the line texture if its index is valid, leaving the stored index unchanged.
void ForgetLineTexture(void) {
    if (IsValidTextureIndex(gEfxLineTexture)) {
        gxForgetTexture(gEfxLineTexture);
    }
}

// Returns 1 when tex is neither -1 nor -2, or 0 otherwise.
int IsValidTextureIndex(s32 tex) {
    if (!(tex != -1 && tex != -2)) {
        return 0;
    }
    return 1;
}
