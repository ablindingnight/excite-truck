// Name entry (0x8023FA50-0x8023FE20): the on-screen keyboard menu that asks for a player name and
// stores it as the identity's default name. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/menu.h"

extern "C" {
char* strcat(char* dst, const char* src);
char* strcpy(char* dst, const char* src);
char* strstr(const char* s, const char* sub);
int strcmp(const char* a, const char* b);
}

void* operator new(size_t size, const char* tag);
char* IdentGetDefaultName(int slot);
void IdentSetDefaultName(const char* name, int slot);

// The keyboard (keyboard.cpp).
#include "game/namechooser.h"

#include "game/menustrlist.h"
#include "game/makeilpos.h"

extern "C" {
void UIHideGroup(int sound);
void UIShowGroup(int sound);
void ShowWirelessWarning(void);
void fn_80236914(int which, f32* out, f32 t);
void StringListInit(MenuStrList* l, int count, int len);
void fn_8022D2BC(MenuStrList* l, int flags);
void StringListAdd(MenuStrList* l, const char* s, int a);
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);
extern char lbl_8055BAC0[8];
extern char lbl_8055BAB8[4];
extern char lbl_8055B860[8];
}

/* Helper name unproven */
static inline MenuItem Text(const char* name, const char* text, const CaptionContext& context) {
    return MenuItem(context, name, text);
}
ModuleTag lbl_8055F1D0;

static UnkStatic123 lbl_804987F8;
extern const u32 lbl_8055F1D8 = MakeILPos(0x7F00, 0);
extern const u32 lbl_8055F1DC = MakeILPos(0xFFFF, 0);
NameChooser* gNameChooserPtr;

extern "C" {

int CheckIfDone(int* result) {
    if (gNameChooserPtr->IsDone()) {
        *result = -2;
        return 1;
    }
    return 0;
}

void fn_8023FA9C(void) {
    UIHideGroup(12);
    ShowWirelessWarning();
    UIHideGroup(31);
    UIShowGroup(12);
}

int InitializeNameEntryMenu(char* name, int maxLen) {
    strcat(name, "_");
    gNameChooserPtr = new ("name_chooser") NameChooser(name, maxLen);
    MenuStrList list;
    StringListInit(&list, 10, 32);
    for (int i = 0; i < 10; i++) {
        StringListAdd(&list, "ENTER NAME", 0);
    }
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (void*)fn_8023FA9C, 0, 0),
        Text("player", "", CaptionContext(4)),
        MenuItem("namechooser", 5, gNameChooserPtr, 0, 0),
        MenuItem("circle_list", 10, &list, 0, 0),
        MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
        MenuItem(lbl_8055B860, 6, NULL, -1, 27),
        MenuItem(lbl_804987F8),
    };
    MenuDesc desc = {"namenter.lyt", items, CheckIfDone, 0, 0};
    int ok = UIDoMappedDialog(&desc, -999, -999, 1) != -1;
    delete gNameChooserPtr;
    gNameChooserPtr = NULL;
    fn_8022D2BC(&list, -1);
    return ok;
}

void ValidatePlayerName(int slot) {
    char name[32];
    strcpy(name, IdentGetDefaultName(slot));
    if (strstr(name, "Player-") || strstr(name, "Guest") || strstr(name, "Driver-")) {
        strcpy(name, "");
    }
    if (InitializeNameEntryMenu(name, 19) && strcmp(IdentGetDefaultName(slot), name) && strcmp(name, "")) {
        IdentSetDefaultName(name, slot);
    }
}

}  // extern "C"

// NonMatching: one item's stores are scheduled differently and the sinit is one of the
// epilogue-scheduled kind.
