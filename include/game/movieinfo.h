#ifndef GAME_MOVIEINFO_H
#define GAME_MOVIEINFO_H

// movieinfo.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/bink.h"
#include "game/common.h"

struct BinkMovie;

struct MovieInfo {
    char name[0x40];  // offset 0x0
    BinkMovie* handle;       // offset 0x40
};

#ifdef __cplusplus
extern "C" {
#endif

int PopSingleMovie(void);


int HasPushedMovie(void);
void ReplaceWithSingleMovie(void);
int PopMovie(void);
int PushMovie(const char* name);
void FreeMovieInfo(MovieInfo* movie);
int IsMoviePlaybackFinished(MovieInfo* movie);
int MovieInfoMatchesName(const char* want, const char* name);
MovieInfo* OpenMoviePlayInfo(const char* name, int flag);
void RenderMovieInfo(MovieInfo* movie, f32 x, f32 y, f32 w, f32 h);
void UpdateMovie(MovieInfo* movie);
#ifdef __cplusplus
}
#endif

#endif
