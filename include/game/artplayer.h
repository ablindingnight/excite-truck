#ifndef GAME_ARTPLAYER_H
#define GAME_ARTPLAYER_H
// ArtAnimManager keeps time for a list of animations. When the results screen
// pauses the finish animation, the manager shifts its start time each update
// so it holds its place as the physics clock advances.

#include "game/common.h"

// A parent/attach transform: uniform scale and an offset.
struct ArtXform {
    // Uniform scale. Parent scale affects position and model size. An attachment also scales the model.
    f32 scale;    // offset 0x0
    // Translation for a parent or element. DrawArtAnim scales both offsets by the parent's scale when present.
    ValVec3 pos;  // offset 0x4
};
struct ArtList;   // artanim.cpp
struct ValueBinding;

// A player for a set of named art animations (artanim.cpp): add by name, start/pause/resume, update and draw
// through an optional art transform. awards, betarace, crushmaster, ringchal and zone own one. The class name is
// the game's (artanim.cpp prints "ArtAnimManager: PauseAnim(%d) called, but %d is not running!").
class ArtAnimManager {
public:
    ArtAnimManager(int n);
    ~ArtAnimManager(void);
    int Add(const char* name, ValueBinding* map);
    void Start(int i);
    void PauseAnim(int i);
    void Resume(int i);
    void StopAll(void);
    void SkipToEnd(void);
    void Update(void);
    void Draw(ArtXform* xf);  // the art transform (or 0)

    // The animations: an ArtList with room for n, new in the constructor.
    ArtList* list;  // offset 0x0
    // Physics time sampled by the manager. Paused entries advance their start time to hold animation time still.
    f32 t;          // offset 0x4
};

#endif
