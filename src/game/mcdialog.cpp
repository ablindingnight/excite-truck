// Memory card dialogs ("mem3line.lyt", "msaving.lyt"): the saving spinner, the
// three-line status/error box and the yes/no prompts shown around memory card access.
// Prompts cover out of room, corrupt, not found and the like.
// Talks to: kernel, uitable, opsound.
#include "game/mcdialog.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/uiapi.h"
#include "game/rmemcard.h"
#include "game/kernel.h"
#include "game/uianime.h"
#include "game/log.h"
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

u8 gSaveSpinnerLit[3];       // which circles are lit
CardTask* gSaveSpinnerTask;   // the task the saving spinner waits on
s32 gSaveSpinnerCloseTime;         // when the spinner may close
s32 gSaveSpinnerPollTime;         // the task is polled only after this
u8 gSaveSpinnerDone;          // the task is done
void (*gMemCardDialogPoll)(void);  // called every poll
u8 gMemCardRemoved;          // the card was removed
s32 gMemCardStatusCloseTime;         // when the status box closes

const char* GetMemoryLayoutFile(void) { return "mem3line.lyt"; }

void saving_dialog_exit(struct Window*);
void saving_dialog_enter(void);
int UpdateSavingDialog(int* result);
void UpdateMemDialogLines(void);
int IsMemCardMessageDone(int* result);
int PollMemCardInserted(int* result);
int PollMemCardReinserted(int* result);
int ConfirmDontEverSave(int);

#include "game/menucaption.h"

// Runs the msaving.lyt saving dialog titled task->Title(): from 1000 ms on it steps task until Done, and closes once
// Done and 1500 ms after it opened. AppInit passes it to a setter that keeps nothing.
void InitializeSaveMenu(CardTask* task) {
    s32 now = GetMilliseconds();
    gSaveSpinnerTask = task;
    gSaveSpinnerCloseTime = now + 1500;
    gSaveSpinnerDone = 0;
    gSaveSpinnerPollTime = now + 1000;
    StringList* list = new ("string_list") StringList(14, 32);
    for (int i = 0; i < 14; i++) {
        list->Add("SAVING", 0);
    }
    MenuItem items[] = {
        MenuItem(saving_dialog_enter),
        MenuItem(saving_dialog_exit),
        CaptionItem("title", task->Title(), strlen(task->Title())),
        MenuItem("circle_list", UIMAP_STRING_LIST, list, 0, 0),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"msaving.lyt", items, UpdateSavingDialog, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    delete list;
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

// The memory card status callback: shows mem3line.lyt with a title and three lines for status (error statuses add an
// explanation, an unknown one asks for another card), lights the circles for the stage, and runs the box until 100 ms
// have passed (IsMemCardMessageDone).
void ShowMemCardStatus(int status) {
    char title[32] = {0};
    char line1[128] = {0};
    char line2[128] = {0};
    char line3[128] = {0};
    // Fill the dialog title and up to three body lines for this memory-card status.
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
    // Set the three progress circles and lit spinner indicators using fall-through stages.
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
    const char* blank = "";
    MenuItem items[] = {
        MenuItem(UpdateMemDialogLines),
        MenuItem("circle1", UIMAP_INT, &circle1, 0, 0),
        MenuItem("circle2", UIMAP_INT, &circle2, 0, 0),
        MenuItem("circle3", UIMAP_INT, &circle3, 0, 0),
        CaptionItem("title", title, 32),
        CaptionItem("line1", line1, 128),
        CaptionItem("line2", line2, 128),
        CaptionItem("line3", line3, 128),
        CaptionItem("line4", blank, 4),
        CaptionItem("line5", blank, 4),
        CaptionItem("lbutton", blank, 4),
        CaptionItem("rbutton", blank, 4),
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
        UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    }
}

void UpdateMemDialogLines(void) {
    for (int i = 0; i < 3; i++) {
        if (gSaveSpinnerLit[i]) {
            UIShowGroup(i + 1);
        } else {
            UIHideGroup(i + 1);
        }
    }
}

int IsMemCardMessageDone(int* result) { return gMemCardStatusCloseTime < GetMilliseconds(); }

// Shows the mem3line.lyt box "Settings are corrupt" with "A - Continue"; kKeyEnter closes it, as does
// PollMemCardReinserted once the card is removed and back. AppInit passes it to a setter that keeps nothing.
void ShowSettingsCorruptDialog(void) {
    const char* tTitle = "Settings are corrupt";
    const char* tLine1 = "Unable to load settings.";
    const char* tLine2 = "Press A to continue.";
    const char* b3 = "";
    const char* b4 = "";
    const char* b5 = "";
    const char* tA = "A - Continue";
    const char* b8 = "";
    MenuItem items[] = {
        MenuItem(kKeyEnter, kUIDialogOk),
        CaptionItem("title", tTitle, 4),
        CaptionItem("line1", tLine1, 4),
        CaptionItem("line2", tLine2, 4),
        CaptionItem("line3", b3, 4),
        CaptionItem("line4", b4, 4),
        CaptionItem("line5", b5, 4),
        CaptionItem("rbutton", tA, 4),
        CaptionItem("lbutton", b8, 4),
        sMenuEnd,
    };
    gMemCardRemoved = 0;
    MenuDesc desc = {NULL, NULL, PollMemCardReinserted, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Shows the "Out of Room" box (its text names an Xbox); returns 1 for kKeyEnter or a card put back, 0 for kKeyEscape.
// AppInit passes it to a setter that keeps nothing.
int ShowOutOfRoomDialog(void) {
    const char* outOfRoom = "Out of Room";
    const char* notEnough = "Your Xbox does not have enough";
    const char* freeBlocks = "free blocks to store settings.";
    const char* pressA = "Press A to continue without saving";
    const char* orB = "or B to free more blocks.";
    const char* aContinue = "A - Continue";
    const char* freeMore = "B - Free More Blocks";
    const char* blank = "";
    MenuItem items[] = {
        MenuItem(kKeyEnter, kUIDialogOk),
        MenuItem(kKeyEscape, kUIDialogBack),
        CaptionItem("title", outOfRoom, 4),
        CaptionItem("line1", notEnough, 4),
        CaptionItem("line2", freeBlocks, 4),
        CaptionItem("line3", pressA, 4),
        CaptionItem("line4", orB, 4),
        CaptionItem("line5", blank, 4),
        CaptionItem("rbutton", aContinue, 4),
        CaptionItem("lbutton", freeMore, 4),
        sMenuEnd,
    };
    gMemCardRemoved = 0;
    MenuDesc desc = {NULL, NULL, PollMemCardReinserted, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
}

// Asks whether to format the memory card; returns 1 for kKeyEnter, or 0 for kKeyEscape once ConfirmDontEverSave gets a
// yes. AppInit passes it to a setter that keeps nothing.
int ShowFormatMemCardDialog(void) {
    const char* tTitle = "Format";
    const char* tLine1 = "Format your memory card  ?";
    const char* b2 = "";
    const char* tLine3 = "This will erase any saved games";
    const char* b4 = "";
    const char* b5 = "";
    const char* tR = "FORMAT";
    const char* tL = "DON'T SAVE";
    MenuItem items[] = {
        MenuItem(kKeyEnter, kUIDialogOk),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        CaptionItem("title", tTitle, 4),
        CaptionItem("line1", tLine1, 4),
        CaptionItem("line2", b2, 4),
        CaptionItem("line3", tLine3, 4),
        CaptionItem("line4", b4, 4),
        CaptionItem("line5", b5, 4),
        CaptionItem("rbutton", tR, 4),
        CaptionItem("lbutton", tL, 4),
        sMenuEnd,
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
}

// Shows "Memory Card Not Found" (RETRY / DON'T SAVE); returns 1 when kKeyEnter or PollMemCardInserted closes it with
// -2; kKeyEscape needs a yes to ConfirmDontEverSave. AppInit passes it to a setter that keeps nothing.
int ShowMemoryCardNotFoundDialog(void) {
    const char* notFound = "Memory Card Not Found";
    const char* insertCard = "Please insert a memory card";
    const char* atLeast = "with at least 280KB of free space";
    const char* intoSlot = "into MEMORY CARD slot 1";
    const char* blank = "";
    const char* blank2 = "";
    const char* retry = "RETRY";
    const char* dontSave = "DON'T SAVE";
    MenuItem items[] = {
        MenuItem(kKeyEnter, kUIDialogOk),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        CaptionItem("title", notFound, 4),
        CaptionItem("line1", insertCard, 4),
        CaptionItem("line2", atLeast, 4),
        CaptionItem("line3", intoSlot, 4),
        CaptionItem("line4", blank, 4),
        CaptionItem("line5", blank2, 4),
        CaptionItem("rbutton", retry, 4),
        CaptionItem("lbutton", dontSave, 4),
        sMenuEnd,
    };
    MenuDesc desc = {NULL, NULL, PollMemCardInserted, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
}

// Asks whether to save to the memory card ("Save Here?"); returns 1 for kKeyEnter, or 0 for kKeyEscape once
// ConfirmDontEverSave gets a yes. AppInit passes it to a setter that keeps nothing.
int ShowSaveToCardPrompt(void) {
    const char* save = "Save Here?";
    const char* askSave = "Do you wish to save your game";
    const char* toCard = "to the memory card in";
    const char* slot1 = "MEMORY CARD slot 1?";
    const char* blank = "";
    const char* blank2 = "";
    const char* yes = "YES";
    const char* dontSave = "DON'T SAVE";
    MenuItem items[] = {
        MenuItem(kKeyEnter, kUIDialogOk),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        CaptionItem("title", save, 4),
        CaptionItem("line1", askSave, 4),
        CaptionItem("line2", toCard, 4),
        CaptionItem("line3", slot1, 4),
        CaptionItem("line4", blank, 4),
        CaptionItem("line5", blank2, 4),
        CaptionItem("rbutton", yes, 4),
        CaptionItem("lbutton", dontSave, 4),
        sMenuEnd,
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
}

// Asks whether to overwrite the saved game ("Overwrite Old Game?"); returns 1 for kKeyEnter, or 0 for kKeyEscape once
// ConfirmDontEverSave gets a yes. AppInit passes it to a setter that keeps nothing.
int ShowOverwriteSaveDialog(void) {
    const char* overwrite = "Overwrite Old Game?";
    const char* savedGame = "There is a saved game on this memory";
    const char* willOverwrite = "card. Saving now will overwrite";
    const char* previous = "your previous saved game.";
    const char* blank = "";
    const char* blank2 = "";
    const char* saveText = "SAVE";
    const char* dontSave = "DON'T SAVE";
    MenuItem items[] = {
        MenuItem(kKeyEnter, kUIDialogOk),
        MenuItem(kKeyEscape, -1, ConfirmDontEverSave),
        CaptionItem("title", overwrite, 4),
        CaptionItem("line1", savedGame, 4),
        CaptionItem("line2", willOverwrite, 4),
        CaptionItem("line3", previous, 4),
        CaptionItem("line4", blank, 4),
        CaptionItem("line5", blank2, 4),
        CaptionItem("rbutton", saveText, 4),
        CaptionItem("lbutton", dontSave, 4),
        sMenuEnd,
    };
    MenuDesc desc = {NULL, NULL, NULL, 0, 0};
    desc.layout = GetMemoryLayoutFile();
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
}

void saving_dialog_exit(struct Window*) {}

void saving_dialog_enter(void) {}

// Poll of InitializeSaveMenu's dialog: from gSaveSpinnerPollTime steps gSaveSpinnerTask until Done, then returns 1
// (close) once past gSaveSpinnerCloseTime. result is left alone.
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

// Poll of ShowMemoryCardNotFoundDialog's box: closes it with kUIDialogOk while a card is present, which
// IsMemCardPresent always reports.
int PollMemCardInserted(int* result) {
    if (IsMemCardPresent()) {
        *result = -2;
        return 1;
    }
    return 0;
}

// Poll of ShowSettingsCorruptDialog's and ShowOutOfRoomDialog's boxes: closes the box with kUIDialogOk once the card
// has been seen missing (gMemCardRemoved) and is present again. IsMemCardPresent always returns 1, so it never does.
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
