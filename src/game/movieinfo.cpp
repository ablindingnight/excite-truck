// Movie info (0x802ECCE4-0x802ED050): a stack of opened movies (the current one on top) with a "missing"
// fallback, plus standalone movie handles. Names are guesses apart from the strings.
// Main type: MoviePlayInfo. Talks to: tevbink (Bink player); used by widgets.cpp's MovieWidget.
#include "game/common.h"
#include "game/movieinfo.h"
#include "game/moduletag.h"

extern "C" {
void* memset(void* dst, int c, u32 n);
char* strrchr(const char* s, int c);
char* strncpy(char* dst, const char* src, u32 n);
int strcasecmp(const char* a, const char* b);
s32 OpenBinkMovie(const char* name, int flag);  // open movie
void UnloadBinkMovie(s32 h);                      // close movie
void UpdateBinkMovie(s32 h);
struct BinkMovie;
void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h);
int fn_802E1718(s32 h);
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

int OpenMovieInfo(MovieInfo* m, const char* name, int flag) {
    memset(m, 0, sizeof(MovieInfo));
    CopyMovieBaseName(m->name, name, 0x40);
    s32 h = OpenBinkMovie(m->name, flag);
    if (!h) {
        h = OpenBinkMovie("missing", flag);
    }
    m->handle = h;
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

int fn_802ECF90(const char* want, const char* name) {
    char buf[0x40];
    if (gMovieStack) {
        return 1;
    }
    CopyMovieBaseName(buf, name, 0x40);
    return strcasecmp(buf, want) == 0;
}

void UpdateMovie(MovieInfo* m) { UpdateBinkMovie(m->handle); }

void FreeMovieInfo(MovieInfo* m) {
    if (!gMovieStack) {
        UnloadBinkMovie(m->handle);
        delete m;
    }
}

void RenderMovieInfo(MovieInfo* m, f32 x, f32 y, f32 w, f32 h) { RenderBinkMovie((BinkMovie*)m->handle, x, y, w, h); }

int fn_802ED040(MovieInfo* m) { return fn_802E1718(m->handle); }

}  // extern "C"
