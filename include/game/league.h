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

extern "C" League* GetLeague(s32 i);  // league i

// league.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

int LeagueGetPlayerCount(void);
s32 GetPlayerController(int player);
int FindDriverIndex(int driver);
void LeagueSetPlayerCount(int n);

s32 GetLeagueIndex(void);
void SetPlayerController(int player, int driver);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void LeagueClearPlayer(int player);
void AssignPlayerDriver(s32 player, int driver);
void FreeLeagues(void);
void InitializeLeagueData(void);
void ResetPlayerPads(void);
#ifdef __cplusplus
}
#endif

#endif
