// AI leagues: the four AI driver leagues (Dirt, Modified, Truck, Cup), each
// loading "<name>.val" for its car width/length, the current league selection, and the player-to-driver
// table.
// Talks to: driver; used by aiwidth and the AI.
// GetLeague(-1) returns the current league. GetPlayerController reads by player.
// SetPlayerController uses driver for both the index and the value.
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

void SetCurrentLeagueIndex(s32 i) { gCurrentLeagueIndex = i; }

void ResetLeagueIndex(void) { gCurrentLeagueIndex = -1; }

// Creates the four leagues, loads each one's car dimensions, sets every player controller entry to 4, and leaves
// league 0 current.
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

s32 GetLeagueIndex(void) { return gCurrentLeagueIndex; }

// League i, or the current league when i is -1.
League* GetLeague(s32 i) {
    if (i == -1) {
        i = gCurrentLeagueIndex;
    }
    return gLeagues[i];
}

int LeagueGetPlayerCount(void) { return GetNumPlayers(); }

void LeagueSetPlayerCount(int n) { SetNumPlayers(n); }

void AssignPlayerDriver(s32 player, int driver) { SetPlayerDriver(player, driver); }

void LeagueClearPlayer(int player) { ClearPlayer(player); }

void SetPlayerController(int player, int driver) { gPlayerControllers[driver] = driver; }

// The index of the first player whose controller entry equals driver; -1 if none does.
int FindDriverIndex(int driver) {
    int n = GetNumPlayers();
    for (int i = 0; i < n; i++) {
        if (driver == gPlayerControllers[i]) {
            return i;
        }
    }
    return -1;
}

s32 GetPlayerController(int player) { return gPlayerControllers[player]; }

// Sets each of the 4 controller entries to its own index.
void ResetPlayerPads(void) {
    for (int i = 0; i < 4; i++) {
        SetPlayerController(i, i);
    }
}
