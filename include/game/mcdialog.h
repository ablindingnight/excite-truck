#ifndef GAME_MCDIALOG_H
#define GAME_MCDIALOG_H

// The live NAND dialog types are shared by rmemcard.cpp and mcstatus.cpp. The callbacks in mcdialog.cpp are unused.
#include "game/common.h"

struct McMsg;
struct McChoice {
    // The choice's label (a string key, localized for NAND dialogs); the dialog shows it as its option text.
    const char* title;  // offset 0x0
    // Value returned on Enter and passed to the menu button. The first choice can return 1 or 0.
    s32 result;   // offset 0x4
};

// Memory card dialog settings with a title, message, layout, optional check, initial selection
// and space for four choices.
struct McDialogCfg {
    // Dialog heading. All eight NAND entries leave it empty and translation changes only the message and choice labels.
    const char* title;     // offset 0x0
    // Message key in the NAND dialog table. A translated copy supplies the message to DrawMessage or the #msg caption.
    const char* text;      // offset 0x4
    // On the layout path, a nonnull name replaces mc_dialog.lyt, starts horizontal selection and plays the popup sound.
    const char* layout;    // offset 0x8
    // Null in all eight NAND dialogs. Neither the background loop nor the menu callback can end one by polling it.
    int (*check)(int* p);  // offset 0xC
    // Every NAND dialog starts on its first choice. Enter returns that choice's result if selection has not moved.
    s32 select;            // offset 0x10
    // Number of choices to draw or copy. The layout hides and disables the remaining option groups up to four.
    s32 count;             // offset 0x14
    // Choice titles and return values. Translation replaces the titles in a copy and keeps the results.
    McChoice entries[4];   // offset 0x18
};

// Memory card dialog interface implemented by the background and manager. InstallMemCardDialogs registers the manager.
class IMcDialog {
public:
    virtual void Open(void) = 0;
    virtual void Close(void) = 0;
    virtual int Run(const McDialogCfg* cfg) = 0;
    virtual void ShowMsg(const McMsg* msg) = 0;
};

class CardTask;

void InitializeSaveMenu(CardTask* task);
void ShowMemCardStatus(int status);
void ShowSettingsCorruptDialog(void);
int ShowOutOfRoomDialog(void);
int ShowFormatMemCardDialog(void);
int ShowMemoryCardNotFoundDialog(void);
int ShowSaveToCardPrompt(void);
int ShowOverwriteSaveDialog(void);
void SetNandDialogHost(IMcDialog* h);

#endif
