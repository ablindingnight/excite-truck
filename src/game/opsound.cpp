// Unused: the old sound menu. Only RunOptionsScreen calls ShowSoundOptions, and nothing calls that screen.
// Menus use ShowOptionsMenu in uioptions.cpp. In Excite Race, Challenge, Versus, Tutorial and replays,
// this file has no part in changing the sound.
// 1. ShowSoundOptions would open sound.lyt. Its two sliders are music and effects. The code lists controls
//    for video, announcer, tyres, quality, race music and mixer too, but the layout leaves them out.
// 2. ShowSoundMenu would read the SOUND options, zero music volume if music is off and watch for changes.
//    On return it would set music_enabled from volume above 0.01 and write the values listed below.
// Talks to: uioptions, uiapi, options, mixer, musicplr.
#include <string.h>
#include "game/common.h"
#include "game/opsound.h"
#include "game/uiapi.h"
#include "game/options.h"
#include "game/musicplr.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/mixer.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/sound.h"
#include "game/menustate.h"

#include "game/slideritem.h"
#include "game/stringlist.h"
#include "game/keycode.h"
#include "game/uiwidget.h"

// The slider range lives in the item's two int argument words: the float bits are copied as ints.
inline MenuItem::MenuItem(const char* label, f32* volume, const MenuRange& range) {
    name = label;
    type = 9;
    data = volume;
    arg0 = *(const int*)&range.lo;
    arg1 = *(const int*)&range.hi;
}

// Sound options state behind the menu items.
class SoundOptions : public UICustomControl {
public:
    // ShowSoundMenu supplies seven option pointers and the mixer name buffer.
    // The preview sound handle starts at zero.
    SoundOptions(f32* fx, f32* music, s32* quality, s32* mixer, char* mixerName, f32* announcer, f32* tire,
                 f32* video) {
        this->mixer = mixer;
        this->fx = fx;
        this->quality = quality;
        this->music = music;
        this->mixerName = mixerName;
        this->announcer = announcer;
        this->tire = tire;
        this->video = video;
        sound = 0;
    }
    // Deletes and clears the preview sound if set. The sound menu leaves this pointer null.
    virtual ~SoundOptions(void) {
        if (sound) {
            delete sound;
            sound = 0;
        }
    }
    virtual void Enter(void);
    virtual void Changed(int item, void* value);
    virtual void DrawCanvas(gxCanvas*);
    // ResetPreview checks sound before setting parameter 0, then sets the announcer volume without a second
    // check. ShowSoundMenu would pass the music volume, but skips the call because opts.sound stays null.
    void ResetPreview(f32 param);
    // The unused sound options screen copies the mixer name, or "N/A" for an invalid index.
    void UpdateMixerName(void) {
        s32 i = *mixer;
        if (i >= 0 && i < GetMixerCount()) {
            strcpy(mixerName, GetMixerByIndex(i)->Name());
        } else {
            strcpy(mixerName, "N/A");
        }
    }

    // The values sound.lyt edits; only the uncalled RunOptionsScreen leads to this screen.
    f32* fx;          // offset 0x18
    f32* music;       // offset 0x1C
    s32* quality;     // offset 0x20
    s32* mixer;       // offset 0x24
    char* mixerName;  // offset 0x28
    f32* announcer;   // offset 0x2C
    // Watched by Enter; Changed never applies it.
    f32* tire;        // offset 0x30
    // Watched by Enter; Changed never applies it.
    f32* video;       // offset 0x34
    GameSound* sound;     // offset 0x38: always 0, nothing sets it
};

s32 gSoundMenuOpenMode = 2;  // how the menu was opened

bool gOptionsMusicEnabled;  // music_enabled
f32 gOptionsMusicVolume;   // music_volume
f32 gOptionsSpotterVolume;   // spotter_volume
f32 gOptionsEffectsVolume;   // effects_volume
f32 gOptionsTireVolume;   // tire_volume
f32 gOptionsVideoVolume;   // video_volume
s32 gOptionsRaceMusicEnabled;   // race_music_enabled
s32 gOptionsSoundQuality;   // quality

// Unused: ShowSoundMenu skips this because the preview pointer stays null.
inline void SoundOptions::ResetPreview(f32 param) {
    if (sound) {
        sound->SetParam0(param);
    }
    sound->SetVolume(gOptionsSpotterVolume);
}

// Hides group 0x1F only in open mode zero, then hides group 1 in every mode.
void HideSoundMenuGroups(void) {
    if (gSoundMenuOpenMode == 0) {
        UIHideGroup(0x1F);
    }
    UIHideGroup(1);
}

// Unused sound menu exit hook. It does nothing. The old menu writes settings after the dialog returns.
void sound_menu_exit(struct Window*) {}

// Unused: read SOUND (section 4), creating missing entries. Start with music off, volumes 1, quality 0
// and race music 1. Apply the effects volume and quality immediately.
void LoadAudioSettings(void) {
    gOptionsMusicEnabled = 0;
    SyncOptionBool(4, "music_enabled", &gOptionsMusicEnabled);
    gOptionsMusicVolume = 1.0f;
    GetOrSetOptionFloat(4, "music_volume", &gOptionsMusicVolume);
    gOptionsSpotterVolume = 1.0f;
    GetOrSetOptionFloat(4, "spotter_volume", &gOptionsSpotterVolume);
    gOptionsEffectsVolume = 1.0f;
    GetOrSetOptionFloat(4, "effects_volume", &gOptionsEffectsVolume);
    SetEffectsVolume(gOptionsEffectsVolume);
    gOptionsSoundQuality = 0;
    SyncOptionInt(4, "quality", &gOptionsSoundQuality);
    SetSoundQuality(gOptionsSoundQuality);
    gOptionsTireVolume = 1.0f;
    GetOrSetOptionFloat(4, "tire_volume", &gOptionsTireVolume);
    gOptionsVideoVolume = 1.0f;
    GetOrSetOptionFloat(4, "video_volume", &gOptionsVideoVolume);
    gOptionsRaceMusicEnabled = 1;
    SyncOptionInt(4, "race_music_enabled", &gOptionsRaceMusicEnabled);
}

// Unused: the default button would reload SOUND from default.opt before reading it again.
int SoundMenuDefault(void) {
    OptionsDefault(4);
    LoadAudioSettings();
    return 0;
}

// Unused sound menu Escape hook. Sets forward animation and returns 1 to accept the -1 result.
int SoundMenuForward(int) { return AdvanceMenu(); }

static const MenuDesc gImageTestMenu = {"imgtest.lyt", 0, 0, 0, 0};

// Unused: the OK path asks for imgtest.lyt, which is absent from the US disc.
void ShowImageTestMenu(void) {
    MenuItem items[] = {
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(kKeyEnter, kUIDialogOk),
        sMenuEnd,
    };
    MenuDesc desc = gImageTestMenu;
    desc.items = items;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Unused: see top. On return write music volume and enable, spotter, tyre and video volumes and race music.
// SetEffectsVolume writes its option directly. ShutdownMixer writes the quality and mixer index.
void ShowSoundMenu(const char* layout) {
    LoadAudioSettings();
    f32 music = gOptionsMusicVolume;
    if (!gOptionsMusicEnabled) {
        music = 0.0f;
        gOptionsMusicVolume = music;
    }
    const char* qualityChoices = "Low\0Medium\0High\0";
    const char* musicChoices = "In-Game Music Off\0In-Game Music On\0\0";
    s32 mixer = GetCurrentMixerIndex();
    char mixerName[0x100];
    SoundOptions opts(&gOptionsEffectsVolume, &gOptionsMusicVolume, &gOptionsSoundQuality, &mixer, mixerName,
                      &gOptionsSpotterVolume, &gOptionsTireVolume, &gOptionsVideoVolume);
    if (opts.sound) {
        opts.ResetPreview(music);
    }
    StringList list(0x11, 0x20);
    for (int i = 0; i < 0x11; i++) {
        list.Add("SOUND", 0);
    }
    MenuItem items[] = {
        MenuItem(HideSoundMenuGroups),
        MenuItem(0, UIMAP_CONTROL, &opts, 0, 0),
        MenuItem("default", UIMAP_BUTTON, (void*)SoundMenuDefault, 0, 0),
        SliderRow("video_volume", &gOptionsVideoVolume, 0.0f, 1.0f),
        SliderRow("sfx_volume", &gOptionsEffectsVolume, 0.0f, 1.0f),
        SliderRow("announcer_volume", &gOptionsSpotterVolume, 0.0f, 1.0f),
        SliderRow("music_volume", &gOptionsMusicVolume, 0.0f, 1.0f),
        SliderRow("tire_volume", &gOptionsTireVolume, 0.0f, 1.0f),
        MenuItem("back", UIMAP_BUTTON, 0, -1, 0),
        MenuItem("quality", UIMAP_CHOICES, &gOptionsSoundQuality, (MenuArg)qualityChoices, 0),
        MenuItem("race_music", UIMAP_CHOICES, &gOptionsRaceMusicEnabled, (MenuArg)musicChoices, 0),
        MenuItem("mixer", UIMAP_INT, &mixer, 0, 0),
        CaptionItem("mixer_name", mixerName, 0x100),
        MenuItem("circle_list", UIMAP_STRING_LIST, &list, 0, 0),
        MenuItem(kKeyEscape, -1, SoundMenuForward),
        MenuItem(sound_menu_exit),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {layout, items, 0, 0, 0};
    if (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk) {
        ShowImageTestMenu();
    }
    gOptionsMusicEnabled = gOptionsMusicVolume > 0.01f;
    SetOptionFloatValue(4, "music_volume", gOptionsMusicVolume);
    SetOptionBooleanValue(4, "music_enabled", gOptionsMusicEnabled);
    SetOptionFloatValue(4, "spotter_volume", gOptionsSpotterVolume);
    SetOptionFloatValue(4, "tire_volume", gOptionsTireVolume);
    SetOptionFloatValue(4, "video_volume", gOptionsVideoVolume);
    SetOptionInt(4, "race_music_enabled", gOptionsRaceMusicEnabled);
}

// Unused: open sound.lyt in mode 0 (hide group 0x1F), then restore mode 2.
void ShowSoundOptions(void) {
    gSoundMenuOpenMode = 0;
    ShowSoundMenu("sound.lyt");
    gSoundMenuOpenMode = 2;
}

// Unused sound menu canvas hook. Even the old dialog would call Draw instead.
void SoundOptions::DrawCanvas(gxCanvas*) {}

// Unused: watch seven four-byte values and fill in the current mixer name.
void SoundOptions::Enter(void) {
    WatchValue(2, mixer, 4);
    WatchValue(0, fx, 4);
    WatchValue(1, quality, 4);
    WatchValue(3, music, 4);
    WatchValue(4, announcer, 4);
    WatchValue(5, tire, 4);
    WatchValue(6, video, 4);
    UpdateMixerName();
}

// Unused: keys 0, 1 and 3 would set effects volume, quality and music volume. Key 2 caps the mixer index
// from above and changes the stored index and label. It leaves the running sound manager on its mixer.
// Key 4 has no preview sound to play. Keys 5 and 6 have no action here.
void SoundOptions::Changed(int item, void* value) {
    switch (item) {
    case 2:
        if (*mixer >= GetMixerCount()) {
            *mixer = GetMixerCount() - 1;
        }
        SetCurrentMixerIndex(*mixer);
        UpdateMixerName();
        break;
    case 3:
        SetMusicPlayerVolume(*music);
        break;
    case 0:
        SetEffectsVolume(*fx);
        break;
    case 1:
        SetSoundQuality(*quality);
        break;
    case 4:
        if (sound) {
            sound->SetVolume(*announcer);
            sound->Stop();
            sound->Play();
        }
        break;
    case 5:
    case 6:
        break;
    }
}

/* Unused, so the linker strips its code, while the object keeps its string */
static const char* OpSoundLayout(void) { return "opsound.lyt"; }
