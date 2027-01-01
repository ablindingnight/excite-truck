// Chooses the background movie for menus. The main menu uses uisingle. The credits temporarily
// put their movie on top, then uncover the previous movie when the credits pages close.
// Before an event, including a Versus race, the game removes the current menu movie if present.
// In that case it opens uisingle afresh when the player returns to the menus.
// If a shared movie is already open, new screens share the top movie even when they ask for another name.
// Closing a screen leaves shared movies open. With none shared, a screen can open and free its own movie.
// If the video file fails to open, the game keeps the requested name and retries on updates.
// HOME stops the movie advancing to the next frame.
// Unused: the game would try the backup movie "missing" only if it failed to create a movie record.
// Talks to: mmain, popwarn, credits, gamedo, uiapi, widgets, tevbink.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/movieinfo.h"
#include "game/moduletag.h"

  // open movie
                      // close movie

struct BinkMovie;



struct MovieStackEntry : MovieInfo {
    MovieStackEntry* next;  // offset 0x44
};

const char* gSingleMovieName = "uisingle";
MovieStackEntry* gMovieStack;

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

// Starts a movie record with the requested name, dropping the final extension and keeping up to
// 63 bytes. Always reports success because even a failed video load creates a record.
// Unused: the attempt to open "missing" would need the record itself to be absent.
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

// Makes a new movie the shared background, keeping any previous one underneath. Reports success
// even if the file failed to open because the game still kept a record.
int PushMovieInfo(const char* name) {
    MovieStackEntry* m = new ("single_movie_info") MovieStackEntry;
    if (OpenMovieInfo(m, name, 1)) {
        m->next = gMovieStack;
        gMovieStack = m;
        return 1;
    }
    delete m;
    return 0;
}

// Unloads and removes the top movie, returning one on success or zero for an empty stack.
int PopSingleMovie(void) { return PopMovieStack(); }

// Pops one pushed movie if present, then pushes "uisingle" even if the video file fails to load.
void ReplaceWithSingleMovie(void) {
    PopSingleMovie();
    PushMovieInfo(gSingleMovieName);
}

// Reports whether the movie stack has an entry.
int HasPushedMovie(void) { return gMovieStack != 0; }

// Adds the credits movie and reports success. The game stores the request to loop but never checks it.
int PushMovie(const char* name) { return PushMovieInfo(name); }

// Unloads the top movie and reveals the previous entry, returning zero if the stack was empty.
int PopMovie(void) { return PopMovieStack(); }

// Gives the screen the current shared movie regardless of the name requested.
// If no movie is shared, opens a separate one for the screen.
MovieInfo* OpenMoviePlayInfo(const char* name, int flag) {
    if (HasPushedMovie()) {
        return gMovieStack;
    }
    MovieInfo* m = new ("MoviePlayInfo") MovieInfo;
    if (!OpenMovieInfo(m, name, flag)) {
        delete m;
        m = 0;
    }
    return m;
}

// Accepts any name while a shared movie is open. Otherwise drops the final extension from
// the requested name and compares the first 63 bytes with the stored name, ignoring case.
int MovieInfoMatchesName(const char* want, const char* name) {
    char buf[0x40];
    if (gMovieStack) {
        return 1;
    }
    CopyMovieBaseName(buf, name, 0x40);
    return strcasecmp(buf, want) == 0;
}

// Updates the movie's Bink handle. The HOME menu blocks frame advance.
void UpdateMovie(MovieInfo* movie) { UpdateBinkMovie(movie->handle); }

// Frees the supplied movie only when no shared movie is open. The game removes shared movies separately.
void FreeMovieInfo(MovieInfo* movie) {
    if (!gMovieStack) {
        UnloadBinkMovie(movie->handle);
        delete movie;
    }
}

// Passes the movie handle and widget rectangle to the Bink renderer.
void RenderMovieInfo(MovieInfo* movie, f32 x, f32 y, f32 w, f32 h) { RenderBinkMovie(movie->handle, x, y, w, h); }

// Unused: would always report unfinished. Only the transition screen asks for notice at the end
// of a movie. The game skips that screen while the shared menu movie is open.
int IsMoviePlaybackFinished(MovieInfo* movie) { return IsBinkPlaybackFinished(movie->handle); }
