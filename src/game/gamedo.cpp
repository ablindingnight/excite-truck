// Single events (0x8023B764-0x8023C2B4): sets up and runs one event, head-to-head sessions and
// direct-to-track starts from the command line. Names are guesses apart from the messages.
// SetupGameDo, RunSinglePlayerEvent and ReturnFromRace: the loading screen, RaceSetup, the driver and
// vehicle map, PreloadRace, RunRace and unload. Also mirror mode ("Enabling Mirror Mode!!").
// Talks to: raceload, gameloop, davmap, eve, driver, ident, eventpath.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/gamedb.h"

extern "C" {
int atoi(const char* s);
int GetHeapUsedBytes(int heap);
int fn_80265D58(void);
}

#include "game/raceresultentry.h"

// The setup gamedo runs an event with: the race setup, then its driver/vehicle map. Name unproven.
struct GameDoSetup : RaceSetup {
    DAVMap dav;  // offset 0x3F8
};

#include "game/gamelistener.h"

// Keeps the result of one race.
class ResultListener : public GameListener {
public:
    virtual void Begin(void) {}
    virtual void End(RaceStandings* r) { result = *r; }
    virtual void Finish(void) {}
    virtual ~ResultListener(void) {}

    RaceStandings result;  // offset 0x4
};

#include "game/sessionscreen.h"

#include "game/heapmark.h"
#include "game/evemode.h"

BOOL OptDirectToTrack(void);
void BuildDAVMap(DAVMap* out, s32 track);
void BuildReversedMap(DAVMap* out, s32 event, const DAVMap* src);
void SetNumPlayers(int n);
void ClearPlayer(int slot);
void SetPlayer(int slot, s32 id, s32 vehicle, u32 color);
void SetPlayerName(const char* name, int slot);
void AchievementsClearSession(void);
int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int slot);
void UnloadEves(void);
void LoadModeEves(int mode);
void LoadArcadeEves(void);
const char* GetEventTypeDisplayName(u32 type);

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int GetDifficultyBool(const char* key, int track, int eve);
int IsWidescreen(void);
void StartGxBlink(int x, int y, int w, int h);
void SetUIActive(int a);
void ShowKioskLoadScreen(int track, int eve, int difficulty);
void StopMusicTrack(void);
void UnloadAllSlotPaths(void);
void UIEnd(void);
void fn_800126B4(RaceSetup* rs, DAVMap* dav, int a, int b);
void fn_800126C0(RaceSetup* rs, DAVMap* dav);
void FinishLoadingScreen(void);
void UIBegin(void);
void LoadAllSlotPaths(void);
void PlayMusicTrack(void);
int HasPushedMovie(void);
void PopSingleMovie(void);
void ReplaceWithSingleMovie(void);
int fn_80204024(void);
void ReloadTocLibrary(void);
void SetInputChannel(int a);
int GetRollCallPlayerCount(void);
void ResetRollCall(void);
void GetRollCallPlayer(int i, s32* vehicle, u32* color, int* pad);
void SetPlayerController(int pad, int slot);
int MenuDoRollCall(int a);
int ProcessMultiplayerEventChoice(int* track, int* eve, int* difficulty);
int fn_8024A4C4(int* track, int* eve, int* difficulty);
SessionScreen* FilterAvailableCars(int a);
int SelectVehicleAndColor(s32* vehicle, u32* color, int a, SessionScreen* screen, int b);
void LeagueSetPlayerCount(int n);
int GetLastKeyChannel(void);
void LeagueClearPlayer(int slot);
int LeagueGetPlayerCount(void);
void AssignPlayerDriver(s32 id, int slot);
void fn_8023B5E0(void);
void SetEventRefFromId(s32* event, s32 index);
extern u8 gUseSoloRace;
}

// gameloop.cpp / raceload.cpp (C++ linkage)
void PreloadRace(RaceSetup* rs, DAVMap* dav);
void UnloadRace(RaceSetup* rs);
void RunRace(RaceSetup* rs, GameListener* listener);
void RunSoloRace(RaceSetup* rs);

static inline int Abs(int v) {
    return v < 0 ? -v : v;
}

int gDirectToTrackPlayers = 1;  // players for direct-to-track starts

extern "C" {

int GetMirrorModeSetting(int track, int eve) { return GetDifficultyBool("mirror_mode", track, eve); }

void StartLoadingBlink(void) {
    int left = 297;
    int right = 397;
    if (!IsWidescreen()) {
        left = 310;
        right = 444;
    }
    StartGxBlink(left * 640 / 512, 392, (right - left) * 640 / 512, 31);
}

void SetRaceTrackFromEvent(RaceSetup* rs, int track, int eve);

void SetupGameDo(GameDoSetup* rs, int track, int eve, int difficulty) {
    SetUIActive(0);
    ShowKioskLoadScreen(track, eve, difficulty);
    StartLoadingBlink();
    StopMusicTrack();
    UnloadAllSlotPaths();
    UIEnd();
    SetRaceTrackFromEvent(rs, track, eve);
    BuildDAVMap(&rs->dav, track);
    fn_800126B4(rs, &rs->dav, 0, 1);
    DAVMap rev;
    BuildReversedMap(&rev, rs->opts.event, &rs->dav);
    PreloadRace(rs, &rev);
}

void ReturnFromRace(GameDoSetup* rs) {
    UnloadRace(rs);
    fn_800126C0(rs, &rs->dav);
    FinishLoadingScreen();
    StartLoadingBlink();
    UIBegin();
    if (!OptDirectToTrack()) {
        LoadAllSlotPaths();
    }
    PlayMusicTrack();
}

void RunRaceOrSolo(GameDoSetup* rs, RaceStandings* out, int skip) {
    if (!skip) {
        ResultListener listener;
        RunRace(rs, &listener);
        if (out) {
            *out = listener.result;
        }
    } else {
        RunSoloRace(rs);
    }
}

void RunSinglePlayerEvent(int track, int eve, RaceStandings* out, int difficulty, int skip) {
    int paused = HasPushedMovie();
    if (paused) {
        PopSingleMovie();
    }
    do {
        HeapMark mark("msingle:do_event()");
        if (fn_80204024()) {
            ReloadTocLibrary();
        }
        GameDoSetup rs;
        SetupGameDo(&rs, track, eve, difficulty);
        rs.opts.level = 0;
        rs.opts.difficulty = difficulty;
        if (GetMirrorModeSetting(difficulty, rs.opts.event)) {
            DebugPrint("Enabling Mirror Mode!!");
            rs.opts.flags |= 2;
        }
        RunRaceOrSolo(&rs, out, skip);
        ReturnFromRace(&rs);
    } while (fn_80204024());
    SetInputChannel(0);
    if (paused) {
        ReplaceWithSingleMovie();
    }
}

void InitializePlayers(void) {
    int n = GetRollCallPlayerCount();
    SetNumPlayers(n);
    for (int i = 0; i < n; i++) {
        s32 id = GetDriver(i)->id;
        s32 vehicle;
        int pad;
        u32 color;
        GetRollCallPlayer(i, &vehicle, &color, &pad);
        SetPlayerController(pad, i);
        ClearPlayer(i);
        SetPlayer(i, id, vehicle, color);
    }
}

void RunMultiplayerEvents(void) {
    int track = 0;
    int eve = 0;
    int difficulty = 0;
    while (ProcessMultiplayerEventChoice(&track, &eve, &difficulty)) {
        ResetRollCall();
        if (MenuDoRollCall(1) != 1) {
            InitializePlayers();
            RunSinglePlayerEvent(track, eve, NULL, difficulty, 0);
            AchievementsClearSession();
        }
    }
}

int ChooseRaceVehicle(s32* id, s32* vehicle, u32* color, int unused) {
    SessionScreen* screen = FilterAvailableCars(1);
    int r = SelectVehicleAndColor(vehicle, color, 0, screen, 0);
    delete screen;
    return r;
}

void RunPlayerRace(void) {
    LeagueSetPlayerCount(1);
    SetPlayerController(GetLastKeyChannel(), 0);
    s32 id = GetDriver(0)->id;
    s32 vehicle = GetVehicle(GetDriver(0)->vehicle)->id;
    u32 color = GetDriver(0)->color;
    int track = 0;
    int eve = 0;
    int difficulty = 0;
    while (fn_8024A4C4(&track, &eve, &difficulty)) {
        if (ChooseRaceVehicle(&id, &vehicle, &color, 0)) {
            u8 skip = gUseSoloRace;
            SetPlayerName(IdentGetSlotName(IdentGetCurrentSlot()), 0);
            SetPlayer(0, id, vehicle, color);
            RaceStandings result;
            RunSinglePlayerEvent(track, eve, &result, difficulty, skip);
            LeagueClearPlayer(0);
        }
    }
}

void ResetLeaguePlayers(void) {
    for (int i = 0; i < LeagueGetPlayerCount(); i++) {
        LeagueClearPlayer(i);
    }
    LeagueSetPlayerCount(1);
}

void LoadRaceModeEves(const char* name, int headToHead) {
    UnloadEves();
    LoadModeEves(kEveCareer);
    ResetRollCall();
    if (headToHead) {
        RunMultiplayerEvents();
    } else {
        while (MenuDoRollCall(headToHead) != 1) {
            InitializePlayers();
            fn_8023B5E0();
        }
    }
    ResetLeaguePlayers();
    UnloadEves();
    LoadArcadeEves();
}

void StartHeadToHeadMode(void) { LoadRaceModeEves("GameDoHeadToHead", 1); }

void fn_8023BEB8(int track, int eve, RaceStandings* out) { RunSinglePlayerEvent(track, eve, out, 0, 0); }

void RunEventByIndex(int index, RaceStandings* out) {
    s32 track = GetEvent(index)->track;
    int eve = -1;
    int i = GetTrack(track)->events;
    while (i-- > 0) {
        if (index == FindTrackEvent(track, i)->id) {
            eve = i;
        }
    }
    fn_8023BEB8(track, eve, out);
}

struct EventStart {
    int track;
    int eve;
    int difficulty;
    RaceStandings* out;
};

void RunEventStart(EventStart* s) { RunSinglePlayerEvent(s->track, s->eve, s->out, s->difficulty, 0); }

void ValidatePlayerCount(const char* arg) {
    int n = atoi(arg);
    gDirectToTrackPlayers = n;
    if (n == 0 || __abs(n) > 4) {
        GamePanic("Can't set %d players.  That's crazy.", n);
    }
}

void GameDoEve(int track, int eve) {
    TrackInfo* t = GetTrack(track);
    EventInfo* e = FindTrackEvent(track, eve);
    DebugPrint("GameDoEve: eve [%s] contest [%s] at %s", t->title,
                e->node->GetString("name", GetEventTypeDisplayName(e->type)), t->name);
    int n = Abs(gDirectToTrackPlayers);
    LeagueSetPlayerCount(n);
    for (int i = 0; i < n; i++) {
        if (gDirectToTrackPlayers >= 0) {
            SetPlayerController(GetLastKeyChannel(), i);
        } else {
            SetPlayerController(i, i);
        }
        AssignPlayerDriver(GetDriver(i)->id, i);
    }
    fn_8023BEB8(track, eve, NULL);
    for (int i = 0; i < n; i++) {
        LeagueClearPlayer(i);
    }
}

void SetRaceTrackFromEvent(RaceSetup* rs, int track, int eve) {
    TrackInfo* t = GetTrack(track);
    EventInfo* e = FindTrackEvent(track, eve);
    if (e->node->Has("track")) {
        SafeStrCopy(rs->track, e->node->GetValue("track"), sizeof(rs->track));
    } else {
        SafeStrCopy(rs->track, t->name, sizeof(rs->track));
    }
    SetEventRefFromId(&rs->opts.event, e->id);
}

}  // extern "C"
