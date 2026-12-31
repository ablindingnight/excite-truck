#ifndef GAME_WINDOW_H
#define GAME_WINDOW_H
// Window tracks menu entries, focus and pointer presses. Widgets register
// their entries here and the input loop sends keys to the active window.

struct gArtSet;

// The menu window, shared by window.cpp, widgetwin.cpp and uiapi.cpp (each had its own
// view of the 0xDE8 class).
#include "game/common.h"
#include "game/uicontext.h"
#include "game/gxcanvas.h"

class UIWidget;
class Window;

struct MenuEntry {
    // The menu sorts on this first word and resets the cursor to the lowest id after each insertion.
    s32 id;     // offset 0x0
    // The widget that registered this id (AddMenuEntry, as it joins the window); the menu cursor moves focus over them.
    UIWidget* w;  // offset 0x4
};

// The mapped dialog's window keeps its widgets, menu cursor and callbacks
// together with the focused, hovered and pressed controls.
class Window {
public:
    Window(const char* bg, s32 x, s32 y, s32 w, s32 h, s32 f);
    ~Window(void);
    // window.cpp's members.
    void PlayKeySound(int key);
    int FindWidgetIndex(UIWidget* widget);
    void MoveMenuCursor(int horizontal, int positive);
    void OpenWidgets(void);
    void CloseWidgets(void);
    void PlayOpenSound(void);
    void CallFade(int phase, f32* times, f32 t);
    void PressPrimary(s32 px, s32 py);
    void ReleasePrimary(s32 px, s32 py);
    void PressSecondary(s32 px, s32 py);
    void ReleaseSecondary(s32 px, s32 py);
    void UpdatePointer(s32 px, s32 py);
    void ScrollHoverUp(s32 px, s32 py);
    void ScrollHoverDown(s32 px, s32 py);
    void ProcessInput(u16 key);
    void FocusNextWidget(void);
    void FocusPrevWidget(void);
    int* AddMenuEntry(s32 id, UIWidget* widget);
    void MenuCursorNext(void);
    void MenuCursorPrev(void);
    void SetMenuIndex(int i);
    int GetMenuIndex(void);
    void ResetMenuCursor(void);
    void UpdateFocus(UIWidget* widget);
    gArtSet* GetCursor(void);
    void UpdateWidgets(void);
    void TickWidgets(void);
    void PreDrawWidgets(void);
    void DrawContent(void);
    int IsGroupVisible(int group);
    void HideGroup(int group, f32 t);
    void ShowGroup(int group, f32 t);
    void EnableGroup(int group);
    void DisableGroup(int group);
    void MoveGroup(int group, int dx, int dy);
    void SetAnimContext(int animIndex, const UIContext* context);
    void AddWidget(UIWidget* widget, int group);
    void FocusWidgetById(int id);
    int FindWidgetAtPosition(s32 px, s32 py);

    // The constructor leaves this null. The destructor checks it before FreeStamp, but no game code assigns a stamp.
    gxStamp* stamp;                // offset 0x0
    // Always null, so destruction skips ReleaseCanvas. The separate inline canvas storage still has its pixels freed.
    gxCanvas* canvas;                // offset 0x4
    // Stays null. US layout backgrounds are empty or dialog, so DrawContent never draws a background image.
    gArtSet* image;             // offset 0x8
    // Each window allocates a 4 by 4 pixel buffer and frees it after deleting its widgets.
    gxCanvas canvas_storage;       // offset 0xC
    // Widgets in AddWidget order; count says how many (AddWidget does not check the 256 limit).
    UIWidget* widgets[256];    // offset 0x30
    // Number of widgets in the array; only AddWidget raises it, and nothing lowers it.
    s32 count;               // offset 0x430
    // Optional callback on the active window during the result loop. Mapped dialogs use it to poll for a result.
    void (*update)(Window* w);  // offset 0x434
    // Optional callback invoked without arguments after the window has opened its widgets.
    void (*open)(void);      // offset 0x438
    // Optional callback passed this window before the widgets close in reverse order.
    void (*close)(Window* w);  // offset 0x43C
    void (*fade)(int phase, f32* times, f32 t);  // offset 0x440: times[0] fades in, times[1] out
    // Below 0.9 alpha this callback can change a copy of the context for one visible widget's draw.
    void (*fadeStyle)(UIContext* context, u32 groupMask, s32 x, s32 y, s32 w, s32 h, int zero,
                      f32 alpha);  // offset 0x444
    // While a widget is pressed, moving over any other widget clears hover. Motion still goes to the pressed widget.
    UIWidget* hover;           // offset 0x448
    // Widget held by a pointer press. It takes cursor priority over hover and blocks normal key dispatch.
    UIWidget* pressed;         // offset 0x44C
    // When no widget is pressed, the focused widget gets the first chance to handle a key.
    UIWidget* focus;           // offset 0x450
    // Window left edge, screen pixels (from its opener; centred on request); drawing offsets the view by it.
    s32 x;                   // offset 0x454
    // Window top edge, screen pixels (from its opener; centred on request); drawing offsets the view by it.
    s32 y;                   // offset 0x458
    // No US layout names a background image. Horizontal centering uses screen width before this unused copy is saved.
    s32 w;                   // offset 0x45C
    // No US layout overrides screen height. Centering gives Y zero before construction. This saved height is unused.
    s32 h;                   // offset 0x460
    // Mask of hidden groups. Showing one group fades a widget in only if none of its other groups remain hidden.
    u32 hiddenGroups;        // offset 0x464
    // Mask of disabled groups. Enabling one group leaves a widget disabled if another set bit still matches it.
    u32 disabledGroups;      // offset 0x468
    // Starts at 1. Hiding more than eight widgets or showing at least eight sets 1 again. No game code reads it.
    u8 b46C;                 // offset 0x46C
    // All 32 bytes start clear and go unused. Separate masks track hidden and disabled groups.
    u8 b46D[0x20];           // offset 0x46D
    u8 pad48D[0x490 - 0x48D];
    // Mapped dialogs pass flags through CreateWidgetWindow. The bare window path and this saved copy are unused.
    s32 f490;                // offset 0x490
    // Each new entry triggers a sort. Up and down can move the menu cursor when this count exceeds one.
    s32 menuCount;           // offset 0x494
    // Current menu ID. Adding an entry selects the first sorted ID. ResetMenuCursor sets -1.
    int menuCur;             // offset 0x498
    u8 pad49C[0x4A0 - 0x49C];
    // Menu entries (id and widget), menuCount used; AddMenuEntry appends one and sorts them by id.
    MenuEntry menu[64];      // offset 0x4A0
    // Copies of 31 initially identical contexts. Drawing switches context when the next visible widget's index changes.
    UIContext animContexts[31];  // offset 0x6A0
    // Dialogs play the popup sound, skip game time resume and pause, and focus the first eligible widget.
    u8 isDialog;             // offset 0xDE4
};

// window.cpp's functions, as it defines them.

void SuppressKeySound(void);
// Unused: only SpinText::HandleKey calls these (no spin control ships). One-line wrappers the game keeps; each calls
// Window::MoveMenuCursor.
void MoveMenuLeft(Window* win);
void MoveMenuRight(Window* win);
void MoveMenuUp(Window* win);
void MoveMenuDown(Window* win);

#endif
