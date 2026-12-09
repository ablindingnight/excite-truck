#ifndef GAME_ARTPLAYER_H
#define GAME_ARTPLAYER_H

#include "game/common.h"

struct ArtXform;  // artanim.cpp
struct ArtList;   // artanim.cpp

// A player for a set of named art animations (artanim.cpp): add by name, start/pause/resume, update and draw
// through an optional art transform. awards, betarace, crushmaster, ringchal and zone own one. Names are guesses.
class ArtAnimManager {
public:
    ArtAnimManager(int n);
    ~ArtAnimManager(void);
    int Add(const char* name, int map);
    void Start(int i);
    void PauseAnim(int i);
    void Resume(int i);
    void StopAll(void);
    void SkipToEnd(void);
    void Update(void);
    void Draw(ArtXform* xf);  // the art transform (or 0)
    void FreeAnims(void);     // releases every entry's animation (inline in artanim.cpp)

    ArtList* list;  // offset 0x0
    f32 t;          // offset 0x4
};

#endif
