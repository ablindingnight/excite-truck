// Excite Truck's application layer (0x800049C0-0x800053CC): startup and shutdown of every
// subsystem, the attract movie, command-line switches and "direct to track" launching. The file
// name is a guess (it holds AppMain); the engine's own names are unknown, so callees keep their
// addresses.
// AppMain picks the run mode from command-line switches (GX test, model viewer, "PA" playlist, direct
// to track, or the normal RunFrontEnd menus).
// Talks to nearly every subsystem; notably cmdline, mmain, gamedo, eve, driver, achieve, mcdialog.
#include <types.h>
#include <string.h>
#include <stdio.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/gamedb.h"

void FlagsInit(void);
void FlagsShutdown(void);
void RepInit(void);
void RepShutdown(void);
void DriverInit(void);
void DriverShutdown(void);
void StatsInit(void);
void StatsShutdown(void);
void LoadingInitHook(void);
void LoadingShutdownHook(void);
void AchievementsShutdown(void);
void AchievementsInit(void);
void IdentShutdown(void);
void IdentInit(void);
void UnlocksShutdown(void);
void UnlocksInit(void);
void ParseOptions(const char* cmdline);
BOOL OptDirectToTrack(void);
BOOL OptPaTest(void);
BOOL OptModelTest(void);
BOOL OptGxTest(void);
void RaceShutdown(void);
void RaceInit(void);
void LoadTimerShutdown(void);
void LoadTimerProgress(void);
void LoadTimerBegin(const char* name, int, int, f32 duration);
void LoadTimerInit(void);

extern "C" {
int strcasecmp(const char* a, const char* b);

void DebugPrint(const char* fmt, ...);  // debug print

void GetCurrentDate(void* time);
void SeedRandomGenerator(int id, u32 seed_hi, u32 seed_lo);
int RandomInt(int id, int range);
int PlayMovieFile(const char* movie);

const char* GetLanguageResName(void);
void QueueResourceSet(const char* res);
void ReleaseResourceSet(const char* res);
void WaitForResourceSet(const char* res);

void GetMilliseconds(void);
void LoadOptionsFile(void);
void InitVideo(int);
void KeepSystemAlive(void);
void InitializeSoundManager(void);
void InitializeUIDrawingContext(void);
void InitializeLanguageSettings(void);
void InstallMemCardDialogs(void);
void fn_802E712C(void);
void LoadEscapeSequenceData(void);
void InitializeLeagueData(void);
void LoadDebugGeometry(void);
void ZoneInit(void);
void RegisterCareerCallbacks(void);
void RegisterTrackMusicSaveData(void);
void fn_801AED54(void);
void fn_802789A8(void);
void RoadSoundInit(void);
void UIBegin(void);
void fn_802E986C(void (*)(int));
void fn_802E9870(void (*)(struct CardTask*));
void fn_802E9874(void (*)(void));
void fn_802E9878(void (*)(void));
void fn_802E987C(void (*)(void));
void fn_802E9880(void (*)(void));
void fn_802E9884(void (*)(void));
void fn_802E9888(void (*)(void));
void ShowMemCardStatus(int status);
struct CardTask;
void InitializeSaveMenu(CardTask* task);
void ShowFormatMemCardDialog(void);
void ShowSaveToCardPrompt(void);
void ShowOverwriteSaveDialog(void);
void ShowOutOfRoomDialog(void);
void ShowMemoryCardNotFoundDialog(void);
void ShowSettingsCorruptDialog(void);
void fn_802789AC(void);
void ClearKeyQueue(void);

void StopMusicTrack(void);
void UIEnd(void);
void RoadSoundShutdown(void);
void fn_802789B0(void);
void HandleAppShutdown(void);
void ZoneShutdown(void);
void FreeDebugGeometry(void);
void FreeLeagues(void);
void FreeEscSequences(void);
void ResetLanguageData(void);
void RemoveMemCardDialogs(void);
void CleanupUIResources(void);
void ShutdownSound(void);
void ShutdownVideo(void);
void CheckForLeakedCallbacks(void);
void fn_8000D878(void);


void fn_80265D48(void);
void fn_80129BD4(void);
void fn_801E78A0(void);
void RunModelTextureViewer(void);
void RunFrontEnd(void);
void CleanUpResources(void);
void fn_80265D4C(void);

void ClearRaceAbortRequest(void);
void ResetAllControls(void);
void InitDrivingOptions(void);
void PlayMusicTrack(void);
void GameDoEve(int eve, int track);
}

int GetNumTracks(void);

extern u32 gGameFlags;
extern u8 gInterludeOption;

struct GameTime {
    u32 unk0;
    u16 a;  // offset 0x4
    u16 b;  // offset 0x6
    u16 c;  // offset 0x8
    u16 d;  // offset 0xA
    u8 unkC[0xC];
};

int gInitialVideoMode = 2;
const char* gLanguageResPlaceholder = "winky";
char gDirectToTrackName[0x20];

// Plays the logos, then one of the attract movies picked from the clock.
void PlayAttractMovie(void) {
    const char* movies[10] = {
        "backsiz.pss", "boatsiz.pss", "bussiz.pss",   "campsiz.pss", "chainsiz.pss",
        "compsiz.pss", "derbbasz.pss", "derbstsz.pss", "flagsiz.pss", "soccsiz.pss",
    };
    GameTime t;

    GetCurrentDate(&t);
    SeedRandomGenerator(6, (t.c << 8) & (t.d ^ t.b * 3600), (t.d << 8) & (t.c * 60 ^ t.a * 43200));
    int idx = RandomInt(6, 10);
    if (PlayMovieFile("logos.pss")) {
        PlayMovieFile(movies[idx]);
    }
}

const char* ResolveResName(const char* name) {
    if (name == gLanguageResPlaceholder) {
        return GetLanguageResName();
    }
    return name;
}

const char* gAppResources[] = {
    "genesis.res", gLanguageResPlaceholder, "common.res", "race.res", "uibig.res",
    "ghostcar.res", "hobbyset.res", "part.res", "mcbanner.res", NULL,
};

void LoadResidentRes(void) {
    for (const char** p = gAppResources; *p != NULL; p++) {
        QueueResourceSet(ResolveResName(*p));
    }
}

void FreeResidentRes(void) {
    for (const char** p = gAppResources; *p != NULL; p++) {
        ReleaseResourceSet(ResolveResName(*p));
    }
}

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
    fn_801AED54();
    RepInit();
    UnlocksInit();
    fn_802789A8();
    RoadSoundInit();
    KeepSystemAlive();
    LoadingInitHook();
    UIBegin();
    fn_802E986C(ShowMemCardStatus);
    fn_802E9870(InitializeSaveMenu);
    fn_802E9874(ShowFormatMemCardDialog);
    fn_802E9878(ShowSaveToCardPrompt);
    fn_802E987C(ShowOverwriteSaveDialog);
    fn_802E9884(ShowOutOfRoomDialog);
    fn_802E9880(ShowMemoryCardNotFoundDialog);
    fn_802E9888(ShowSettingsCorruptDialog);
    fn_802789AC();
    KeepSystemAlive();
    ClearKeyQueue();
    PlayAttractMovie();
}

void AppShutdown(void) {
    StopMusicTrack();
    fn_802E9880(NULL);
    fn_802E9884(NULL);
    fn_802E9878(NULL);
    fn_802E9874(NULL);
    fn_802E986C(NULL);
    UIEnd();
    LoadingShutdownHook();
    RoadSoundShutdown();
    fn_802789B0();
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

void AppMain(void) {
    fn_80265D48();
    fn_80129BD4();
    AppInit();
    DebugPrint("AppMain is 0x%x", AppMain);
    if (OptGxTest()) {
        fn_801E78A0();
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
    fn_80265D4C();
}

// Name of the contest/eve/track to jump straight into ("$name"/"@name" picks a contest).
void SetDirectToTrackName(const char* name) {
    SafeStrCopy(gDirectToTrackName, name, sizeof(gDirectToTrackName));
}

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

const char* ValueNode::GetString(const char* key, const char* def) {
    if (Has(key)) {
        return GetValue(key);
    }
    return def;
}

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
    direct_to_track("DirectToTrack");  // the default eve's name (retail data), not this function's
}

void PlayEves(void) {
    char name[0x40];

    for (int i = 0;; i++) {
        sprintf(name, "PA_Eve%d", i);
        if (!direct_to_track(name)) {
            break;
        }
    }
}
