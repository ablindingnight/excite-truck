#ifndef GAME_UIOBJS_H
#define GAME_UIOBJS_H
#include <string.h>
#include "game/common.h"
#include "game/gart.h"
#include "game/gtext.h"
#include "game/sound.h"
#include "game/simplearray.h"
#include "game/strfunc.h"

struct TextStyle {
    TextStyle(const char* file) {
        font = 0;
        color = -1;
        flags = 9;
        scale = 1.0f;
        alpha = 1.0f;
        font = gTextGetFont(file);
    }
    ~TextStyle(void) {
        ReleaseGTextFont(font);
        font = 0;
    }
    GTextFont* font;  // offset 0x0
    u32 color;   // offset 0x4
    u32 flags;   // offset 0x8
    f32 scale;   // offset 0xC
    f32 alpha;   // offset 0x10
};

struct UIImageDef {
    char name[0x20];  // offset 0x0
    char file[0x20];  // offset 0x20
    gArtSet* img;     // offset 0x40
    int frame;        // offset 0x44
};

struct UIFont {
    char name[0x20];   // offset 0x0
    TextStyle* style;  // offset 0x20
};

struct UISound {
    char name[0x20];  // offset 0x0
    Sound2D* snd;     // offset 0x20
    u8 loop;          // offset 0x24
    f32 volume;       // offset 0x28
};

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
    virtual TextStyle* GetStyle(const char* name);
    virtual TextStyle* SetStyle(const char* name, u32 flags, int size, u32 color);
    virtual void PlaySound(const char* name);
    virtual void StopSound(const char* name);
    virtual void SetSoundVolume(const char* name, f32 volume);

    int FindImage(const char* name) {
        for (int i = 0; i < images.count; i++) {
            if (SameName(images.data[i].name, name)) {
                return i;
            }
        }
        return -1;
    }
    UIImageDef* Image(int i) { return &images.data[i]; }
    UISound* Sound(int i) { return &sounds.data[i]; }
    int FindFont(const char* name) {
        for (int i = 0; i < fonts.count; i++) {
            if (SameName(fonts.data[i].name, name)) {
                return i;
            }
        }
        return -1;
    }
    int FindSound(const char* name) {
        for (int i = 0; i < sounds.count; i++) {
            if (SameName(sounds.data[i].name, name)) {
                return i;
            }
        }
        return -1;
    }

    FixedSimpleArray<UIImageDef, 32> images;  // offset 0x4
    FixedSimpleArray<UIFont, 32> fonts;    // offset 0x910
    FixedSimpleArray<UISound, 32> sounds;  // offset 0xD9C
};

#ifdef __cplusplus
extern "C" {
#endif

UIObjectsImpl* CreateUIObjects(void);

#ifdef __cplusplus
}
#endif

#endif
