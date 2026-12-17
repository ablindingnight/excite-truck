#ifndef GAME_LEAGUE_H
#define GAME_LEAGUE_H

#include "game/common.h"

// A league entry (league.cpp allocates four, tag "league"): the car size its races use and its name. Shared by league,
// eve, aiwidth and placecar, which each had their own view. Field names are guesses.
struct League {
    f32 carWid;     // offset 0x0
    f32 carLen;     // offset 0x4
    char name[32];  // offset 0x8
};

// league.cpp's functions, as it defines them.

extern "C" {
void InitializeLeagueData(void);
void FreeLeagues(void);
s32 GetLeagueIndex(void);
League* GetLeague(s32 i);  // league i
int LeagueGetPlayerCount(void);
void LeagueSetPlayerCount(int n);
void AssignPlayerDriver(s32 player, int driver);
void LeagueClearPlayer(int player);
void SetPlayerController(int player, int driver);
int FindDriverIndex(int driver);
s32 GetPlayerController(int player);
void ResetPlayerPads(void);
}

#endif
