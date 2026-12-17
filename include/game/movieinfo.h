#ifndef GAME_MOVIEINFO_H
#define GAME_MOVIEINFO_H

// movieinfo.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/bink.h"
#include "game/common.h"

struct MovieInfo {
    char name[0x40];  // offset 0x0
    BinkMovie* handle;       // offset 0x40
};

extern "C" {
int PopSingleMovie(void);
void ReplaceWithSingleMovie(void);
int HasPushedMovie(void);
int PushMovie(const char* name);
int PopMovie(void);
MovieInfo* OpenMoviePlayInfo(const char* name, int flag);
int MovieInfoMatchesName(const char* want, const char* name);
void UpdateMovie(MovieInfo* movie);
void FreeMovieInfo(MovieInfo* movie);
void RenderMovieInfo(MovieInfo* movie, f32 x, f32 y, f32 w, f32 h);
int IsMoviePlaybackFinished(MovieInfo* movie);
}

#endif
