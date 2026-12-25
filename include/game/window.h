#ifndef GAME_WINDOW_H
#define GAME_WINDOW_H

struct gArtSet;

// The menu window, shared by window.cpp, widgetwin.cpp and uiapi.cpp (each had its own
// view of the 0xDE8 class).
#include "game/common.h"
#include "game/uicontext.h"
#include "game/gxcanvas.h"

class UIWidget;
class Window;

struct MenuEntry {
    s32 id;     // offset 0x0
    UIWidget* w;  // offset 0x4
};

class Window {
public:
    Window(const char* bg, s32 x, s32 y, s32 w, s32 h, s32 f);
    ~Window(void);
    // window.cpp's members, in the order it defines them.
    void PlayKeySound(int key);
    int FindWidgetIndex(UIWidget* widget);
    void MoveMenuCursor(int horizontal, int negative);
    void OpenWidgets(void);
    void CloseWidgets(void);
    void PlayOpenSound(void);
    void CallFade(int phase, f32* times, f32 t);
    void HandlePress(s32 px, s32 py);
    void HandlePressRelease(s32 px, s32 py);
    void PressB(s32 px, s32 py);
    void HandleRelease(s32 px, s32 py);
    void UpdatePointer(s32 px, s32 py);
    void ScrollHoverUp(s32 px, s32 py);
    void ProcessInput(u16 key);
    void UpdateMenuSelectionBack(void);
    int GetMenuIndex(void);
    void UpdateFocus(UIWidget* widget);
    gArtSet* GetCursor(void);
    void UpdateWidgets(void);
    void TickWidgets(void);
    void DrawContent(void);
    void HideGroup(int group, f32 t);
    void ShowGroup(int group, f32 t);
    void MoveGroup(int group, int a, int b);
    void SetStyle(int style_index, const UIContext* style);
    void AddWidget(UIWidget* widget, int group);
    void FocusWidgetById(int id);
    int FindWidgetAtPosition(s32 px, s32 py);

    gxStamp* stamp;                // offset 0x0
    gxCanvas* canvas;                // offset 0x4
    gArtSet* image;             // offset 0x8
    gxCanvas canvas_storage;       // offset 0xC
    UIWidget* widgets[256];    // offset 0x30
    s32 count;               // offset 0x430
    void (*update)(Window* w);  // offset 0x434
    void (*open)(void);      // offset 0x438
    void (*close)(Window* w);  // offset 0x43C
    void (*fade)(int phase, f32* times, f32 t);  // offset 0x440: times[0] fades in, times[1] out
    void (*fadeStyle)(UIContext* s, u32 mask, s32 x, s32 y, s32 h, s32 dh, int a, f32 t);  // offset 0x444
    UIWidget* hover;           // offset 0x448
    UIWidget* pressed;         // offset 0x44C
    UIWidget* focus;           // offset 0x450
    s32 x;                   // offset 0x454
    s32 y;                   // offset 0x458
    s32 w;                   // offset 0x45C
    s32 h;                   // offset 0x460
    u32 hiddenGroups;        // offset 0x464
    u32 disabledGroups;      // offset 0x468
    u8 b46C;                 // offset 0x46C
    u8 b46D[0x20];           // offset 0x46D
    u8 pad48D[0x490 - 0x48D];
    s32 f490;                // offset 0x490
    s32 menuCount;           // offset 0x494
    int menuCur;             // offset 0x498
    u8 pad49C[0x4A0 - 0x49C];
    MenuEntry menu[64];      // offset 0x4A0
    UIContext styles[31];        // offset 0x6A0
    u8 noSound;              // offset 0xDE4
};

// window.cpp's functions, as it defines them.

void SuppressKeySound(void);
void ForwardPointerToHover(Window* win, s32 x, s32 y);
void FocusNextWidget(Window* win);
void FocusPrevWidget(Window* win);
int* UpdateMenuEntries(Window* win, s32 id, UIWidget* widget);
void UpdateMenuSelection(Window* win);
void MoveMenuHorizontal(Window* win);
void MoveMenuHorizontalBack(Window* win);
void MoveMenuVertical(Window* win);
void MoveMenuVerticalBack(Window* win);
void SetMenuIndex(Window* win, int i);
void ResetMenuCursor(Window* win);
void DrawVisibleWidgets(Window* win);
int IsWidgetGroupVisible(Window* win, int group);
void EnableWidgetGroup(Window* win, int group);
void DisableWidgetGroup(Window* win, int group);

#endif
