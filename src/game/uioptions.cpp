// Options menu (0x802399AC-0x8023B5E0, "options.lyt" / "options_uni.lyt"): the main options screen
// (sound, screen, controller, extras, soundtracks, credits, aspect ratio, audio, erase data, units,
// stats) and the universal options page with its widgets: aspect ratio and audio mode lists, music and
// sound effect sliders, the track music choice, the icon set and the erase-data button. Names are
// guesses apart from the strings.
#include "game/common.h"
#include "game/menu.h"
#include <stdarg.h>
#include "game/menuwidget.h"
#include "game/menuwidget_inl.h"

void* operator new[](size_t size, const char* tag);

#include "game/menustate.h"

#include "game/slideritem.h"

inline MenuItem::MenuItem(const char* n, f32* v, const MenuRange& r) {
    type = 9;
    name = n;
    data = v;
    arg0 = *(const int*)&r.lo;
    arg1 = *(const int*)&r.hi;
}

// Retail-proven cast (user 2026-11-16: genuine, spelling unproven): same form as tunemenu's Slider (see the aids audit note there); union locals and
// the MenuItem(n, v, MenuRange) constructor both give 99.82, the cast on the parameters is exact.
static inline MenuItem VolumeItem(const char* n, f32* v, f32 lo, f32 hi) {
    return MenuItem(n, 9, v, *(int*)&lo, *(int*)&hi);
}

int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int slot);
void IdentClearSlot(void);

extern "C" {
int IsChallengePathDone(int a);
int UIGroupIsVisible(int sound);
void UIHideGroup(int sound);
void UIShowGroup(int sound);
void UIDisableGroup(int sound);
void UIEnableGroup(int sound);
int UIGetMenuIndex(void);
void UISetMenuIndex(int a);
const char* GetLocalizedString(const char* key);  // localized string
int ShowYesNoDialogSimple(const char* head, const char* body, int a);
void fn_80236914(int which, f32* out, f32 t);
void ValidatePlayerName(int slot);
void fn_8023D1C0(void);
void LoadDisplayLayout(void);
void LoadAudioLayout(void);
void ShowControlsMenu(int);
void CreateAdjustMenu(void);
void fn_80278A24(void);
void ShowUnlockMenu(void);
void ShowUnitsMenu(void);
void fn_8024C370(void);
void ShowStatsMenu(void);
void GamePanic(const char* fmt, ...);
void DebugPrint(const char* fmt, ...);
int HasMp3Tracks(void);
s32 GetTrackMusicMode(void);
void SetTrackMusicMode(s32 mode);
void SetEffectsVolume(f32 v);
void SetMusicPlayerVolume(f32 v);
void SetDisplayType(s32 mode);
void MixerSetSoundMode(s32 mode);
s32 GetDisplayType(void);
s32 GetSoundMode(void);
void GetOrSetOptionFloat(int section, const char* key, f32* v);
void SetOptionFloatValue(int section, const char* key, f32 v);
void SyncOptionInt(int section, const char* key, s32* v);
void SetOptionInt(int section, const char* key, s32 v);
u8 IsCareerPathFullyUnlocked(int a);
int fn_802E8D84(void);
void MemCardSystemSave(void);
void UnloadAllSlotPaths(void);
void InitializeCareerEvents(void);
void MenuDoControlUnified(void);
void ShowCredits(int a, int b, int c);
void UpdateUIPulse(int a);
void SetWidgetWindowResult(int a);
void DrawStyledText(int id, int x, int y, int z, int w, int h, const char* s, int sel, int extra, f32 scale);
void* gTextGetFont(const char* font);
void ReleaseGTextFont(void* font);
int ConfirmEraseBody(int unused);
int fn_802399AC(void);
extern char lbl_8055BABC[4];
extern char lbl_8055BAB8[4];
extern char lbl_8055B860[8];
}

// The options values behind the universal page, with the values on entry.
struct OptValues {
    OptValues(void) {}
    s32 aspect;     // offset 0x0
    s32 aspectOld;  // offset 0x4
    s32 audio;      // offset 0x8
    s32 audioOld;   // offset 0xC
    f32 music;      // offset 0x10
    f32 sfx;        // offset 0x14
    s32 track;      // offset 0x18
    s32 trackOld;   // offset 0x1C
    s32 icon;       // offset 0x20
};


// A choice list drawn with its own font (the aspect ratio).
class VideoList : public MenuState {
public:
    VideoList(s32* v, const char* s, ...) {
        va_list ap;
        int i;
        font = gTextGetFont("uifnt_o.gtx");
        dirty = 0;
        va_start(ap, s);
        count = 0;
        do {
            count++;
        } while (va_arg(ap, const char*));
        strs = new ("VideoListCustom") const char*[count];
        va_start(ap, s);
        i = 0;
        do {
            strs[i++] = s;
            s = va_arg(ap, const char*);
        } while (s);
        value = v;
    }
    virtual ~VideoList(void) {
        delete[] strs;
        ReleaseGTextFont(font);
        font = 0;
    }
    virtual void Draw(void) {}
    virtual void Prev(void) {
        dirty = 1;
        *value = (count + *value - 1) % count;
    }
    virtual void Next(void) {
        dirty = 1;
        *value = (*value + 1) % count;
    }
    virtual int HasPrev(void) { return *value > 0; }
    virtual int HasNext(void) { return *value < count - 1; }
    virtual const char* Get(void) { return strs[*value]; }

    const char** strs;  // offset 0x18
    s32 count;          // offset 0x1C
    s32* value;         // offset 0x20
    void* font;         // offset 0x24
    u8 dirty;           // offset 0x28
};

// A list of localized choices for one value.
class ChoiceList : public MenuWidget {
public:
    ChoiceList(s32* v, const char* s, ...) {
        va_list ap;
        int i;
        va_start(ap, s);
        count = 0;
        do {
            count++;
        } while (va_arg(ap, const char*));
        strs = new ("StringMultiCustom") const char*[count];
        va_start(ap, s);
        i = 0;
        do {
            strs[i++] = s;
            s = va_arg(ap, const char*);
        } while (s);
        value = v;
    }
    virtual ~ChoiceList(void) { delete[] strs; }
    virtual void Prev(void) { *value = (count + *value - 1) % count; }
    virtual void Next(void) { *value = (*value + 1) % count; }
    virtual int HasPrevious(void) { return *value > 0; }
    virtual int HasNext(void) { return *value < count - 1; }
    virtual const char* Current(void) { return strs[*value]; }

    const char** strs;  // offset 0x10
    s32 count;          // offset 0x14
    s32* value;         // offset 0x18
};

// A choice list whose visible length can be cut down (the track music list).
class ChoiceListVar : public MenuWidget {
public:
    ChoiceListVar(s32* v, const char* s, ...) {
        va_list ap;
        int i;
        va_start(ap, s);
        count = 0;
        do {
            count++;
        } while (va_arg(ap, const char*));
        strs = new ("StringMultiCustom") const char*[count];
        va_start(ap, s);
        i = 0;
        do {
            strs[i++] = s;
            s = va_arg(ap, const char*);
        } while (s);
        total = count;
        value = v;
    }
    virtual ~ChoiceListVar(void) { delete[] strs; }
    virtual void Prev(void) { *value = (count + *value - 1) % count; }
    virtual void Next(void) { *value = (*value + 1) % count; }
    virtual int HasPrevious(void) { return *value > 0; }
    virtual int HasNext(void) { return *value < count - 1; }
    virtual const char* Current(void) { return strs[*value]; }
    virtual void SetCount(s32 n) { count = n; }
    virtual void Set(s32 v) { *value = v; }
    virtual s32 Value(void) { return *value; }

    const char** strs;  // offset 0x10
    s32 count;          // offset 0x14
    s32 total;          // offset 0x18
    s32* value;         // offset 0x1C
};

// The erase-data button: armed while the layout's cursor is on it.
class EraseButton : public MenuState {
public:
    EraseButton(void) {
        sel = 0;
        armed = 0;
    }
    virtual void Enter(void) { f18 = -1; }
    virtual void Update(void) {
        u32 on = UIGetMenuIndex() == 4;
        if (armed != on) {
            UpdateUIPulse(0);
            if (on) {
                sel = 1;
            } else {
                sel = 0;
            }
            armed = on;
        }
    }
    virtual int Key(int key) {
        switch (key) {
        case 0xD:
            if (armed && ConfirmEraseBody(0)) {
                SetWidgetWindowResult(6);
                break;
            }
            return 0;
        default:
            return 0;
        }
        return 1;
    }
    virtual void Draw(void) {
        s32 h0 = h;
        s32 w0 = w;
        s32 y0 = y;
        s32 x0 = x;
        DrawStyledText(0xCB, x0, y0, 0, w0, h0, GetLocalizedString("UIOptions:ERASEDATA"), sel, 0, 1.0f);
    }
    virtual int Armed(void);

    s32 f18;   // offset 0x18
    s32 sel;   // offset 0x1C
    u8 armed;  // offset 0x20
};

ModuleTag lbl_8055F100;
static MenuItem lbl_804986F8;
static OptValues sCur;    // lbl_8049870C
static OptValues sSaved;  // lbl_80498730
#pragma explicit_zero_data on
char lbl_8055BAB8[4] = "";  // shared empty menu-item names
char lbl_8055BABC[4] = "";
char lbl_8055BAC0[8] = "";
#pragma explicit_zero_data reset
s32 lbl_8055BAC8 = -1;
u32 lbl_8055F108 = ARGB(0x7F, 0, 0, 0);
EraseButton* gEraseButton;

// The music/sound/icon caption widgets share this base.
class OptCaption : public MenuState {
public:
    OptCaption(void) { sel = 0; }
    virtual void Enter(void) {}
    virtual void Exit(void) {}
    virtual void Update(void) {}
    virtual void Draw(void) {}
    virtual int Key(int key) { return 0; }

    s32 sel;  // offset 0x18
};

class SfxCaption : public OptCaption {
public:
    virtual void Update(void) {
        if (!gEraseButton->Armed()) {
            switch (UIGetMenuIndex()) {
            case 1:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
    }
    virtual void Draw(void) {
        s32 h0 = h;
        s32 w0 = w;
        s32 y0 = y;
        s32 x0 = x;
        DrawStyledText(0xC9, x0, y0, 0, w0, h0, GetLocalizedString("UIOptions:SFXVOLUME"), sel, 0, 1.0f);
    }
};

class MusicCaption : public OptCaption {
public:
    virtual void Update(void) {
        if (!gEraseButton->Armed()) {
            switch (UIGetMenuIndex()) {
            case 0:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
    }
    virtual void Draw(void) {
        s32 h0 = h;
        s32 w0 = w;
        s32 y0 = y;
        s32 x0 = x;
        DrawStyledText(0xC9, x0, y0, 0, w0, h0, GetLocalizedString("UIOptions:MUSICVOLUME"), sel, 0, 1.0f);
    }
};

class IconCaption : public OptCaption {
public:
    IconCaption(void) { special = 0; }
    virtual void Enter(void) {
        if (fn_802399AC() || special) {
            UIEnableGroup(6);
            UIShowGroup(6);
        } else {
            UIDisableGroup(6);
            UIHideGroup(6);
        }
    }
    virtual void Update(void) {
        if (!gEraseButton->Armed()) {
            switch (UIGetMenuIndex()) {
            case 3:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
    }
    virtual void Draw(void) {
        s32 h0 = h;
        s32 w0 = w;
        s32 y0 = y;
        s32 x0 = x;
        DrawStyledText(0xC9, x0, y0, 0, w0, h0, GetLocalizedString("UIOptions:ICONS"), sel, 0, 1.0f);
    }

    u8 special;  // offset 0x1C
};

// The race music caption: hides the track music choice while custom soundtracks are off.
class TrackCaption : public MenuState {
public:
    TrackCaption(ChoiceListVar* l) {
        list = l;
        enabled = 1;
    }
    virtual void Enter(void) {
        s32 m = GetTrackMusicMode();
        if (m == 2) {
            list->SetCount(3);
        } else {
            list->SetCount(2);
        }
        list->Set(m);
    }
    virtual void Exit(void) {}
    virtual int Key(int key) { return 0; }
    virtual void Update(void) {
        u32 en = HasMp3Tracks();
        if (en == 1) {
            UIEnableGroup(3);
        } else {
            list->Set(0);
            if (UIGetMenuIndex() == 2) {
                UISetMenuIndex(1);
            }
            UIDisableGroup(3);
        }
        if (en == 0) {
            sel = 4;
        } else {
            switch (UIGetMenuIndex()) {
            case 2:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
        if (enabled != en && en != 0) {
            list->Set(GetTrackMusicMode());
        }
        enabled = en;
    }
    virtual void Draw(void) {
        s32 h0 = h;
        s32 w0 = w;
        s32 y0 = y;
        s32 x0 = x;
        DrawStyledText(0xC9, x0, y0, 0, w0, h0, GetLocalizedString("UIOptions:RACE_MUSIC"), sel, 0, 1.0f);
    }

    s32 sel;              // offset 0x18
    ChoiceListVar* list;  // offset 0x1C
    u8 enabled;           // offset 0x20
};

class SoundCaption;
SoundCaption* lbl_8055F110;

// Plays the "sound on" cue on entry; Dolby when the audio mode allows it.
class SoundCaption : public MenuState {
public:
    SoundCaption(void) {
        lbl_8055F110 = this;
        dolby = IsCareerPathFullyUnlocked(1);
    }
    virtual ~SoundCaption(void) { lbl_8055F110 = 0; }
    virtual void Enter(void) {
        if (dolby) {
            UIShowGroup(0x1D);
        } else {
            UIHideGroup(0x1D);
        }
    }
    static int Dolby(void) {
        if (lbl_8055F110 && lbl_8055F110->dolby) {
            return 1;
        }
        return 0;
    }

    u8 dolby;  // offset 0x18
};


extern "C" {

int fn_802399AC(void) { return IsChallengePathDone(1) != 0; }

int ConfirmEraseBody(int unused) {
    int a = UIGroupIsVisible(0x1E);
    int b = UIGroupIsVisible(0x1D);
    int r;
    if (a) {
        UIHideGroup(0x1E);
    }
    if (b) {
        UIHideGroup(0x1D);
    }
    r = ShowYesNoDialogSimple(IdentGetSlotName(IdentGetCurrentSlot()), GetLocalizedString("UIOptions:CONFIRM_ERASE_BODY"), 0);
    if (b) {
        UIShowGroup(0x1D);
    }
    if (a) {
        UIShowGroup(0x1E);
    }
    return r;
}

void fn_80239A94(void) { lbl_8055BAC8 = UIGetMenuIndex(); }

void fn_80239AB8(void) { UISetMenuIndex(lbl_8055BAC8); }

void DrawOptionsScreen(void) {
    int done = 0;
    do {
        MenuItem items[] = {
            MenuItem(lbl_8055BAC0, 8, (void*)fn_80239AB8, 0, 0),
            MenuItem(lbl_8055BABC, 8, (void*)fn_80239A94, 1, 0),
            MenuItem(lbl_8055B860, 6, 0, -1, 0x1B),
            MenuItem("volume", 0, 0, 0, 0),
            MenuItem("screen", 0, 0, 8, 0),
            MenuItem("controller", 0, 0, 3, 0),
            MenuItem("extras", 0, 0, 10, 0),
            MenuItem("soundtracks", 0, 0, 11, 0),
            MenuItem("credits", 0, 0, 16, 0),
            MenuItem("aspectratio", 0, 0, 4, 0),
            MenuItem("audioquality", 0, 0, 5, 0),
            MenuItem("erasedata", 0, (void*)ConfirmEraseBody, 6, 0),
            MenuItem("units", 0, 0, 12, 0),
            MenuItem("stats", 0, 0, 13, 0),
            MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
            lbl_804986F8,
        };
        MenuDesc desc = {"options.lyt", 0, 0, 0, 0};
        desc.items = items;
        switch (UIDoMappedDialog(&desc, -999, -999, 1)) {
        case 15:
            ValidatePlayerName(IdentGetCurrentSlot());
            break;
        case 0:
            fn_8023D1C0();
            break;
        case 4:
            LoadDisplayLayout();
            break;
        case 6:
            IdentClearSlot();
            done = 1;
            break;
        case 5:
            LoadAudioLayout();
            break;
        case 3:
            ShowControlsMenu(GetLastKeyChannel());
            break;
        case 8:
            CreateAdjustMenu();
            break;
        case 16:
            fn_80278A24();
            break;
        case 9:
            ShowUnlockMenu();
            break;
        case 12:
            ShowUnitsMenu();
            break;
        case 11:
            fn_8024C370();
            break;
        case 13:
            ShowStatsMenu();
            break;
        case -2:
        case -1:
            done = 1;
            break;
        case 1:
        case 2:
        case 7:
        case 10:
        case 14:
            break;
        default:
            GamePanic("bad options return");
            break;
        }
    } while (!done);
}

int ConfirmTrackMusicChange(void) {
    if (sCur.track != sCur.trackOld && HasMp3Tracks()) {
        return ShowYesNoDialogSimple(GetLocalizedString("TrackMusic:CONFIRM_CHANGE_HEAD"), GetLocalizedString("TrackMusic:CONFIRM_CHANGE_BODY"), 0);
    }
    return 1;
}

void UpdateAudioSettings(const OptValues* v, int force) {
    SetEffectsVolume(v->sfx);
    SetMusicPlayerVolume(v->music);
    if (force || v->aspect != v->aspectOld) {
        DebugPrint("WSM: %d", v->aspect);
        SetDisplayType(v->aspect);
    }
    if (force || v->audio != v->audioOld) {
        MixerSetSoundMode(v->audio);
    }
}

int UpdateOptionsScreen(int* result) {
    UpdateAudioSettings(&sCur, 0);
    sCur.aspectOld = sCur.aspect;
    sCur.audioOld = sCur.audio;
    if (gEraseButton->Armed()) {
        UIShowGroup(0x1E);
    } else {
        UIHideGroup(0x1E);
    }
    return 0;
}
}

int EraseButton::Armed(void) { return armed; }

static const MenuDesc lbl_802FA054 = {"options_uni.lyt", 0, UpdateOptionsScreen, 0, 0};

extern "C" void ShowOptionsMenu(void) {
    int run;
    sCur.aspectOld = sCur.aspect = GetDisplayType();
    {
        VideoList aspect(&sCur.aspect, GetLocalizedString("Display:STANDARD"), GetLocalizedString("Display:WIDESCREEN"), 0);
        sCur.audioOld = sCur.audio = GetSoundMode();
        {
            ChoiceList audio(&sCur.audio, GetLocalizedString("Audio:MONO"), GetLocalizedString("Audio:STEREO"),
                             GetLocalizedString("Audio:DOLBY_PRO_LOGIC_II"), 0);
            sCur.trackOld = sCur.track = GetTrackMusicMode();
            {
                ChoiceListVar track(&sCur.track, GetLocalizedString("TrackMusic:DEFAULT_ALL"),
                                    GetLocalizedString("TrackMusic:RANDOM_ALL"), GetLocalizedString("TrackMusic:CUSTOMIZED"), 0);
                sCur.music = 1.0f;
                GetOrSetOptionFloat(4, "music_volume", &sCur.music);
                sCur.sfx = 1.0f;
                GetOrSetOptionFloat(4, "effects_volume", &sCur.sfx);
                {
                    EraseButton erase;
                    gEraseButton = &erase;
                    sCur.icon = 0;
                    SyncOptionInt(IdentGetCurrentSlot() + 0xC, "icon_set", &sCur.icon);
                    {
                        ChoiceList icons(&sCur.icon, GetLocalizedString("IconSet:NORMAL"),
                                         GetLocalizedString("IconSet:SPECIAL1"), 0);
                        SfxCaption sfx;
                        MusicCaption music;
                        TrackCaption trackCap(&track);
                        IconCaption iconCap;
                        SoundCaption sound;
                        MenuItem items[] = {
                            MenuItem(0, 5, &sound, 0, 0),
                            MenuItem("cvideo", 5, &aspect, 0, 0),
                            VolumeItem("music_volume", &sCur.music, 0.0f, 1.0f),
                            MenuItem("mvcustom", 5, &music, 0, 0),
                            VolumeItem("sfx_volume", &sCur.sfx, 0.0f, 1.0f),
                            MenuItem("sfxcustom", 5, &sfx, 0, 0),
                            MenuItem("audio", 16, 0, (MenuArg)&track, 0),
                            MenuItem("ascustom", 5, &trackCap, 0, 0),
                            MenuItem("iconset", 16, 0, (MenuArg)&icons, 0),
                            MenuItem("iconcustom", 5, &iconCap, 0, 0),
                            MenuItem("cerase", 5, &erase, 0, 0),
                            MenuItem("decide", 0, 0, -2, 0),
                            MenuItem(lbl_8055B860, 6, (void*)ConfirmTrackMusicChange, -1, 0x1B),
                            MenuItem(lbl_8055B860, 6, (void*)SoundCaption::Dolby, 0x10, 0x121),
                            lbl_804986F8,
                        };
                        MenuDesc desc = lbl_802FA054;
                        desc.items = items;
                        sSaved = sCur;
                        run = 1;
                        while (run) {
                            switch (UIDoMappedDialog(&desc, -999, -999, 1)) {
                            case -2:
                            case -1:
                                SetOptionFloatValue(4, "music_volume", sCur.music);
                                SetOptionFloatValue(4, "effects_volume", sCur.sfx);
                                SetOptionInt(IdentGetCurrentSlot() + 0xC, "icon_set", sCur.icon);
                                if (HasMp3Tracks()) {
                                    SetTrackMusicMode(sCur.track);
                                }
                                if (fn_802E8D84()) {
                                    MemCardSystemSave();
                                }
                                run = 0;
                                gEraseButton = 0;
                                break;
                            case 6:
                                UnloadAllSlotPaths();
                                IdentClearSlot();
                                InitializeCareerEvents();
                                run = 0;
                                break;
                            case 4:
                                aspect.Next();
                                break;
                            case 5:
                                audio.Next();
                                break;
                            case 3:
                                MenuDoControlUnified();
                                break;
                            case 16:
                                ShowCredits(0, 1, 0);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
}
