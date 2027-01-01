// Loads a line texture with the race effects. The game never draws with this texture.
// When the track closes, the game releases the texture if it loaded successfully.
// The game keeps the old texture number until the next load, even after releasing the texture.
// Talks to: efxman, texture.
#include "game/common.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/drawline.h"


s32 gEfxLineTexture = -1;

int IsValidTextureIndex(s32 tex);

// Store the texture number for efx_line.tex. If that file is missing, the game tries badtex.tex instead.
// If neither file is available, there is no texture to release when the track closes.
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
