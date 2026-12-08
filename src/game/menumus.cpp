// Menu music (0x8020C140-0x8020CA28): the track's music, the pre-race and post-race songs streamed as
// three sounds, which one plays depending on loading and race state, the goal-line sting after a race,
// and the master volume fade. Names are guesses apart from the file names.
#include "game/common.h"
#include "game/sound.h"
#include "game/mathutil.h"

BOOL IsLoadingActive(void);
BOOL IsLoadingFading(void);

extern "C" {
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
f32 GetMenuMusicVolume(void);                                       // music volume
void fn_80210510(f32 volume);
void fn_8021037C(void);
void fn_802103BC(void);
void fn_80210444(void);
u8 fn_802104B8(void);
void fn_80210688(int a);
}  // extern "C"
u8 IsEscapeMenuActive(void);
int fn_80009C84(void);
extern "C" {
int fn_801B85CC(void);   // race over
int GetWorldFadeAlpha(void);
int IsResourceSetLoaded(const char* name);  // resource ready
void WaitForResourceSet(const char* name);
u8 IsMemAllowedWhenDisabled(void);
void MemAllowWhenDisabled(void);
void MemForbidWhenDisabled(void);
void fn_802064D0(const char* name);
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


ModuleTag lbl_8055EE30;
Sound2D* gGoalLineSound;  // goal line sting
s32 lbl_8055EE3C;       // race end time
u8 gRaceMusicPaused;        // paused
u8 lbl_8055EE41;        // track song loaded
u8 lbl_8055EE42;        // pre-race song loaded
u8 lbl_8055EE43;        // post-race song loaded
u8 lbl_8055EE44;        // race over
u8 lbl_8055EE45;        // loading seen
u8 lbl_8055EE46;
f32 lbl_8055EE48;  // music volume
f32 gRaceMusicFade;  // fade
f32 gRaceMusicFadeTarget;  // fade target
f32 lbl_8055EE54;  // post-race duck
u8 lbl_8055EE58;   // muted
MusicTrack gRaceMusicTracks[3];
char gTrackMusicSongName[0x20];  // track song
const char* lbl_8055B5D0 = "mus_prerace.sng";
const char* lbl_8055B5D4 = "mus_postrace.sng";

extern "C" {

void UpdateMusicVolume(void) {
    f32 v = lbl_8055EE48 * gRaceMusicFade;
    if (lbl_8055EE58) {
        if (gRaceMusicPaused) {
            v = 0.2f * v;
        }
        fn_80210510(v);
        for (int i = 0; i < 3; i++) {
            for (int part = 0; part < 1; part++) {
                if (gRaceMusicTracks[i].snd[part]) {
                    gRaceMusicTracks[i].snd[part]->SetVolume(0.0f);
                }
            }
        }
    } else {
        f32 music = v * lbl_8055EE54;
        if (lbl_8055EE46) {
            music *= (255 - GetWorldFadeAlpha()) / 255.0f;
        }
        fn_80210510(0.0f);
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
    lbl_8055EE48 = GetMenuMusicVolume();
    gRaceMusicFade = 1.0f;
    gRaceMusicFadeTarget = 1.0f;
    lbl_8055EE54 = 1.0f;
    for (int i = 0; i < 3; i++) {
        MusicTrack* t = &gRaceMusicTracks[i];
        const char* song = NULL;
        u8* loaded = NULL;
        switch (i) {
        case 0:
            song = gTrackMusicSongName;
            loaded = &lbl_8055EE41;
            break;
        case 1:
            song = lbl_8055B5D0;
            loaded = &lbl_8055EE42;
            break;
        case 2:
            song = lbl_8055B5D4;
            loaded = &lbl_8055EE43;
            break;
        }
        if (!*loaded && IsResourceSetLoaded(song)) {
            WaitForResourceSet(song);
            HeapGuard guard;
            fn_802064D0(gTrackMusicSongName);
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
    fn_8021037C();
    gGoalLineSound = CreateSound2D("goalline.sfx", 1);
    lbl_8055EE45 = 0;
    lbl_8055EE46 = 0;
}

void StopMusicAndCleanup(void) {
    if (gGoalLineSound) {
        delete gGoalLineSound;
    }
    gGoalLineSound = NULL;
    fn_802103BC();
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
    ReleaseResourceSet(lbl_8055B5D4);
    ReleaseResourceSet(lbl_8055B5D0);
    lbl_8055EE43 = 0;
    lbl_8055EE42 = 0;
    lbl_8055EE41 = 0;
}

void fn_8020C54C(void) {
    fn_80210444();
    gRaceMusicFade = 1.0f;
    gRaceMusicFadeTarget = 1.0f;
    lbl_8055EE54 = 1.0f;
    lbl_8055EE48 = GetMenuMusicVolume();
    gRaceMusicPaused = 0;
    lbl_8055EE44 = 0;
    lbl_8055EE3C = 0;
    lbl_8055EE45 = 0;
    lbl_8055EE46 = 0;
}

void UpdateMusicState(void) {
    if (!lbl_8055EE41 || !lbl_8055EE43 || !lbl_8055EE42) {
        LoadMusicTracks();
    }
    lbl_8055EE58 = fn_802104B8();
    gRaceMusicPaused = IsEscapeMenuActive();
    MusicTrack* t;
    int pre;
    int loading = 0;
    if (IsLoadingActive() && !fn_80009C84()) {
        loading = 1;
    }
    pre = loading;
    int over = 1;
    if (!fn_801B85CC() && !fn_80009C84()) {
        over = 0;
    }
    if (!lbl_8055EE45) {
        lbl_8055EE45 = loading;
    } else {
        lbl_8055EE46 = 1;
        pre = lbl_8055EE45;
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
    lbl_8055EE54 = 1.0f;
    if (over && !lbl_8055EE44) {
        lbl_8055EE44 = 1;
        if (!fn_80009C84()) {
            lbl_8055EE3C = GetMilliseconds();
            if (gGoalLineSound) {
                gGoalLineSound->Play();
            }
        }
    } else if (!over) {
        if (gGoalLineSound) {
            gGoalLineSound->Stop();
        }
    } else if (!fn_80009C84()) {
        s32 now = GetMilliseconds();
        if (now >= lbl_8055EE3C && now < lbl_8055EE3C + 4000) {
            track = 0;
            f32 k = InvLerp(0.0f, 1000.0f, now - lbl_8055EE3C);
            k = MaxF(MinF(1.0f, k), 0.0f);
            lbl_8055EE54 = Lerp(1.0f, 0.0f, k);
        }
    }
    f32 d = MaxF(MinF(0.2f, gRaceMusicFadeTarget - gRaceMusicFade), -0.2f);
    gRaceMusicFade = MaxF(MinF(1.0f, gRaceMusicFade + d), 0.0f);
    UpdateMusicVolume();
    t = gRaceMusicTracks;
    for (int i = 0; i < 3; i++, t++) {
        if (i == track) {
            int sting = 0;
            if (lbl_8055EE44 && track == 2 && !fn_80009C84()) {
                s32 now = GetMilliseconds();
                if (now >= lbl_8055EE3C && now < lbl_8055EE3C + 4000) {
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
    fn_80210688(0);
}

void fn_8020C8F4(u32) {}

void fn_8020C8F8(void) {}

void fn_8020C8FC(void) {}

void SetPauseState(u8 paused) { gRaceMusicPaused = paused; }

void SetMenuMusicVolume(f32 volume) {
    lbl_8055EE48 = volume;
    UpdateMusicVolume();
}

void SetRaceMusicFadeTarget(f32 target) { gRaceMusicFadeTarget = target; }

void fn_8020C918(int) {}

void fn_8020C91C(int) {}

void LoadTrackMusic(const char* track) {
    const char* name = track;
    int i;
    SafeSprintf(gTrackMusicSongName, 0x20, "mus_%s.sng", track);
    QueueResourceSet(gTrackMusicSongName);
    QueueResourceSet(lbl_8055B5D0);
    QueueResourceSet(lbl_8055B5D4);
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
