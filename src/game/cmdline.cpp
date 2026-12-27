// Command-line switches: each "-name" found sets a bit in the option word,
// and "-name:arg" passes arg to the option's handler. AppMain picks its mode from these bits.
// Talks to: app, gamedo, davmap, locale (handlers).
// ParseOptions collects flags and runs the handlers. A missing colon gives
// the handler an empty argument. Either bit in 0x24 also sets the bit read
// by OptDirectToTrack.
#include "game/cenvmap.h"
#include "game/davmap.h"
#include <string.h>
#include <ctype.h>
#include "game/common.h"
#include "game/cmdline.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/gamedo.h"
#include "game/stub14.h"
#include "game/app.h"

typedef void (*OptionHandler)(const char* arg);

struct Option {
    const char* name;
    u32 flag;
    OptionHandler handler;
};


u32 gCommandLineFlags;

// Switch table: name, flag bit, handler. Switches with flag 0 only call their handler.
Option gCommandLineOptions[] = {
    {"-direct_to_track", 0x1, SetDirectToTrackName},
    {"-model_test", 0x2, NULL},
    {"-pa_test", 0x4, NULL},
    {"-no_sound", 0x8, NULL},
    {"-no_music", 0x10, NULL},
    {"-autogen_envmap", 0x20, SetAutogenEnvMap},
    {"-gx_test", 0x40, NULL},
    {"-profile", 0x80, NULL},
    {"-car_image", 0x100, SetForceChassis},
    {"-car_icon", 0x1000, SetForceChassis},
    {"-force_chassis", 0, SetForceChassis},
    {"-widescreen", 0x200, NULL},
    {"-e3_demo", 0x400, NULL},
    {"-players", 0, ValidatePlayerCount},
    {"-cars", 0, SetForcedRacers},
    {"-wmapgen", 0x800, SetWMapGen},
    {"-default_colors", 0, SetDefaultColors},
    {"-locale", 0, SetLanguageFromString},
    {"", 0, NULL},
    {NULL, 0, NULL},
};

// Returns where `opt` starts a whitespace-separated token of `cmdline`, or NULL.
const char* FindOption(const char* cmdline, const char* opt) {
    const char* found = NULL;
    int len = strlen(opt);

    for (;;) {
        while (*cmdline != '\0' && isspace(*cmdline)) {
            cmdline++;
        }
        if (strncmp(cmdline, opt, len) == 0) {
            found = cmdline;
            break;
        }
        if (*cmdline == '\0') {
            break;
        }
        while (*cmdline != '\0' && !isspace(*cmdline)) {
            cmdline++;
        }
    }
    return found;
}

// Clears the flags, then for each switch found ORs in its flag; a switch with a handler also calls it with the text
// after ':' (up to the next space), or an empty string. Switches 0x4 (-pa_test) and 0x20 (-autogen_envmap) also set
// 0x1 (direct to track).
void ParseOptions(const char* cmdline) {
    gCommandLineFlags = 0;
    for (Option* opt = gCommandLineOptions; opt->name != NULL; opt++) {
        const char* option_text = FindOption(cmdline, opt->name);
        if (option_text == NULL) {
            continue;
        }
        gCommandLineFlags |= opt->flag;
        if (opt->handler == NULL) {
            continue;
        }
        char arg[0x100] = {0};

        if (option_text[strlen(opt->name)] == ':') {
            SafeStrCopy(arg, option_text + strlen(opt->name) + 1, sizeof(arg));
            char* end = arg;
            while (*end != '\0' && !isspace(*end)) {
                end++;
            }
            *end = '\0';
        }
        opt->handler(arg);
    }
    if (gCommandLineFlags & 0x24) {
        gCommandLineFlags |= 1;
    }
}

BOOL OptDirectToTrack(void) { return gCommandLineFlags & 1; }
BOOL OptModelTest(void) { return (gCommandLineFlags >> 1) & 1; }
BOOL OptPaTest(void) { return (gCommandLineFlags >> 2) & 1; }
BOOL OptNoSound(void) { return (gCommandLineFlags >> 3) & 1; }
BOOL OptGxTest(void) { return (gCommandLineFlags >> 6) & 1; }
BOOL OptProfile(void) { return (gCommandLineFlags >> 7) & 1; }
BOOL OptCarImage(void) { return (gCommandLineFlags >> 8) & 1; }
BOOL OptCarIcon(void) { return (gCommandLineFlags >> 12) & 1; }
BOOL OptWidescreen(void) { return (gCommandLineFlags >> 9) & 1; }
BOOL OptE3Demo(void) { return (gCommandLineFlags >> 10) & 1; }
