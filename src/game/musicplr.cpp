// Menu music. UI startup selects mus_ui (0), queues both .sng sets and starts the "music" task. As each set
// loads, the task builds a voice. With playback enabled it loops the selected voice and stops the other.
// Credits request mus_credits (1), then silence (-1) on the way out, then the previously current song.
// On a change the old song fades to zero over 280 ms. At 400 ms the new selection takes full menu volume.
// Switching from silence is immediate. A later request can replace a pending one.
// Profile selection copies player_music_vol (default 0.7) to music_volume. Leaving or saving copies it back.
// Excite Race, Challenge, Versus and Tutorial stop and release this player before racing. menumus.cpp takes the
// volume for race music. Returning to the menus sets up song 0 again and requests playback.
// Unused: IsMusicTrackPlaying (kiosk path, no E3 switch) and part 1 (loop bound 1). Talks to: uiapi, sound, bg,
// credits, options, ident.
#include "game/bg.h"
#include "game/ident.h"
#include "game/mem.h"
#include <stdio.h>
#include "game/common.h"
#include "game/sound.h"
#include "game/res.h"
#include "game/options.h"
#include "game/musicplr.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/clamp01.h"
#include "game/mathutil.h"
#include "game/identevent.h"




// Unit-local (port ODR: other units define a different MusicTrack).
namespace {
struct MusicTrack {
    Sound2D* voice;     // offset 0x0
    // Memory the voice is built in, sizeof(Sound2D) bytes.
    u8* buf;            // offset 0x4
};
}  // namespace

int gMusicOptionCallback = -1;          // settings callback handle
u8 gMusicPlayerActive;
u8 gMusicSongLoaded[2];             // song loaded
f32 gMenuMusicVolume;               // volume
u8 gMusicPlaying;                // playing
int gCurrentSong;               // current song
volatile int gRequestedSong;      // requested song
s32 gSongRequestTime;               // time of the request
MusicTrack gMusicPlayerTracks[2];

// Syncs the menu music volume with the music_volume option.
void SetMusicVolume(void) {
    f32 v = GetMenuMusicVolume();
    GetOrSetOptionFloat(4, "music_volume", &v);
    SetMusicPlayerVolume(v);
}

// Selection reads the profile. Leaving and pre-save store the shared option, not a temporary playback fade.
// Clearing sets the shared option and playback volume to 0.7. options.cpp removes the profile section.
void SyncProfileMusicVolume(int ident, int event) {
    f32 v = 0.7f;
    switch (event) {
    case kIdentSelected:
        GetOrSetOptionFloat(ident + 0xC, "player_music_vol", &v);
        SetOptionFloatValue(4, "music_volume", v);
        SetMusicPlayerVolume(v);
        break;
    case kIdentPreSave:
    case kIdentLeaving:
        GetOrSetOptionFloat(4, "music_volume", &v);
        SetOptionFloatValue(ident + 0xC, "player_music_vol", v);
        break;
    case kIdentCleared:
        SetOptionFloatValue(4, "music_volume", v);
        SetMusicPlayerVolume(v);
        break;
    }
}

const char* gMusicPlayerSongNames[2] = {"mus_ui", "mus_credits"};
// Each active update checks for a change (see top). Negative elapsed time also switches immediately.
// For each ready set, create its voice once from <name>.sfx. Apply the same fade to both voices, then request
// a loop for the current song if enabled and a stop for every other case.
void UpdateMusicFadeAndLoad(void) {
    if (gMusicPlayerActive) {
        f32 fade = 1.0f;
        s32 dt = GetMilliseconds() - gSongRequestTime;
        if (gCurrentSong != gRequestedSong) {
            if (dt >= 400 || dt < 0 || gCurrentSong == -1) {
                gCurrentSong = gRequestedSong;
            } else {
                fade = LerpRange(0.0f, 0.7f, 1.0f, 0.0f, dt / 400.0f);
            }
        }
        for (int i = 0; i < 2; i++) {
            MusicTrack* t = &gMusicPlayerTracks[i];
            int part;
            char buf[0x40];
            if (!gMusicSongLoaded[i]) {
                sprintf(buf, "%s.sng", gMusicPlayerSongNames[i]);
                if (IsResourceSetLoaded(buf)) {
                    WaitForResourceSet(buf);
                    // One part only: the voice loads the right stream, <name>.2.sfx, itself.
                    for (part = 0; part < 1; part++) {
                        sprintf(buf, "%s%s.sfx", gMusicPlayerSongNames[i], part == 1 ? ".2" : "");
                        t->voice = CreateSound2DInPlace(buf, kSndClassUi, t->buf, sizeof(Sound2D));
                        DebugPrint("music: track %d.%d (%s) is loaded (%p)", i, part, buf, t->voice);
                    }
                    gMusicSongLoaded[i] = 1;
                }
            }
            for (part = 0; part < 1; part++) {
                Sound2D* v = t->voice;
                if (v) {
                    v->SetVolume(gMenuMusicVolume * fade);
                    v->SetPan(0.0f);
                    v->SetDepth(0.0f);
                    if (i == gCurrentSong && gMusicPlaying) {
                        v->PlayLoop();
                    } else {
                        v->Stop();
                    }
                }
            }
        }
    }
}

// Allocates a buffer for each of the two songs, sets the volume to 0.7 and hooks the option and profile callbacks.
void InitializeMusicBuffer(void) {
    for (int i = 0; i < 2; i++) {
        gMusicPlayerTracks[i].buf = new ("mus_buf") u8[sizeof(Sound2D)];
    }
    gMusicPlaying = 0;
    gMenuMusicVolume = 0.7f;
    SetOptionFloatValue(4, "music_volume", 0.7f);
    gMusicOptionCallback = RegisterOptionCallback("Music", SetMusicVolume);
    IdentRegisterCallback(SyncProfileMusicVolume);
}

// Stops music playback, unregisters the volume option callback and
// frees both music track buffers.
void ShutdownMusicPlayer(void) {
    StopMusicTrack();
    RemoveOptionCallback(gMusicOptionCallback, SetMusicVolume);
    gMusicOptionCallback = -1;
    for (int i = 0; i < 2; i++) {
        delete[] gMusicPlayerTracks[i].buf;
        gMusicPlayerTracks[i].buf = NULL;
    }
}

// Starts on song 0, queues both songs' .sng sets, adds the "music" task and waits for the first set.
void InitializeMusicPlayer(void) {
    DebugPrint("music: begin UI!");
    gCurrentSong = 0;
    gMusicPlayerActive = 1;
    gRequestedSong = 0;
    gSongRequestTime = 0;
    for (int i = 0; i < 2; i++) {
        char buf[0x40];
        sprintf(buf, "%s.sng", gMusicPlayerSongNames[i]);
        gMusicSongLoaded[i] = 0;
        DebugPrint("music: loading %s...", buf);
        QueueResourceSet(buf);
    }
    RegisterBackgroundTask(UpdateMusicFadeAndLoad, "music");
    char buf[0x40];
    sprintf(buf, "%s.sng", gMusicPlayerSongNames[0]);
    WaitForResourceSet(buf);
}

// Removes the task, destroys the voices and releases both sets.
void ReleaseMusicPlayer(void) {
    RemoveBackgroundFunction(UpdateMusicFadeAndLoad);
    gMusicPlayerActive = 0;
    for (int i = 0; i < 2; i++) {
        if (gMusicPlayerTracks[i].voice) {
            DestroyGameSound(gMusicPlayerTracks[i].voice);
            gMusicPlayerTracks[i].voice = NULL;
        }
        char buf[0x40];
        sprintf(buf, "%s.sng", gMusicPlayerSongNames[i]);
        ReleaseResourceSet(buf);
        gMusicSongLoaded[i] = 0;
    }
}

// Reads the stored menu music volume before the song fade is applied.
f32 GetMenuMusicVolume(void) { return gMenuMusicVolume; }

// Stores the menu music volume without clamping it. The background update applies the fade.
void SetMusicPlayerVolume(f32 volume) { gMenuMusicVolume = volume; }

// Sets the music playing flag after a silent DebugPrint call. The track loop starts elsewhere.
void PlayMusicTrack(void) {
    DebugPrint("music: play!");
    gMusicPlaying = 1;
}

// Clears the menu playback request. The background update stops the voice while the flag is clear.
void StopMusicTrack(void) { gMusicPlaying = 0; }

// Unused: the kiosk checks the playback request even if no voice has loaded yet.
int IsMusicTrackPlaying(void) { return gMusicPlaying; }

// Requests another song and notes the time of the request.
void UpdateMusicTrackIndex(int song) {
    if (song != gRequestedSong) {
        DebugPrint("music: setting song idx to %d", song);
        gRequestedSong = song;
        gSongRequestTime = GetMilliseconds();
    }
}

// Returns the current song index so credits can request it again afterward, even if a change is pending.
int GetCurrentSong(void) { return gCurrentSong; }
