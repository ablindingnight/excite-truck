// Memory card dialogs (0x8023E5A8-0x8023FA50, "mem3line.lyt", "msaving.lyt"): the saving spinner, the
// three-line status/error box and the yes/no prompts shown around memory card access. Names are guesses
// apart from the strings.
// Prompts cover out of room, corrupt, not found and the like.
// Talks to: kernel, uitable, opsound.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include <string.h>

#include "game/stringlist.h"
#include "game/keycode.h"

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
void StringListAdd(StringList* l, const char* s, int a);
void UIHideGroup(int sound);
void UIShowGroup(int sound);
void UiAnimeTick(int which, f32* out, f32 t);
s32 GetMilliseconds(void);  // milliseconds
int IsMemCardPresent(void);
void DebugPrint(const char* fmt, ...);  // debug print
int ShowYesNoDialogWithPoll(const char* title, const char* msg, int (*poll)(int*));
}

u8 gSaveSpinnerLit[3];       // which circles are lit
CardTask* gSaveSpinnerTask;   // the task the saving spinner waits on
s32 gSaveSpinnerCloseTime;         // when the spinner may close
s32 gSaveSpinnerPollTime;         // when the task is first polled
u8 gSaveSpinnerDone;          // the task is done
void (*gMemCardDialogPoll)(void);  // called every poll
u8 gMemCardRemoved;          // the card was removed
s32 gMemCardStatusCloseTime;         // when the status box closes

extern "C" {

const char* GetMemoryLayoutFile(void) { return "mem3line.lyt"; }

void fn_8023F870(struct Window*);
void fn_8023F874(void);
int UpdateSavingDialog(int* result);
void UpdateMemDialogLines(void);
int IsMemCardMessageDone(int* result);
int PollMemCardInserted(int* result);
int PollMemCardReinserted(int* result);
int ConfirmDontEverSave(int);

static inline MenuItem MakeSavingTitle(CardTask* task) {
    const struct { int length; } label = {(int)strlen(task->Title())};
    return MenuItem("title", task->Title(), CaptionContext(label.length));
}

void InitializeSaveMenu(CardTask* task) {
    s32 now = GetMilliseconds();
    gSaveSpinnerTask = task;
    gSaveSpinnerCloseTime = now + 1500;
    gSaveSpinnerDone = 0;
    gSaveSpinnerPollTime = now + 1000;
    struct { StringList* list; } strings;
    strings.list = new ("string_list") StringList(14, 32);
    for (int i = 0; i < 14; i++) {
        StringListAdd(strings.list, "SAVING", 0);
    }
    MenuItem items[] = {
        MenuItem(fn_8023F874),
        MenuItem(fn_8023F870),
        MakeSavingTitle(task),
        MenuItem("circle_list", 10, strings.list, 0, 0),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"msaving.lyt", items, UpdateSavingDialog, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
    delete strings.list;
}

// A blank caption item whose context is read through its address at item entry (the by-value context is an
// object; retail reads it before the item stores, so the cut after line4's text store keeps one li 4 for all
// four blank items). Helper name and form unproven (mcdialog-A 2026-11-30).
static inline MenuItem BlankItem(const char* n, const char* t, CaptionContext context) {
    return MenuItem(n, 3, t, *reinterpret_cast<const int*>(&context), 0);
}
// ShowMemCardStatus's status: the dialog title and which spinner circles are lit.
enum MemCardStatus {
    kMcLoading = 0,      // "Loading..."
    kMcLoadError = 1,    // "Loading Error!"
    kMcLoaded = 2,       // "Loading" (done)
    kMcSaving = 3,       // "Saving..."
    kMcSaveError = 4,    // "Saving Error!"
    kMcSaved = 5,        // "Saving" (done)
    kMcNoSpace = 6,      // "Saving Error!": not enough space
    kMcFormatting = 7,   // "Formating..."
    kMcFormatError = 8,  // "Formating Error!"
    kMcFormatted = 9,    // "Formating" (done)
    kMcChecking = 10     // "Checking..."
};

void ShowMemCardStatus(int status) {
    char title[32] = {0};
    char line1[128] = {0};
    char line2[128] = {0};
    char line3[128] = {0};
    switch (status) {
    case kMcLoading:
        strcpy(title, "Loading...");
        break;
    case kMcChecking:
        strcpy(title, "Checking...");
        break;
    case kMcSaving:
        strcpy(title, "Saving...");
        break;
    case kMcLoaded:
        strcpy(title, "Loading");
        break;
    case kMcSaved:
        strcpy(title, "Saving");
        break;
    case kMcFormatting:
        strcpy(title, "Formating...");
        break;
    case kMcFormatted:
        strcpy(title, "Formating");
        break;
    case kMcLoadError:
        strcpy(title, "Loading Error!");
        strcpy(line1, "An error loading your game");
        strcpy(line2, "from the memory card");
        strcpy(line3, "occurred");
        break;
    case kMcSaveError:
        strcpy(title, "Saving Error!");
        strcpy(line1, "An error occurred while saving");
        strcpy(line2, "your game on the memory card");
        strcpy(line3, "");
        break;
    case kMcNoSpace:
        strcpy(title, "Saving Error!");
        strcpy(line1, "There is insufficient free space");
        strcpy(line2, "on your memory card");
        strcpy(line3, "(280KB required)");
        break;
    case kMcFormatError:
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
    gSaveSpinnerLit[0] = 0;
    gSaveSpinnerLit[2] = 0;
    gSaveSpinnerLit[1] = 0;
    int circle1 = 1;
    int circle2 = 0;
    int circle3 = 0;
    switch (status) {
    case kMcLoaded:
        circle3 = 1;
    case kMcLoading:
    case kMcLoadError:
        circle2 = 1;
    case kMcChecking:
        gSaveSpinnerLit[0] = 1;
        gSaveSpinnerLit[2] = 1;
        gSaveSpinnerLit[1] = 1;
        break;
    case kMcSaved:
        circle3 = 1;
    case kMcSaving:
    case kMcSaveError:
    case kMcNoSpace:
        circle2 = 1;
        circle1 = 0;
        gSaveSpinnerLit[2] = 1;
        gSaveSpinnerLit[1] = 1;
        break;
    case kMcFormatted:
        circle2 = 1;
    case kMcFormatting:
    case kMcFormatError:
        gSaveSpinnerLit[0] = 1;
        break;
    }
    gMemCardStatusCloseTime = GetMilliseconds() + 100;
    const char* blank = "";  // name unproven
    MenuItem items[] = {
        MenuItem(UpdateMemDialogLines),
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
        sMenuEnd,
    };
    MenuDesc desc = {"mem3line.lyt", items, IsMemCardMessageDone, 0, 0};
    int show;
    switch (status) {
    case kMcSaving:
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
    u8* lit = gSaveSpinnerLit;
    for (int i = 0; i < 3; i++, lit++) {
        if (*lit) {
            UIShowGroup(i + 1);
        } else {
            UIHideGroup(i + 1);
        }
    }
}

int IsMemCardMessageDone(int* result) { return gMemCardStatusCloseTime < GetMilliseconds(); }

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
        MenuItem(kKeyEnter, -2),
        MenuItem(CaptionContext(4), "title", tTitle),
        MenuItem(CaptionContext(4), "line1", tLine1),
        MenuItem(CaptionContext(4), "line2", tLine2),
        MenuItem(CaptionContext(4), "line3", b3),
        MenuItem(CaptionContext(4), "line4", b4),
        MenuItem(CaptionContext(4), "line5", b5),
        MenuItem(CaptionContext(4), "rbutton", tA),
        MenuItem("lbutton", b8, CaptionContext(4)),
        sMenuEnd,
    };
    gMemCardRemoved = 0;
    MenuDesc desc = {NULL, NULL, PollMemCardReinserted, 0, 0};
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
        MenuItem(kKeyEnter, -2),
        MenuItem(kKeyEscape, -1),
        MenuItem(CaptionContext(4), "title", outOfRoom),
        MenuItem("line1", notEnough, CaptionContext(4)),
        MenuItem("line2", 3, freeBlocks, 4, 0),
        MenuItem("line3", 3, pressA, 4, 0),
        MenuItem("line4", 3, orB, 4, 0),
        MenuItem("line5", blank, CaptionContext(4)),
        BlankItem("rbutton", aContinue, CaptionContext(4)),
        MenuItem("lbutton", freeMore, CaptionContext(4)),
        sMenuEnd,
    };
    gMemCardRemoved = 0;
    MenuDesc desc = {NULL, NULL, PollMemCardReinserted, 0, 0};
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
    MenuItem items[] = {
        MenuItem(kKeyEnter, -2),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        MenuItem(CaptionContext(4), "title", tTitle),
        MenuItem(CaptionContext(4), "line1", tLine1),
        MenuItem(CaptionContext(4), "line2", b2),
        MenuItem(CaptionContext(4), "line3", tLine3),
        MenuItem(CaptionContext(4), "line4", b4),
        MenuItem(CaptionContext(4), "line5", b5),
        BlankItem("rbutton", tR, 4),
        MenuItem("lbutton", tL, CaptionContext(4)),
        sMenuEnd,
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
    MenuItem items[] = {
        MenuItem(kKeyEnter, -2),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        MenuItem(CaptionContext(4), "title", notFound),
        MenuItem("line1", 3, insertCard, 4, 0),
        MenuItem(CaptionContext(4), "line2", atLeast),
        MenuItem(CaptionContext(4), "line3", intoSlot),
        MenuItem("line4", blank, CaptionContext(4)),
        MenuItem(CaptionContext(4), "line5", blank2),
        BlankItem("rbutton", retry, 4),
        MenuItem("lbutton", dontSave, CaptionContext(4)),
        sMenuEnd,
    };
    MenuDesc desc = {NULL, NULL, PollMemCardInserted, 0, 0};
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
    MenuItem items[] = {
        MenuItem(kKeyEnter, -2),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        MenuItem(CaptionContext(4), "title", save),
        MenuItem("line1", 3, askSave, 4, 0),
        MenuItem(CaptionContext(4), "line2", toCard),
        MenuItem(CaptionContext(4), "line3", slot1),
        MenuItem("line4", blank, CaptionContext(4)),
        MenuItem(CaptionContext(4), "line5", blank2),
        BlankItem("rbutton", yes, 4),
        MenuItem("lbutton", dontSave, CaptionContext(4)),
        sMenuEnd,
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
    MenuItem items[] = {
        MenuItem(kKeyEnter, -2),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        MenuItem(CaptionContext(4), "title", overwrite),
        MenuItem("line1", 3, savedGame, 4, 0),
        MenuItem(CaptionContext(4), "line2", willOverwrite),
        MenuItem(CaptionContext(4), "line3", previous),
        MenuItem("line4", blank, CaptionContext(4)),
        MenuItem(CaptionContext(4), "line5", blank2),
        BlankItem("rbutton", saveText, 4),
        MenuItem("lbutton", dontSave, CaptionContext(4)),
        sMenuEnd,
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = (MenuItem*)items;
    return UIDoMappedDialog(&desc, -999, -999, 1) == -2;
}

void fn_8023F870(struct Window*) {}

void fn_8023F874(void) {}

int UpdateSavingDialog(int* result) {
    if (gMemCardDialogPoll) {
        gMemCardDialogPoll();
    }
    s32 now = GetMilliseconds();
    if (!gSaveSpinnerDone) {
        if (now > gSaveSpinnerPollTime) {
            if (gSaveSpinnerTask->Done()) {
                gSaveSpinnerDone = 1;
            } else {
                gSaveSpinnerTask->Step();
            }
        }
    } else if (now > gSaveSpinnerCloseTime) {
        return 1;
    }
    return 0;
}

int PollMemCardInserted(int* result) {
    if (IsMemCardPresent()) {
        *result = -2;
        return 1;
    }
    return 0;
}

int PollMemCardReinserted(int* result) {
    if (gMemCardDialogPoll) {
        gMemCardDialogPoll();
    }
    if (!IsMemCardPresent()) {
        gMemCardRemoved = 1;
        return 0;
    }
    if (gMemCardRemoved && IsMemCardPresent()) {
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

int ConfirmDontEverSave(int) { return ShowYesNoDialogWithPoll("Don't Ever Save", "Are you sure?", 0); }

// Stripped from ET; only its string remains.
void McDialogStrippedImageError(void) { DebugPrint("mmemcard: image %s not found"); }

}  // extern "C"
