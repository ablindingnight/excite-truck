// Excite Truck's application layer: startup and shutdown of every subsystem, the attract movie,
// command-line switches and "direct to track" launching. AppMain picks the run mode from switches
// (GX test, model viewer, "PA" playlist, direct to track, or the normal RunFrontEnd menus).
// Talks to nearly every subsystem; notably cmdline, mmain, gamedo, eve, driver, achieve, mcdialog.
#include "game/trackmusic.h"
#include "game/achieve.h"
#include "game/driver.h"
#include "game/loading.h"
#include "game/mcdialog.h"
#include "game/race.h"
#include "game/vidsetup.h"
#include "game/ident.h"
#include "game/dbgflag.h"
#include <types.h>
#include <string.h>
#include <stdio.h>
#include "game/common.h"
#include "game/controls.h"
#include "game/res.h"
#include "game/eve.h"
#include "game/mcsys.h"
#include "game/rmemcard.h"
#include "game/musicplr.h"
#include "game/keybd.h"
#include "game/random.h"
#include "game/unk_80127398.h"
#include "game/cmdline.h"
#include "game/kernel.h"
#include "game/loadtimer.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/gamedb.h"
#include "game/sound.h"
#include "game/gtext.h"
#include "game/options.h"
#include "game/uiapi.h"
#include "game/uidraw.h"
#include "game/stats.h"
#include "game/pathcareer.h"
#include "game/league.h"
#include "game/recordmgr.h"
#include "game/dbgdraw.h"
#include "game/carlayout.h"
#include "game/roadsound.h"

void FlagsInit(void);
void FlagsShutdown(void);
void RepInit(void);
void RepShutdown(void);
void UnlocksShutdown(void);
void UnlocksInit(void);

extern "C" {

void InstallMemCardDialogs(void);
void ZoneInit(void);
void OnAppInit(void);
void OnAppMemCardCallbacksSet(void);

void OnAppShutdown(void);
void ZoneShutdown(void);
void RemoveMemCardDialogs(void);
void fn_8000D878(void);

void NetworkInit(void);
void BeginAppResources(void);
void RunGxTest(void);
void RunModelTextureViewer(void);
void RunFrontEnd(void);
void CleanUpResources(void);
void NetworkShutdown(void);

void GameDoEve(int track, int eve);
}

extern u8 gInterludeOption;

int gInitialVideoMode = 2;
const char* gLanguageResPlaceholder = "winky";
char gDirectToTrackName[0x20];

// Plays the logos, then one of the attract movies picked from the clock.
void PlayAttractMovie(void) {
    const char* movies[10] = {
        "backsiz.pss", "boatsiz.pss", "bussiz.pss",   "campsiz.pss", "chainsiz.pss",
        "compsiz.pss", "derbbasz.pss", "derbstsz.pss", "flagsiz.pss", "soccsiz.pss",
    };
    KDate t;

    GetCurrentDate(&t);
    SeedRandomGenerator(6, (t.min << 8) & (t.sec ^ t.hour * 3600), (t.sec << 8) & (t.min * 60 ^ t.day * 43200));
    int idx = RandomInt(6, 10);
    if (PlayMovieFile("logos.pss")) {
        PlayMovieFile(movies[idx]);
    }
}

// The language resource has no fixed name: its placeholder entry is swapped for the current language's file.
const char* ResolveResName(const char* name) {
    if (name == gLanguageResPlaceholder) {
        return GetLanguageResName();
    }
    return name;
}

// Resource sets kept loaded for the whole run; the list ends at NULL.
const char* gAppResources[] = {
    "genesis.res", gLanguageResPlaceholder, "common.res", "race.res", "uibig.res",
    "ghostcar.res", "hobbyset.res", "part.res", "mcbanner.res", NULL,
};

// Queue every resident resource set for loading.
void LoadResidentRes(void) {
    for (const char** resource_name = gAppResources; *resource_name != NULL; resource_name++) {
        QueueResourceSet(ResolveResName(*resource_name));
    }
}

// Release every resident resource set.
void FreeResidentRes(void) {
    for (const char** resource_name = gAppResources; *resource_name != NULL; resource_name++) {
        ReleaseResourceSet(ResolveResName(*resource_name));
    }
}

// Start-up in order: load genesis.res, options, video and sound, then common.res, the game databases and save-data
// modules (drivers, race, ident, stats, achievements, flags, records ...), the UI and memory-card dialogs, and
// finally the logos and an attract movie.
void AppInit(void) {
    GetMilliseconds();
    LoadResidentRes();
    WaitForResourceSet("genesis.res");
    LoadOptionsFile();
    InitVideo(gInitialVideoMode);
    KeepSystemAlive();
    KeepSystemAlive();
    InitializeSoundManager();
    InitializeUIDrawingContext();
    InitializeLanguageSettings();
    InstallMemCardDialogs();
    fn_802E712C();
    LoadTimerInit();
    LoadTimerBegin("app_begin", 1, 1, 12538.0f);
    KeepSystemAlive();
    WaitForResourceSet("common.res");
    LoadEscapeSequenceData();
    InitializeLeagueData();
    DriverInit();
    LoadTimerProgress();
    KeepSystemAlive();
    LoadTimerProgress();
    KeepSystemAlive();
    LoadDebugGeometry();
    RaceInit();
    IdentInit();
    StatsInit();
    AchievementsInit();
    FlagsInit();
    ZoneInit();
    RegisterCareerCallbacks();
    RegisterTrackMusicSaveData();
    RecordManagerBegin();
    RepInit();
    UnlocksInit();
    OnAppInit();
    RoadSoundInit();
    KeepSystemAlive();
    LoadingInitHook();
    UIBegin();
    MemCardSetStatusCallback(ShowMemCardStatus);
    MemCardSetSaveMenuCallback(InitializeSaveMenu);
    MemCardSetFormatPromptCallback(ShowFormatMemCardDialog);
    MemCardSetSavePromptCallback(ShowSaveToCardPrompt);
    MemCardSetOverwritePromptCallback(ShowOverwriteSaveDialog);
    MemCardSetOutOfRoomCallback(ShowOutOfRoomDialog);
    MemCardSetNotFoundCallback(ShowMemoryCardNotFoundDialog);
    MemCardSetCorruptSettingsCallback(ShowSettingsCorruptDialog);
    OnAppMemCardCallbacksSet();
    KeepSystemAlive();
    ClearKeyQueue();
    PlayAttractMovie();
}

// Shut everything down, roughly in the reverse of AppInit, ending with the resident resources.
void AppShutdown(void) {
    StopMusicTrack();
    MemCardSetNotFoundCallback(NULL);
    MemCardSetOutOfRoomCallback(NULL);
    MemCardSetSavePromptCallback(NULL);
    MemCardSetFormatPromptCallback(NULL);
    MemCardSetStatusCallback(NULL);
    UIEnd();
    LoadingShutdownHook();
    RoadSoundShutdown();
    OnAppShutdown();
    UnlocksShutdown();
    RepShutdown();
    HandleAppShutdown();
    ZoneShutdown();
    FlagsShutdown();
    AchievementsShutdown();
    StatsShutdown();
    IdentShutdown();
    RaceShutdown();
    FreeDebugGeometry();
    DriverShutdown();
    FreeLeagues();
    FreeEscSequences();
    LoadTimerShutdown();
    ResetLanguageData();
    RemoveMemCardDialogs();
    CleanupUIResources();
    ShutdownSound();
    ShutdownVideo();
    CheckForLeakedCallbacks();
    FreeResidentRes();
    fn_8000D878();
}

// Pass the switches to ParseOptions; "-interlude" or "/interlude" also sets the interlude option.
int ParseCommandLine(const char* args) {
    if (args != NULL) {
        ParseOptions(args);
        while (*args != '\0') {
            switch (*args) {
            case '-':
            case '/':
                if (strncmp(args + 1, "interlude", 9) == 0) {
                    gInterludeOption = 1;
                } else if (strncmp(args + 1, "res:", 4) == 0) {
                }
                break;
            case ' ':
                break;
            }
            args++;
        }
    }
    return 1;
}

void PlayEves(void);
void DirectToTrackDefault(void);

// One run of the program: pick the mode from the switches (GX test, model viewer, PA test (PlayEves), direct to track),
// else the normal front end, then shut down.
void AppMain(void) {
    NetworkInit();
    BeginAppResources();
    AppInit();
    DebugPrint("AppMain is 0x%x", AppMain);
    if (OptGxTest()) {
        RunGxTest();
    } else if (OptModelTest()) {
        RunModelTextureViewer();
    } else if (OptPaTest()) {
        PlayEves();
    } else if (OptDirectToTrack()) {
        DirectToTrackDefault();
    } else {
        RunFrontEnd();
    }
    AppShutdown();
    CleanUpResources();
    NetworkShutdown();
}

// Name of the contest/eve/track to jump straight into ("$name"/"@name" picks a contest).
void SetDirectToTrackName(const char* name) {
    SafeStrCopy(gDirectToTrackName, name, sizeof(gDirectToTrackName));
}

// Find the track and eve whose event node is named name (case-insensitive).
int FindContest(int* out_track, int* out_eve, const char* name) {
    int found = 0;
    for (int track_idx = 0; track_idx < GetNumTracks(); track_idx++) {
        TrackInfo* track = GetTrack(track_idx);
        for (int eve_idx = 0; eve_idx < track->events; eve_idx++) {
            if (strcasecmp(FindTrackEvent(track_idx, eve_idx)->node->GetString("name", ""), name) == 0) {
                *out_track = track_idx;
                found = 1;
                *out_eve = eve_idx;
                break;
            }
        }
        if (found) {
            break;
        }
    }
    return found;
}

// Find a track by name and use its first eve.
int FindTrack(int* out_track, int* out_eve, const char* name) {
    int found = 0;
    for (int track_idx = 0; track_idx < GetNumTracks(); track_idx++) {
        if (strcasecmp(name, GetTrack(track_idx)->name) == 0) {
            *out_track = track_idx;
            found = 1;
            *out_eve = 0;
            break;
        }
    }
    return found;
}

// Find a track by its title and use its first eve.
int FindEve(int* out_track, int* out_eve, const char* name) {
    int found = 0;
    for (int track_idx = 0; track_idx < GetNumTracks(); track_idx++) {
        if (strcasecmp(GetTrack(track_idx)->title, name) == 0) {
            *out_track = track_idx;
            found = 1;
            *out_eve = 0;
            break;
        }
    }
    return found;
}

#include "game/flagguard.h"

// The developers' name, from its "direct_to_track:" messages (Excitebike's twin prints the same). Was DirectToTrack.
// Launch one eve without the menus: gDirectToTrackName picks it ("$" or "@" prefix = contest name, otherwise a
// track name), or name is looked up as a title when that is empty. Always returns 0.
int direct_to_track(const char* name) {
    int found;

    ClearRaceAbortRequest();
    ResetAllControls();
    InitDrivingOptions();
    {
        FlagGuard guard;
        int eve = 0;
        int track = GetNumTracks();

        if (gDirectToTrackName[0] == '$' || gDirectToTrackName[0] == '@') {
            found = FindContest(&track, &eve, gDirectToTrackName + 1);
            if (!found) {
                DebugPrint("direct_to_track: Can't find contest named \"%s\"", gDirectToTrackName + 1);
            }
        } else if (gDirectToTrackName[0] != '\0') {
            found = FindTrack(&track, &eve, gDirectToTrackName);
            if (!found) {
                DebugPrint("direct_to_track: Can't find eve at track \"%s\"", gDirectToTrackName);
            }
        } else {
            found = FindEve(&track, &eve, name);
            if (!found) {
                DebugPrint("direct_to_track: Can't find eve named \"%s\"", name);
            }
        }

        if (found) {
            PlayMusicTrack();
            GameDoEve(track, eve);
        } else if (gDirectToTrackName[0] != '\0') {
            DebugPrint("no eves for \"%s\"", gDirectToTrackName);
        } else {
            DebugPrint("no eves are called \"%s\"", name);
        }
    }
    return 0;
}

void DirectToTrackDefault(void) {
    direct_to_track("DirectToTrack");  // the default eve's name, not this function's
}

// Run PA_Eve0, PA_Eve1, ... for as long as each returns nonzero; direct_to_track always returns 0, so only PA_Eve0
// runs.
void PlayEves(void) {
    char name[0x40];

    for (int i = 0;; i++) {
        sprintf(name, "PA_Eve%d", i);
        if (!direct_to_track(name)) {
            break;
        }
    }
}
