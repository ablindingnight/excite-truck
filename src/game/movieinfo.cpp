// Movie info (0x802ECCE4-0x802ED050): a stack of opened movies (the current one on top) with a "missing"
// fallback, plus standalone movie handles. Names are guesses apart from the strings.
// Main type: MoviePlayInfo. Talks to: tevbink (Bink player); used by widgets.cpp's MovieWidget.
#include <string.h>
#include "game/common.h"
#include "game/movieinfo.h"
#include "game/moduletag.h"

extern "C" {
s32 OpenBinkMovie(const char* name, int flag);  // open movie
void UnloadBinkMovie(s32 h);                      // close movie
void UpdateBinkMovie(s32 h);
struct BinkMovie;
void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h);
int IsBinkPlaybackFinished(s32 h);
}

void* operator new(size_t size, const char* tag);

struct MovieInfo {
    char name[0x40];  // offset 0x0
    s32 handle;       // offset 0x40
};

struct MovieStackEntry : MovieInfo {
    MovieStackEntry* next;  // offset 0x44
};

const char* gSingleMovieName = "uisingle";
MovieStackEntry* gMovieStack;

extern "C" {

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

int OpenMovieInfo(MovieInfo* movie, const char* name, int flag) {
    memset(movie, 0, sizeof(MovieInfo));
    CopyMovieBaseName(movie->name, name, 0x40);
    s32 h = OpenBinkMovie(movie->name, flag);
    if (!h) {
        h = OpenBinkMovie("missing", flag);
    }
    movie->handle = h;
    return h != 0;
}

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

int MovieInfoMatchesName(const char* want, const char* name) {
    char buf[0x40];
    if (gMovieStack) {
        return 1;
    }
    CopyMovieBaseName(buf, name, 0x40);
    return strcasecmp(buf, want) == 0;
}

void UpdateMovie(MovieInfo* movie) { UpdateBinkMovie(movie->handle); }

void FreeMovieInfo(MovieInfo* movie) {
    if (!gMovieStack) {
        UnloadBinkMovie(movie->handle);
        delete movie;
    }
}

void RenderMovieInfo(MovieInfo* movie, f32 x, f32 y, f32 w, f32 h) { RenderBinkMovie((BinkMovie*)movie->handle, x, y, w, h); }

int IsMoviePlaybackFinished(MovieInfo* movie) { return IsBinkPlaybackFinished(movie->handle); }

}  // extern "C"
