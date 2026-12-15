// Input bindings (0x801A75B4-0x801A9660): named controls ("Joystick Up", "Key_SPACE", ...) for the
// pads, keyboard and mouse, their current and previous-frame values, edge detection, reading and
// writing them as option strings and finding the control the player is pressing. Names are guesses
// apart from the strings.
// Talks to: options, eventq; used by controls.
#include <string.h>
#include "game/common.h"
#include "game/keybd.h"
#include "game/eventq.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/binding.h"
#include "game/locstring.h"
#include "game/joy.h"
#include "game/strcopy.h"


struct Mouse {
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
    u8 button0_down;  // offset 0x8
    u8 button1_down;  // offset 0x9
    u8 button2_down;  // offset 0xA
};

struct BindEntry {
    const char* name;   // offset 0x0
    const char* label;  // offset 0x4
    s32 type;           // offset 0x8
    s32 code;           // offset 0xC
    u8 key;             // offset 0x10
    u8 pad11[0x14 - 0x11];
    u8 used;  // offset 0x14
    u8 pad15[0x18 - 0x15];
};

struct NamePair {
    const char* name;
    const char* text;
};

extern "C" {
u8 ScanCodeToKey(int key);
int ReadBindingJoyStatus(JoyStatus* out, int chan);
void LoadOptionString(int section, const char* key, char* out, int len);
void SetOptionString(int section, const char* name, const char* text);
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
}

// This unit's data, in the target's order (names from the symbol map).
extern "C" {

// DUMP_DATA gBindingNameAliases {cstr,cstr}
extern const NamePair gBindingNameAliases[21] = {
#include "dumpdata/gBindingNameAliases.inc"
};

// DUMP_DATA gBindEntries {cstr,cstr,s32,s32,u8,u8[3],u8,u8[3]}
BindEntry gBindEntries[0x7A] = {
#include "dumpdata/gBindEntries.inc"
};
}

u8 gKeyboardBindingsDisabled;          // keyboard disabled
BindEntry* gBindableControls;  // the bindable controls
s32 gBindEntryCount;         // how many
s8 gKeyCodesFilled;          // key codes filled in

static JoyStatus gCurrentPads[4];  // current pads
static JoyStatus gPreviousPads[4];  // last frame's
static Mouse gMouse;  // current mouse
static Mouse gLastMouseState;  // last frame's

static LocString s_joyAXPlus("ControlStrings:JoyAXPlus");
static LocString s_joyAYPlus("ControlStrings:JoyAYPlus");
static LocString s_joyBXPlus("ControlStrings:JoyBXPlus");
static LocString s_joyBYPlus("ControlStrings:JoyBYPlus");
static LocString s_joyAXMinus("ControlStrings:JoyAXMinus");
static LocString s_joyAYMinus("ControlStrings:JoyAYMinus");
static LocString s_joyBXMinus("ControlStrings:JoyBXMinus");
static LocString s_joyBYMinus("ControlStrings:JoyBYMinus");
static LocString s_joyALeft("ControlStrings:JoyALeft");
static LocString s_joyARight("ControlStrings:JoyARight");
static LocString s_joyAUp("ControlStrings:JoyAUp");
static LocString s_joyADown("ControlStrings:JoyADown");
static LocString s_joyBLeft("ControlStrings:JoyBLeft");
static LocString s_joyBRight("ControlStrings:JoyBRight");
static LocString s_joyBUp("ControlStrings:JoyBUp");
static LocString s_joyBDown("ControlStrings:JoyBDown");
static LocString s_button1("ControlStrings:Button1");
static LocString s_button2("ControlStrings:Button2");
static LocString s_button3("ControlStrings:Button3");
static LocString s_button4("ControlStrings:Button4");
static LocString s_button5("ControlStrings:Button5");
static LocString s_button6("ControlStrings:Button6");
static LocString s_button7("ControlStrings:Button7");
static LocString s_button8("ControlStrings:Button8");
static LocString s_button9("ControlStrings:Button9");
static LocString s_button10("ControlStrings:Button10");
static LocString s_button11("ControlStrings:Button11");
static LocString s_button12("ControlStrings:Button12");
static LocString s_button13("ControlStrings:Button13");
static LocString s_button14("ControlStrings:Button14");
static LocString s_button15("ControlStrings:Button15");
static LocString s_button16("ControlStrings:Button16");
static LocString s_povLeft("ControlStrings:POVLeft");
static LocString s_povRight("ControlStrings:POVRight");
static LocString s_povFront("ControlStrings:POVFront");
static LocString s_povBack("ControlStrings:POVBack");
static LocString s_povAny("ControlStrings:POVAny");
static LocString s_mouseUp("ControlStrings:MouseUp");
static LocString s_mouseDown("ControlStrings:MouseDown");
static LocString s_mouseLeft("ControlStrings:MouseLeft");
static LocString s_mouseRight("ControlStrings:MouseRight");
static LocString s_mouseButtonLeft("ControlStrings:MouseButtonLeft");
static LocString s_mouseButtonMiddle("ControlStrings:MouseButtonMiddle");
static LocString s_mouseButtonRight("ControlStrings:MouseButtonRight");
static LocString s_keySHIFT("ControlStrings:KeySHIFT");
static LocString s_keyCTRL("ControlStrings:KeyCTRL");
static LocString s_keyRSHIFT("ControlStrings:KeyRSHIFT");
static LocString s_keyRCTRL("ControlStrings:KeyRCTRL");
static LocString s_keyINS("ControlStrings:KeyINS");
static LocString s_keyDEL("ControlStrings:KeyDEL");
static LocString s_keySPACE("ControlStrings:KeySPACE");
static LocString s_keyUP("ControlStrings:KeyUP");
static LocString s_keyDOWN("ControlStrings:KeyDOWN");
static LocString s_keyLEFT("ControlStrings:KeyLEFT");
static LocString s_keyRIGHT("ControlStrings:KeyRIGHT");
static LocString s_unknown("ControlStrings:Unknown\0");

extern "C" {

void InitializeInputBindings(void);
f32 GetJoystickAxisValue(const Binding* binding);
f32 GetPrevBindingAxis(const Binding* binding);
int WasBindingPressed(const Binding* binding);
int IsBindingPressed(const Binding* binding);
int IsDigitalBinding(Binding* binding);
int ControlExists(const Binding* binding);
void GetBindingName(char* out, int len, Binding* binding);
void BindInputToDevice(Binding* binding, const char* name);
void CopyBindingEntry(Binding* binding, BindEntry* entry);
BindEntry* FindMatchingBindingEntry(Binding* binding);

const NamePair* FindInputBindingByName(const char* name) {
    const NamePair* p = gBindingNameAliases;
    for (int i = 0; i < 21; i++, p++) {
        if (!strcasecmp(p->name, name)) {
            return p;
        }
    }
    return 0;
}

void InitializeInputBindings(void) {
    if (!gKeyCodesFilled) {
        gBindEntries[73].key = ScanCodeToKey(0x1E);
        gBindEntries[74].key = ScanCodeToKey(0x30);
        gBindEntries[75].key = ScanCodeToKey(0x2E);
        gBindEntries[76].key = ScanCodeToKey(0x20);
        gBindEntries[77].key = ScanCodeToKey(0x12);
        gBindEntries[78].key = ScanCodeToKey(0x21);
        gBindEntries[79].key = ScanCodeToKey(0x22);
        gBindEntries[80].key = ScanCodeToKey(0x23);
        gBindEntries[81].key = ScanCodeToKey(0x17);
        gBindEntries[82].key = ScanCodeToKey(0x24);
        gBindEntries[83].key = ScanCodeToKey(0x25);
        gBindEntries[84].key = ScanCodeToKey(0x26);
        gBindEntries[85].key = ScanCodeToKey(0x32);
        gBindEntries[86].key = ScanCodeToKey(0x31);
        gBindEntries[87].key = ScanCodeToKey(0x18);
        gBindEntries[88].key = ScanCodeToKey(0x10);
        gBindEntries[89].key = ScanCodeToKey(0x13);
        gBindEntries[90].key = ScanCodeToKey(0x1F);
        gBindEntries[91].key = ScanCodeToKey(0x16);
        gBindEntries[92].key = ScanCodeToKey(0x2F);
        gBindEntries[93].key = ScanCodeToKey(0x11);
        gBindEntries[94].key = ScanCodeToKey(0x2D);
        gBindEntries[95].key = ScanCodeToKey(0x15);
        gBindEntries[96].key = ScanCodeToKey(0x2C);
        gBindEntries[97].key = ScanCodeToKey(0x7);
        gBindEntries[98].key = ScanCodeToKey(0x8);
        gBindEntries[99].key = ScanCodeToKey(0x9);
        gBindEntries[100].key = ScanCodeToKey(0xA);
        gBindEntries[101].key = ScanCodeToKey(0xB);
        gBindEntries[102].key = ScanCodeToKey(0x1A);
        gBindEntries[103].key = ScanCodeToKey(0x1B);
        gBindEntries[104].key = ScanCodeToKey(0x27);
        gBindEntries[105].key = ScanCodeToKey(0x28);
        gBindEntries[106].key = ScanCodeToKey(0x33);
        gBindEntries[107].key = ScanCodeToKey(0x34);
        gBindEntries[108].key = ScanCodeToKey(0x35);
        gBindEntries[109].key = ScanCodeToKey(0xC);
        gBindEntries[110].key = ScanCodeToKey(0xD);
        gKeyCodesFilled = 1;
    }
    gBindableControls = gBindEntries;
    gBindEntryCount = 0x7A;
}

void InitializeJoyStatus(int reset) {
    s32 x;
    s32 y;
    s32 buttons;
    if (reset) {
        JoyStatus* p = gCurrentPads;
        for (int i = 0; i < 4; i++, p++) {
            memset(p, 0, sizeof(*p));
            ReadBindingJoyStatus(p, i);
        }
    }
    GetMouseState(&x, &y, &buttons);
    s32 w = gScreenWidth / 2;
    gMouse.x = (f32)(x - w) / (f32)w;
    gMouse.y = (f32)(y - (gScreenHeight / 2)) / (f32)(gScreenHeight / 2);
    gMouse.button0_down = buttons & 1;
    gMouse.button1_down = (buttons >> 1) & 1;
    gMouse.button2_down = (buttons >> 2) & 1;
}

void SaveInputBinding(Binding* binding, const char* key, int section) {
    char buf[32] = {0};
    GetBindingName(buf, sizeof(buf), binding);
    LoadOptionString(section, key, buf, sizeof(buf));
    BindInputToDevice(binding, buf);
}

void SaveBinding(Binding* binding, const char* key, int section) {
    char buf[32];
    GetBindingName(buf, sizeof(buf), binding);
    SetOptionString(section, key, buf);
}

void ResetInputBindState(void) {
    gMouse.x = 0.0f;
    gMouse.y = 0.0f;
    gMouse.button2_down = 0;
    gMouse.button1_down = 0;
    gMouse.button0_down = 0;
    InitializeJoyStatus(1);
    InitializeJoyStatus(1);
    for (int i = 0; i < 4; i++) {
        gPreviousPads[i] = gCurrentPads[i];
    }
    gLastMouseState = gMouse;
}

int FindValidInputBinding(Binding* out) {
    InitializeInputBindings();
    for (int i = 0; i < gBindEntryCount; i++) {
        if (!gBindableControls[i].used) {
            Binding b;
            b.pad = 0;
            b.latched = 0;
            CopyBindingEntry(&b, &gBindableControls[i]);
            if (b.type != 5 && b.type != 6) {
                if (IsDigitalBinding(&b)) {
                    if (IsBindingPressed(&b) && !WasBindingPressed(&b)) {
                        *out = b;
                        return 1;
                    }
                } else {
                    f32 v = GetJoystickAxisValue(&b);
                    if ((f32)__fabs(GetPrevBindingAxis(&b)) < 0.25 && v > 0.5f) {
                        *out = b;
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

void BindInputKey(const char* key, const char* name, int section) {
    Binding b;
    b.pad = 0;
    b.latched = 0;
    BindInputToDevice(&b, name);
    SaveBinding(&b, key, section);
}

void GetBindingText(char* out, int len, Binding* binding) {
    BindEntry* entry = FindMatchingBindingEntry(binding);
    if (entry) {
        const NamePair* p = FindInputBindingByName(entry->name);
        if (p) {
            SafeStrCopy(out, p->text, len);
        } else {
            SafeStrCopy(out, entry->label ? entry->label : (const char*)&entry->key, len);
        }
    } else {
        SafeStrCopy(out, "Unknown", len);
    }
    out[len - 1] = 0;
}

void EnableKeyboardBindings(void) { gKeyboardBindingsDisabled = 0; }

f32 GetJoystickAxisValue(const Binding* binding) {
    if (!ControlExists(binding)) {
        return 0.0f;
    }
    JoyStatus* pad_state = &gCurrentPads[binding->pad];
    switch (binding->type) {
    case 2:
        switch (binding->code) {
        case 0:
            return MaxF(0.0f, -pad_state->x);
        case 1:
            return MaxF(0.0f, pad_state->x);
        case 2:
            return MaxF(0.0f, -pad_state->y);
        case 3:
            return MaxF(0.0f, pad_state->y);
        case 4:
            return MaxF(0.0f, -pad_state->ax3);
        case 5:
            return MaxF(0.0f, pad_state->ax3);
        case 6:
            return MaxF(0.0f, -pad_state->ax2);
        case 7:
            return MaxF(0.0f, pad_state->ax2);
        case 8:
            return MaxF(0.0f, -pad_state->ax4);
        case 9:
            return MaxF(0.0f, pad_state->ax4);
        case 10:
            return MaxF(0.0f, -pad_state->ax5);
        case 11:
            return MaxF(0.0f, pad_state->ax5);
        case 12:
            return MaxF(0.0f, -pad_state->ax6);
        case 13:
            return MaxF(0.0f, pad_state->ax6);
        case 14:
            return MaxF(0.0f, -pad_state->ax7);
        case 15:
            return MaxF(0.0f, pad_state->ax7);
        case 16:
            return 0.5f * (1.0f - pad_state->x);
        case 17:
            return 0.5f * (1.0f - pad_state->y);
        case 18:
            return 0.5f * (1.0f - pad_state->ax3);
        case 19:
            return 0.5f * (1.0f - pad_state->ax2);
        case 20:
            return 0.5f * (1.0f - pad_state->ax4);
        case 21:
            return 0.5f * (1.0f - pad_state->ax5);
        case 22:
            return 0.5f * (1.0f - pad_state->ax6);
        case 23:
            return 0.5f * (1.0f - pad_state->ax7);
        case 24:
            return 0.5f * (1.0f + pad_state->x);
        case 25:
            return 0.5f * (1.0f + pad_state->y);
        case 26:
            return 0.5f * (1.0f + pad_state->ax3);
        case 27:
            return 0.5f * (1.0f + pad_state->ax2);
        case 28:
            return 0.5f * (1.0f + pad_state->ax4);
        case 29:
            return 0.5f * (1.0f + pad_state->ax5);
        case 30:
            return 0.5f * (1.0f + pad_state->ax6);
        case 31:
            return 0.5f * (1.0f + pad_state->ax7);
        }
        break;
    case 3:
        if (binding->code >= 0 && (u32)binding->code < 32) {
            return pad_state->buttons[binding->code] ? 1.0f : 0.0f;
        }
        break;
    case 4:
        return (pad_state->dir & binding->code) ? 1.0f : 0.0f;
    case 5:
        switch (binding->code) {
        case 0:
            return MaxF(0.0f, -gMouse.x);
        case 1:
            return MaxF(0.0f, gMouse.x);
        case 2:
            return MaxF(0.0f, -gMouse.y);
        case 3:
            return MaxF(0.0f, gMouse.y);
        case 4:
            return 0.5f * (1.0f - gMouse.x);
        case 6:
            return 0.5f * (1.0f - gMouse.y);
        case 5:
            return 0.5f * (1.0f + gMouse.x);
        case 7:
            return 0.5f * (1.0f + gMouse.y);
        }
        break;
    case 6:
        switch (binding->code) {
        case 0:
            return gMouse.button0_down ? 1.0f : 0.0f;
        case 2:
            return gMouse.button1_down ? 1.0f : 0.0f;
        case 1:
            return gMouse.button2_down ? 1.0f : 0.0f;
        }
        break;
    case 1:
        if (!gKeyboardBindingsDisabled) {
            return IsKeyDown(binding->key) ? 1.0f : 0.0f;
        }
        break;
    }
    return 0.0f;
}

f32 GetPrevBindingAxis(const Binding* binding) {
    if (binding->type == 1) {
        return 0.0f;
    }

    int pad = binding->pad;
    JoyStatus saved = gCurrentPads[pad];
    Mouse m = gMouse;
    gCurrentPads[pad] = gPreviousPads[pad];
    gMouse = gLastMouseState;
    f32 result = GetJoystickAxisValue(binding);
    gCurrentPads[pad] = saved;
    gMouse = m;
    return result;
}

int WasBindingPressed(const Binding* binding) {
    if (binding->type == 1) {
        return 0;
    }

    int pad = binding->pad;
    JoyStatus saved = gCurrentPads[pad];
    Mouse m = gMouse;
    gCurrentPads[pad] = gPreviousPads[pad];
    gMouse = gLastMouseState;
    int result = IsBindingPressed(binding);
    gCurrentPads[pad] = saved;
    gMouse = m;
    return result;
}

int IsBindingPressed(const Binding* binding) { return GetJoystickAxisValue(binding) > 0.2f; }

int IsBindingJustPressed(Binding* binding) {
    switch (binding->type) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        if (IsBindingPressed(binding)) {
            if (!binding->latched) {
                binding->latched = 1;
                return 1;
            }
        } else {
            binding->latched = 0;
            return 0;
        }
        break;
    }
    return 0;
}

int IsDigitalBinding(Binding* binding) {
    return binding->type == 1 || binding->type == 3 || binding->type == 4 || binding->type == 6;
}

int ControlExists(const Binding* binding) {
    s32 type = binding->type;
    JoyInfo info = gCurrentPads[binding->pad].info;
    if (type == 4) {
        return (info.hold >> 15) & 1;
    }
    if (type == 3) {
        return (info.bits & (1 << binding->code)) != 0;
    }
    if (type == 2) {
        switch (binding->code) {
        case 0:
        case 1:
        case 16:
        case 24:
            return (info.hold >> 0) & 1;
        case 2:
        case 3:
        case 17:
        case 25:
            return (info.hold >> 1) & 1;
        case 4:
        case 5:
        case 18:
        case 26:
            return (info.hold >> 3) & 1;
        case 6:
        case 7:
        case 19:
        case 27:
            return (info.hold >> 2) & 1;
        case 8:
        case 9:
        case 20:
        case 28:
            return (info.hold >> 4) & 1;
        case 10:
        case 11:
        case 21:
        case 29:
            return (info.hold >> 5) & 1;
        case 12:
        case 13:
        case 22:
        case 30:
            return (info.hold >> 6) & 1;
        case 14:
        case 15:
        case 23:
        case 31:
            return (info.hold >> 7) & 1;
        default:
            GamePanic("ControlExists: unhandled axis %d", binding->code);
            return 0;
        }
    }
    return type != 0;
}

int GetControlCount(void*) {
    InitializeInputBindings();
    return 21;
}

void BindInputByIndex(Binding* binding, int i) {
    char unused[32] = {0};
    BindInputToDevice(binding, gBindingNameAliases[i].name);
}

void GetBindingName(char* out, int len, Binding* binding) {
    BindEntry* entry = FindMatchingBindingEntry(binding);
    if (entry) {
        strncpy(out, entry->name, len);
    } else {
        out[0] = 0;
    }
    out[len - 1] = 0;
}

void BindInputToDevice(Binding* binding, const char* name) {
    InitializeInputBindings();
    for (int i = 0; i < gBindEntryCount; i++) {
        if (!strcasecmp(gBindableControls[i].name, name)) {
            CopyBindingEntry(binding, &gBindableControls[i]);
            return;
        }
    }
    binding->type = 0;
}

void CopyBindingEntry(Binding* binding, BindEntry* entry) {
    binding->type = entry->type;
    switch (binding->type) {
    case 2:
        binding->code = entry->code;
        break;
    case 3:
        binding->code = entry->code;
        break;
    case 5:
        binding->code = entry->code;
        break;
    case 6:
        binding->code = entry->code;
        break;
    case 4:
        binding->code = entry->code;
        break;
    case 1:
        binding->key = entry->code;
        break;
    }
}

BindEntry* FindMatchingBindingEntry(Binding* binding) {
    InitializeInputBindings();
    int n = gBindEntryCount;
    for (int i = 0; i < n; i++) {
        BindEntry* e = &gBindableControls[i];
        if (binding->type == e->type) {
            switch (binding->type) {
            case 2:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case 4:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case 3:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case 5:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case 6:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case 1:
                if (binding->key == (u8)e->code) {
                    return &gBindableControls[i];
                }
                break;
            }
        }
    }
    return 0;
}
}
