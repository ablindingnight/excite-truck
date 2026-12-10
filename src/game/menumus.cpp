// Menu music (0x8020C140-0x8020CA28): the track's music, the pre-race and post-race songs streamed as
// three sounds, which one plays depending on loading and race state, the goal-line sting after a race,
// and the master volume fade. Names are guesses apart from the file names.
// The pre-race song is "mus_prerace.sng".
// Talks to: sound, unk_8020F3B4 (track music choices), loading, world.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sound.h"
#include "game/mathutil.h"

BOOL IsLoadingActive(void);
BOOL IsLoadingFading(void);

extern "C" {
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
f32 GetMenuMusicVolume(void);                                       // music volume
void SetTrackMusicVolume(f32 volume);
void InitTrackMusic(void);
void ShutdownTrackMusic(void);
void ResetTrackMusic(void);
u8 HasTrackMusic(void);
void UpdateTrackMusic(int a);
}  // extern "C"
u8 IsEscapeMenuActive(void);
int IsReplayScreenActive(void);
extern "C" {
int IsArenaDone(void);   // race over
int GetWorldFadeAlpha(void);
int IsResourceSetLoaded(const char* name);  // resource ready
void WaitForResourceSet(const char* name);
u8 IsMemAllowedWhenDisabled(void);
void MemAllowWhenDisabled(void);
void MemForbidWhenDisabled(void);
void LoadSoundPackage(const char* name);
void ReleaseResourceSet(const char* name);
void QueueResourceSet(const char* name);
s32 GetMilliseconds(void);  // milliseconds
}

extern "C" Sound2D* CreateSound2D(const char* name, int flags);

// Unit-local (port ODR: other units define a different MusicTrack).
namespace {
struct MusicTrack {
    char name[0x20];  // offset 0x0
    Sound2D* snd[1];  // offset 0x20, one per part (a song has one part)
};
}  // namespace


Sound2D* gGoalLineSound;  // goal line sting
s32 gRaceMusicEndTime;       // race end time
u8 gRaceMusicPaused;        // paused
u8 gTrackSongLoaded;        // track song loaded
u8 gPreRaceSongLoaded;        // pre-race song loaded
u8 gPostRaceSongLoaded;        // post-race song loaded
u8 gMusicRaceOver;        // race over
u8 gMusicLoadingSeen;        // loading seen
u8 gMusicFollowsWorldFade;
f32 gRaceMusicVolume;  // music volume
f32 gRaceMusicFade;  // fade
f32 gRaceMusicFadeTarget;  // fade target
f32 gPostRaceMusicDuck;  // post-race duck
u8 gRaceMusicMuted;   // muted
MusicTrack gRaceMusicTracks[3];
char gTrackMusicSongName[0x20];  // track song
const char* gPreraceSongName = "mus_prerace.sng";
const char* gPostraceSongName = "mus_postrace.sng";

extern "C" {

void UpdateMusicVolume(void) {
    f32 v = gRaceMusicVolume * gRaceMusicFade;
    if (gRaceMusicMuted) {
        if (gRaceMusicPaused) {
            v = 0.2f * v;
        }
        SetTrackMusicVolume(v);
        for (int i = 0; i < 3; i++) {
            for (int part = 0; part < 1; part++) {
                if (gRaceMusicTracks[i].snd[part]) {
                    gRaceMusicTracks[i].snd[part]->SetVolume(0.0f);
                }
            }
        }
    } else {
        f32 music = v * gPostRaceMusicDuck;
        if (gMusicFollowsWorldFade) {
            music *= (255 - GetWorldFadeAlpha()) / 255.0f;
        }
        SetTrackMusicVolume(0.0f);
        for (int i = 0; i < 3; i++) {
            for (int part = 0; part < 1; part++) {
                if (gRaceMusicTracks[i].snd[part]) {
                    gRaceMusicTracks[i].snd[part]->SetVolume(gRaceMusicPaused ? 0.2f * music : music);
                }
            }
        }
    }
}

/* Helper name unproven */
struct HeapGuard {
    u8 open;
    HeapGuard() {
        open = IsMemAllowedWhenDisabled();
        if (!open) {
            MemAllowWhenDisabled();
        }
    }
    ~HeapGuard() {
        if (!open) {
            MemForbidWhenDisabled();
        }
    }
};

void LoadMusicTracks(void) {
    gRaceMusicPaused = 0;
    gRaceMusicVolume = GetMenuMusicVolume();
    gRaceMusicFade = 1.0f;
    gRaceMusicFadeTarget = 1.0f;
    gPostRaceMusicDuck = 1.0f;
    for (int i = 0; i < 3; i++) {
        MusicTrack* t = &gRaceMusicTracks[i];
        const char* song = NULL;
        u8* loaded = NULL;
        switch (i) {
        case 0:
            song = gTrackMusicSongName;
            loaded = &gTrackSongLoaded;
            break;
        case 1:
            song = gPreraceSongName;
            loaded = &gPreRaceSongLoaded;
            break;
        case 2:
            song = gPostraceSongName;
            loaded = &gPostRaceSongLoaded;
            break;
        }
        if (!*loaded && IsResourceSetLoaded(song)) {
            WaitForResourceSet(song);
            HeapGuard guard;
            LoadSoundPackage(gTrackMusicSongName);
            for (int part = 0; part < 1; part++) {
                if (t->name[0]) {
                    t->snd[part] = CreateSound2D(t->name, 0);
                }
                if (t->snd[part]) {
                    t->snd[part]->SetPan(0.0f);
                    t->snd[part]->SetDepth(0.0f);
                }
            }
            *loaded = 1;
        }
    }
    UpdateMusicVolume();
}

void LoadGoalLineSound(void) {
    InitTrackMusic();
    gGoalLineSound = CreateSound2D("goalline.sfx", 1);
    gMusicLoadingSeen = 0;
    gMusicFollowsWorldFade = 0;
}

void FreeRaceMusic(void) {
    if (gGoalLineSound) {
        delete gGoalLineSound;
    }
    gGoalLineSound = NULL;
    ShutdownTrackMusic();
    for (int i = 0; i < 3; i++) {
        for (int part = 0; part < 1; part++) {
            if (gRaceMusicTracks[i].snd[part]) {
                gRaceMusicTracks[i].snd[part]->Stop();
                delete gRaceMusicTracks[i].snd[part];
                gRaceMusicTracks[i].snd[part] = NULL;
            }
        }
    }
    ReleaseResourceSet(gTrackMusicSongName);
    ReleaseResourceSet(gPostraceSongName);
    ReleaseResourceSet(gPreraceSongName);
    gPostRaceSongLoaded = 0;
    gPreRaceSongLoaded = 0;
    gTrackSongLoaded = 0;
}

void ResetRaceMusic(void) {
    ResetTrackMusic();
    gRaceMusicFade = 1.0f;
    gRaceMusicFadeTarget = 1.0f;
    gPostRaceMusicDuck = 1.0f;
    gRaceMusicVolume = GetMenuMusicVolume();
    gRaceMusicPaused = 0;
    gMusicRaceOver = 0;
    gRaceMusicEndTime = 0;
    gMusicLoadingSeen = 0;
    gMusicFollowsWorldFade = 0;
}

void UpdateMusicState(void) {
    if (!gTrackSongLoaded || !gPostRaceSongLoaded || !gPreRaceSongLoaded) {
        LoadMusicTracks();
    }
    gRaceMusicMuted = HasTrackMusic();
    gRaceMusicPaused = IsEscapeMenuActive();
    MusicTrack* t;
    int pre;
    int loading = 0;
    if (IsLoadingActive() && !IsReplayScreenActive()) {
        loading = 1;
    }
    pre = loading;
    int over = 1;
    if (!IsArenaDone() && !IsReplayScreenActive()) {
        over = 0;
    }
    if (!gMusicLoadingSeen) {
        gMusicLoadingSeen = loading;
    } else {
        gMusicFollowsWorldFade = 1;
        pre = gMusicLoadingSeen;
    }
    int track = 0;
    if (pre) {
        track = 1;
    } else if (over) {
        track = 2;
    }
    if (loading && IsLoadingFading()) {
        track = -1;
    }
    gPostRaceMusicDuck = 1.0f;
    if (over && !gMusicRaceOver) {
        gMusicRaceOver = 1;
        if (!IsReplayScreenActive()) {
            gRaceMusicEndTime = GetMilliseconds();
            if (gGoalLineSound) {
                gGoalLineSound->Play();
            }
        }
    } else if (!over) {
        if (gGoalLineSound) {
            gGoalLineSound->Stop();
        }
    } else if (!IsReplayScreenActive()) {
        s32 now = GetMilliseconds();
        if (now >= gRaceMusicEndTime && now < gRaceMusicEndTime + 4000) {
            track = 0;
            f32 k = InvLerp(0.0f, 1000.0f, now - gRaceMusicEndTime);
            k = MaxF(MinF(1.0f, k), 0.0f);
            gPostRaceMusicDuck = Lerp(1.0f, 0.0f, k);
        }
    }
    f32 d = MaxF(MinF(0.2f, gRaceMusicFadeTarget - gRaceMusicFade), -0.2f);
    gRaceMusicFade = MaxF(MinF(1.0f, gRaceMusicFade + d), 0.0f);
    UpdateMusicVolume();
    t = gRaceMusicTracks;
    for (int i = 0; i < 3; i++, t++) {
        if (i == track) {
            int sting = 0;
            if (gMusicRaceOver && track == 2 && !IsReplayScreenActive()) {
                s32 now = GetMilliseconds();
                if (now >= gRaceMusicEndTime && now < gRaceMusicEndTime + 4000) {
                    sting = 1;
                }
            }
            for (int part = 0; part < 1; part++) {
                if (t->snd[part] && !sting) {
                    t->snd[part]->PlayLoop();
                    t->snd[part]->SetPitch(1.0f);
                }
            }
        } else {
            for (int part = 0; part < 1; part++) {
                if (t->snd[part]) {
                    t->snd[part]->Stop();
                }
            }
        }
    }
    UpdateTrackMusic(0);
}

void fn_8020C8F4(u32) {}

void fn_8020C8F8(void) {}

void fn_8020C8FC(void) {}

void SetPauseState(u8 paused) { gRaceMusicPaused = paused; }

void SetMenuMusicVolume(f32 volume) {
    gRaceMusicVolume = volume;
    UpdateMusicVolume();
}

void SetRaceMusicFadeTarget(f32 target) { gRaceMusicFadeTarget = target; }

void fn_8020C918(int) {}

void PlayMenuSong(int) {}

void LoadTrackMusic(const char* track) {
    const char* name = track;
    int i;
    SafeSprintf(gTrackMusicSongName, 0x20, "mus_%s.sng", track);
    QueueResourceSet(gTrackMusicSongName);
    QueueResourceSet(gPreraceSongName);
    QueueResourceSet(gPostraceSongName);
    for (i = 0; i < 3; i++) {
        MusicTrack* t = &gRaceMusicTracks[i];
        for (int alt = 0; alt < 1; alt++) {
            switch (i) {
            case 0:
                SafeSprintf(t->name, 0x20, "mus_%s%s.sfx", name, alt == 1 ? ".2" : "");
                break;
            case 1:
                SafeSprintf(t->name, 0x20, "mus_prerace.sfx");
                break;
            case 2:
                SafeSprintf(t->name, 0x20, "mus_postrace.sfx");
                break;
            }
        }
    }
}

}  // extern "C"
