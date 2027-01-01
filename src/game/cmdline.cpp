// Checks startup options that could send the game straight to a track or a test screen.
// The Wii game passes an empty command line. The check runs, leaves all the options off and
// lets the game start at the menus. No race or replay changes those choices.
// Unused: extra options would let a developer set a fallback truck or language from text after a colon.
// Talks to: kernel, app, gamedo, davmap, locale, mrender, voicesnd.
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
    // Unused: a nonzero number would enable this option if a command-line word started with its name.
    u32 flag;
    // Unused: some switches would also pass along text, such as a truck name.
    OptionHandler handler;
};


u32 gCommandLineFlags;

// The game checks these names in order. Some options, such as language, would just pass on a value.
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

// Looks for the first word starting with the switch name. The Wii supplies no words.
// Unused: a longer word starting with the same name would also match.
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

// Turns all switches off once, then checks the names in table order. The Wii supplies no switches.
// Unused: the first match for each name would count. For switches that take text, a colon immediately
// after the name would introduce the text, ending at whitespace or after 255 bytes. Without the colon
// the switch would still match but pass on empty text. Either -pa_test or -autogen_envmap would also
// request a direct start. The event test would take priority over ordinary direct entry.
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

// Always false at US startup. Direct-to-track, PA test and automatic environment map switches would set this flag.
BOOL OptDirectToTrack(void) { return gCommandLineFlags & 1; }
// Tests -model_test for the model and texture viewer. The empty startup command line leaves it off.
BOOL OptModelTest(void) { return (gCommandLineFlags >> 1) & 1; }
// The Wii game always skips the event test.
// Unused: -pa_test would try to start an event in place of the ordinary direct start.
BOOL OptPaTest(void) { return (gCommandLineFlags >> 2) & 1; }
// Tests -no_sound only for the voice volume scale. With no startup switches the mixer uses 1.0.
BOOL OptNoSound(void) { return (gCommandLineFlags >> 3) & 1; }
// The Wii game always skips the graphics test.
// Unused: the graphics test would take priority over all other startup choices.
BOOL OptGxTest(void) { return (gCommandLineFlags >> 6) & 1; }
// Always false. Profiling never imposes its 500-frame limit, single physics tick or AI driver override.
BOOL OptProfile(void) { return (gCommandLineFlags >> 7) & 1; }
// The empty command line leaves -car_image off. That switch, -car_icon or direct track entry would suppress tips.
BOOL OptCarImage(void) { return (gCommandLineFlags >> 8) & 1; }
// US startup leaves -car_icon off. Car image mode, direct track entry or a tutorial can also suppress loading tips.
BOOL OptCarIcon(void) { return (gCommandLineFlags >> 12) & 1; }
// US startup never forces widescreen here. The display test can still select it from the system aspect ratio.
BOOL OptWidescreen(void) { return (gCommandLineFlags >> 9) & 1; }
// The empty command line keeps E3 mode off, skipping the kiosk and leaving the initial heat burn rate at 0.4.
BOOL OptE3Demo(void) { return (gCommandLineFlags >> 10) & 1; }
