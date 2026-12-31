#ifndef GAME_UIOBJS_H
#define GAME_UIOBJS_H

// Named UI image, font, and sound asset registries (uiobjs.cpp; used by achview, evpath, garage).
#include <string.h>
#include "game/common.h"
#include "game/gart.h"
#include "game/gtext.h"
#include "game/sound.h"
#include "game/simplearray.h"
#include "game/strfunc.h"

// UIObjectsImpl image entry with a name, art file, handle and frame for drawing and sizing.
struct UIImageDef {
    // The first matching name selects an image and frame. Several names can share the same art file.
    char name[0x20];  // offset 0x0
    // Bounded copy of the image file name returned on a matching lookup for the cup display.
    char file[0x20];  // offset 0x20
    // The art set loaded for file (AddImage); the draws and size queries use it, and the destructor forgets it.
    gArtSet* img;     // offset 0x40
    // Picture index within the art set. Both the size queries and the scaled and unscaled draws use this picture.
    int frame;        // offset 0x44
};

struct UIFont {
    // Event paths register normal and outline here. The unused style lookups compare these names without case.
    char name[0x20];   // offset 0x0
    // Style allocated by AddFont and deleted at teardown. The GetStyle and SetStyle methods have no callers here.
    GTextStyle* style;  // offset 0x20
};

// UIObjectsImpl sound entry. PlaySound scales its volume by the effects volume and checks its loop flag.
struct UISound {
    // Play, stop and volume changes look up this cue name. Different cues can use the same sound file.
    char name[0x20];  // offset 0x0
    // UI-owned 2D sound. Loops use PlayLoop. For a playing one-shot the UI calls Restart before Play.
    Sound2D* snd;     // offset 0x20
    // Achievement and score tallies loop. Other cues restart if already playing.
    u8 loop;          // offset 0x24
    // Per-sound gain, initially 1. PlaySound multiplies it by effects volume before the loop or one-shot choice.
    f32 volume;       // offset 0x28
};

// Named UI resources kept by screens such as the event path. Holds up to 32
// images, 32 fonts and 32 sounds with lookup and playback methods.
class UIObjectsImpl {
public:
    virtual ~UIObjectsImpl(void);
    virtual void AddImage(const char* name, const char* file, int frame);
    virtual void AddFont(const char* name, const char* file);
    virtual void AddSound(const char* name, const char* file, u8 loop);
    virtual void DrawImage(const char* name, u32 flags, int color, f32 x, f32 y);
    virtual void DrawImageScaled(const char* name, u32 flags, int color, f32 x, f32 y, f32 scale);
    virtual f32 GetWidth(const char* name);
    virtual f32 GetHeight(const char* name);
    virtual const char* GetFile(const char* name);
    virtual int GetFrame(const char* name);
    virtual GTextStyle* GetStyle(const char* name);
    virtual GTextStyle* SetStyle(const char* name, u32 flags, int size, u32 color);
    virtual void PlaySound(const char* name);
    virtual void StopSound(const char* name);
    virtual void SetSoundVolume(const char* name, f32 volume);

    // Returns the first image index matching the name without regard to case, or -1 if absent.
    int FindImage(const char* name) {
        for (int i = 0; i < images.count; i++) {
            if (SameName(images.data[i].name, name)) {
                return i;
            }
        }
        return -1;
    }
    // Returns a pointer into the image definitions by index. The four callers check FindImage first.
    UIImageDef* Image(int i) { return &images.data[i]; }
    // Returns the first font index with this name (any case), or -1. Only GetStyle and SetStyle, unused, call it.
    int FindFont(const char* name) {
        for (int i = 0; i < fonts.count; i++) {
            if (SameName(fonts.data[i].name, name)) {
                return i;
            }
        }
        return -1;
    }
    // Returns the first sound index matching the name without regard to case, or -1 if absent.
    int FindSound(const char* name) {
        for (int i = 0; i < sounds.count; i++) {
            if (SameName(sounds.data[i].name, name)) {
                return i;
            }
        }
        return -1;
    }

    // Each entry holds a file, art reference and frame. Cleanup drops the art references before clearing the count.
    FixedSimpleArray<UIImageDef, 32> images;  // offset 0x4
    // Each named font owns a style until cleanup. No game code calls GetStyle or SetStyle.
    FixedSimpleArray<UIFont, 32> fonts;    // offset 0x910
    // Named UI sounds with a loop flag and individual volume. The destructor deletes the sound objects.
    FixedSimpleArray<UISound, 32> sounds;  // offset 0xD9C
};

UIObjectsImpl* CreateUIObjects(void);

#endif
