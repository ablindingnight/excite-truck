// Driving controls. The driver looks up each action by name in the options for the assigned Wii Remote.
// 1. Look up a name without regard to case in a table of 122 controls. An unknown name leaves
//    the action unbound. If the option itself is missing, store the current binding's name.
//    The driver assigns the controller separately. Changing a binding leaves its press latch alone.
// 2. Once driving input is ready, sample all four controller slots except while paused or
//    playing back recorded physics. A disconnected slot or a control the pad does not report
//    gives zero. Buttons and D-pad directions read as off or on. Each tilt direction reads one side of an axis.
//    Unused: a whole-axis binding would map the full tilt range to a value from zero to one.
// 3. The held test stays true while the value exceeds 0.2. The new-press test returns true
//    just once until that same test sees a release. Each binding remembers this separately,
//    without comparing consecutive controller samples.
// 4. Unused on Wii: a control picker with 21 display names and a separate Set Control dialog
//    that would compare the first pad with a snapshot taken on opening. No shipped layout has
//    the detection widget. The keyboard and mouse tables have no live key or mouse input here.
// Talks to: controls, options, physdriver, joy, rjoy, keybd, eventq and widgets.
#include "game/vidsetup.h"
#include <string.h>
#include "game/common.h"
#include "game/inputbind.h"
#include "game/keybd.h"
#include "game/eventq.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/binding.h"
#include "game/locstring.h"
#include "game/joy.h"
#include "game/strcopy.h"
#include "game/options.h"


struct Mouse {
    // -1..1 from the screen centre; nothing writes gMouseX and gMouseY, so it reads -1 (y too).
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
    // Buttons 0 to 2, always 0 (gMouseButtons is never written).
    u8 button0_down;  // offset 0x8
    u8 button1_down;  // offset 0x9
    u8 button2_down;  // offset 0xA
};

// name: what BindInputToDevice matches, ignoring case. label: shown without an alias, NULL shows the key character.
struct BindEntry {
    const char* name;   // offset 0x0
    const char* label;  // offset 0x4
    // kBind* type: key, pad axis or button, mouse axis or button, hat.
    s32 type;           // offset 0x8
    // Which axis, button or hat; for a key, its key byte.
    s32 code;           // offset 0xC
    // Key character, shown when label is NULL.
    u8 key;             // offset 0x10
    u8 pad11[0x14 - 0x11];
    // 1 in the data: FindValidInputBinding (rebinding) skips the control.
    u8 used;  // offset 0x14
    u8 pad15[0x18 - 0x15];
};

// name: a BindEntry name. text: its button text, preferred over the label.
struct NamePair {
    const char* name;
    const char* text;
};


// This unit's data (names from the symbol map).
// DUMP_DATA gBindingNameAliases {cstr,cstr}
extern const NamePair gBindingNameAliases[21] = {
#include "dumpdata/gBindingNameAliases.inc"
};

// Axis codes for four possible pairs of inputs. A reads x and y, B ax3 and ax2, C ax4 and ax5, D ax6 and ax7.
// The Wii Remote supplies tilt in x and y.
enum PadAxisCode {
    kJoyALeft = 0, kJoyARight = 1, kJoyAUp = 2, kJoyADown = 3,
    kJoyBLeft = 4, kJoyBRight = 5, kJoyBUp = 6, kJoyBDown = 7,
    kJoyCLeft = 8, kJoyCRight = 9, kJoyCUp = 10, kJoyCDown = 11,
    kJoyDLeft = 12, kJoyDRight = 13, kJoyDUp = 14, kJoyDDown = 15,
    kJoyAXPlus = 16, kJoyAYPlus = 17, kJoyBXPlus = 18, kJoyBYPlus = 19,
    kJoyCXPlus = 20, kJoyCYPlus = 21, kJoyDXPlus = 22, kJoyDYPlus = 23,
    kJoyAXMinus = 24, kJoyAYMinus = 25, kJoyBXMinus = 26, kJoyBYMinus = 27,
    kJoyCXMinus = 28, kJoyCYMinus = 29, kJoyDXMinus = 30, kJoyDYMinus = 31
};

u8 gKeyboardBindingsDisabled;          // keyboard disabled
BindEntry* gBindableControls;  // the bindable controls
s32 gBindEntryCount;         // how many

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

void InitializeInputBindings(void);
f32 GetPrevBindingAxis(const Binding* binding);
int WasBindingPressed(const Binding* binding);
void GetBindingName(char* out, int len, Binding* binding);
void CopyBindingEntry(Binding* binding, BindEntry* entry);
BindEntry* FindMatchingBindingEntry(Binding* binding);

// Unused: the control picker would search 21 names for a display label, ignoring case.
// The first match would win. No US menu opens the picker.
const NamePair* FindInputBindingByName(const char* name) {
    const NamePair* p = gBindingNameAliases;
    for (int i = 0; i < 21; i++, p++) {
        if (!strcasecmp(p->name, name)) {
            return p;
        }
    }
    return 0;
}

// Binding and alias lookups share these 122 controls. Outside MWCC,
// slots 73 through 110 get their keys from scan codes.
void InitializeInputBindings(void) {
    // Every control that can be bound. The keyboard rows ask for their key when this first runs.
    // DUMP_DATA gBindEntries {cstr,cstr,s32,s32,u8,u8[3],u8,u8[3]} call=73-110:4:ScanCodeToKey(3)
    static BindEntry gBindEntries[0x7A] = {
#include "dumpdata/gBindEntries.inc"
    };
#ifndef __MWERKS__
    // PORT: the PC port reads the table from the game's own data, so the calls in the rows above never run there.
    for (int i = 73; i <= 110; i++) {
        gBindEntries[i].key = ScanCodeToKey(gBindEntries[i].code);
    }
#endif
    gBindableControls = gBindEntries;
    gBindEntryCount = 0x7A;
}

// Reads the four pads into gCurrentPads when reset is set (every caller passes 1) and the mouse into gMouse, relative
// to the screen centre in half-screen units; UpdatePhysDrivers is one caller.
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

// Reads the binding saved under key (the current one is the default) and binds it.
void LoadInputBinding(Binding* binding, const char* key, int section) {
    char buf[32] = {0};
    GetBindingName(buf, sizeof(buf), binding);
    LoadOptionString(section, key, buf, sizeof(buf));
    BindInputToDevice(binding, buf);
}

// Stores up to 15 bytes of the binding name in the string option, or an empty string if no entry matches.
void SaveBinding(Binding* binding, const char* key, int section) {
    char buf[32];
    GetBindingName(buf, sizeof(buf), binding);
    SetOptionString(section, key, buf);
}

// Unused: the Set Control dialog would read the pads and mouse twice and keep the second readings as the
// baseline for the whole search. The previous-value helpers always return zero for keyboard keys.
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

// Unused: no menu lets players assign controls. The search would check the listed controls in order, except the
// Space key, using the first controller and skipping mouse inputs. A supported button or D-pad direction must be
// newly pressed. An axis reading must go from a magnitude below 0.25 to a value above 0.5. A held keyboard key
// would qualify without a new press, but the game never records a held key. The search would hand back the first
// match, or report that nothing matched.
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
                    if (FAbs(GetPrevBindingAxis(&b)) < 0.25 && v > 0.5f) {
                        *out = b;
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

// PhysDriver::Init zeros the pad and latch here, binds by device name and saves the binding.
void BindInputKey(const char* key, const char* name, int section) {
    Binding b;
    b.pad = 0;
    b.latched = 0;
    BindInputToDevice(&b, name);
    SaveBinding(&b, key, section);
}

// Writes the binding's display text into out: its control's gBindingNameAliases text (such as "A Button"), else the
// control's label, else its key character; "Unknown" when no control matches.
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

// Clears the keyboard binding lockout. No code sets it to a nonzero value in this build.
void EnableKeyboardBindings(void) { gKeyboardBindingsDisabled = 0; }

// The value of a binding from 0 to 1 (0 when its control does not exist): a pad axis (one direction, or the full range
// either way), a pad button or direction, a mouse axis or button, or a key unless keyboard bindings are disabled.
f32 GetJoystickAxisValue(const Binding* binding) {
    if (!ControlExists(binding)) {
        return 0.0f;
    }
    JoyStatus* pad_state = &gCurrentPads[binding->pad];
    switch (binding->type) {
    // Pad axes use split directions for codes 0-15, inverted full range for 16-23 and full range for 24-31.
    case kBindPadAxis:
        switch (binding->code) {
        case kJoyALeft:
            return MaxF(0.0f, -pad_state->x);
        case kJoyARight:
            return MaxF(0.0f, pad_state->x);
        case kJoyAUp:
            return MaxF(0.0f, -pad_state->y);
        case kJoyADown:
            return MaxF(0.0f, pad_state->y);
        case kJoyBLeft:
            return MaxF(0.0f, -pad_state->ax3);
        case kJoyBRight:
            return MaxF(0.0f, pad_state->ax3);
        case kJoyBUp:
            return MaxF(0.0f, -pad_state->ax2);
        case kJoyBDown:
            return MaxF(0.0f, pad_state->ax2);
        case kJoyCLeft:
            return MaxF(0.0f, -pad_state->ax4);
        case kJoyCRight:
            return MaxF(0.0f, pad_state->ax4);
        case kJoyCUp:
            return MaxF(0.0f, -pad_state->ax5);
        case kJoyCDown:
            return MaxF(0.0f, pad_state->ax5);
        case kJoyDLeft:
            return MaxF(0.0f, -pad_state->ax6);
        case kJoyDRight:
            return MaxF(0.0f, pad_state->ax6);
        case kJoyDUp:
            return MaxF(0.0f, -pad_state->ax7);
        case kJoyDDown:
            return MaxF(0.0f, pad_state->ax7);
        case kJoyAXPlus:
            return 0.5f * (1.0f - pad_state->x);
        case kJoyAYPlus:
            return 0.5f * (1.0f - pad_state->y);
        case kJoyBXPlus:
            return 0.5f * (1.0f - pad_state->ax3);
        case kJoyBYPlus:
            return 0.5f * (1.0f - pad_state->ax2);
        case kJoyCXPlus:
            return 0.5f * (1.0f - pad_state->ax4);
        case kJoyCYPlus:
            return 0.5f * (1.0f - pad_state->ax5);
        case kJoyDXPlus:
            return 0.5f * (1.0f - pad_state->ax6);
        case kJoyDYPlus:
            return 0.5f * (1.0f - pad_state->ax7);
        case kJoyAXMinus:
            return 0.5f * (1.0f + pad_state->x);
        case kJoyAYMinus:
            return 0.5f * (1.0f + pad_state->y);
        case kJoyBXMinus:
            return 0.5f * (1.0f + pad_state->ax3);
        case kJoyBYMinus:
            return 0.5f * (1.0f + pad_state->ax2);
        case kJoyCXMinus:
            return 0.5f * (1.0f + pad_state->ax4);
        case kJoyCYMinus:
            return 0.5f * (1.0f + pad_state->ax5);
        case kJoyDXMinus:
            return 0.5f * (1.0f + pad_state->ax6);
        case kJoyDYMinus:
            return 0.5f * (1.0f + pad_state->ax7);
        }
        break;
    // Test a numbered pad button or a direction mask.
    case kBindPadButton:
        if (binding->code >= 0 && (u32)binding->code < 32) {
            return pad_state->buttons[binding->code] ? 1.0f : 0.0f;
        }
        break;
    case kBindPov:
        return (pad_state->dir & binding->bits) ? 1.0f : 0.0f;
    // Read the mouse axes or buttons, or check a key if keyboard bindings are enabled.
    case kBindMouseAxis:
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
    case kBindMouseButton:
        // Binding codes 1 and 2 are crossed against the device's bits: code 2 reads bit 1, code 1 reads bit 2.
        switch (binding->code) {
        case 0:
            return gMouse.button0_down ? 1.0f : 0.0f;
        case 2:
            return gMouse.button1_down ? 1.0f : 0.0f;
        case 1:
            return gMouse.button2_down ? 1.0f : 0.0f;
        }
        break;
    case kBindKey:
        if (!gKeyboardBindingsDisabled) {
            return IsKeyDown(binding->key) ? 1.0f : 0.0f;
        }
        break;
    }
    return 0.0f;
}

// The binding's GetJoystickAxisValue in the pad and mouse state ResetInputBindState saved; 0 for a key (type 1).
f32 GetPrevBindingAxis(const Binding* binding) {
    if (binding->type == kBindKey) {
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

// Whether the binding was pressed (IsBindingPressed) in the state ResetInputBindState saved; 0 for a key (type 1).
int WasBindingPressed(const Binding* binding) {
    if (binding->type == kBindKey) {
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

// Tests for a value above 0.2, even if the binding was already held. A missing control reads as zero.
int IsBindingPressed(const Binding* binding) { return GetJoystickAxisValue(binding) > 0.2f; }

// 1 on the first call that finds the binding pressed (types 1 to 6), then 0 until a call finds it released, which
// clears binding->latched; 0 for other types.
int IsBindingJustPressed(Binding* binding) {
    switch (binding->type) {
    case kBindKey:
    case kBindPadAxis:
    case kBindPadButton:
    case kBindPov:
    case kBindMouseAxis:
    case kBindMouseButton:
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

// Returns true only for key, pad button, POV and mouse button bindings.
int IsDigitalBinding(Binding* binding) {
    return binding->type == kBindKey || binding->type == kBindPadButton || binding->type == kBindPov ||
           binding->type == kBindMouseButton;
}

// Whether the binding's control is present, from gCurrentPads[pad].info: hold bits for a direction (type 4) or an
// axis (2), bits for a button (3); other types count unless 0. An unknown axis code panics.
int ControlExists(const Binding* binding) {
    s32 type = binding->type;
    JoyInfo info = gCurrentPads[binding->pad].info;
    if (type == kBindPov) {
        return (info.hold >> 15) & 1;
    }
    if (type == kBindPadButton) {
        return (info.bits & (1 << binding->code)) != 0;
    }
    if (type == kBindPadAxis) {
        switch (binding->code) {
        case kJoyALeft:
        case kJoyARight:
        case kJoyAXPlus:
        case kJoyAXMinus:
            return (info.hold >> 0) & 1;
        case kJoyAUp:
        case kJoyADown:
        case kJoyAYPlus:
        case kJoyAYMinus:
            return (info.hold >> 1) & 1;
        case kJoyBLeft:
        case kJoyBRight:
        case kJoyBXPlus:
        case kJoyBXMinus:
            return (info.hold >> 3) & 1;
        case kJoyBUp:
        case kJoyBDown:
        case kJoyBYPlus:
        case kJoyBYMinus:
            return (info.hold >> 2) & 1;
        case kJoyCLeft:
        case kJoyCRight:
        case kJoyCXPlus:
        case kJoyCXMinus:
            return (info.hold >> 4) & 1;
        case kJoyCUp:
        case kJoyCDown:
        case kJoyCYPlus:
        case kJoyCYMinus:
            return (info.hold >> 5) & 1;
        case kJoyDLeft:
        case kJoyDRight:
        case kJoyDXPlus:
        case kJoyDXMinus:
            return (info.hold >> 6) & 1;
        case kJoyDUp:
        case kJoyDDown:
        case kJoyDYPlus:
        case kJoyDYMinus:
            return (info.hold >> 7) & 1;
        default:
            GamePanic("ControlExists: unhandled axis %d", binding->code);
            return 0;
        }
    }
    return type != 0;
}

// Unused controls menu helper. Would initialize the bindings and return the alias count of 21.
int GetBindingAliasCount(void*) {
    InitializeInputBindings();
    return 21;
}

// Unused controls menu helper. Would pass the indexed alias name to BindInputToDevice.
void BindInputByIndex(Binding* binding, int i) {
    char unused[32] = {0};
    BindInputToDevice(binding, gBindingNameAliases[i].name);
}

// LoadInputBinding and SaveBinding use the entry name or an empty
// string for an unrecognized binding. The last byte is always zero.
void GetBindingName(char* out, int len, Binding* binding) {
    BindEntry* entry = FindMatchingBindingEntry(binding);
    if (entry) {
        strncpy(out, entry->name, len);
    } else {
        out[0] = 0;
    }
    out[len - 1] = 0;
}

// Binds binding to the control called name (any case, such as "Button 6" or "POV Left"); type 0 when no control has it.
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

// Copies the entry's type and code into the binding, a key (type 1) taking the code as its key byte; types other than
// 1 to 6 get only the type.
void CopyBindingEntry(Binding* binding, BindEntry* entry) {
    binding->type = entry->type;
    switch (binding->type) {
    case kBindPadAxis:
        binding->code = entry->code;
        break;
    case kBindPadButton:
        binding->code = entry->code;
        break;
    case kBindMouseAxis:
        binding->code = entry->code;
        break;
    case kBindMouseButton:
        binding->code = entry->code;
        break;
    case kBindPov:
        binding->code = entry->code;
        break;
    case kBindKey:
        binding->key = entry->code;
        break;
    }
}

// The first bindable control with the binding's type and code (a key, type 1, by the code's low byte), or 0; types
// other than 1 to 6 never match.
BindEntry* FindMatchingBindingEntry(Binding* binding) {
    InitializeInputBindings();
    int n = gBindEntryCount;
    for (int i = 0; i < n; i++) {
        BindEntry* e = &gBindableControls[i];
        if (binding->type == e->type) {
            switch (binding->type) {
            case kBindPadAxis:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case kBindPov:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case kBindPadButton:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case kBindMouseAxis:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case kBindMouseButton:
                if (binding->code == e->code) {
                    return &gBindableControls[i];
                }
                break;
            case kBindKey:
                if (binding->key == (u8)e->code) {
                    return &gBindableControls[i];
                }
                break;
            }
        }
    }
    return 0;
}
