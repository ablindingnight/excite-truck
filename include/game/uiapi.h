#ifndef GAME_UIAPI_H
#define GAME_UIAPI_H

struct gArtSet;
// uiapi.cpp's functions that other files call, as it defines them.
#include "game/common.h"

// Only kinds reached by the factory, plus the terminator, are named.
enum UIWidgetKind {
    kWidgetEnd = 0,
    kWidgetButton = 2,
    kWidgetUnsupportedBButton = 3,
    kWidgetStaticText = 5,
    kWidgetFloatNumber = 6,
    kWidgetIntNumber = 7,
    kWidgetIntRange = 8,
    kWidgetSpinControl = 9,
    kWidgetStringChoice = 10,
    kWidgetTextInput = 11,
    kWidgetControlBinding = 12,
    kWidgetCheckBox = 13,
    kWidgetRadioButton = 14,
    kWidgetBRadioButton = 15,
    kWidgetTabButton = 16,
    kWidgetUnsupportedStamproll = 17,
    kWidgetFloatRange = 18,
    kWidgetVerticalScrollBar = 20,
    kWidgetHorizontalScrollBar = 21,
    kWidgetListBox = 23,
    kWidgetCustom = 26,
    kWidgetBTabButton = 27,
    kWidgetStyledText = 28,
    kWidgetColumn = 31,
    kWidgetArt = 33,
    kWidgetBack = 34,
    kWidgetCircleList = 35,
    kWidgetBottomBar = 36,
    kWidgetBarTab = 37,
    kWidgetMenuImage = 38,
    kWidgetMovie = 39,
    kWidgetDynamicBackground = 41,
    kWidgetFadeButton = 42,
    kWidgetTextBox = 43,
    kWidgetButtonList = 44,
    kWidgetRotatingImage = 45,
    kWidgetControlButton = 46,
    kWidgetColorBackground = 47,
    kWidgetTopTabDisplay = 48,
    kWidgetMutableChoice = 49,
    kWidgetSimpleSlider = 50,
    kWidgetTabBox = 51,
    kWidgetSwfMovie = 52,
    kWidgetDynamicTexture = 53,
    kWidgetModel = 54,
};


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
    int window;         // 0x88 the widget's group in its window: the number UIHideGroup and UIShowGroup take
    int group;          // 0x8C becomes the widget's style slot (UIWidget::style)
    int offColor, onColor, highlightColor;
    u32 field9c;        // 0x9C
    int fielda0;        // 0xA0
    int fielda4, fielda8, fieldac, fieldb0;
    u8 rest[0x80];      // 0xB4 (descriptor stride 0x134)
};

struct UIStyle {
    const char* name;
    int kind;
    void* value;        // 0x08
    void* arg0;         // 0x0C: the MenuItem's arg0 (its meaning depends on the kind)
    void* arg1;         // 0x10: the MenuItem's arg1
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

class UIContext;

UILayout* LoadLayoutFile(const char* name);
void ReleaseLytFile(UILayout* f);
UILayout* BuildMenuLayout(const UIMapping* desc);
void FreeLytFile(UILayout* f);
// popwarn.cpp: front-end dialog poller; a nonzero result closes the dialog.
int PollFrontEndSelectionMenu(int* item);
gArtSet* UIGetArrowImage(int dir, int set);
void UIBegin(void);
void UIEnd(void);
int UIIsLite(void);
void UpdateUIFrameTime(void);
void UIPlayTransitionIn(const char* filename);
void UIPlayTransitionOut(const char* filename);
s32 UIGroupIsVisible(s32 group);
// The UI group hidden while an OK or yes/no box shows (not the box's own group). Layouts also use group 0x1F
// for their own things (setmenu's rivals option, evpath's cup bar, garage's unlock reveal); there it stays 0x1F.
enum UIGroupId { kUIGroupBehindPopup = 0x1F };
void UIHideGroup(s32 group);
void UIShowGroup(s32 group);
void UIDisableGroup(s32 group);
void UIEnableGroup(s32 group);
void UIMoveGroup(s32 group, s32 x, s32 y);
void UISetMenuIndex(s32 menu_index);
s32 UIGetMenuIndex(void);
f32 GetUIFrameTime(void);
// PlayUISound's slot (gUISounds), named after the sound UIBeginMode(1) loads into it; UIBegin, its only caller, uses
// mode 1. Another mode would load rd_press, rd_accept (slots 1-3), rd_unprsnt, nothing, repair.sfx and register.sfx.
enum UISoundId {
    kUISoundPress = 0,     // a_press.sfx
    kUISoundError = 1,     // a_error.sfx
    kUISoundAccept = 2,    // a_accept.sfx
    kUISoundBack = 3,      // a_back.sfx
    kUISoundUnprsnt = 4,   // a_unprsnt.sfx
    kUISoundPopup = 5      // a_popup.sfx
};
void PlayUISound(s32 sound_index);
void ShowOkDialog(const char* title, const char* message);
int ShowYesNoDialogWithPoll(const char* title, const char* message, int (*poll)(int*));
int ShowYesNoDialogSimple(const char* title, const char* message, int defaultYes);
int IsFirstLayout(void);
int GetUIWidgetGroup(void);
const char* GetLastLayoutName(void);
void UIUpdateAnimeContext(s32 style_index, const UIContext* style);

extern "C++" gArtSet* GetBlinkerArt(s32 side);

#endif
