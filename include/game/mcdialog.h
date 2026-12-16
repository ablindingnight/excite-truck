#ifndef GAME_MCDIALOG_H
#define GAME_MCDIALOG_H
#include "game/common.h"

struct McMsg;
struct McChoice {
    const char* title;  // offset 0x0
    s32 result;   // offset 0x4
};

struct McDialogCfg {
    const char* title;     // offset 0x0
    const char* text;      // offset 0x4
    const char* layout;    // offset 0x8
    int (*check)(u8* p);   // offset 0xC
    s32 select;            // offset 0x10
    s32 count;             // offset 0x14
    McChoice entries[4];   // offset 0x18
};

class IMcDialog {  /* Class name unproven */
public:
    virtual void Open(void) = 0;
    virtual void Close(void) = 0;
    virtual int Run(const McDialogCfg* cfg) = 0;
    virtual void ShowMsg(const McMsg* msg) = 0;
};

extern "C" void SetNandDialogHost(IMcDialog* dialog);
class CardTask;
struct CardTask;

#ifdef __cplusplus
extern "C" {
#endif

void InitializeSaveMenu(CardTask* task);
int ShowFormatMemCardDialog(void);
void ShowMemCardStatus(int status);
int ShowMemoryCardNotFoundDialog(void);
int ShowOutOfRoomDialog(void);
int ShowOverwriteSaveDialog(void);
int ShowSaveToCardPrompt(void);
void ShowSettingsCorruptDialog(void);

#ifdef __cplusplus
}
#endif

#endif
