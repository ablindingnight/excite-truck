// Settings menus (0x8023C2B4-0x8023C9C8): the display and audio menus (each a pair of option
// cyclers, a screen adjust entry and back/exit), the screen adjust page, and the option cycler
// itself, which steps an int through a NULL-terminated list of labels. Names are guesses apart
// from the layout names and labels.
#include <stdarg.h>
#include "game/common.h"
#include "game/menu.h"
#include "game/menuwidget_inl.h"

void* operator new[](size_t size, const char* tag);

// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
// Steps *value through a NULL-terminated list of labels.
class StringMulti : public MenuWidget {
public:
    StringMulti(int* value, const char* label, ...) {
        va_list args;
        va_start(args, label);
        count = 0;
        do {
            count++;
        } while (va_arg(args, const char*) != NULL);
        va_end(args);
        labels = new ("StringMulti") const char*[count];
        va_start(args, label);
        int i = 0;
        do {
            labels[i++] = label;
            label = va_arg(args, const char*);
        } while (label != NULL);
        va_end(args);
        this->value = value;
    }
    virtual ~StringMulti(void) { delete[] labels; }
    virtual void Prev(void) { *value = (*value + count - 1) % count; }
    virtual void Next(void) { *value = (*value + 1) % count; }
    virtual const char* Current(void) { return labels[*value]; }

    const char** labels;  // offset 0x10
    int count;            // offset 0x14
    int* value;           // offset 0x18
};

extern "C" {
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);
void fn_80236914(int which, f32* out, f32 t);
void fn_80236900(void);
int AreRivalsEnabled(void);
void UIHideGroup(int id);
void UIMoveGroup(s32 group, s32 x, s32 y);
int UIGetMenuIndex(void);
const char* GetLocalizedString(const char* key);  // localize
void DebugPrint(const char* fmt, ...);    // debug print
int GetDisplayType(void);                     // widescreen mode
void SetDisplayType(int mode);
int GetSoundMode(void);                     // sound mode
void MixerSetSoundMode(int mode);
extern char lbl_8055BAC0[8];
extern char lbl_8055BAB8[4];
extern char lbl_8055B860[8];
}

ModuleTag lbl_8055F138;
static MenuItem lbl_80498788;
u32 lbl_8055F140 = ARGB(0x7F, 0, 0, 0);
int gMenuSoundMode;  // sound mode
int gMenuDisplayType;  // widescreen mode
int gAppliedSoundMode;  // sound mode applied
int gAppliedDisplayType;  // widescreen mode applied
int lbl_8055F154;  // screen adjust

extern "C" {

void HideRivalsOption(void) {
    if (!AreRivalsEnabled()) {
        UIHideGroup(0x1F);
    }
}

int fn_8023C2E4(void) {
    fn_80236900();
    return 1;
}

int UpdateDisplayAudioMenu(int* result) {
    if (result) {
        int left = UIGetMenuIndex() == 2;
        int adjust = lbl_8055F154;
        int v;
        if (left) {
            v = adjust - 5;
            v = v < 0 ? 0 : v;
        } else {
            v = adjust + 5;
            v = v > 70 ? 70 : v;
        }
        int d = v - adjust;
        lbl_8055F154 += d;
        if (d) {
            UIMoveGroup(7, 0, d);
        }
    }
    if (gMenuDisplayType != gAppliedDisplayType) {
        gAppliedDisplayType = gMenuDisplayType;
        DebugPrint("WSM: %d", gMenuDisplayType);
        SetDisplayType(gMenuDisplayType);
    }
    if (gMenuSoundMode != gAppliedSoundMode) {
        gAppliedSoundMode = gMenuSoundMode;
        MixerSetSoundMode(gMenuSoundMode);
    }
    return 0;
}

int fn_8023C3CC(void) { return 0; }

void CreateAdjustMenu(void) {
    MenuItem items[] = {
        MenuItem(lbl_8055B860, 6, (void*)fn_8023C2E4, -1, 27),
        MenuItem(lbl_8055B860, 6, (void*)fn_8023C3CC, -10, 0x126),
        MenuItem(lbl_8055B860, 6, (void*)fn_8023C3CC, 10, 0x128),
        MenuItem(lbl_8055B860, 6, (void*)fn_8023C3CC, -1, 0x125),
        MenuItem(lbl_8055B860, 6, (void*)fn_8023C3CC, 1, 0x127),
        MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
        MenuItem(lbl_8055BAC0, 8, (void*)HideRivalsOption, 0, 0),
        lbl_80498788,
    };
    MenuDesc desc = {"s_adjust.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
}

void SetupDisplayAudioMenu(const char* layout) {
    gAppliedDisplayType = gMenuDisplayType = GetDisplayType();
    StringMulti display(&gMenuDisplayType, GetLocalizedString("Display:STANDARD"), GetLocalizedString("Display:WIDESCREEN"), NULL);
    gAppliedSoundMode = gMenuSoundMode = GetSoundMode();
    StringMulti audio(&gMenuSoundMode, GetLocalizedString("Audio:MONO"), GetLocalizedString("Audio:STEREO"),
                      GetLocalizedString("Audio:DOLBY_PRO_LOGIC_II"), NULL);
    MenuItem items[] = {
        MenuItem("display", 16, NULL, (MenuArg)&display, 0),
        MenuItem("audio", 16, NULL, (MenuArg)&audio, 0),
        MenuItem(lbl_8055B860, 6, (void*)fn_8023C2E4, -1, 27),
        MenuItem("adjust", 0, NULL, 3, 0),
        MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
        MenuItem(lbl_8055BAC0, 8, (void*)HideRivalsOption, 0, 0),
        lbl_80498788,
    };
    MenuDesc desc = {layout, items, UpdateDisplayAudioMenu, 0, 0};
    for (;;) {
        lbl_8055F154 = 0;
        if (UIDoMappedDialog(&desc, -999, -999, 1) != 3) {
            break;
        }
        CreateAdjustMenu();
    }
    UpdateDisplayAudioMenu(NULL);
}

void LoadAudioLayout(void) { SetupDisplayAudioMenu("audio.lyt"); }

void LoadDisplayLayout(void) { SetupDisplayAudioMenu("display.lyt"); }

}  // extern "C"

// NonMatching: UpdateDisplayAudioMenu keeps the step in a different register (2 diffs); MenuWidget's inline dtor is
// emitted here as a weak copy that the target keeps in menu.cpp; the 0x48 zero bytes after the vtable
// (also after other menu widgets' vtables) are not reproduced.
