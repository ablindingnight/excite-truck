// Controller options menu (0x80263080-0x80263F30, "contunified.lyt"): a rumble and a speaker toggle
// for each of two controllers, saved to the "force_feedback" / "controller_speaker" options, and a
// "decide" button. The items are menu states. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/menu.h"
#include "game/menustate.h"

extern "C" {
const char* GetLocalizedString(const char* key);  // localize
void DrawStyledText(int style, int x, int y, int z, int w, int h, const char* text, int color, int a, f32 scale);
}

static inline void DrawText(const MenuState& menu, int style, int dx, int dy, const char* key, int color) {
    int x, y, w, h;
    h = menu.h;
    w = menu.w;
    y = menu.y;
    x = menu.x;
    DrawStyledText(style, x + dx, y + dy, 0, w, h, GetLocalizedString(key), color, 0, 1.0f);
}

class Sound {
public:
    virtual ~Sound(void);
    void Play(void) {
        play = 1;
        b4B = 0;
        b4A = 0;
    }
    void SetMask(u32 m) {
        mask = m;
        b4F = 1;
    }
    void SetVolume(f32 v) {
        if (v != vol) {
            volDirty = 1;
            vol = v;
        }
    }

    f32 pitch;  // offset 0x4
    f32 vol;    // offset 0x8
    u8 padC[0x14 - 0xC];
    u32 mask;   // offset 0x14
    u8 pad18[0x49 - 0x18];
    u8 play;      // offset 0x49
    u8 b4A;       // offset 0x4A
    u8 b4B;       // offset 0x4B
    u8 b4C;       // offset 0x4C
    u8 volDirty;  // offset 0x4D
    u8 b4E;       // offset 0x4E
    u8 b4F;       // offset 0x4F
};

// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
extern "C" {
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);
void UpdateUIPulse(int a);
s32 gTextGetFont(const char* name);  // load font
void ReleaseGTextFont(s32 font);
Sound* CreateSound2D(const char* name, int flags);
void SyncOptionBool(int section, const char* name, bool* v);
void SetOptionBooleanValue(int section, const char* name, bool v);
s32 GetMilliseconds(void);  // milliseconds
void SetRemoteRumble(int ch, f32 a, f32 b);
int fn_802E8D84(void);
int MemCardSystemSave(void);
void StopRumble(int ch);
int CountActiveControllers(void);
void GamePanic(const char* fmt, ...);
extern char lbl_8055B860[8];
}

ModuleTag lbl_8055F428;
static MenuItem lbl_80498F40;
u32 lbl_8055F430 = ARGB(0x7F, 0, 0, 0);
int gControllerRow;      // the selected row
int gLastControllerRow = 4;  // the last row

// The "decide" row: confirms the menu.
class DecideItem : public MenuState {
public:
    DecideItem(void) { selected = 0; }
    virtual ~DecideItem(void) {}
    virtual void Exit(void) {}
    virtual void Update(void) {
        if (gControllerRow == gLastControllerRow) {
            selected = 1;
        } else {
            selected = 0;
        }
    }
    virtual void Draw(void) { DrawText(*this, 0x12, 0, 0, "UIOptions:DECIDE", selected); }

    int selected;  // offset 0x18
};

// An on/off option row.
class OptionItem : public MenuState {
public:
    OptionItem(void) {
        selected = 0;
        value = 1;
        focused = 0;
        font = gTextGetFont("uifnt_o.gtx");
    }
    virtual ~OptionItem(void) {
        ReleaseGTextFont(font);
        font = 0;
    }
    virtual void Unk60(void) {}
    virtual void Exit(void) {}
    virtual void Save(void) {}
    virtual int Key(int key) {
        if (focused) {
            switch (key) {
            case 0x125:
                if (!value) {
                    value = 1;
                }
                break;
            case 0x127:
                if (value) {
                    value = 0;
                }
                break;
            }
        }
        return 0;
    }
    virtual void Update(void) {
        if (gControllerRow == index) {
            selected = 1;
            focused = 1;
        } else {
            selected = 0;
            focused = 0;
        }
    }
    virtual void Draw(void) {
        int on;
        int off;
        if (focused) {
            if (value) {
                on = 3;
                off = 0;
            } else {
                on = 0;
                off = 3;
            }
        } else {
            if (value) {
                on = 2;
                off = 0;
            } else {
                on = 0;
                off = 2;
            }
        }
        if (index % 2 != 0) {
            DrawText(*this, 0xC9, 0, 0, "UIOptions:SPEAKER", selected);
        } else {
            DrawText(*this, 0xC9, 0, 0, "UIOptions:RUMBLE", selected);
        }
        DrawText(*this, 0xCA, 345, 2, "UIOptions:ENABLE", on);
        DrawText(*this, 0xCA, 445, 2, "UIOptions:DISABLE", off);
    }

    s32 font;      // offset 0x18
    int selected;  // offset 0x1C
    int index;     // offset 0x20
    int pad;       // offset 0x24 (the controller)
    bool value;    // offset 0x28
    bool focused;  // offset 0x29
};

class RumbleItem : public OptionItem {
public:
    RumbleItem(void) { start = -1000.0f; }
    virtual void Load(int pad) {
        this->pad = pad;
        index = pad * 2;
        SyncOptionBool(pad + 8, "force_feedback", &value);
    }
    virtual void Save(void) { SetOptionBooleanValue(pad + 8, "force_feedback", value); }
    virtual int Key(int key) {
        if (focused) {
            switch (key) {
            case 0x125:
                if (!value) {
                    value = 1;
                    start = (f32)GetMilliseconds() / 1000.0f;
                }
                break;
            case 0x127:
                if (value) {
                    value = 0;
                }
                break;
            }
        }
        return OptionItem::Key(key);
    }
    virtual void Update(void) {
        if ((f32)GetMilliseconds() / 1000.0f - start < 0.5f) {
            // NOTE (form unproven, verdict: legitimate source; Codex locator lead, 2026-11-04): the two named argument locals give the original's
            // load order (both floats before pad); a const or literal form loads pad first.
            f32 strength = 1.0f;
            f32 stopLevel = 0.0f;
            SetRemoteRumble(pad, strength, stopLevel);
        } else {
            SetRemoteRumble(pad, 0.0f, 0.0f);
        }
        OptionItem::Update();
    }

    f32 start;  // offset 0x2C
};

class SpeakerItem : public OptionItem {
public:
    SpeakerItem(void) {
        changed = 0;
        mask = 0;
        sound = CreateSound2D("a_accept.sfx", 0);
        if (sound) {
            sound->SetVolume(1.0f);
        } else {
            GamePanic("Invalid sound file in SpeakerControl");
        }
    }
    virtual ~SpeakerItem(void) {
        if (sound) {
            delete sound;
        }
    }
    virtual void Load(int pad) {
        this->pad = pad;
        index = pad * 2 + 1;
        SyncOptionBool(pad + 8, "controller_speaker", &value);
        mask |= 1 << this->pad;
    }
    virtual void Save(void) { SetOptionBooleanValue(pad + 8, "controller_speaker", value); }
    virtual int Key(int key) {
        if (focused) {
            switch (key) {
            case 0x125:
                if (!value) {
                    value = 1;
                    changed = 1;
                }
                break;
            case 0x127:
                if (value) {
                    value = 0;
                }
                break;
            }
        }
        return OptionItem::Key(key);
    }
    virtual void Update(void) {
        if (changed) {
            changed = 0;
            sound->SetMask(mask);
            sound->Play();
        }
        OptionItem::Update();
    }

    bool changed;  // offset 0x2A
    u32 mask;      // offset 0x2C
    Sound* sound;  // offset 0x30
};

extern "C" {

int PreviousControlPage(void) {
    if (--gControllerRow < 0) {
        gControllerRow = 0;
    }
    UpdateUIPulse(0);
    return 0;
}

int SelectNextControllerRow(void) {
    if (++gControllerRow > gLastControllerRow) {
        gControllerRow = gLastControllerRow;
    }
    UpdateUIPulse(0);
    return 0;
}

int IsLastControllerRow(void) { return gControllerRow == gLastControllerRow; }

void MenuDoControlUnified(void) {
    RumbleItem rumble[2];
    SpeakerItem speaker[2];
    for (int i = 0; i < 2; i++) {
        rumble[i].Load(i);
        speaker[i].Load(i);
    }
    DecideItem decide;
    MenuItem items[] = {
        MenuItem("c1rumble", 5, &rumble[0], 0, 0),
        MenuItem("c1speaker", 5, &speaker[0], 0, 0),
        MenuItem("c2rumble", 5, &rumble[1], 0, 0),
        MenuItem("c2speaker", 5, &speaker[1], 0, 0),
        MenuItem("decide", 5, &decide, 0, 0),
        MenuItem(lbl_8055B860, 6, (void*)PreviousControlPage, 0, 0x126),
        MenuItem(lbl_8055B860, 6, (void*)SelectNextControllerRow, 0, 0x128),
        MenuItem(lbl_8055B860, 6, (void*)IsLastControllerRow, -2, 13),
        MenuItem(lbl_8055B860, 6, NULL, -1, 27),
        lbl_80498F40,
    };
    MenuDesc desc = {"contunified.lyt", items, NULL, 0, 0};
    switch (UIDoMappedDialog(&desc, -999, -999, 1)) {
    case -2:
        for (int i = 0; i < 2; i++) {
            rumble[i].Save();
            speaker[i].Save();
        }
        if (fn_802E8D84()) {
            MemCardSystemSave();
        }
        for (int i = 0; i < CountActiveControllers(); i++) {
            StopRumble(i);
        }
    case -1:
        gControllerRow = 0;
        break;
    default:
        GamePanic("MenuDoControlUnified: invalid return value from dialog!");
        break;
    }
}

}  // extern "C"
