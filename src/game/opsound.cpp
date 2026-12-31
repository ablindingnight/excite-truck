// Sound options menu ("sound.lyt"; the "opsound.lyt" string is unused): music, sound effect,
// announcer, tyre and video volumes, the sound quality and race music choices and the speaker mixer,
// saved to option section 4.
// Talks to: options, mixer.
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

// It reads the announcer volume here, after SetParam0 (so it is defined below the volume globals).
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

// Reads the option section 4 (SOUND) settings into their globals: music_enabled, music_volume, spotter_volume,
// effects_volume and quality (each applied as soon as it is read), tire_volume, video_volume and race_music_enabled;
// one not there yet is created from the default (off, volumes 1, quality 0, race music 1).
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

// The "default" button: reloads option section 4 from the default options file, then reads it into the globals.
int SoundMenuDefault(void) {
    OptionsDefault(4);
    LoadAudioSettings();
    return 0;
}

// Unused sound menu Escape hook. Sets forward animation and returns 1 to accept the -1 result.
int SoundMenuForward(int) { return AdvanceMenu(); }

static const MenuDesc gImageTestMenu = {"imgtest.lyt", 0, 0, 0, 0};

// Opens the "imgtest.lyt" dialog, centred, with Escape giving kUIDialogBack and Enter giving kUIDialogOk.
// ShowSoundMenu calls it when its own dialog returns kUIDialogOk.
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

// Loads the audio settings and shows the sound menu: sliders for video, effects, announcer, music and tire volume,
// the sound quality and in-game music choices and the mixer. Afterwards the music (on when its volume is above 0.01),
// spotter, tire and video volumes and the race music setting are saved as options; the effects volume is saved as it
// is set (SetEffectsVolume), the quality and the mixer only by ShutdownMixer.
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

// Only the unused RunOptionsScreen calls this. Opens sound.lyt in mode 0 to hide group 0x1F, then sets mode 2.
void ShowSoundOptions(void) {
    gSoundMenuOpenMode = 0;
    ShowSoundMenu("sound.lyt");
    gSoundMenuOpenMode = 2;
}

// Unused sound menu canvas hook. Even the old dialog would call Draw instead.
void SoundOptions::DrawCanvas(gxCanvas*) {}

// Watches (4 bytes each) the mixer index (key 2), effects volume (0), sound quality (1), music (3), announcer (4),
// tire (5) and video (6) values the menu edits, then fills mixerName for the current mixer.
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

// Applies a watched value the menu changed (keys set in Enter): 2 keeps the mixer index below GetMixerCount(), selects
// that mixer and updates mixerName; 3 sets the music player volume, 0 the effects volume, 1 the sound quality; 4 plays
// the announcer sample again (when loaded) at the new volume. 5 and 6 (tire, video) do nothing here.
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
