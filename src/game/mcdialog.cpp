// Memory card dialogs (0x8023E5A8-0x8023FA50, "mem3line.lyt", "msaving.lyt"): the saving spinner, the
// three-line status/error box and the yes/no prompts shown around memory card access. Names are guesses
// apart from the strings.
#include "game/common.h"
#include "game/menu.h"
#include <string.h>

#include "game/menustrlist.h"

// The memory card operation being waited on.
class CardTask {
public:
    virtual ~CardTask(void);
    virtual const char* Title(void);  // 0x0C
    virtual int Done(void);           // 0x10
    virtual void Step(void);          // 0x14
};

extern "C" {
extern "C++" void* operator new(unsigned long size, const char* tag);
MenuStrList* StringListInit(MenuStrList* l, int count, int len);
void fn_8022D2BC(MenuStrList* l, int flags);
void StringListAdd(MenuStrList* l, const char* s, int a);
void UIHideGroup(int sound);
void UIShowGroup(int sound);
void fn_80236914(int which, f32* out, f32 t);
s32 GetMilliseconds(void);  // milliseconds
int fn_802E8D84(void);
void DebugPrint(const char* fmt, ...);  // debug print
int ShowYesNoDialogWithPoll(const char* title, const char* msg, int a);
extern char lbl_8055BAC0[8];
extern char lbl_8055BABC[4];
extern char lbl_8055BAB8[4];
extern char lbl_8055B860[8];
}

ModuleTag lbl_8055F1A0;
u32 lbl_8055F1A8 = ARGB(0x7F, 0, 0, 0);
static UnkStatic123 lbl_804987E0;
u8 lbl_8055F1AC[3];       // which circles are lit
CardTask* lbl_8055F1B0;   // the task the saving spinner waits on
s32 lbl_8055F1B4;         // when the spinner may close
s32 lbl_8055F1B8;         // when the task is first polled
u8 lbl_8055F1BC;          // the task is done
void (*lbl_8055F1C0)(void);  // called every poll
u8 lbl_8055F1C4;          // the card was removed
s32 lbl_8055F1C8;         // when the status box closes

extern "C" {

const char* GetMemoryLayoutFile(void) { return "mem3line.lyt"; }

void fn_8023F870(void);
void fn_8023F874(void);
int UpdateSavingDialog(int* result);
void UpdateMemDialogLines(void);
int IsMemCardMessageDone(int* result);
int fn_8023F91C(int* result);
int fn_8023F964(int* result);
int ConfirmDontEverSave(void);

static inline MenuItem MakeSavingTitle(CardTask* task) {
    const struct { int length; } label = {(int)strlen(task->Title())};
    return MenuItem("title", task->Title(), CaptionContext(label.length));
}

void InitializeSaveMenu(CardTask* task) {
    s32 now = GetMilliseconds();
    lbl_8055F1B0 = task;
    lbl_8055F1B4 = now + 1500;
    lbl_8055F1BC = 0;
    lbl_8055F1B8 = now + 1000;
    struct { MenuStrList* list; } strings;
    strings.list = (MenuStrList*)operator new(0x14, "string_list");
    if (strings.list) {
        strings.list = StringListInit(strings.list, 14, 32);
    }
    for (int i = 0; i < 14; i++) {
        StringListAdd(strings.list, "SAVING", 0);
    }
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (void*)fn_8023F874, 0, 0),
        MenuItem(lbl_8055BABC, 8, (void*)fn_8023F870, 1, 0),
        MakeSavingTitle(task),
        MenuItem("circle_list", 10, strings.list, 0, 0),
        MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
        MenuItem(lbl_804987E0),
    };
    MenuDesc desc = {"msaving.lyt", items, UpdateSavingDialog, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
    fn_8022D2BC(strings.list, 1);
}

// Dialog item records: MenuItem's layout and forms; the circle items (char* name) store the name first.
// Class name and form unproven.
struct DlgItem {
    DlgItem(const CaptionContext& context, const char* n, const char* t) { type = 3; name = n; data = t; arg0 = *reinterpret_cast<const int*>(&context); arg1 = 0; }
    DlgItem(const char* n, CaptionContext context, const char* t) { name = n; type = 3; data = t; arg0 = context.value; arg1 = 0; }
    DlgItem(const char* n, const char* t, CaptionContext context = CaptionContext()) { type = 3; name = n; data = t; arg0 = (int)context.value; arg1 = 0; }
    DlgItem(const char* n, int t, const void* d, MenuArg a0, int a1) { type = t; name = n; data = d; arg0 = a0; arg1 = a1; }
    DlgItem(char* n, int t, const void* d, MenuArg a0, int a1) { name = n; type = t; data = d; arg0 = a0; arg1 = a1; }
    DlgItem(const UnkStatic123& end) { name = (const char*)end.unk0; type = end.unk4; data = (const void*)end.unk8; arg0 = end.unkC; arg1 = end.unk10; }
    const char* name; int type; const void* data; MenuArg arg0; int arg1;
};
static inline DlgItem DI(const void* n, int t, const char* d, MenuArg a, int c) {  // name unproven
    return DlgItem((const char*)n, t, d, a, c);
}
// A caption item whose by-value context is read through its address at item entry (the DlgItem twin of BlankItem).
// Helper name and form unproven (mcdialog-A 2026-12-01).
static inline DlgItem DlgBlank(const char* n, const char* t, CaptionContext context) {
    return DlgItem(n, 3, t, *reinterpret_cast<const int*>(&context), 0);
}
// A blank caption item whose context is read through its address at item entry (the by-value context is an
// object; retail reads it before the item stores, so the cut after line4's text store keeps one li 4 for all
// four blank items). Helper name and form unproven (mcdialog-A 2026-11-30).
static inline MenuItem BlankItem(const char* n, const char* t, CaptionContext context) {
    return MenuItem(n, 3, t, *reinterpret_cast<const int*>(&context), 0);
}
void ShowMemCardStatus(int status) {
    char title[32] = {0};
    char line1[128] = {0};
    char line2[128] = {0};
    char line3[128] = {0};
    switch (status) {
    case 0:
        strcpy(title, "Loading...");
        break;
    case 10:
        strcpy(title, "Checking...");
        break;
    case 3:
        strcpy(title, "Saving...");
        break;
    case 2:
        strcpy(title, "Loading");
        break;
    case 5:
        strcpy(title, "Saving");
        break;
    case 7:
        strcpy(title, "Formating...");
        break;
    case 9:
        strcpy(title, "Formating");
        break;
    case 1:
        strcpy(title, "Loading Error!");
        strcpy(line1, "An error loading your game");
        strcpy(line2, "from the memory card");
        strcpy(line3, "occurred");
        break;
    case 4:
        strcpy(title, "Saving Error!");
        strcpy(line1, "An error occurred while saving");
        strcpy(line2, "your game on the memory card");
        strcpy(line3, "");
        break;
    case 6:
        strcpy(title, "Saving Error!");
        strcpy(line1, "There is insufficient free space");
        strcpy(line2, "on your memory card");
        strcpy(line3, "(280KB required)");
        break;
    case 8:
        strcpy(title, "Formating Error!");
        strcpy(line1, "An error occured while formating");
        strcpy(line2, "your memory card");
        strcpy(line3, "");
        break;
    default:
        DebugPrint("mmemcard: Unknown status passed from memory card controller");
        strcpy(title, "Unknown error!");
        strcpy(line1, "An unknown error occured. Please");
        strcpy(line2, "insert another memory card");
        strcpy(line3, "into MEMORY CARD slot 1");
        break;
    }
    lbl_8055F1AC[0] = 0;
    lbl_8055F1AC[2] = 0;
    lbl_8055F1AC[1] = 0;
    int circle1 = 1;
    int circle2 = 0;
    int circle3 = 0;
    switch (status) {
    case 2:
        circle3 = 1;
    case 0:
    case 1:
        circle2 = 1;
    case 10:
        lbl_8055F1AC[0] = 1;
        lbl_8055F1AC[2] = 1;
        lbl_8055F1AC[1] = 1;
        break;
    case 5:
        circle3 = 1;
    case 3:
    case 4:
    case 6:
        circle2 = 1;
        circle1 = 0;
        lbl_8055F1AC[2] = 1;
        lbl_8055F1AC[1] = 1;
        break;
    case 9:
        circle2 = 1;
    case 7:
    case 8:
        lbl_8055F1AC[0] = 1;
        break;
    }
    lbl_8055F1C8 = GetMilliseconds() + 100;
    const char* blank = "";  // name unproven
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (void*)UpdateMemDialogLines, 0, 0),
        MenuItem("circle1", 2, &circle1, 0, 0),
        MenuItem("circle2", 2, &circle2, 0, 0),
        MenuItem("circle3", 2, &circle3, 0, 0),
        MenuItem("title", title, CaptionContext(32)),
        MenuItem("line1", line1, CaptionContext(128)),
        MenuItem("line2", 3, line2, 128, 0),
        MenuItem("line3", 3, line3, 128, 0),
        BlankItem("line4", blank, 4),
        MenuItem("line5", 3, blank, 4, 0),
        MenuItem("lbutton", 3, blank, 4, 0),
        MenuItem("rbutton", 3, blank, 4, 0),
        MenuItem(lbl_804987E0),
    };
    MenuDesc desc = {"mem3line.lyt", items, IsMemCardMessageDone, 0, 0};
    int show;
    switch (status) {
    case 3:
        show = 1;
        break;
    default:
        show = 1;
        break;
    }
    if (show) {
        UIDoMappedDialog(&desc, -999, -999, 1);
    }
}

void UpdateMemDialogLines(void) {
    u8* lit = lbl_8055F1AC;
    for (int i = 0; i < 3; i++, lit++) {
        if (*lit) {
            UIShowGroup(i + 1);
        } else {
            UIHideGroup(i + 1);
        }
    }
}

int IsMemCardMessageDone(int* result) { return lbl_8055F1C8 < GetMilliseconds(); }

void ShowSettingsCorruptDialog(void) {
    const char* tTitle = "Settings are corrupt";  // name unproven
    const char* tLine1 = "Unable to load settings.";  // name unproven
    const char* tLine2 = "Press A to continue.";  // name unproven
    const char* b3 = "";  // name unproven
    const char* b4 = "";  // name unproven
    const char* b5 = "";  // name unproven
    const char* tA = "A - Continue";  // name unproven
    const char* b8 = "";  // name unproven
    MenuItem items[] = {
        MenuItem(lbl_8055B860, 6, NULL, -2, 13),
        MenuItem(CaptionContext(4), "title", tTitle),
        MenuItem(CaptionContext(4), "line1", tLine1),
        MenuItem(CaptionContext(4), "line2", tLine2),
        MenuItem(CaptionContext(4), "line3", b3),
        MenuItem(CaptionContext(4), "line4", b4),
        MenuItem(CaptionContext(4), "line5", b5),
        MenuItem(CaptionContext(4), "rbutton", tA),
        MenuItem("lbutton", b8, CaptionContext(4)),
        MenuItem(lbl_804987E0),
    };
    lbl_8055F1C4 = 0;
    MenuDesc desc = {NULL, NULL, fn_8023F964, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    UIDoMappedDialog(&desc, -999, -999, 1);
}

int ShowOutOfRoomDialog(void) {
    const char* outOfRoom = "Out of Room";  // name unproven
    const char* notEnough = "Your Xbox does not have enough";  // name unproven
    const char* freeBlocks = "free blocks to store settings.";  // name unproven
    const char* pressA = "Press A to continue without saving";  // name unproven
    const char* orB = "or B to free more blocks.";  // name unproven
    const char* aContinue = "A - Continue";  // name unproven
    const char* freeMore = "B - Free More Blocks";  // name unproven
    const char* blank = "";  // name unproven
    MenuItem items[] = {
        MenuItem(lbl_8055B860, 6, NULL, -2, 13),
        MenuItem(lbl_8055B860, 6, NULL, -1, 27),
        MenuItem(CaptionContext(4), "title", outOfRoom),
        MenuItem("line1", notEnough, CaptionContext(4)),
        MenuItem("line2", 3, freeBlocks, 4, 0),
        MenuItem("line3", 3, pressA, 4, 0),
        MenuItem("line4", 3, orB, 4, 0),
        MenuItem("line5", blank, CaptionContext(4)),
        BlankItem("rbutton", aContinue, CaptionContext(4)),
        MenuItem("lbutton", freeMore, CaptionContext(4)),
        MenuItem(lbl_804987E0),
    };
    lbl_8055F1C4 = 0;
    MenuDesc desc = {NULL, NULL, fn_8023F964, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    return UIDoMappedDialog(&desc, -999, -999, 1) == -2;
}

int ShowFormatMemCardDialog(void) {
    const char* tTitle = "Format";  // name unproven
    const char* tLine1 = "Format your memory card  ?";  // name unproven
    const char* b2 = "";  // name unproven
    const char* tLine3 = "This will erase any saved games";  // name unproven
    const char* b4 = "";  // name unproven
    const char* b5 = "";  // name unproven
    const char* tR = "FORMAT";  // name unproven
    const char* tL = "DON'T SAVE";  // name unproven
    DlgItem items[] = {
        DlgItem((const char*)lbl_8055B860, 6, NULL, -2, 13),
        DlgItem((const char*)lbl_8055B860, 6, (void*)ConfirmDontEverSave, -1, 27),
        DlgItem(CaptionContext(4), "title", tTitle),
        DlgItem(CaptionContext(4), "line1", tLine1),
        DlgItem(CaptionContext(4), "line2", b2),
        DlgItem(CaptionContext(4), "line3", tLine3),
        DlgItem(CaptionContext(4), "line4", b4),
        DlgItem(CaptionContext(4), "line5", b5),
        DlgBlank("rbutton", tR, 4),
        DlgItem("lbutton", tL, CaptionContext(4)),
        DlgItem(lbl_804987E0),
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = (MenuItem*)items;
    return UIDoMappedDialog(&desc, -999, -999, 1) == -2;
}

int ShowMemoryCardNotFoundDialog(void) {
    const char* notFound = "Memory Card Not Found";  // name unproven
    const char* insertCard = "Please insert a memory card";  // name unproven
    const char* atLeast = "with at least 280KB of free space";  // name unproven
    const char* intoSlot = "into MEMORY CARD slot 1";  // name unproven
    const char* blank = "";  // name unproven
    const char* blank2 = "";  // name unproven
    const char* retry = "RETRY";  // name unproven
    const char* dontSave = "DON'T SAVE";  // name unproven
    DlgItem items[] = {
        DlgItem((const char*)lbl_8055B860, 6, NULL, -2, 13),
        DlgItem((const char*)lbl_8055B860, 6, (void*)ConfirmDontEverSave, -1, 27),
        DlgItem(CaptionContext(4), "title", notFound),
        DI("line1", 3, insertCard, 4, 0),
        DlgItem(CaptionContext(4), "line2", atLeast),
        DlgItem(CaptionContext(4), "line3", intoSlot),
        DlgItem("line4", blank, CaptionContext(4)),
        DlgItem(CaptionContext(4), "line5", blank2),
        DlgBlank("rbutton", retry, 4),
        DlgItem("lbutton", dontSave, CaptionContext(4)),
        DlgItem(lbl_804987E0),
    };
    MenuDesc desc = {NULL, NULL, fn_8023F91C, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = (MenuItem*)items;
    return UIDoMappedDialog(&desc, -999, -999, 1) == -2;
}

int ShowSaveToCardPrompt(void) {
    const char* save = "Save Here?";  // name unproven
    const char* askSave = "Do you wish to save your game";  // name unproven
    const char* toCard = "to the memory card in";  // name unproven
    const char* slot1 = "MEMORY CARD slot 1?";  // name unproven
    const char* blank = "";  // name unproven
    const char* blank2 = "";  // name unproven
    const char* yes = "YES";  // name unproven
    const char* dontSave = "DON'T SAVE";  // name unproven
    DlgItem items[] = {
        DlgItem((const char*)lbl_8055B860, 6, NULL, -2, 13),
        DlgItem((const char*)lbl_8055B860, 6, (void*)ConfirmDontEverSave, -1, 27),
        DlgItem(CaptionContext(4), "title", save),
        DlgItem("line1", 3, askSave, 4, 0),
        DlgItem(CaptionContext(4), "line2", toCard),
        DlgItem(CaptionContext(4), "line3", slot1),
        DlgItem("line4", blank, CaptionContext(4)),
        DlgItem(CaptionContext(4), "line5", blank2),
        DlgBlank("rbutton", yes, 4),
        DlgItem("lbutton", dontSave, CaptionContext(4)),
        DlgItem(lbl_804987E0),
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = (MenuItem*)items;
    return UIDoMappedDialog(&desc, -999, -999, 1) == -2;
}

int ShowOverwriteSaveDialog(void) {
    const char* overwrite = "Overwrite Old Game?";  // name unproven
    const char* savedGame = "There is a saved game on this memory";  // name unproven
    const char* willOverwrite = "card. Saving now will overwrite";  // name unproven
    const char* previous = "your previous saved game.";  // name unproven
    const char* blank = "";  // name unproven
    const char* blank2 = "";  // name unproven
    const char* saveText = "SAVE";  // name unproven
    const char* dontSave = "DON'T SAVE";  // name unproven
    DlgItem items[] = {
        DlgItem((const char*)lbl_8055B860, 6, NULL, -2, 13),
        DlgItem((const char*)lbl_8055B860, 6, (void*)ConfirmDontEverSave, -1, 27),
        DlgItem(CaptionContext(4), "title", overwrite),
        DlgItem("line1", 3, savedGame, 4, 0),
        DlgItem(CaptionContext(4), "line2", willOverwrite),
        DlgItem(CaptionContext(4), "line3", previous),
        DlgItem("line4", blank, CaptionContext(4)),
        DlgItem(CaptionContext(4), "line5", blank2),
        DlgBlank("rbutton", saveText, 4),
        DlgItem("lbutton", dontSave, CaptionContext(4)),
        DlgItem(lbl_804987E0),
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = (MenuItem*)items;
    return UIDoMappedDialog(&desc, -999, -999, 1) == -2;
}

void fn_8023F870(void) {}

void fn_8023F874(void) {}

int UpdateSavingDialog(int* result) {
    if (lbl_8055F1C0) {
        lbl_8055F1C0();
    }
    s32 now = GetMilliseconds();
    if (!lbl_8055F1BC) {
        if (now > lbl_8055F1B8) {
            if (lbl_8055F1B0->Done()) {
                lbl_8055F1BC = 1;
            } else {
                lbl_8055F1B0->Step();
            }
        }
    } else if (now > lbl_8055F1B4) {
        return 1;
    }
    return 0;
}

int fn_8023F91C(int* result) {
    if (fn_802E8D84()) {
        *result = -2;
        return 1;
    }
    return 0;
}

int fn_8023F964(int* result) {
    if (lbl_8055F1C0) {
        lbl_8055F1C0();
    }
    if (!fn_802E8D84()) {
        lbl_8055F1C4 = 1;
        return 0;
    }
    if (lbl_8055F1C4 && fn_802E8D84()) {
        *result = -2;
        return 1;
    }
    return 0;
}

// Stripped from ET; only its strings remain.
void McDialogStrippedImages(void) {
    DebugPrint("*uibig.res/mc_check.img");
    DebugPrint("*uibig.res/mc_notfound.img");
    DebugPrint("*uibig.res/mc_full.img");
}

int ConfirmDontEverSave(void) { return ShowYesNoDialogWithPoll("Don't Ever Save", "Are you sure?", 0); }

// Stripped from ET; only its string remains.
void McDialogStrippedImageError(void) { DebugPrint("mmemcard: image %s not found"); }

}  // extern "C"
