// League settings give computer drivers a common truck size for judging space. This file also
// keeps track of which Wii Remote goes with each player and passes player changes to the driver list.
// Startup reads dimensions for Dirt, Modified, Truck and Cup. Dirt stays selected for play.
// The computer uses Dirt's width of 2.55 metres and length of 6.2 metres regardless of truck choice.
// At startup no player has a Remote assigned. Before the main menu, resetting controls pairs each
// player with the same numbered Wii Remote. Later assignments ignore the supplied Remote number
// and store the player number as the Remote number, even during Versus setup.
// A search by Remote stops at the current number of players. Clearing a player resets
// the driver's details but leaves that count and the Remote assignment alone.
// Talks to: app, eve, driver, aicar, aiwidth, placecar, controls, gamedo, physdriver, replay.
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/driver.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"




#include "game/league.h"

u8 gLeaguesInitialized;
s32 gCurrentLeagueIndex = -1;
League* gLeagues[4];
s32 gPlayerControllers[4];

// Name of league 0 to 3: Dirt, Modified, Truck, Cup; any other number is a fatal error.
const char* GetLeagueName(int i) {
    switch (i) {
    case 3:
        return "Cup";
    case 1:
        return "Modified";
    case 2:
        return "Truck";
    case 0:
        return "Dirt";
    default:
        GamePanic("driver: bad league %d", i);
        return 0;
    }
}

// The current league; a fatal error when none is set.
League* GetActiveLeague(void) {
    if (gCurrentLeagueIndex == -1) {
        GamePanic("AIDriver: league not set!");
    }
    return gLeagues[gCurrentLeagueIndex];
}

// Loads "<league name>.val" and reads car_wid and car_len from its "Info" node into the active league.
void LoadCarDimensions(void) {
    char buf[0x100];
    League* l = GetActiveLeague();
    sprintf(buf, "%s.val", l->name);
    ValueTable* table = LoadValueTable(buf);
    int i = 0;
    for (;;) {
        ValueNode* node = table->GetChild(i++);
        if (!node) {
            break;
        }
        if (!strcasecmp(node->GetName(), "Info")) {
            l->carWid = node->GetFloat("car_wid");
            l->carLen = node->GetFloat("car_len");
        }
    }
    FreeValueTable(table);
}

// Select the league by number. Startup selects each league in turn and leaves Dirt selected.
void SetCurrentLeagueIndex(s32 i) { gCurrentLeagueIndex = i; }

// Restores the unset index -1 after each league's dimensions load. GetActiveLeague panics on that value.
void ResetLeagueIndex(void) { gCurrentLeagueIndex = -1; }

// Read the truck sizes for all four leagues and select Dirt. Mark every player as having no
// Wii Remote yet by using 4, one past the last Remote number.
void InitializeLeagueData(void) {
    gLeaguesInitialized = 1;
    gCurrentLeagueIndex = -1;
    for (int i = 0; i < 4; i++) {
        gLeagues[i] = new ("league") League;
        memset(gLeagues[i], 0, sizeof(League));
        strcpy(gLeagues[i]->name, GetLeagueName(i));
        SetCurrentLeagueIndex(i);
        GetActiveLeague();
        for (int j = 0; j < 4; j++) {
            gPlayerControllers[j] = 4;
        }
        LoadCarDimensions();
        ResetLeagueIndex();
    }
    SetCurrentLeagueIndex(0);
}

// AppShutdown deletes and clears all four league slots and resets the initialization flag.
void FreeLeagues(void) {
    for (int i = 0; i < 4; i++) {
        delete gLeagues[i];
        gLeagues[i] = 0;
    }
    gLeaguesInitialized = 0;
}

// Returns the index left at zero by setup. The bonus calculation forwards it to a stub that returns zero.
s32 GetLeagueIndex(void) { return gCurrentLeagueIndex; }

// League i, or the current league when i is -1.
League* GetLeague(s32 i) {
    if (i == -1) {
        i = gCurrentLeagueIndex;
    }
    return gLeagues[i];
}

// Reads the driver system's player count, separate from the number of cars in a race.
int LeagueGetPlayerCount(void) { return GetNumPlayers(); }

// Replaces the driver system's player count without initializing slots or checking the range.
void LeagueSetPlayerCount(int n) { SetNumPlayers(n); }

// Unused: would assign a driver to a player. The game would supply the driver's ID first,
// then the player number.
void AssignPlayerDriver(s32 player, int driver) { SetPlayerDriver(player, driver); }

// Resets one driver slot to its numbered player defaults and clears its look validity without changing the count.
void LeagueClearPlayer(int player) { ClearPlayer(player); }

// Pair the player with the Wii Remote of the same number, ignoring the requested Remote number.
void SetPlayerController(int player, int driver) { gPlayerControllers[driver] = driver; }

// Return the first current player assigned to this Wii Remote, or -1 if no player matches.
int FindDriverIndex(int driver) {
    int n = GetNumPlayers();
    for (int i = 0; i < n; i++) {
        if (driver == gPlayerControllers[i]) {
            return i;
        }
    }
    return -1;
}

// Return the player's Wii Remote number. The game numbers the four Remotes from 0 to 3.
// Until a Remote is assigned, the result is 4.
s32 GetPlayerController(int player) { return gPlayerControllers[player]; }

// Sets each of the 4 controller entries to its own index.
void ResetPlayerPads(void) {
    for (int i = 0; i < 4; i++) {
        SetPlayerController(i, i);
    }
}
