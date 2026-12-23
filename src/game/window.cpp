// Menu window (0x80216D14-0x80218E98): a window holds up to 256 widgets, its background (".img" or
// the plain "dialog" frame), 31 text styles, the pointer press/release/move routing with hover,
// press and keyboard focus, the menu cursor over registered menu items (next/previous/spatial
// moves), widget groups that fade or disable together, and drawing the widgets with their styles.
// Names are guesses apart from the strings.
// Main type: Window, built from a .lyt layout. Talks to: widgets, uiapi, uianime, uictx, image, res.
#include <stdlib.h>
#include "game/uianime.h"

class UIWidget;
#include <string.h>
#include "game/common.h"
#include "game/image.h"
#include "game/uidraw.h"
#include "game/uiapi.h"
#include "game/res.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"

extern "C" {
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
}

#include "game/uiwidget.h"
#include "game/window.h"
#include "game/keycode.h"

class Window;

extern "C" {
u32 GetWidgetGroupMask(int group);
void AllowKeySound(void);
void SetCanvasSize(gxCanvas* canvas, int w, int h);
void FreeCanvasPixels(gxCanvas* canvas);
int FindWidgetAtPosition(Window* win, s32 x, s32 y);
void PlayWindowKeySound(Window* win, int key);
int FindWindowWidgetIndex(Window* win, UIWidget* widget);
void MoveWindowMenuCursor(Window* win, int horizontal, int negative);
void AnimateWidgetFadeOut(UIWidget* self, float duration);
void FadeInWidget(UIWidget* self, float duration);
}

u8 gKeySoundSuppressed;  // keys muted

// A widget counts as visible while it is shown or still fading in.
static inline BOOL Visible(const UIWidget* widget) {
    BOOL r = FALSE;
    if (widget->shown || widget->fade_in_remaining >= 0.0f) {
        r = TRUE;
    }
    return r;
}

// Style slot of a widget: read through stylePtr when it has one, else its own style number.
static inline s32 StyleOf(const UIWidget* widget) { return widget->stylePtr ? *(int*)widget->stylePtr : widget->style; }

// Draw opacity: rises 0 to 1 while fading in, falls to 0 while fading out, else 1 when shown.
static inline f32 Alpha(const UIWidget* widget) {
    if (widget->fade_in_remaining >= 0.0f) {
        return 1.0f - widget->fade_in_remaining;
    }
    if (widget->fade_out_remaining >= 0.0f) {
        return widget->fade_out_remaining;
    }
    if (widget->shown) {
        return 1.0f;
    }
    return 0.0f;
}

static inline int Sign(int negative) { return negative ? -1 : 1; }

static inline int Max0(int x) { return x < 0 ? 0 : x; }

extern "C" {

// Widget groups are bits in a 32-bit mask; a negative group means "no group".
u32 GetWidgetGroupMask(int group) { return group < 0 ? 0 : 1 << group; }

void SuppressKeySound(void) { gKeySoundSuppressed = 1; }

void AllowKeySound(void) { gKeySoundSuppressed = 0; }
}

// bg ending in ".img" loads that image; the name "dialog" sets noSound (which later skips the black clear and
// auto-focuses).
Window::Window(const char* bg, s32 x, s32 y, s32 w, s32 h, s32 f) {
    UIContext* s;
    this->x = x;
    f490 = f;
    this->y = y;
    this->w = w;
    this->h = h;
    b46C = 1;
    count = 0;
    update = 0;
    open = 0;
    close = 0;
    fade = 0;
    fadeStyle = 0;
    hover = 0;
    pressed = 0;
    focus = 0;
    disabledGroups = 0;
    hiddenGroups = 0;
    SetCanvasSize(&canvas_storage, 4, 4);
    noSound = 0;
    stamp = 0;
    canvas = 0;
    image = 0;
    if (bg && *bg) {
        if (strstr(bg, ".img")) {
            if (ResourceExists(bg)) {
                image = gxGetImage(bg);
            } else {
                DebugPrint("UI: missing background %s", bg);
            }
        } else if (strcasecmp(bg, "dialog") == 0) {
            noSound = 1;
        }
    }
    for (int i = 0; i < 0x20; i++) {
        b46D[i] = 0;
    }
    menuCount = 0;
    menuCur = -1;
    s = CreateIdentityUIContext();
    for (int i = 0; i < 31; i++) {
        styles[i] = *s;
    }
    DeleteUIContext(s);
}

// Deletes the widgets last to first and gives back the canvas pixels, stamp, canvas and background image.
Window::~Window(void) {
    for (int i = count - 1; i >= 0; i--) {
        delete widgets[i];
    }
    FreeCanvasPixels(&canvas_storage);
    if (stamp) {
        FreeStamp(stamp);
    }
    if (canvas) {
        ReleaseCanvas(canvas);
    }
    if (image) {
        ReleaseImage(image);
    }
}

extern "C" {

// Opens every widget (when the window has a fade callback it also marks the widget's style in the UI animation
// state), then calls the window's open callback if it has one.
void OpenWindowWidgets(Window* win) {
    for (int i = 0; i < win->count; i++) {
        win->widgets[i]->Open();
        if (win->fade) {
            UiAnimeMarkWidgetStyle(StyleOf(win->widgets[i]));
        }
    }
    if (win->open) {
        win->open();
    }
}

// Calls the window's close callback if it has one, closes the widgets last to first and sets the key sound muted flag
// (SuppressKeySound).
void CloseWindowWidgets(Window* win) {
    if (win->close) {
        win->close(win);
    }
    for (int i = win->count - 1; i >= 0; i--) {
        win->widgets[i]->Close();
    }
    SuppressKeySound();
}

void PlayWindowOpenSound(Window* win) {}

// Run the window's fade callback, if it has one.
void CallWindowFade(Window* win, int phase, f32* times, f32 t) {
    if (win->fade) {
        win->fade(phase, times, t);
    }
}

// Primary press: find the widget under the pointer, give it focus if it can take it, and forward the press.
void HandleWindowPress(Window* win, s32 x, s32 y) {
    if (!win->pressed) {
        s32 lx = x - win->x;
        s32 ly = y - win->y;
        int i = FindWidgetAtPosition(win, lx, ly);
        UIWidget* pressed_widget = 0;
        if (i >= 0) {
            pressed_widget = win->widgets[i];
        }
        win->pressed = pressed_widget;
        if (pressed_widget && pressed_widget->CanFocus()) {
            if (win->focus != pressed_widget) {
                UpdateWindowFocus(win, pressed_widget);
            }
        } else {
            UpdateWindowFocus(win, 0);
        }
        if (pressed_widget) {
            pressed_widget->PressPrimary(lx, ly);
        }
    }
}

// Releases the primary press on the pressed widget (position relative to the window) and clears the pressed widget.
void HandleWindowPressRelease(Window* win, s32 x, s32 y) {
    UIWidget* pressed_widget = win->pressed;
    x -= win->x;
    y -= win->y;
    if (pressed_widget) {
        pressed_widget->ReleasePrimary(x, y);
    }
    win->pressed = 0;
}

// Secondary press: same lookup as the primary press, but it only moves focus to a widget that can take it.
void WindowPressB(Window* win, s32 x, s32 y) {
    if (!win->pressed) {
        s32 lx = x - win->x;
        s32 ly = y - win->y;
        int i = FindWidgetAtPosition(win, lx, ly);
        UIWidget* pressed_widget = 0;
        if (i >= 0) {
            pressed_widget = win->widgets[i];
        }
        win->pressed = pressed_widget;
        if (pressed_widget && win->focus != pressed_widget && pressed_widget->CanFocus()) {
            UpdateWindowFocus(win, pressed_widget);
        }
        if (pressed_widget) {
            pressed_widget->PressSecondary(lx, ly);
        }
    }
}

// Releases the secondary press on the pressed widget and clears the pressed widget.
void HandleWindowRelease(Window* win, s32 x, s32 y) {
    UIWidget* pressed_widget = win->pressed;
    x -= win->x;
    y -= win->y;
    if (pressed_widget) {
        pressed_widget->ReleaseSecondary(x, y);
    }
    win->pressed = 0;
}

// Track the pointer: swap Hover/Unhover between widgets, and keep sending moves to the pressed widget.
void UpdateWindowPointer(Window* win, s32 x, s32 y) {
    s32 lx = x - win->x;
    s32 ly = y - win->y;
    int i = FindWidgetAtPosition(win, lx, ly);
    UIWidget* hover_widget = 0;
    if (i >= 0) {
        hover_widget = win->widgets[i];
    }
    if (win->pressed && hover_widget != win->pressed) {
        hover_widget = 0;
    }
    if (hover_widget != win->hover) {
        if (win->hover) {
            win->hover->Unhover();
        }
        win->hover = hover_widget;
        if (hover_widget) {
            hover_widget->Hover();
        }
    }
    if (!hover_widget) {
        hover_widget = win->pressed;
    }
    if (hover_widget) {
        hover_widget->PointerMove(lx, ly);
    }
}

// Scrolls the hovered widget up.
void ScrollWindowHoverUp(Window* win, s32 x, s32 y) {
    if (win->hover) {
        win->hover->ScrollUp(x, y);
    }
}

// Scrolls the hovered widget down.
void ForwardPointerToHover(Window* win, s32 x, s32 y) {
    if (win->hover) {
        win->hover->ScrollDown(x, y);
    }
}

// Offer the key to the focused widget, then to every other shown, enabled widget; the first taker plays the key sound.
void ProcessWindowInput(Window* win, u16 key) {
    AllowKeySound();
    if (!win->pressed) {
        if (win->focus && win->focus->HandleKey(key)) {
            PlayWindowKeySound(win, key);
            return;
        }
        for (int i = 0; i < win->count; i++) {
            UIWidget* widget = win->widgets[i];
            if (widget != win->focus && Visible(widget) && widget->enabled && widget->HandleKey(key)) {
                PlayWindowKeySound(win, key);
                return;
            }
        }
    }
}

// Move focus to the next shown, enabled, focusable widget after the current one, wrapping around.
void FocusNextWidget(Window* win) {
    int i = win->focus ? FindWindowWidgetIndex(win, win->focus) : 0;
    if (i >= 0) {
        for (int n = 0; n < win->count - 1; n++) {
            i++;
            UIWidget* widget = win->widgets[i % win->count];
            if (Visible(widget) && widget->CanFocus() && widget->enabled) {
                UpdateWindowFocus(win, widget);
                return;
            }
        }
    } else {
        DebugPrint("Couldn't find widget");
    }
}

// Like FocusNextWidget, but goes backward from the focused widget.
void FocusPrevWidget(Window* win) {
    int i = win->focus ? FindWindowWidgetIndex(win, win->focus) : 0;
    for (int n = 0; n < win->count - 1; n++) {
        i--;
        UIWidget* widget = win->widgets[(i + win->count) % win->count];
        if (Visible(widget) && widget->CanFocus() && widget->enabled) {
            UpdateWindowFocus(win, widget);
            return;
        }
    }
}

// qsort order for the menu list: by entry id.
int CompareMenuEntryIds(const void* a, const void* b) { return *(const s32*)a - *(const s32*)b; }

// Add a menu item, keep the list sorted by id, put the cursor on the lowest id, and return the cursor's address.
int* UpdateMenuEntries(Window* win, s32 id, UIWidget* widget) {
    win->menu[win->menuCount].id = id;
    win->menu[win->menuCount].w = widget;
    win->menuCount++;
    qsort(win->menu, win->menuCount, sizeof(MenuEntry), CompareMenuEntryIds);
    win->menuCur = win->menu[0].id;
    return &win->menuCur;
}

// Step the menu cursor forward to the next shown, enabled entry; it stays put if that wraps with 3 or fewer shown.
void UpdateMenuSelection(Window* win) {
    int n = win->menuCount;
    int next;
    int i;
    int cur;
    UIWidget* widget;
    if (n < 1) {
        return;
    }
    cur = -1;
    int vis = 0;
    for (int j = 0; j < n; j++) {
        if (win->menuCur == win->menu[j].id) {
            cur = j;
        }
        widget = win->menu[j].w;
        if (Visible(widget) && widget->enabled) {
            vis++;
        }
    }
    next = -1;
    for (i = 1; i < n; i++) {
        int idx = (cur + i) % n;
        UIWidget* widget = win->menu[idx].w;
        if (Visible(widget) && widget->enabled) {
            next = idx;
            break;
        }
    }
    if (next < 0) {
        return;
    }
    if (next <= cur && vis <= 3) {
        return;
    }
    win->menuCur = win->menu[next].id;
}

// Same as UpdateMenuSelection but steps backward.
void UpdateWindowMenuSelection(Window* win) {
    UIWidget* widget;
    int n = win->menuCount;
    if (n < 1) {
        return;
    }
    int cur = -1;
    int vis = 0;
    int i = n;
    while (i-- > 0) {
        if (win->menuCur == win->menu[i].id) {
            cur = i;
        }
        widget = win->menu[i].w;
        if (Visible(widget) && widget->enabled) {
            vis++;
        }
    }
    int next = -1;
    for (int j = 1; j < n; j++) {
        int idx = (cur + n - j) % n;
        UIWidget* widget = win->menu[idx].w;
        if (Visible(widget) && widget->enabled) {
            next = idx;
            break;
        }
    }
    if (next < 0) {
        return;
    }
    if (next >= cur && vis <= 3) {
        return;
    }
    win->menuCur = win->menu[next].id;
}

// Spatial cursor move: only entries more than 10 units away along the chosen axis count, scored by that distance plus
// 300 per unit of sideways offset past 10, and the lowest score wins.
void MoveWindowMenuCursor(Window* win, int horizontal, int negative) {
    int n;
    int i;
    int cur;
    int best;
    int bestScore;
    int score;
    s32 dx;

    n = win->menuCount;

    if (n < 1) {
        return;
    }
    cur = -1;
    for (int first = 0; first < n; first++) {
        if (win->menuCur == win->menu[first].id) {
            cur = first;
        }
    }
    UIWidget* current_widget = win->menu[cur].w;
    best = cur;
    s32 pos[2] = {current_widget->left, current_widget->top};
    bestScore = 100000;
    for (i = 0; i < n; i++) {

        if (i == cur) {
            continue;
        }
        UIWidget* widget = win->menu[i].w;
        if (!Visible(widget) || !widget->enabled) {
            continue;
        }
        dx = pos[0] - widget->left;
        s32 dy = pos[1] - widget->top;
        if (horizontal) {
            if (dx * Sign(negative) <= 10) {
                continue;
            }
        } else {
            if (dy * Sign(negative) <= 10) {
                continue;
            }
        }
        if (horizontal) {
            score = dx * Sign(negative) + Max0(abs(dy) - 10) * 300;
        } else {
            score = dy * Sign(negative) + Max0(abs(dx) - 10) * 300;
        }
        if (score < bestScore) {
            best = i;
            bestScore = score;
        }
    }
    if (best != -1) {
        win->menuCur = win->menu[best].id;
    }
}

void MoveMenuHorizontal(Window* win) { MoveWindowMenuCursor(win, 1, 0); }

void MoveMenuHorizontalBack(Window* win) { MoveWindowMenuCursor(win, 1, 1); }

void MoveMenuVertical(Window* win) { MoveWindowMenuCursor(win, 0, 0); }

void MoveMenuVerticalBack(Window* win) { MoveWindowMenuCursor(win, 0, 1); }

// Put the cursor on the i-th menu entry (list position, not id).
void SetMenuIndex(Window* win, int i) {
    if (i < 0 || i >= win->menuCount) {
        DebugPrint("SetMenuIndex(%d) out of range (%d)", i, win->menuCount);
        return;
    }
    win->menuCur = win->menu[i].id;
}

// The position in the menu list of the entry the cursor is on (0, with a message, if it is not found).
int GetWindowMenuIndex(Window* win) {
    for (int i = 0; i < win->menuCount; i++) {
        if (win->menuCur == win->menu[i].id) {
            return i;
        }
    }
    DebugPrint("GetMenuIndex fails");
    return 0;
}

// Clear the menu cursor (menuCur = -1: none selected).
void ResetMenuCursor(Window* win) { win->menuCur = -1; }

// Moves focus to the widget (or none): blurs the old one and focuses the new one; nothing happens when it is the
// same.
void UpdateWindowFocus(Window* win, UIWidget* widget) {
    if (widget != win->focus) {
        if (win->focus) {
            win->focus->Blur();
        }
        win->focus = widget;
        if (widget) {
            widget->Focus();
        }
    }
}

// Index of the last (topmost) enabled, visible widget that the point hits, or -1.
int FindWidgetAtPosition(Window* win, s32 x, s32 y) {
    for (int i = win->count - 1; i >= 0; i--) {
        UIWidget* widget = win->widgets[i];
        if (widget->enabled && Visible(widget) && widget->HitTest(x, y)) {
            return i;
        }
    }
    return -1;
}

// The widget's index in the window, or -1.
int FindWindowWidgetIndex(Window* win, UIWidget* widget) {
    for (int i = 0; i < win->count; i++) {
        if (win->widgets[i] == widget) {
            return i;
        }
    }
    return -1;
}

// The cursor image of the pressed widget, else of the hovered one, else none.
gArtSet* GetWindowCursor(Window* win) {
    if (win->pressed) {
        return win->pressed->CursorImage();
    }
    if (win->hover) {
        return win->hover->CursorImage();
    }
    return 0;
}

// Update every widget, then step the cursor backward if its current entry is hidden or disabled.
void UpdateWindowWidgets(Window* win) {
    UIWidget* widget;
    for (int i = 0; i < win->count; i++) {
        win->widgets[i]->Update();
    }
    BOOL found = 0;
    for (int i = 0; i < win->menuCount; i++) {
        if (win->menuCur == win->menu[i].id) {
            widget = win->menu[i].w;
            if (widget->enabled && Visible(widget)) {
                found = 1;
                break;
            }
        }
    }
    if (!found) {
        UpdateWindowMenuSelection(win);
    }
}

// Updates every widget's background.
void TickWindowWidgets(Window* win) {
    for (int i = 0; i < win->count; i++) {
        win->widgets[i]->UpdateBackground();
    }
}

// Calls PreDraw on every visible widget.
void DrawVisibleWidgets(Window* win) {
    for (int i = 0; i < win->count; i++) {
        if (Visible(win->widgets[i])) {
            win->widgets[i]->PreDraw();
        }
    }
}

// Draw the background (image, or a black clear for the first layout unless it is a dialog window), then each visible
// widget under its style
// context; a widget with alpha under 0.9 also gets the window's fadeStyle callback.
void DrawWindowContent(Window* win) {
    if (win->image) {
        f32 x;
        f32 y;
        CalculateScreenPosition(&x, &y, 0, 0);
        DrawImageFrame(win->image, 0, x, y, 0.0f);
    } else if (IsFirstLayout() && !win->noSound) {
        SetRenderClearColor(0xFF000000);
        ClearRenderScreen(3);
    }
    int style = -1;
    for (int i = 0; i < win->count; i++) {
        UIWidget* widget = win->widgets[i];
        if (!Visible(widget)) {
            continue;
        }
        int s = StyleOf(widget);
        if (s != style) {
            if (style != -1) {
                PopUIContext();
            }
            style = s;
            AppendNodeToUIList(&win->styles[s]);
        }
        f32 alpha = Alpha(widget);
        BOOL pushed = 0;
        if (alpha < 0.9f && win->fadeStyle) {
            s32 x;
            u32 mask;
            s32 y;
            pushed = 1;
            UIContext tmp;
            tmp = *GetTopUIContext();
            f32 a = Alpha(widget);
            y = widget->top;
            x = widget->left;
            mask = widget->group;
            win->fadeStyle(&tmp, mask, x, y, widget->Width(), widget->bottom - y, 0, a);
            AppendNodeToUIList(&tmp);
        }
        widget->Draw();
        if (pushed) {
            PopUIContext();
        }
    }
    if (style != -1) {
        PopUIContext();
    }
}

int IsWidgetGroupVisible(Window* win, int group) { return (win->hiddenGroups & GetWidgetGroupMask(group)) == 0; }

// Mark the group hidden and fade out every widget in a hidden group over t.
void HideWindowGroup(Window* win, int group, f32 t) {
    if (!(win->hiddenGroups & GetWidgetGroupMask(group))) {
        win->hiddenGroups |= GetWidgetGroupMask(group);
        int n = 0;
        for (int i = 0; i < win->count; i++) {
            if (win->hiddenGroups & win->widgets[i]->group) {
                AnimateWidgetFadeOut(win->widgets[i], t);
                n++;
            }
        }
        if (n > 8) {
            win->b46C = 1;
        }
    }
}

// Unhide the group and fade in the widgets that no longer sit in a hidden group.
void ShowWindowGroup(Window* win, int group, f32 t) {
    if (win->hiddenGroups & GetWidgetGroupMask(group)) {
        int n = 0;
        win->hiddenGroups &= ~GetWidgetGroupMask(group);
        for (int i = 0; i < win->count; i++) {
            if (!(win->hiddenGroups & win->widgets[i]->group)) {
                FadeInWidget(win->widgets[i], t);
                n++;
            }
        }
        if (n >= 8) {
            win->b46C = 1;
        }
    }
}

// Re-enable the group's widgets (those left in no disabled group) and mark shown ones dirty for a redraw.
void EnableWidgetGroup(Window* win, int group) {
    if (win->disabledGroups & GetWidgetGroupMask(group)) {
        UIWidget* widget;
        win->disabledGroups &= ~GetWidgetGroupMask(group);
        for (int i = 0; i < win->count; i++) {
            widget = win->widgets[i];
            if (!(win->disabledGroups & widget->group)) {
                widget->enabled = 1;
                if (widget->shown) {
                    widget->dirty = 1;
                }
            }
        }
    }
}

// Disable every widget in the group and mark shown ones dirty for a redraw.
void DisableWidgetGroup(Window* win, int group) {
    if (!(win->disabledGroups & GetWidgetGroupMask(group))) {
        UIWidget* widget;
        win->disabledGroups |= GetWidgetGroupMask(group);
        for (int i = 0; i < win->count; i++) {
            widget = win->widgets[i];
            if (win->disabledGroups & widget->group) {
                widget->enabled = 0;
                if (widget->shown) {
                    widget->dirty = 1;
                }
            }
        }
    }
}

// Shift every widget in the group by (a, b).
void MoveWindowGroup(Window* win, int group, int a, int b) {
    u32 group_mask = GetWidgetGroupMask(group);
    for (int i = 0; i < win->count; i++) {
        if (group_mask & win->widgets[i]->group) {
            win->widgets[i]->MoveBy(a, b);
        }
    }
}

void SetWindowStyle(Window* win, int style_index, const UIContext* style) { win->styles[style_index] = *style; }

// Append the widget and tag it with its group mask; in a "dialog" window the first focusable widget takes focus.
void AddWidgetToWindow(Window* win, UIWidget* widget, int group) {
    win->widgets[win->count++] = widget;
    if (widget->CanFocus() && !win->focus && win->noSound) {
        UpdateWindowFocus(win, widget);
    }
    widget->group = GetWidgetGroupMask(group);
    widget->window = win;
    widget->OnAddedToWindow();
}

// Focus the first focusable widget whose FocusId matches.
void FocusWindowWidgetById(Window* win, int id) {
    for (int i = 0; i < win->count; i++) {
        if (win->widgets[i]->CanFocus() && id == win->widgets[i]->FocusId()) {
            UpdateWindowFocus(win, win->widgets[i]);
            return;
        }
    }
}

// Enter and Pause play UI sound 2, Escape sound 3, other keys sound 0, unless keys are muted.
void PlayWindowKeySound(Window* win, int key) {
    if (gKeySoundSuppressed) {
        return;
    }
    if (key == kKeyEnter || key == kKeyPause) {
        PlayUISound(2);
    } else if (key == kKeyEscape) {
        PlayUISound(3);
    } else {
        PlayUISound(0);
    }
}
}
