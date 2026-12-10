// AI leagues (0x80137950-0x80137D58): the four AI driver leagues (Dirt, Modified, Truck, Cup), each
// loading "<name>.val" for its car width/length, the current league selection, and the player-to-driver
// table. Names are guesses.
// Talks to: driver; used by aiwidth and the AI.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
char* strcpy(char* d, const char* s);
int strcasecmp(const char* a, const char* b);
void* memset(void* p, int c, size_t n);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
}

void* operator new(size_t size, const char* tag);

int GetNumPlayers(void);
void SetNumPlayers(int n);
void SetPlayerDriver(s32 player, int driver);
void ClearPlayer(int player);

#include "game/league.h"

u8 gLeaguesInitialized;
s32 gCurrentLeagueIndex = -1;
League* gLeagues[4];
s32 gPlayerControllers[4];

extern "C" {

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

League* GetActiveLeague(void) {
    if (gCurrentLeagueIndex == -1) {
        GamePanic("AIDriver: league not set!");
    }
    return gLeagues[gCurrentLeagueIndex];
}

void LoadCarDimensions(void) {
    char buf[0x100];
    League* l = GetActiveLeague();
    sprintf(buf, "%s.val", l->name);
    ValueTable* t = LoadValueTable(buf);
    int i = 0;
    for (;;) {
        ValueNode* n = t->GetChild(i++);
        if (!n) {
            break;
        }
        if (!strcasecmp(n->GetName(), "Info")) {
            l->carWid = n->GetFloat("car_wid");
            l->carLen = n->GetFloat("car_len");
        }
    }
    FreeValueTable(t);
}

void SetCurrentLeagueIndex(s32 i) { gCurrentLeagueIndex = i; }

void ResetLeagueIndex(void) { gCurrentLeagueIndex = -1; }

void InitializeLeagueData(void) {
    gLeaguesInitialized = 1;
    gCurrentLeagueIndex = -1;
    for (int i = 0; i < 4; i++) {
        gLeagues[i] = (League*)operator new(sizeof(League), "league");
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

void FreeLeagues(void) {
    for (int i = 0; i < 4; i++) {
        delete gLeagues[i];
        gLeagues[i] = 0;
    }
    gLeaguesInitialized = 0;
}

s32 GetLeagueIndex(void) { return gCurrentLeagueIndex; }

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

void ResetPlayerPads(void) {
    for (int i = 0; i < 4; i++) {
        SetPlayerController(i, i);
    }
}

}  // extern "C"
