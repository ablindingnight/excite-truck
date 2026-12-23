// Movie info: a stack of opened movies (the current one on top) with a "missing"
// fallback, plus standalone movie handles. Names are guesses apart from the strings.
// Main type: MoviePlayInfo. Talks to: tevbink (Bink player); used by widgets.cpp's MovieWidget.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/movieinfo.h"
#include "game/moduletag.h"

extern "C" {
  // open movie
                      // close movie

struct BinkMovie;


}



struct MovieStackEntry : MovieInfo {
    MovieStackEntry* next;  // offset 0x44
};

const char* gSingleMovieName = "uisingle";
MovieStackEntry* gMovieStack;

extern "C" {

// Copies src without its extension, at most n characters including the end mark.
void CopyMovieBaseName(char* dst, const char* src, int n) {
    const char* dot = strrchr(src, '.');
    if (dot) {
        int len = dot + 1 - src;
        if (len < n) {
            n = len;
        }
    }
    strncpy(dst, src, n);
    dst[n - 1] = 0;
}

// Clears the movie, stores its base name (up to 0x3F characters) and opens that Bink movie, falling back to the movie
// "missing"; returns whether a movie was opened.
int OpenMovieInfo(MovieInfo* movie, const char* name, int flag) {
    memset(movie, 0, sizeof(MovieInfo));
    CopyMovieBaseName(movie->name, name, 0x40);
    BinkMovie* h = OpenBinkMovie(movie->name, flag);
    if (!h) {
        h = OpenBinkMovie("missing", flag);
    }
    movie->handle = h;
    return h != 0;
}

// Unloads and removes the top pushed movie; returns 0 if there is none.
int PopMovieStack(void) {
    if (gMovieStack) {
        UnloadBinkMovie(gMovieStack->handle);
        MovieStackEntry* next = gMovieStack->next;
        delete gMovieStack;
        gMovieStack = next;
        return 1;
    }
    return 0;
}

// Opens a movie on top of the stack; returns 0 (and drops it) if none could be opened.
int PushMovieInfo(const char* name) {
    MovieStackEntry* m = (MovieStackEntry*)operator new(sizeof(MovieStackEntry), "single_movie_info");
    if (OpenMovieInfo(m, name, 1)) {
        m->next = gMovieStack;
        gMovieStack = m;
        return 1;
    }
    delete m;
    return 0;
}

int PopSingleMovie(void) { return PopMovieStack(); }

void ReplaceWithSingleMovie(void) {
    PopSingleMovie();
    PushMovieInfo(gSingleMovieName);
}

int HasPushedMovie(void) { return gMovieStack != 0; }

int PushMovie(const char* name) { return PushMovieInfo(name); }

int PopMovie(void) { return PopMovieStack(); }

// While a movie is pushed, returns that top movie instead of opening name.
MovieInfo* OpenMoviePlayInfo(const char* name, int flag) {
    if (HasPushedMovie()) {
        return gMovieStack;
    }
    MovieInfo* m = (MovieInfo*)operator new(sizeof(MovieInfo), "MoviePlayInfo");
    if (!OpenMovieInfo(m, name, flag)) {
        delete m;
        m = 0;
    }
    return m;
}

// True while a movie is pushed, else when the base name of name equals want (ignoring case).
int MovieInfoMatchesName(const char* want, const char* name) {
    char buf[0x40];
    if (gMovieStack) {
        return 1;
    }
    CopyMovieBaseName(buf, name, 0x40);
    return strcasecmp(buf, want) == 0;
}

void UpdateMovie(MovieInfo* movie) { UpdateBinkMovie(movie->handle); }

// Unloads and frees the movie, unless a pushed movie is in use.
void FreeMovieInfo(MovieInfo* movie) {
    if (!gMovieStack) {
        UnloadBinkMovie(movie->handle);
        delete movie;
    }
}

void RenderMovieInfo(MovieInfo* movie, f32 x, f32 y, f32 w, f32 h) { RenderBinkMovie(movie->handle, x, y, w, h); }

int IsMoviePlaybackFinished(MovieInfo* movie) { return IsBinkPlaybackFinished(movie->handle); }

}  // extern "C"
