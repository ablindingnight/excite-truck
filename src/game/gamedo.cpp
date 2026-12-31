// Single events: sets up and runs one event, head-to-head sessions and
// direct-to-track starts from the command line.
// SetupGameDo, RunSinglePlayerEvent and ReturnFromRace: the loading screen, RaceSetup, the driver and
// vehicle map, PreloadRace, RunRace and unload. Also mirror mode ("Enabling Mirror Mode!!").
// Talks to: raceload, gameloop, davmap, eve, driver, ident, eventpath.
#include "game/terrpick.h"
#include "game/difficulty.h"
#include "game/gameloop.h"
#include "game/multievt.h"
#include <stdlib.h>
#include "game/common.h"
#include "game/raceload.h"
#include "game/loadscrn.h"
#include "game/mroll.h"
#include "game/achieve.h"
#include "game/eventpath.h"
#include "game/eve.h"
#include "game/league.h"
#include "game/race.h"
#include "game/driver.h"
#include "game/ident.h"
#include "game/musicplr.h"
#include "game/joy.h"
#include "game/keybd.h"
#include "game/cmdline.h"
#include "game/mem.h"
#include "game/movieinfo.h"
#include "game/homebtn.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include "game/gx.h"
#include "game/uiapi.h"
#include "game/res.h"
#include "game/heapmark.h"
#include "game/gamedo.h"

#include "game/raceresultentry.h"

// The setup gamedo runs an event with: the race setup, then its driver/vehicle map.
struct GameDoSetup : RaceSetup {
    DAVMap dav;  // offset 0x3F8
};

#include "game/gamelistener.h"

// Keeps the result of one race.
class ResultListener : public GameListener {
public:
    // Empty start callback called once before the retry and restart loops. End copies the standings after each attempt.
    virtual void Begin(void) {}
    // Copies the latest attempt's standings into the listener, replacing any result from a previous try.
    virtual void End(RaceStandings* r) { result = *r; }
    // Empty final callback after retries and restarts. Preserves the last standings for the caller.
    virtual void Finish(void) {}
    // Ends the local race listener's lifetime without extra cleanup, even when no output was requested.
    virtual ~ResultListener(void) {}

    RaceStandings result;  // offset 0x4
};

#include "game/sessionscreen.h"

#include "game/heapmark.h"
#include "game/evemode.h"
#include "game/stub10.h"


void BeginRaceCarStates(RaceSetup* rs, DAVMap* dav, int a, int b);
void EndRaceCarStates(RaceSetup* rs, DAVMap* dav);

// gameloop.cpp / raceload.cpp (C++ linkage)


int gDirectToTrackPlayers = 1;  // players for direct-to-track starts

// Reads the mirror_mode setting for a difficulty level and event (the parameters are named track and eve).
int GetMirrorModeSetting(int track, int eve) { return GetDifficultyBool("mirror_mode", track, eve); }

// Starts a blink (StartGxBlink) over a region of the loading screen; the 4:3 and widescreen positions differ.
void StartLoadingBlink(void) {
    int left = 297;
    int right = 397;
    if (!IsWidescreen()) {
        left = 310;
        right = 444;
    }
    StartGxBlink(left * 640 / 512, 392, (right - left) * 640 / 512, 31);
}

void SetRaceTrackFromEvent(RaceSetup* setup, int track, int eve);

// Shows the loading screen, unloads the menus, picks the track, builds the DAV map and a reversed copy, and
// preloads the race with the reversed copy.
void SetupGameDo(GameDoSetup* setup, int track, int eve, int difficulty) {
    SetUIActive(0);
    ShowKioskLoadScreen(track, eve, difficulty);
    StartLoadingBlink();
    StopMusicTrack();
    UnloadAllSlotPaths();
    UIEnd();
    SetRaceTrackFromEvent(setup, track, eve);
    setup->dav.Build(track);
    BeginRaceCarStates(setup, &setup->dav, 0, 1);
    DAVMap rev;
    BuildReversedMap(&rev, setup->opts.event, &setup->dav);
    PreloadRace(setup, &rev);
}

// Unloads the race, ends the car states and brings the menus back.
void ReturnFromRace(GameDoSetup* setup) {
    UnloadRace(setup);
    EndRaceCarStates(setup, &setup->dav);
    FinishLoadingScreen();
    StartLoadingBlink();
    UIBegin();
    if (!OptDirectToTrack()) {
        LoadAllSlotPaths();
    }
    PlayMusicTrack();
}

// Runs the race and copies the standings to out; with skip set it runs RunSoloRace instead and leaves out alone.
void RunRaceOrSolo(GameDoSetup* setup, RaceStandings* out, int skip) {
    if (!skip) {
        ResultListener listener;
        RunRace(setup, &listener);
        if (out) {
            *out = listener.result;
        }
    } else {
        RunSoloRace(setup);
    }
}

// Sets up, runs and unloads one event; repeats while terrain edit mode is on. Mirror mode (flag 2)
// is set when the settings ask for it.
void RunSinglePlayerEvent(int track, int eve, RaceStandings* out, int difficulty, int skip) {
    int paused = HasPushedMovie();
    if (paused) {
        PopSingleMovie();
    }
    do {
        HeapMark mark("msingle:do_event()");
        if (IsTerrainEditMode()) {
            ReloadTocLibrary();
        }
        GameDoSetup setup;
        SetupGameDo(&setup, track, eve, difficulty);
        setup.opts.level = 0;
        setup.opts.difficulty = difficulty;
        if (GetMirrorModeSetting(difficulty, setup.opts.event)) {
            DebugPrint("Enabling Mirror Mode!!");
            setup.opts.flags |= 2;
        }
        RunRaceOrSolo(&setup, out, skip);
        ReturnFromRace(&setup);
    } while (IsTerrainEditMode());
    SetInputChannel(0);
    if (paused) {
        ReplaceWithSingleMovie();
    }
}

// Gives each roll call player a driver, pad, vehicle and color.
void InitializePlayers(void) {
    int n = GetRollCallPlayerCount();
    SetNumPlayers(n);
    for (int i = 0; i < n; i++) {
        s32 id = GetDriver(i)->id;
        u32 vehicle;
        s32 pad;
        u32 color;
        GetRollCallPlayer(i, &vehicle, &color, &pad);
        SetPlayerController(pad, i);
        ClearPlayer(i);
        SetPlayer(i, id, vehicle, color);
    }
}

// Loops: choose an event, roll call, race it; ends when no event is chosen.
void RunMultiplayerEvents(void) {
    s32 track = 0;
    s32 eve = 0;
    s32 difficulty = 0;
    while (ProcessMultiplayerEventChoice(&track, &eve, &difficulty)) {
        ResetRollCall();
        if (MenuDoRollCall(1) != 1) {
            InitializePlayers();
            RunSinglePlayerEvent(track, eve, NULL, difficulty, 0);
            AchievementsClearSession();
        }
    }
}

// Passes the filtered screen to SelectVehicleAndColor, deletes the screen and returns the dialog result.
int ChooseRaceVehicle(s32* id, s32* vehicle, u32* color, int unused) {
    SessionScreen* screen = FilterAvailableCars(1);
    int dialog_result = SelectVehicleAndColor(vehicle, color, 0, screen, 0);
    delete screen;
    return dialog_result;
}

// Single race loop: choose an event and a vehicle, then race.
void RunPlayerRace(void) {
    LeagueSetPlayerCount(1);
    SetPlayerController(GetLastKeyChannel(), 0);
    s32 id = GetDriver(0)->id;
    s32 vehicle = GetVehicle(GetDriver(0)->vehicle)->id;
    u32 color = GetDriver(0)->color;
    s32 track = 0;
    s32 eve = 0;
    s32 difficulty = 0;
    while (ChooseSingleRaceEvent(&track, &eve, &difficulty)) {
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

// Calls LeagueClearPlayer for each current player, then sets the player count to one.
void ResetLeaguePlayers(void) {
    for (int i = 0; i < LeagueGetPlayerCount(); i++) {
        LeagueClearPlayer(i);
    }
    LeagueSetPlayerCount(1);
}

// Loads the career eves, runs the head-to-head events (RunMultiplayerEvents), then resets the league to one player
// and loads the arcade eves. name is not used; headToHead 0 would repeat the roll call, but no caller passes 0.
void LoadRaceModeEves(const char* name, int headToHead) {
    UnloadEves();
    LoadModeEves(kEveCareer);
    ResetRollCall();
    if (headToHead) {
        RunMultiplayerEvents();
    } else {
        while (MenuDoRollCall(headToHead) != 1) {
            InitializePlayers();
            OnRollCallPlayersInitialized();
        }
    }
    ResetLeaguePlayers();
    UnloadEves();
    LoadArcadeEves();
}

// Starts versus play with career events. Multiplayer handles roll call after event choice, then arcade events reload.
void StartHeadToHeadMode(void) { LoadRaceModeEves("GameDoHeadToHead", 1); }

// Runs the single-player event with difficulty and skip both set to zero.
void RunEventAtDefaultDifficulty(int track, int eve, RaceStandings* out) {
    RunSinglePlayerEvent(track, eve, out, 0, 0);
}

// Runs event index (GetEvent) at difficulty 0 as its track's contest with that id (RunTutorialEvent calls it).
void RunEventByIndex(int index, RaceStandings* out) {
    s32 track = GetEvent(index)->track;
    int eve = -1;
    int i = GetTrack(track)->events;
    while (i-- > 0) {
        if (index == FindTrackEvent(track, i)->id) {
            eve = i;
        }
    }
    RunEventAtDefaultDifficulty(track, eve, out);
}

// Starts a career or challenge event with a results listener at the selected difficulty. Never takes the solo path.
void RunEventStart(CareerRun* s) { RunSinglePlayerEvent(s->track, s->index, s->out, s->difficulty, 0); }

// Reads the player count of a direct-to-track start; 0 or more than 4 (either sign) is a fatal error.
void ValidatePlayerCount(const char* arg) {
    int n = atoi(arg);
    gDirectToTrackPlayers = n;
    if (n == 0 || __abs(n) > 4) {
        GamePanic("Can't set %d players.  That's crazy.", n);
    }
}

// Direct-to-track start of one event. A negative player count gives each player the pad of the same number;
// otherwise they all use the last key channel.
void GameDoEve(int track, int eve) {
    Track* track_info = GetTrack(track);
    EventInfo* event_info = FindTrackEvent(track, eve);
    DebugPrint("GameDoEve: eve [%s] contest [%s] at %s", track_info->title,
                event_info->node->GetString("name", GetEventTypeDisplayName(event_info->type)), track_info->name);
    int n = (gDirectToTrackPlayers < 0 ? -gDirectToTrackPlayers : gDirectToTrackPlayers);
    LeagueSetPlayerCount(n);
    for (int i = 0; i < n; i++) {
        if (gDirectToTrackPlayers >= 0) {
            SetPlayerController(GetLastKeyChannel(), i);
        } else {
            SetPlayerController(i, i);
        }
        AssignPlayerDriver(GetDriver(i)->id, i);
    }
    RunEventAtDefaultDifficulty(track, eve, NULL);
    for (int i = 0; i < n; i++) {
        LeagueClearPlayer(i);
    }
}

// Uses the event's "track" value if it has one, else the track's name.
void SetRaceTrackFromEvent(RaceSetup* setup, int track, int eve) {
    Track* track_info = GetTrack(track);
    EventInfo* event_info = FindTrackEvent(track, eve);
    if (event_info->node->Has("track")) {
        SafeStrCopy(setup->track, event_info->node->GetValue("track"), sizeof(setup->track));
    } else {
        SafeStrCopy(setup->track, track_info->name, sizeof(setup->track));
    }
    SetEventRefFromId(&setup->opts, event_info->id);
}
