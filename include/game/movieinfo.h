#ifndef GAME_MOVIEINFO_H
#define GAME_MOVIEINFO_H

// Menu screens share the current background movie. Without a shared movie, each screen can open its own.
#include "game/bink.h"
#include "game/common.h"

struct MovieInfo {
    // Requested base name used for matching. A failed Bink open still returns a wrapper, bypassing the fallback.
    char name[0x40];  // offset 0x0
    // Opened Bink movie. Pop unloads the top movie and FreeMovieInfo skips unloading while the stack is in use.
    BinkMovie* handle;       // offset 0x40
};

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

#endif
