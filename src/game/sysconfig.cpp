// System settings: reads the console settings (aspect ratio, sound mode,
// progressive scan, Wii Remote rumble and speaker volume) once and caches them.
// Talks to: kernel (init), homebtn, rjoy.
#include "game/spu.h"
#include "game/common.h"
#include "game/file.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/SC/scapi.h>
#include <revolution/SC/scsystem.h>
#include "game/sysconfig.h"


u8 gSysConfigRead;   // read
s32 gSystemAspectRatio;  // widescreen
s32 gConsoleSoundMode;  // sound mode
bool gProgressiveMode;  // progressive
bool gRumbleEnabled;  // rumble
f32 gWpadSpeakerVolume;  // speaker volume

// Always returns NULL.
FileSystem* CreateSdFileSystem(void) { return 0; }


// Starts the system configuration and waits while its status is 1; status 2 is a fatal error. Reads the aspect ratio
// (wide, else standard), the sound mode (mono or surround, else stereo) and whether progressive scan is on, then the
// Wii Remote settings.
void InitializeSystemConfig(void) {
    u32 status;
    SCInit();
    do {
        status = SCCheckStatus();
    } while (status == 1);
    if (status == 2) {
        GamePanic("config: SCCheckStatus returns error!");
    }
    switch (SCGetAspectRatio()) {
    case SC_ASPECT_STD:
    default:
        gSystemAspectRatio = SC_ASPECT_STD;
        break;
    case SC_ASPECT_WIDE:
        gSystemAspectRatio = SC_ASPECT_WIDE;
        break;
    }
    switch (SCGetSoundMode()) {
    case SC_SND_MONO:
        gConsoleSoundMode = kSoundMono;
        break;
    case SC_SND_STEREO:
    default:
        gConsoleSoundMode = kSoundStereo;
        break;
    case SC_SND_SURROUND:
        gConsoleSoundMode = kSoundSurround;
        break;
    }
    gProgressiveMode = SCGetProgressiveMode() == 1;
    gSysConfigRead = 1;
    UpdateWpadSettings();
}

// Empty system shutdown hook. The cached console settings stay intact.
void SystemConfigEnd(void) {}

// Rumble is on when the Wii Remote motor mode is 1; the speaker volume is the system's value divided by 127.
void UpdateWpadSettings(void) {
    gRumbleEnabled = SCGetWpadMotorMode() == 1;
    gWpadSpeakerVolume = SCGetWpadSpeakerVolume() / 127.0f;
}

// Returns the console aspect ratio. A value of 1 selects widescreen for HOME and forces widescreen in display setup.
s32 GetSystemAspectRatio(void) { return gSystemAspectRatio; }

// Returns the console's mono, stereo or surround setting for mixer startup, defaulting to stereo.
s32 GetConsoleSoundMode(void) { return gConsoleSoundMode; }

// Reports the console's progressive setting. NTSC output also needs a DTV connection for 480p.
int IsProgressiveMode(void) { return gProgressiveMode; }

// Returns the cached Wii Remote motor permission that the controller code copies into its rumble flag.
bool IsRumbleEnabled(void) { return gRumbleEnabled; }

// Returns the console speaker setting divided by 127 for all four Wii Remote channels.
f32 GetWpadSpeakerVolume(void) { return gWpadSpeakerVolume; }
