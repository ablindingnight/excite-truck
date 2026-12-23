// UI objects ("UIObjects_impl"): a menu's named images, text styles and sounds,
// each in a fixed list of 32 entries looked up by case-insensitive name, with drawing at an anchored
// position, text style setup and sound playback. Names are guesses apart from the tags.
// Talks to: gart, gtext, sound, res.
#include "game/mem.h"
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


// A named image resource (not uiwidget.h's UIImage widget). Name unproven.





// Make an empty set of UI objects (images, styles and sounds are added by name afterwards).
extern "C" UIObjectsImpl* CreateUIObjects(void) { return new ("UIObjects_impl") UIObjectsImpl; }

// Give back every image, delete every style and every sound.
UIObjectsImpl::~UIObjectsImpl(void) {
    for (int i = 0; i < images.count; i++) {
        gArtForget(images[i].img);
    }
    images.count = 0;
    for (int i = 0; i < fonts.count; i++) {
        delete fonts[i].style;
    }
    fonts.count = 0;
    for (int i = 0; i < sounds.count; i++) {
        delete sounds[i].snd;
    }
    sounds.count = 0;
}

// Add a named image: an art file and which picture (frame) of it to show.
void UIObjectsImpl::AddImage(const char* name, const char* file, int frame) {
    UIImageDef* e = images.Add();
    SafeStrCopy(e->name, name, sizeof(e->name));
    SafeStrCopy(e->file, file, sizeof(e->file));
    e->img = gArtGet(file);
    e->frame = frame;
}

// Add a named text style built from a font file.
void UIObjectsImpl::AddFont(const char* name, const char* file) {
    UIFont* e = fonts.Add();
    SafeStrCopy(e->name, name, sizeof(e->name));
    e->style = new ("gText") GTextStyle(file);
}

// Add a named 2D UI sound at full volume; loop says whether PlaySound loops it.
void UIObjectsImpl::AddSound(const char* name, const char* file, u8 loop) {
    UISound* e = sounds.Add();
    SafeStrCopy(e->name, name, sizeof(e->name));
    e->snd = CreateSound2D(file, kSndClassUi);
    e->volume = 1.0f;
    e->loop = loop;
}

// Draw the picture at its own size. flags move the anchor: 2 right-aligns, 4 centres across, 0x40 puts y at the
// bottom, 0x10 at the middle (the same bits as the style alignment flags in uistyle.cpp).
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

// DrawImage with the picture size multiplied by scale.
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

// The width of the named image's picture; 0 when there is no such image.
f32 UIObjectsImpl::GetWidth(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        UIImageDef* e = Image(i);
        return GetPictureWidth(e->img, e->frame);
    }
    return 0.0f;
}

// The height of the named image's picture; 0 when there is no such image.
f32 UIObjectsImpl::GetHeight(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        UIImageDef* e = Image(i);
        return GetArtHeight(e->img, e->frame);
    }
    return 0.0f;
}

// The file of the named image; NULL when there is none.
const char* UIObjectsImpl::GetFile(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        return images[i].file;
    }
    return NULL;
}

// The picture number of the named image; 0 when there is none.
int UIObjectsImpl::GetFrame(const char* name) {
    int i = FindImage(name);
    if (i >= 0) {
        return images[i].frame;
    }
    return 0;
}

// The style of the named font; NULL when there is none.
GTextStyle* UIObjectsImpl::GetStyle(const char* name) {
    int i = FindFont(name);
    if (i >= 0) {
        return fonts[i].style;
    }
    return NULL;
}

// Set a style's alignment bits from flags, its size (pixels, kept as a scale of the font height) and its color.
GTextStyle* UIObjectsImpl::SetStyle(const char* name, u32 flags, int size, u32 color) {
    int i = FindFont(name);
    if (i >= 0) {
        GTextStyle* s = fonts[i].style;
        s->align = (s->align & ~7) | (flags & 7);
        s->align = (s->align & ~0x58) | (flags & 0x78);
        int h = GetGTextFontHeight(s->font);
        s->scale = (f32)size / (f32)h;
        s->color = color;
        return s;
    }
    return NULL;
}

// Play at the sound's volume times the master effects volume: loops start a loop; others restart if still playing.
void UIObjectsImpl::PlaySound(const char* name) {
    int i = FindSound(name);
    if (i >= 0) {
        UISound* e = &sounds[i];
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

// When the name is found and it has a sound object, stops that sound.
void UIObjectsImpl::StopSound(const char* name) {
    int i = FindSound(name);
    if (i >= 0) {
        Sound2D* s = sounds[i].snd;
        if (s) {
            s->Stop();
        }
    }
}

// Stores the volume of the named sound.
void UIObjectsImpl::SetSoundVolume(const char* name, f32 volume) {
    int i = FindSound(name);
    if (i >= 0) {
        sounds[i].volume = volume;
    }
}
