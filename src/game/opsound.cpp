// GameSound options menu (0x8023CA18-0x8023D4B8, "opsound.lyt" / "sound.lyt"): music, sound effect,
// announcer, tyre and video volumes, the sound quality and race music choices and the speaker mixer,
// saved to option section 4. Names are guesses apart from the strings.
// Talks to: options, mixer.
#include <string.h>
#include "game/common.h"
#include "game/uiapi.h"
#include "game/options.h"
#include "game/musicplr.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/mixer.h"
#include "game/menu.h"
#include "game/sound.h"
#include "game/menustate.h"



#include "game/slideritem.h"

// The slider range lives in the item's two int argument words: the float bits are copied as ints (the target
// builds the range on the stack and reads it back with lwz, 2026-11-08).
inline MenuItem::MenuItem(const char* label, f32* volume, const MenuRange& range) {
    name = label;
    type = 9;
    data = volume;
    arg0 = *(const int*)&range.lo;
    arg1 = *(const int*)&range.hi;
}

// Helper name unproven; retail-proven cast (user 2026-11-16: genuine, spelling unproven) as in tunemenu/uioptions (aids audit 2026-11-16): each volume row reads
// its own lo/hi stack slots back with lwz, the by-value inline form; 84.32 -> 84.84 over the MenuRange constructor.
static inline MenuItem VolumeItem(const char* label, f32* volume, f32 lo, f32 hi) {
    return MenuItem(label, 9, volume, *(int*)&lo, *(int*)&hi);
}

#include "game/stringlist.h"
#include "game/keycode.h"

extern "C" {

void OptionsDefault(int section);
s32 GetMixerCount(void);  // mixer count
Mixer* GetMixerByIndex(int i);
void SetCurrentMixerIndex(s32 i);
s32 GetCurrentMixerIndex(void);
void SetSoundQuality(s32 quality);
void MenuStateWatchValue(MenuState* m, int item, void* value, int kind);
}

// GameSound options state behind the menu items.
class SoundOptions : public MenuState {
public:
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
    virtual ~SoundOptions(void) {
        if (sound) {
            delete sound;
            sound = 0;
        }
    }
    virtual void Enter(void);
    virtual void Changed(int item, void* value);
    virtual void Unk24(gxCanvas*);
    // Restarts the announcer preview at the announcer volume. The menu calls it only when a sample is loaded; right
    // after construction none is, so MWCC turns the caller's test into a branch over the (kept) body, as in the target.
    // param is the menu's music volume; on this (dead) path retail stores the register that holds it.
    void ResetPreview(f32 param);
    void UpdateMixerName(void) {
        s32 i = *mixer;
        if (i >= 0 && i < GetMixerCount()) {
            strcpy(mixerName, GetMixerByIndex(i)->Name());
        } else {
            strcpy(mixerName, "N/A");
        }
    }

    f32* fx;          // offset 0x18
    f32* music;       // offset 0x1C
    s32* quality;     // offset 0x20
    s32* mixer;       // offset 0x24
    char* mixerName;  // offset 0x28
    f32* announcer;   // offset 0x2C
    f32* tire;        // offset 0x30
    f32* video;       // offset 0x34
    GameSound* sound;     // offset 0x38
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

extern "C" {

void HideSoundMenuGroups(void) {
    if (gSoundMenuOpenMode == 0) {
        UIHideGroup(0x1F);
    }
    UIHideGroup(1);
}

void sound_menu_exit(struct Window*) {}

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

int InitializeSoundOptions(void) {
    OptionsDefault(4);
    LoadAudioSettings();
    return 0;
}

int SoundMenuForward(int) { return AdvanceMenu(); }

static const MenuDesc gImageTestMenu = {"imgtest.lyt", 0, 0, 0, 0};

void InitializeSoundMenu(void) {
    MenuItem items[] = {
        MenuItem(kKeyEscape, -1),
        MenuItem(kKeyEnter, -2),
        sMenuEnd,
    };
    MenuDesc desc = gImageTestMenu;
    desc.items = items;
    UIDoMappedDialog(&desc, -999, -999, 1);
}

void ShowSoundMenu(const char* layout) {
    static char qualities[] = "Low\0Medium\0High\0";
    static char raceMusic[] = "In-Game Music Off\0In-Game Music On\0\0";
    LoadAudioSettings();
    f32 music = gOptionsMusicVolume;
    if (!gOptionsMusicEnabled) {
        music = 0.0f;
        gOptionsMusicVolume = music;
    }
    {
        const char* qualityChoices = qualities;
        const char* musicChoices = raceMusic;
        s32 mixer = GetCurrentMixerIndex();
        char mixerName[0x100];
        SoundOptions opts(&gOptionsEffectsVolume, &gOptionsMusicVolume, &gOptionsSoundQuality, &mixer, mixerName, &gOptionsSpotterVolume,
                          &gOptionsTireVolume, &gOptionsVideoVolume);
        if (opts.sound) {
            opts.ResetPreview(music);
        }
        StringList list(0x11, 0x20);
        for (int i = 0; i < 0x11; i++) {
            StringListAdd(&list, "SOUND", 0);
        }
        {
            MenuItem items[] = {
                MenuItem(HideSoundMenuGroups),
                MenuItem(0, 5, &opts, 0, 0),
                MenuItem("default", 0, (void*)InitializeSoundOptions, 0, 0),
                VolumeItem("video_volume", &gOptionsVideoVolume, 0.0f, 1.0f),
                VolumeItem("sfx_volume", &gOptionsEffectsVolume, 0.0f, 1.0f),
                VolumeItem("announcer_volume", &gOptionsSpotterVolume, 0.0f, 1.0f),
                VolumeItem("music_volume", &gOptionsMusicVolume, 0.0f, 1.0f),
                VolumeItem("tire_volume", &gOptionsTireVolume, 0.0f, 1.0f),
                MenuItem("back", 0, 0, -1, 0),
                MenuItem("quality", 7, &gOptionsSoundQuality, (MenuArg)qualityChoices, 0),
                MenuItem("race_music", 7, &gOptionsRaceMusicEnabled, (MenuArg)musicChoices, 0),
                MenuItem("mixer", 2, &mixer, 0, 0),
                MenuItem("mixer_name", mixerName, CaptionContext(0x100)),
                MenuItem("circle_list", 10, &list, 0, 0),
                MenuItem(kKeyEscape, -1, SoundMenuForward),
                MenuItem(sound_menu_exit),
                MenuItem(UiAnimeTick),
                sMenuEnd,
            };
            MenuDesc desc = {layout, items, 0, 0, 0};
            if (UIDoMappedDialog(&desc, -999, -999, 1) == -2) {
                InitializeSoundMenu();
            }
        }
        gOptionsMusicEnabled = gOptionsMusicVolume > 0.01f;
        SetOptionFloatValue(4, "music_volume", gOptionsMusicVolume);
        SetOptionBooleanValue(4, "music_enabled", gOptionsMusicEnabled);
        SetOptionFloatValue(4, "spotter_volume", gOptionsSpotterVolume);
        SetOptionFloatValue(4, "tire_volume", gOptionsTireVolume);
        SetOptionFloatValue(4, "video_volume", gOptionsVideoVolume);
        SetOptionInt(4, "race_music_enabled", gOptionsRaceMusicEnabled);
    }
}
}

extern "C" void ShowSoundOptions(void) {
    gSoundMenuOpenMode = 0;
    ShowSoundMenu("sound.lyt");
    gSoundMenuOpenMode = 2;
}

void SoundOptions::Unk24(gxCanvas*) {}

void SoundOptions::Enter(void) {
    MenuStateWatchValue(this, 2, mixer, 4);
    MenuStateWatchValue(this, 0, fx, 4);
    MenuStateWatchValue(this, 1, quality, 4);
    MenuStateWatchValue(this, 3, music, 4);
    MenuStateWatchValue(this, 4, announcer, 4);
    MenuStateWatchValue(this, 5, tire, 4);
    MenuStateWatchValue(this, 6, video, 4);
    UpdateMixerName();
}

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

/* Helper name unproven: unused, so MWCC drops it but keeps its string */
static const char* OpSoundLayout(void) { return "opsound.lyt"; }
