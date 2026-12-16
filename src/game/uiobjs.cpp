// UI objects (0x80258354-0x802590F8, "UIObjects_impl"): a menu's named images, text styles and sounds,
// each in a fixed list of 32 entries looked up by case-insensitive name, with drawing at an anchored
// position, text style setup and sound playback. Names are guesses apart from the tags.
// Talks to: gart, gtext, sound, res.
#include "game/uiobjs.h"
#include <string.h>
#include "game/common.h"
#include "game/gtext.h"
#include "game/mixer.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/sound.h"
#include "game/simplearray.h"
#include "game/strcopy.h"
#include "game/strfunc.h"

void* operator new(size_t size, const char* tag);


extern "C" Sound2D* CreateSound2D(const char* name, int flags);


// A named image resource (not uiwidget.h's UIImage widget). Name unproven.





extern "C" UIObjectsImpl* CreateUIObjects(void) { return new ("UIObjects_impl") UIObjectsImpl; }

UIObjectsImpl::~UIObjectsImpl(void) {
    for (int i = 0; i < images.count; i++) {
        gArtForget(images.data[i].img);
    }
    images.count = 0;
    for (int i = 0; i < fonts.count; i++) {
        delete fonts.data[i].style;
    }
    fonts.count = 0;
    for (int i = 0; i < sounds.count; i++) {
        delete sounds.data[i].snd;
    }
    sounds.count = 0;
}

void UIObjectsImpl::AddImage(const char* name, const char* file, int frame) {
    UIImageDef* e = &images.data[images.count++];
    SafeStrCopy(e->name, name, sizeof(e->name));
    SafeStrCopy(e->file, file, sizeof(e->file));
    e->img = gArtGet(file);
    e->frame = frame;
}

void UIObjectsImpl::AddFont(const char* name, const char* file) {
    UIFont* e = &fonts.data[fonts.count++];
    SafeStrCopy(e->name, name, sizeof(e->name));
    e->style = new ("gText") TextStyle(file);
}

void UIObjectsImpl::AddSound(const char* name, const char* file, u8 loop) {
    UISound* e = &sounds.data[sounds.count++];
    SafeStrCopy(e->name, name, sizeof(e->name));
    e->snd = CreateSound2D(file, 0);
    e->volume = 1.0f;
    e->loop = loop;
}

void UIObjectsImpl::DrawImage(const char* name, u32 flags, int color, f32 x, f32 y) {
    int i = FindImage(name);
    if (i >= 0) {
        UIImageDef* e = Image(i);
        f32 w = GetPictureWidth(e->img, e->frame);
        f32 h = GetArtHeight(e->img, e->frame);
        if (flags & 2) {
            x -= w;
        } else if (flags & 4) {
            x -= 0.5f * w;
        }
        if (flags & 0x40) {
            y += h;
        } else if (flags & 0x10) {
            y += 0.5f * h;
        }
        DrawArtPictureRect(e->img, x, y, 0.0f, w, h, e->frame, color);
    }
}

void UIObjectsImpl::DrawImageScaled(const char* name, u32 flags, int color, f32 x, f32 y, f32 scale) {
    int i = FindImage(name);
    if (i >= 0) {
        UIImageDef* e = Image(i);
        f32 w = scale * GetPictureWidth(e->img, e->frame);
        f32 h = scale * GetArtHeight(e->img, e->frame);
        if (flags & 2) {
            x -= w;
        } else if (flags & 4) {
            x -= 0.5f * w;
        }
        if (flags & 0x40) {
            y += h;
        } else if (flags & 0x10) {
            y += 0.5f * h;
        }
        DrawArtPictureRect(e->img, x, y, 0.0f, w, h, e->frame, color);
    }
}

f32 UIObjectsImpl::GetWidth(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        UIImageDef* e = Image(i);
        return GetPictureWidth(e->img, e->frame);
    }
    return 0.0f;
}

f32 UIObjectsImpl::GetHeight(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        UIImageDef* e = Image(i);
        return GetArtHeight(e->img, e->frame);
    }
    return 0.0f;
}

const char* UIObjectsImpl::GetFile(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        return images.data[i].file;
    }
    return NULL;
}

int UIObjectsImpl::GetFrame(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        return images.data[i].frame;
    }
    return 0;
}

TextStyle* UIObjectsImpl::GetStyle(const char* name) {
    int i = FindFont(name);
    if (i >= 0) {
        return fonts.data[i].style;
    }
    return NULL;
}

TextStyle* UIObjectsImpl::SetStyle(const char* name, u32 flags, int size, u32 color) {
    int i = FindFont(name);
    if (i >= 0) {
        TextStyle* s = fonts.data[i].style;
        s->flags = (s->flags & ~7) | (flags & 7);
        s->flags = (s->flags & ~0x58) | (flags & 0x78);
        int h = GetGTextFontHeight(s->font);
        s->scale = (f32)size / (f32)h;
        s->color = color;
        return s;
    }
    return NULL;
}

void UIObjectsImpl::PlaySound(const char* name) {
    int i = FindSound(name);
    if (i >= 0) {
        UISound* e = Sound(i);
        if (e->snd) {
            e->snd->SetVolume(e->volume * GetEffectsVolume());
            if (e->loop) {
                e->snd->PlayLoop();
            } else {
                if (e->snd->playing) {
                    e->snd->Restart();
                }
                e->snd->Play();
            }
        }
    }
}

void UIObjectsImpl::StopSound(const char* name) {
    int i = FindSound(name);
    if (i >= 0) {
        Sound2D* s = sounds.data[i].snd;
        if (s) {
            s->Stop();
        }
    }
}

void UIObjectsImpl::SetSoundVolume(const char* name, f32 volume) {
    int i = FindSound(name);
    if (i >= 0) {
        sounds.data[i].volume = volume;
    }
}
