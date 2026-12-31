#ifndef GAME_LEAGUE_H
#define GAME_LEAGUE_H
// League records and the functions in league.cpp that set up and look up leagues
// and match players to drivers and controllers.

#include "game/common.h"

// A league entry (league.cpp allocates four, tag "league"): the car size its races use and its name.
struct League {
    // Dirt sets width to 2.55. AI halves the remaining lane width, then takes off one foot plus two more unless calm.
    f32 carWid;     // offset 0x0
    // League car_len used for AI and spacing. GetAiCarHalfLength adds one foot to half this length.
    f32 carLen;     // offset 0x4
    // Base name for the league's .val file and one of the four names used to parse the track's league setting.
    char name[32];  // offset 0x8
};

// league.cpp's functions, as it defines them.

void InitializeLeagueData(void);
void FreeLeagues(void);
s32 GetLeagueIndex(void);
League* GetLeague(s32 i);  // league i, or the current league when i is -1
int LeagueGetPlayerCount(void);
void LeagueSetPlayerCount(int n);
void AssignPlayerDriver(s32 player, int driver);
void LeagueClearPlayer(int player);
void SetPlayerController(int player, int driver);
int FindDriverIndex(int driver);
s32 GetPlayerController(int player);
void ResetPlayerPads(void);

#endif
