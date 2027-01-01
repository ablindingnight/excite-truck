// Reads the Wii's picture, sound and controller settings at startup.
// Widescreen on the console forces widescreen in the game and adjusts the HOME Menu to match.
// On NTSC the game uses 480p when progressive scan is on and the video connection supports it.
// The sound mixer starts with the console's mono, stereo or surround setting.
// When the player leaves the HOME Menu, the game reads the Wii Remote settings again and updates
// rumble permission. The game stores the speaker volume for four Wii Remotes, but the sound mixer
// uses only the first two volume settings for Wii Remote playback.
// Talks to: kernel, homebtn, mrender, gx, mixer, rjoy, spu, file.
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

// Gives the general file system no SD card reader. MP3 playback handles the card separately.
FileSystem* CreateSdFileSystem(void) { return 0; }


// Waits for the console settings to be ready and stops the game if the console reports an error.
// Unknown aspect ratios and sound modes fall back to standard screen proportions and stereo.
// Also reads progressive scan, rumble and Wii Remote speaker volume.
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

// Unused: the title screen keeps the menu loop running. Shutdown would leave the settings in memory.
void SystemConfigEnd(void) {}

// Reads whether the Wii allows rumble and divides the Wii Remote speaker setting by 127 to get the volume scale.
void UpdateWpadSettings(void) {
    gRumbleEnabled = SCGetWpadMotorMode() == 1;
    gWpadSpeakerVolume = SCGetWpadSpeakerVolume() / 127.0f;
}

// Reports whether the console uses widescreen for display setup and the HOME Menu.
s32 GetSystemAspectRatio(void) { return gSystemAspectRatio; }

// Returns the console's mono, stereo or surround setting for mixer startup, defaulting to stereo.
s32 GetConsoleSoundMode(void) { return gConsoleSoundMode; }

// Reports the console's progressive setting. NTSC output also needs a DTV connection for 480p.
int IsProgressiveMode(void) { return gProgressiveMode; }

// Tells the controller system whether the Wii allows rumble.
bool IsRumbleEnabled(void) { return gRumbleEnabled; }

// Returns the console speaker setting divided by 127 for all four Wii Remote channels.
f32 GetWpadSpeakerVolume(void) { return gWpadSpeakerVolume; }
