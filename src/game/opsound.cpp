// GameSound options menu (0x8023CA18-0x8023D4B8, "opsound.lyt" / "sound.lyt"): music, sound effect,
// announcer, tyre and video volumes, the sound quality and race music choices and the speaker mixer,
// saved to option section 4. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/mixer.h"
#include "game/menu.h"
#include "game/sound.h"
#include "game/menustate.h"

extern "C" {
char* strcpy(char* d, const char* s);
}


#include "game/slideritem.h"

// The slider range lives in the item's two int argument words: the float bits are copied as ints (the target
// builds the range on the stack and reads it back with lwz, 2026-11-08).
inline MenuItem::MenuItem(const char* n, f32* v, const MenuRange& r) {
    name = n;
    type = 9;
    data = v;
    arg0 = *(const int*)&r.lo;
    arg1 = *(const int*)&r.hi;
}

// Helper name unproven; retail-proven cast (user 2026-11-16: genuine, spelling unproven) as in tunemenu/uioptions (aids audit 2026-11-16): each volume row reads
// its own lo/hi stack slots back with lwz, the by-value inline form; 84.32 -> 84.84 over the MenuRange constructor.
static inline MenuItem VolumeItem(const char* n, f32* v, f32 lo, f32 hi) {
    return MenuItem(n, 9, v, *(int*)&lo, *(int*)&hi);
}

#include "game/menustrlist.h"

extern "C" {
MenuStrList* StringListInit(MenuStrList* l, int count, int len);
void fn_8022D2BC(MenuStrList* l, int flags);
void StringListAdd(MenuStrList* l, const char* s, int a);
void UIHideGroup(int sound);
void fn_80236900(void);
void fn_80236914(int which, f32* out, f32 t);
void OptionsDefault(int section);
void GetOrSetOptionFloat(int section, const char* key, f32* v);
void SetOptionFloatValue(int section, const char* key, f32 v);
void SyncOptionInt(int section, const char* key, s32* v);
void SetOptionInt(int section, const char* key, s32 v);
void SyncOptionBool(int section, const char* key, bool* v);
void SetOptionBooleanValue(int section, const char* key, bool v);
s32 GetMixerCount(void);  // mixer count
Mixer* GetMixerByIndex(int i);
void SetCurrentSoundOption(s32 i);
s32 GetCurrentMixerIndex(void);
void SetEffectsVolume(f32 v);
void SetSoundOption(s32 q);
void SetMusicPlayerVolume(f32 v);
void fn_80221EA0(MenuState* m, int item, void* value, int kind);
extern char lbl_8055BAC0[8];
extern char lbl_8055BABC[4];
extern char lbl_8055BAB8[4];
extern char lbl_8055B860[8];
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
    // Restarts the announcer preview at volume v. The menu calls it only when a sample is loaded; right after
    // construction none is, so MWCC turns the caller's test into a branch over the (kept) body, as in the target.
    // v by const reference: retail reads the volume global at the SetVolume compare, after SetParam0.
    // param is the menu's music volume; on this (dead) path retail stores the register that holds it.
    void ResetPreview(const f32& v, f32 param) {
        if (sound) {
            sound->SetParam0(param);
        }
        sound->SetVolume(v);
    }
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

s32 lbl_8055BB68 = 2;  // how the menu was opened

ModuleTag lbl_8055F158;
bool gOptionsMusicEnabled;  // music_enabled
f32 gOptionsMusicVolume;   // music_volume
f32 gOptionsSpotterVolume;   // spotter_volume
f32 gOptionsEffectsVolume;   // effects_volume
f32 gOptionsTireVolume;   // tire_volume
f32 gOptionsVideoVolume;   // video_volume
s32 gOptionsRaceMusicEnabled;   // race_music_enabled
s32 gOptionsSoundQuality;   // quality
static MenuItem lbl_804987A0;

extern "C" {

void HideSoundMenuGroups(void) {
    if (lbl_8055BB68 == 0) {
        UIHideGroup(0x1F);
    }
    UIHideGroup(1);
}

void fn_8023CA50(void) {}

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
    SetSoundOption(gOptionsSoundQuality);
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

int fn_8023CB80(void) {
    fn_80236900();
    return 1;
}

static const MenuDesc gImageTestMenu = {"imgtest.lyt", 0, 0, 0, 0};

void InitializeSoundMenu(void) {
    MenuItem items[] = {
        MenuItem(lbl_8055B860, 6, 0, -1, 0x1B),
        MenuItem(lbl_8055B860, 6, 0, -2, 0xD),
        lbl_804987A0,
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
            opts.ResetPreview(gOptionsSpotterVolume, music);
        }
        MenuStrList list;
        int i;
        StringListInit(&list, 0x11, 0x20);
        for (i = 0; i < 0x11; i++) {
            StringListAdd(&list, "SOUND", 0);
        }
        {
            MenuItem items[] = {
                MenuItem(lbl_8055BAC0, 8, (void*)HideSoundMenuGroups, 0, 0),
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
                MenuItem(lbl_8055B860, 6, (void*)fn_8023CB80, -1, 0x1B),
                MenuItem(lbl_8055BABC, 8, (void*)fn_8023CA50, 1, 0),
                MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
                lbl_804987A0,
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
        fn_8022D2BC(&list, -1);
    }
}
}

extern "C" void fn_8023D1C0(void) {
    lbl_8055BB68 = 0;
    ShowSoundMenu("sound.lyt");
    lbl_8055BB68 = 2;
}

void SoundOptions::Unk24(gxCanvas*) {}

void SoundOptions::Enter(void) {
    fn_80221EA0(this, 2, mixer, 4);
    fn_80221EA0(this, 0, fx, 4);
    fn_80221EA0(this, 1, quality, 4);
    fn_80221EA0(this, 3, music, 4);
    fn_80221EA0(this, 4, announcer, 4);
    fn_80221EA0(this, 5, tire, 4);
    fn_80221EA0(this, 6, video, 4);
    UpdateMixerName();
}

void SoundOptions::Changed(int item, void* value) {
    switch (item) {
    case 2:
        if (*mixer >= GetMixerCount()) {
            *mixer = GetMixerCount() - 1;
        }
        SetCurrentSoundOption(*mixer);
        UpdateMixerName();
        break;
    case 3:
        SetMusicPlayerVolume(*music);
        break;
    case 0:
        SetEffectsVolume(*fx);
        break;
    case 1:
        SetSoundOption(*quality);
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
