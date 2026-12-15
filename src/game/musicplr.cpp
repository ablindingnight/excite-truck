// Menu music (0x80209FFC-0x8020A6AC): the two streamed menu songs (mus_ui and mus_credits), the
// music volume setting, and the crossfade when the song changes. Names are guesses apart from the
// file names, keys and messages.
// Settings "music_volume" and "player_music_vol"; runs as the "music" background task.
// Talks to: sound, options, ident, bg.
#include <stdio.h>
#include "game/common.h"
#include "game/sound.h"
#include "game/res.h"
#include "game/options.h"
#include "game/musicplr.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/identevent.h"

void* operator new[](size_t size, const char* tag);
void IdentRegisterCallback(void (*cb)(int, int));

extern "C" {
int RegisterOptionCallback(const char* name, void (*cb)(void));
void RemoveOptionCallback(int handle, void (*cb)(void));
void RegisterBackgroundTask(void (*fn)(void), const char* name);
void RemoveBackgroundFunction(void (*fn)(void));
Sound2D* CreateSound2DInPlace(const char* name, int cls, void* mem, int size);
void DestroyGameSound(GameSound* sound);
}


/* Helper name unproven */
static inline f32 FadeRamp(s32 dt, f32 a, f32 b) { return MIN(1.0f, ((f32)dt / 400.0f - a) / (b - a)); }

// Unit-local (port ODR: other units define a different MusicTrack).
namespace {
struct MusicTrack {
    Sound2D* voice;     // offset 0x0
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

extern "C" {


void SetMusicVolume(void) {
    f32 v = GetMenuMusicVolume();
    GetOrSetOptionFloat(4, "music_volume", &v);
    SetMusicPlayerVolume(v);
}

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
void UpdateMusicFadeAndLoad(void) {
    if (gMusicPlayerActive) {
        f32 fade = 1.0f;
        s32 dt = GetMilliseconds() - gSongRequestTime;
        if (gCurrentSong != gRequestedSong) {
            if (dt >= 400 || dt < 0 || gCurrentSong == -1) {
                gCurrentSong = gRequestedSong;
            } else {
                f32 t = FadeRamp(dt, 0.0f, 0.7f);
                fade = Lerp(1.0f, 0.0f, MaxF(t, 0.0f));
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
                    for (part = 0; part < 1; part++) {
                        sprintf(buf, "%s%s.sfx", gMusicPlayerSongNames[i], part == 1 ? ".2" : "");
                        t->voice = CreateSound2DInPlace(buf, 0, t->buf, sizeof(Sound2D));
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

void ShutdownMusicPlayer(void) {
    StopMusicTrack();
    RemoveOptionCallback(gMusicOptionCallback, SetMusicVolume);
    gMusicOptionCallback = -1;
    for (int i = 0; i < 2; i++) {
        delete[] gMusicPlayerTracks[i].buf;
        gMusicPlayerTracks[i].buf = NULL;
    }
}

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

f32 GetMenuMusicVolume(void) { return gMenuMusicVolume; }

void SetMusicPlayerVolume(f32 volume) { gMenuMusicVolume = volume; }

void PlayMusicTrack(void) {
    DebugPrint("music: play!");
    gMusicPlaying = 1;
}

void StopMusicTrack(void) { gMusicPlaying = 0; }

int IsMusicTrackPlaying(void) { return gMusicPlaying; }

void UpdateMusicTrackIndex(int song) {
    if (song != gRequestedSong) {
        DebugPrint("music: setting song idx to %d", song);
        gRequestedSong = song;
        gSongRequestTime = GetMilliseconds();
    }
}

int GetCurrentSong(void) { return gCurrentSong; }

}  // extern "C"
