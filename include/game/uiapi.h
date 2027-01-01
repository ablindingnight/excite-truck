#ifndef GAME_UIAPI_H
#define GAME_UIAPI_H
// Menu layouts, controls, dialog answers, groups and sounds. autolyt.cpp loads the layouts. Unused: it
// would build a plain layout from a menu's list of choices. In the garage the truck selection check keeps
// waiting for input.

struct gArtSet;
// uiapi.cpp's functions that other files call, as it defines them.
#include "game/common.h"
#include "game/menuitem.h"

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
    // Kind-specific flags passed to the widget (text and art options); CustomText takes mask 0x80000000 as its mode.
    int flags;          // 0x04
    // x and y: position in layout pixels, byte-swapped on load; widgets take them as their left and top.
    int x, y;           // 0x08
    // Always 0: no shipped widget sets it (1,427 of 1,427) and built layouts zero it. Becomes the widget's kind.
    int kind;           // 0x10
    int dx, dy;         // 0x14 size
    // Text height from the layout. TextBox divides by font height for its scale and Column passes the integer part.
    float scale;        // 0x1C
    char style[0x20];   // 0x20 style name
    char name[0x40];    // 0x40 text / resource name ('#' = style reference)
    int field80, field84;  // field84 sets the CustomText text effect or the Column background color.
    int group;          // 0x88 the widget's group in its window: the number UIHideGroup and UIShowGroup take
    int animIndex;      // 0x8C the "anim_index" of the screen's animation file that moves and fades this widget
    // TextBox takes offColor directly. CustomText also uses it for the highlighted off text.
    // CustomText uses onColor for both on foregrounds.
    // Column uses highlightColor for both highlighted foregrounds, regardless of offColor and onColor.
    int offColor, onColor, highlightColor;
    // Six words whose meaning depends on the widget kind: a colour, a count, a mode, a speed... TextBox,
    // ControlButton and CustomText read param2..param4 as a rotation (x, y, z, floats).
    u32 param0;         // 0x9C
    // Widget argument: art color (CircleList too, unused). TextBox: 0 all lines, 1 clip with a note, else clip only.
    int param1;         // 0xA0
    int param2, param3, param4, param5;  // param2-4: float angle bits or a param2 flag. param5: backdrop or tab flag.
    u8 rest[0x80];      // 0xB4 (descriptor stride 0x134)
};

// A layout a window is built from (loaded from a .lyt file, or built by BuildMenuLayout when the name starts with
// '$'), for UIDoMappedDialog and friends.
struct UILayout {
    // The loader swaps this word and never tests it. It is 1 in eight US layouts and zero in the other 75.
    u32 unk0;
    char name[0x20];    // 0x04 layout / background image name
    s8 hasBack;         // 0x24 also build back.lyt
    // Would request the named camera when opening a window in lite mode. Clear in all 83 US layouts.
    s8 hasCamera;       // 0x25
    u8 pad26[2];
    // Lite mode could select a camera by name. All US layouts leave the camera switch clear.
    char camera[0x3C];  // 0x28
    UIDesc* descs;      // 0x64 widget descriptors, terminated by type 0
};

class UIContext;

UILayout* LoadLayoutFile(const char* name);
void ReleaseLytFile(UILayout* f);
UILayout* BuildMenuLayout(const MenuDesc* desc);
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
// OK and Yes/No boxes ask the window underneath to hide this group. Cup and event menus and the truck
// unlock screen use it for button prompts.
// Unused: The old Display and Audio menus would try to hide this group with rivals disabled.
// Neither layout puts any controls in the group.
enum UIGroupId {
    kUIGroupBehindPopup = 0x1F,
    kUIGroupPrompts = 0x1F  // the same group, named for what layouts keep in it: Back, Continue and Records prompts
};
void UIHideGroup(s32 group);
void UIShowGroup(s32 group);
void UIDisableGroup(s32 group);
void UIEnableGroup(s32 group);
void UIMoveGroup(s32 group, s32 dx, s32 dy);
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
int GetUIWidgetAnimIndex(void);
const char* GetLastLayoutName(void);
void UIUpdateAnimeContext(s32 animIndex, const UIContext* context);

extern "C++" gArtSet* GetBlinkerArt(s32 side);

#endif
