// From Wii startup to the menus. The kernel passes an empty command line, so AppMain takes the front-end path.
// 1. BeginAppResources resets the random generators and starts the resource directory. AppInit queues nine
//    resource sets, including the language set. It waits for genesis.res before reading options and starting
//    video and sound, then for common.res before setting up the league, drivers, races and player records.
// 2. Once the menus and save prompts are ready, PlayAttractMovie picks a clip. The logo request returns zero,
//    so neither the logos nor that clip play here.
// 3. RunFrontEnd enters the main menu loop. Excite Race, Challenge, Versus and Tutorial all run within it.
//    Returning from a race reopens the menus. Retry, Restart and replay do not repeat app startup.
// Unused: the graphics test, model viewer, PA test and direct race launch all need startup switches.
// The title screen keeps the menu loop going, so control never reaches AppShutdown on this path.
// Talks to: kernel, cmdline, sysinit, res, locale, uidraw, mcdialog, carlayout, mmain, popwarn, gamedo.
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
#include "game/mmain.h"
#include "game/modeltest.h"
#include "game/rep.h"
#include "game/mcstatus.h"
#include "game/controls.h"
#include "game/res.h"
#include "game/eve.h"
#include "game/mcsys.h"
#include "game/rmemcard.h"
#include "game/musicplr.h"
#include "game/keybd.h"
#include "game/random.h"
#include "game/sysupdate.h"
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
#include "game/flagguard.h"
#include "game/carrival.h"
#include "game/gamedo.h"
#include "game/stub17.h"
#include "game/stub18.h"
#include "game/sysinit.h"
#include "game/unlocks.h"
#include "game/version.h"
#include "game/zone.h"
#include "game/app.h"
#include "game/flags.h"


void NetworkInit(void);
void NetworkShutdown(void);

int gInitialVideoMode = 2;
const char* gLanguageResPlaceholder = "winky";
char gDirectToTrackName[0x20];

// Seed random stream 6 from the clock and pick one of ten clips. PlayMovieFile always returns zero, so the
// logos.pss request fails and the picked clip is never requested.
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

// Startup queues these nine sets, substituting the selected language at the placeholder.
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

// Unused: app shutdown would release the sets queued at startup.
void FreeResidentRes(void) {
    for (const char** resource_name = gAppResources; *resource_name != NULL; resource_name++) {
        ReleaseResourceSet(ResolveResName(*resource_name));
    }
}

// Start drawing, language and save support before the common.res wait. Register the game data and
// menu callbacks afterward, then clear the key queue before trying the movie.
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
    MemCardSystemPrepare();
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

// Unused: would close the UI, stop the game services and release the resident sets.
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

// The empty startup string clears the option flags in ParseOptions and skips the extra interlude scan.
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

// Enter the front end after app setup. The tests above RunFrontEnd all fail with the Wii command line.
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

// Unused: store the direct launch option for the contest or track lookup.
void SetDirectToTrackName(const char* name) {
    SafeStrCopy(gDirectToTrackName, name, sizeof(gDirectToTrackName));
}

// Unused: search all tracks for the first matching event name, ignoring case.
int FindContest(int* out_track, int* out_eve, const char* name) {
    int found = 0;
    for (int track_idx = 0; track_idx < GetNumTracks(); track_idx++) {
        Track* track = GetTrack(track_idx);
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

// Unused: match the track name and select event zero.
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

// Unused: match the track title and select event zero.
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

// Unused: a stored name starting with $ or @ selects a contest. Any other nonempty name selects a track.
// With no stored name, look up the argument as a track title. Return zero even if the race ran.
int direct_to_track(const char* name) {
    int found;

    ClearRaceAbortRequest();
    ResetAllControls();
    InitDrivingOptions();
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
    return 0;
}

// Unused: supply DirectToTrack as the fallback track title.
void DirectToTrackDefault(void) {
    direct_to_track("DirectToTrack");  // the default eve's name, not this function's
}

// Unused: pass PA_Eve0 as the first fallback title. The zero return ends the loop after one attempt.
void PlayEves(void) {
    char name[0x40];

    for (int i = 0;; i++) {
        sprintf(name, "PA_Eve%d", i);
        if (!direct_to_track(name)) {
            break;
        }
    }
}
