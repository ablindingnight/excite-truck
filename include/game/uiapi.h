#ifndef GAME_UIAPI_H
#define GAME_UIAPI_H

struct gArtSet;
// uiapi.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
// One widget in a version 5 layout. autolyt.cpp loads or builds it and uiapi.cpp creates the widget.
struct UIDesc {
    u32 type;           // 0x00 widget kind
    int flags;          // 0x04
    int x, y;           // 0x08
    int kind;           // 0x10
    int dx, dy;         // 0x14 size
    float scale;        // 0x1C
    char style[0x20];   // 0x20 style name
    char name[0x40];    // 0x40 text / resource name ('#' = style reference)
    int field80, field84;
    int window;         // 0x88
    int group;          // 0x8C
    int field90, field94, field98;
    u32 field9c;        // 0x9C
    int fielda0;        // 0xA0
    int fielda4, fielda8, fieldac, fieldb0;
    u8 rest[0x80];      // 0xB4 (descriptor stride 0x134)
};

struct UIStyle {
    const char* name;
    int kind;
    void* value;        // 0x08
    void* arg1;         // 0x0C
    void* arg2;         // 0x10
    // A float item (sliders, arrows, numeric fields) keeps its float here; the other kinds keep ints, strings or code.
    float* FloatValue(void) const { return (float*)value; }
};

// Layout + mapping a window is built from (UIDoMappedDialog and friends).
struct UILayout {
    u32 unk0;
    char name[0x20];    // 0x04 layout / background image name
    s8 hasBack;         // 0x24 also build back.lyt
    s8 hasCamera;       // 0x25
    u8 pad26[2];
    char camera[0x3C];  // 0x28
    UIDesc* descs;      // 0x64 widget descriptors, terminated by type 0
};
struct UIMapping {
    const char* name;   // 0x00 layout name ('$' = built in)
    UIStyle* styles;    // 0x04 style table, terminated by kind 0x7B
    int field8;
    mutable UILayout* layout;   // 0x0C cached foreground layout
    mutable UILayout* back;     // 0x10 cached background layout
};

extern "C" {
// popwarn.cpp: front-end dialog poller; a nonzero result closes the dialog.
int PollFrontEndSelectionMenu(int* item);

UILayout* LoadLayoutFile(const char* name);
UILayout* BuildMenuLayout(const UIMapping* map);
void ReleaseLytFile(UILayout* layout);
void FreeLytFile(UILayout* layout);
}

extern "C" {
#endif

void UIHideGroup(s32 group);
void UIShowGroup(s32 group);
void PlayUISound(s32 sound_index);
f32 GetUIFrameTime(void);
void UISetMenuIndex(s32 menu_index);
s32 UIGetMenuIndex(void);
void UIDisableGroup(s32 group);

void UIPlayTransitionIn(const char* filename);
void UIPlayTransitionOut(const char* filename);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C++" gArtSet* GetBlinkerArt(s32 arg0);
#endif


#ifdef __cplusplus
extern "C" {
#endif
int IsFirstLayout(void);
void ShowOkDialog(const char* title, const char* message);
int ShowYesNoDialogWithPoll(const char* title, const char* message, int (*poll)(int*));
void UIBegin(void);
void UIEnableGroup(s32 group);
void UIEnd(void);
void UIMoveGroup(s32 group, s32 x, s32 y);
void UpdateUIFrameTime(void);
const char* GetLastLayoutName(void);
int GetUIWidgetGroup(void);
int ShowYesNoDialogSimple(const char* title, const char* message, int defaultNo);
gArtSet* UIGetArrowImage(int dir, int set);
s32 UIGroupIsVisible(s32 group);
int UIIsLite(void);
#ifdef __cplusplus
}
#endif

#endif
