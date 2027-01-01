// Unused: the game would ignore the text supplied with the -wmapgen startup option.
// The Wii starts the game with an empty command line.
// Talks to: cmdline.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub14.h"


// Unused: the game would take up to 255 bytes immediately after -wmapgen: and stop at the first
// space or other whitespace. Without the colon the game would supply empty text. This step would ignore either.
void SetWMapGen(const char*) {}
