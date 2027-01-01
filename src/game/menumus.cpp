// PreloadRace queues three built-in songs. Each physics tick, even paused, UpdateMusicState checks for
// loaded sets, creates their sounds and chooses which to loop. Front-end music lives in musicplr.cpp.
// 1. Excite Race, Challenge and Versus wait for the player to continue. Excite Race shows race goals,
//    Challenge shows tips and Versus shows neither panel. The pre-race song can start once the loading
//    picture fades away. At the continue prompt, once the course has faded in, pressing 2 on the first
//    Wii Remote restarts race physics and resets the song choice for racing. Tutorial, Retry and Restart
//    skip this wait.
// 2. At a normal finish the first tick requests the goal-line sound, stops the track song and holds
//    back the post-race song. Later ticks before four seconds select the track song again. Its volume
//    falls to zero over the first second after the finish. At four seconds the post-race song takes over.
//    A fresh replay goes straight to post-race music without the goal-line sound.
// 3. With an SD card song selected, the built-in songs still get play and stop calls at zero volume.
//    The MP3 player gets the music level without the world or finish fade. The pause menu cuts either
//    source to one fifth. Race cleanup stops and frees the built-in songs.
// Unused: the empty interlude and kiosk hooks and the jump camera's pause request (no event has jump points).
// Talks to: raceload, phystask, loading, amaster, replay, trackmusic, musicplr, sound, voldash, carsnd.
#include "game/menumus.h"
#include "game/racesetup.h"
#include "game/trackmusic.h"
#include "game/amaster.h"
#include "game/common.h"
#include "game/res.h"
#include "game/replay.h"
#include "game/musicplr.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/loading.h"
#include "game/escape.h"
#include "game/world.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/sound.h"
#include "game/mathutil.h"



// Unit-local (port ODR: other units define a different MusicTrack).
namespace {
struct MusicTrack {
    // Sound file, such as "mus_<track>.sfx" (".2" for the alternate); no sound when empty.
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
u8 gRaceMusicMuted;   // set while an SD-card song plays (HasTrackMusic): the built-in songs get no volume
MusicTrack gRaceMusicTracks[3];
char gTrackMusicSongName[0x20];  // track song
const char* gPreraceSongName = "mus_prerace.sng";
const char* gPostraceSongName = "mus_postrace.sng";

// Puts gRaceMusicVolume * gRaceMusicFade (x0.2 while paused) on SetTrackMusicVolume if gRaceMusicMuted, else on the
// gRaceMusicTracks sounds (times gPostRaceMusicDuck, and the world fade if gMusicFollowsWorldFade); the other gets 0.
void UpdateMusicVolume(void) {
    f32 v = gRaceMusicVolume * gRaceMusicFade;
    if (gRaceMusicMuted) {
        if (gRaceMusicPaused) {
            v = 0.2f * v;
        }
        SetTrackMusicVolume(v);
        for (int i = 0; i < 3; i++) {
            for (int part = 0; part < sizeof(gRaceMusicTracks[i].snd) / sizeof(gRaceMusicTracks[i].snd[0]); part++) {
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
            for (int part = 0; part < sizeof(gRaceMusicTracks[i].snd) / sizeof(gRaceMusicTracks[i].snd[0]); part++) {
                if (gRaceMusicTracks[i].snd[part]) {
                    gRaceMusicTracks[i].snd[part]->SetVolume(gRaceMusicPaused ? 0.2f * music : music);
                }
            }
        }
    }
}


// Sets gRaceMusicVolume from GetMenuMusicVolume, resets fade, duck and pause, and makes each named song's Sound2D
// once its .sng set has loaded (flagging the song); ends with UpdateMusicVolume.
// LoadSoundPackage is given the track song's name for all three sets.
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
            for (int part = 0; part < sizeof(t->snd) / sizeof(t->snd[0]); part++) {
                if (t->name[0]) {
                    t->snd[part] = CreateSound2D(t->name, kSndClassUi);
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

// Initializes track music, requests goalline.sfx in the countdown class and clears the loading and world-fade flags.
void LoadGoalLineSound(void) {
    InitTrackMusic();
    gGoalLineSound = CreateSound2D("goalline.sfx", kSndClassCountdown);
    gMusicLoadingSeen = 0;
    gMusicFollowsWorldFade = 0;
}

// Deletes gGoalLineSound, calls ShutdownTrackMusic, stops and deletes the three songs' sounds, releases their .sng
// resource sets and clears their loaded flags. CleanupRaceSession calls it.
void FreeRaceMusic(void) {
    if (gGoalLineSound) {
        delete gGoalLineSound;
    }
    gGoalLineSound = NULL;
    ShutdownTrackMusic();
    for (int i = 0; i < 3; i++) {
        for (int part = 0; part < sizeof(gRaceMusicTracks[i].snd) / sizeof(gRaceMusicTracks[i].snd[0]); part++) {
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

// ResetRacePhysics calls this to reset track music, fades, ducking, pause, race end and loading state.
// Sets race volume from GetMenuMusicVolume. UpdateMusicState refreshes gRaceMusicMuted separately.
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

// A loading wait keeps pre-race music selected until reset. From the wait's second tick the built-in
// songs follow the world fade. While the waiting screen's picture fades, select no song.
// Without a wait, select the track song during racing and the post-race song on replay or at the finish.
// Outside replay, the first finish tick requests the goal-line sound and blocks the post-race loop.
// Subsequent ticks before four seconds select the track song with a fade to silence over the first second.
void UpdateMusicState(void) {
    if (!gTrackSongLoaded || !gPostRaceSongLoaded || !gPreRaceSongLoaded) {
        LoadMusicTracks();
    }
    gRaceMusicMuted = HasTrackMusic();
    gRaceMusicPaused = IsEscapeMenuActive();
    MusicTrack* t;
    int pre;
    int loading = IsLoadingWaiting() && !IsReplayScreenActive();
    pre = loading;
    bool over = IsArenaDone() || IsReplayScreenActive();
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
    // Play the goal-line sting when a non-replay race ends and duck the track music during it.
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
            k = Clamp(k, 0.0f, 1.0f);
            gPostRaceMusicDuck = Lerp(1.0f, 0.0f, k);
        }
    }
    f32 d = Clamp(gRaceMusicFadeTarget - gRaceMusicFade, -0.2f, 0.2f);
    gRaceMusicFade = Clamp(gRaceMusicFade + d, 0.0f, 1.0f);
    UpdateMusicVolume();
    // Loop the active music track unless the finish sting is playing, and stop the other two.
    for (int i = 0; i < 3; i++) {
        t = &gRaceMusicTracks[i];
        if (i == track) {
            int sting = 0;
            if (gMusicRaceOver && track == 2 && !IsReplayScreenActive()) {
                s32 now = GetMilliseconds();
                if (now >= gRaceMusicEndTime && now < gRaceMusicEndTime + 4000) {
                    sting = 1;
                }
            }
            for (int part = 0; part < sizeof(t->snd) / sizeof(t->snd[0]); part++) {
                if (t->snd[part] && !sting) {
                    t->snd[part]->PlayLoop();
                    t->snd[part]->SetPitch(1.0f);
                }
            }
        } else {
            for (int part = 0; part < sizeof(t->snd) / sizeof(t->snd[0]); part++) {
                if (t->snd[part]) {
                    t->snd[part]->Stop();
                }
            }
        }
    }
    UpdateTrackMusic(0);
}

// Unused play hook for interlude music events with a song number. Physics never enables those events.
void PlayInterludeSong(u32) {}

// Unused stop hook for the interlude song sentinel or a reset after a non-overlapping song.
void StopInterludeSong(void) {}

// Unused cut hook for immediate interlude music or a reset after a non-overlapping song.
void OnInterludeSongCut(void) {}

// Unused: only the jump camera asks for this pause, and no event has a jump_file. The next music tick
// takes the pause setting from the escape menu.
void SetRaceMusicPaused(u8 paused) { gRaceMusicPaused = paused; }

// Stores the race music volume and immediately calls UpdateMusicVolume to apply the current fade.
void SetRaceMusicVolume(f32 volume) {
    gRaceMusicVolume = volume;
    UpdateMusicVolume();
}

// Sets the race music fade target. Each update moves the fade toward it by at most 0.2.
void SetRaceMusicFadeTarget(f32 target) { gRaceMusicFadeTarget = target; }

// Empty key sequence hook in the E3 kiosk menu, which normal startup skips.
void OnKioskKeySequenceMatched(int) {}

// Empty menu song hook after the kiosk loop's fatal load check.
void PlayMenuSong(int) {}

// PreloadRace queues the track, pre-race and post-race .sng sets here. Each gets one .sfx name.
// Unused: the second part in this loop. If voicesnd finds the first sample it looks for .2.sfx itself.
void LoadTrackMusic(const RaceSetup* setup) {
    const char* track = setup->track;
    int i;
    SafeSprintf(gTrackMusicSongName, 0x20, "mus_%s.sng", track);
    QueueResourceSet(gTrackMusicSongName);
    QueueResourceSet(gPreraceSongName);
    QueueResourceSet(gPostraceSongName);
    for (i = 0; i < 3; i++) {
        MusicTrack* t = &gRaceMusicTracks[i];
        for (int alt = 0; alt < sizeof(t->snd) / sizeof(t->snd[0]); alt++) {
            switch (i) {
            case 0:
                SafeSprintf(t->name, 0x20, "mus_%s%s.sfx", track, alt == 1 ? ".2" : "");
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
