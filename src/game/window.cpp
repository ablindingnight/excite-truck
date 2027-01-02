// A menu window owns its widgets. The widget with keyboard focus gets first chance at a key.
// The menu cursor is separate. It holds the ID of a registered entry, such as a slider or choice.
// 1. uiapi builds the window from a layout. Adding an entry sorts the list by ID and selects the first.
//    A dialog also gives focus to the first widget that can take it.
// 2. With no pointer press held, try the focused widget, then other visible, enabled widgets in order.
//    Stop at the first handler that accepts the key. It can suppress that key's sound.
// 3. Next and Previous skip disabled and invisible entries. With three or fewer eligible entries
//    they refuse to wrap. After updating the widgets, try Previous if the selection is no longer usable.
// 4. The usual hide command hides a group immediately. A timed hide can fade it out instead.
//    Widgets in a disabled group get no keys, except that the focused one is still offered them.
//    Draw the background image if present, then visible widgets in order, switching animation
//    contexts as their indices change.
// Unused: no pointer events enter the queue. Opening and returning to a window can still update hover.
// Spatial cursor moves need a spin control, absent from the US layouts.
// Talks to: uiapi, widgetwin, widgets, joy, uianime, uictx, image, res.
#include <stdlib.h>
#include "game/uianime.h"
#include "game/gxcanvas.h"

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

#include "game/uiwidget.h"
#include "game/window.h"
#include "game/keycode.h"

class Window;

u32 GetWidgetGroupMask(int group);
void AllowKeySound(void);

u8 gKeySoundSuppressed;  // keys muted

// A widget counts as visible while it is shown or still fading in.
static inline BOOL Visible(const UIWidget* widget) {
    BOOL r = FALSE;
    if (widget->shown || widget->fade_in_remaining >= 0.0f) {
        r = TRUE;
    }
    return r;
}

// Animation index of a widget: read through animIndexPtr when it has one, else its own number.
static inline s32 AnimIndexOf(const UIWidget* widget) {
    return widget->animIndexPtr ? *(int*)widget->animIndexPtr : widget->animIndex;
}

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

// Unused: only MoveMenuCursor uses it, reached only from SpinText (no spin control ships). -1 if nonzero, else 1.
static inline int Sign(int negative) { return negative ? -1 : 1; }

// Unused: only MoveMenuCursor uses it, reached only from SpinText (no spin control ships). x, or 0 when negative.
static inline int Max0(int x) { return x < 0 ? 0 : x; }

// Widget groups are bits in a 32-bit mask; a negative group means "no group".
u32 GetWidgetGroupMask(int group) { return group < 0 ? 0 : 1 << group; }

// Mutes the sound of the key being handled (ProcessInput allows it for the next); 38 calls in 8 files.
void SuppressKeySound(void) { gKeySoundSuppressed = 1; }

// Lets key sounds play again; Window::ProcessInput calls it before offering each key.
void AllowKeySound(void) { gKeySoundSuppressed = 0; }

// A bg with ".img" anywhere in its name loads that image; the name "dialog" sets isDialog (a pop-up: it later skips
// the black clear and auto-focuses).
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
    isDialog = 0;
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
            isDialog = 1;
        }
    }
    for (int i = 0; i < 0x20; i++) {
        b46D[i] = 0;
    }
    menuCount = 0;
    menuCur = -1;
    s = CreateIdentityUIContext();
    for (int i = 0; i < 31; i++) {
        animContexts[i] = *s;
    }
    DeleteUIContext(s);
}

// Delete the window's controls from last to first and free the pixels of its built-in 4-by-4 canvas.
// Unused: the window would also release a stamp graphic, a separate canvas and a background image
// if present. No window receives the first two, and no US layout specifies a window background image.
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

// Opens every widget (when the window has a fade callback it also marks the widget's animation index in the UI
// animation state), then calls the window's open callback if it has one.
void Window::OpenWidgets(void) {
    for (int i = 0; i < count; i++) {
        widgets[i]->Open();
        if (fade) {
            UiAnimeMarkAnimIndex(AnimIndexOf(widgets[i]));
        }
    }
    if (open) {
        open();
    }
}

// Calls the window's close callback if it has one, closes the widgets last to first and sets the key sound muted flag
// (SuppressKeySound).
void Window::CloseWidgets(void) {
    if (close) {
        close(this);
    }
    for (int i = count - 1; i >= 0; i--) {
        widgets[i]->Close();
    }
    SuppressKeySound();
}

// Empty in the game. RunWindow (widgetwin.cpp) calls it on the window underneath when a non-dialog window
// closes.
void Window::PlayOpenSound(void) {}

// Run the window's fade callback, if it has one.
void Window::CallFade(int phase, f32* times, f32 t) {
    if (fade) {
        fade(phase, times, t);
    }
}

// Unused: the game never queues pointer presses. The window would ignore a primary press if a control
// were already pressed. Otherwise it would pick the topmost enabled control under the pointer that is
// shown or fading in. It would give that control focus if possible and clear focus otherwise, including
// on a miss. The chosen control would receive the press even if it could not take focus.
void Window::PressPrimary(s32 px, s32 py) {
    if (!pressed) {
        s32 lx = px - x;
        s32 ly = py - y;
        int i = FindWidgetAtPosition(lx, ly);
        UIWidget* pressed_widget = 0;
        if (i >= 0) {
            pressed_widget = widgets[i];
        }
        pressed = pressed_widget;
        if (pressed_widget && pressed_widget->CanFocus()) {
            if (focus != pressed_widget) {
                UpdateFocus(pressed_widget);
            }
        } else {
            UpdateFocus(0);
        }
        if (pressed_widget) {
            pressed_widget->PressPrimary(lx, ly);
        }
    }
}

// Releases the primary press on the pressed widget (position relative to the window) and clears the pressed widget.
void Window::ReleasePrimary(s32 px, s32 py) {
    UIWidget* pressed_widget = pressed;
    px -= x;
    py -= y;
    if (pressed_widget) {
        pressed_widget->ReleasePrimary(px, py);
    }
    pressed = 0;
}

// Secondary press: same lookup as the primary press, but it only moves focus to a widget that can take it.
void Window::PressSecondary(s32 px, s32 py) {
    if (!pressed) {
        s32 lx = px - x;
        s32 ly = py - y;
        int i = FindWidgetAtPosition(lx, ly);
        UIWidget* pressed_widget = 0;
        if (i >= 0) {
            pressed_widget = widgets[i];
        }
        pressed = pressed_widget;
        if (pressed_widget && focus != pressed_widget && pressed_widget->CanFocus()) {
            UpdateFocus(pressed_widget);
        }
        if (pressed_widget) {
            pressed_widget->PressSecondary(lx, ly);
        }
    }
}

// Releases the secondary press on the pressed widget and clears the pressed widget.
void Window::ReleaseSecondary(s32 px, s32 py) {
    UIWidget* pressed_widget = pressed;
    px -= x;
    py -= y;
    if (pressed_widget) {
        pressed_widget->ReleaseSecondary(px, py);
    }
    pressed = 0;
}

// Track the pointer: swap Hover/Unhover between widgets, and keep sending moves to the pressed widget.
void Window::UpdatePointer(s32 px, s32 py) {
    s32 lx = px - x;
    s32 ly = py - y;
    int i = FindWidgetAtPosition(lx, ly);
    UIWidget* hover_widget = 0;
    if (i >= 0) {
        hover_widget = widgets[i];
    }
    if (pressed && hover_widget != pressed) {
        hover_widget = 0;
    }
    if (hover_widget != hover) {
        if (hover) {
            hover->Unhover();
        }
        hover = hover_widget;
        if (hover_widget) {
            hover_widget->Hover();
        }
    }
    if (!hover_widget) {
        hover_widget = pressed;
    }
    if (hover_widget) {
        hover_widget->PointerMove(lx, ly);
    }
}

// Scrolls the hovered widget up.
void Window::ScrollHoverUp(s32 px, s32 py) {
    if (hover) {
        hover->ScrollUp(px, py);
    }
}

// Scrolls the hovered widget down.
void Window::ScrollHoverDown(s32 px, s32 py) {
    if (hover) {
        hover->ScrollDown(px, py);
    }
}

// Offer the key to the focused widget, then to every other shown, enabled widget; the first taker plays the key sound.
void Window::ProcessInput(u16 key) {
    AllowKeySound();
    if (!pressed) {
        if (focus && focus->HandleKey(key)) {
            PlayKeySound(key);
            return;
        }
        for (int i = 0; i < count; i++) {
            UIWidget* widget = widgets[i];
            if (widget != focus && Visible(widget) && widget->enabled && widget->HandleKey(key)) {
                PlayKeySound(key);
                return;
            }
        }
    }
}

// Move focus to the next shown, enabled, focusable widget after the current one, wrapping around.
// With no focus the loop starts at 0 and visits only 1..count-1, so widget 0 is never picked.
void Window::FocusNextWidget(void) {
    int i = focus ? FindWidgetIndex(focus) : 0;
    if (i >= 0) {
        for (int n = 0; n < count - 1; n++) {
            i++;
            UIWidget* widget = widgets[i % count];
            if (Visible(widget) && widget->CanFocus() && widget->enabled) {
                UpdateFocus(widget);
                return;
            }
        }
    } else {
        DebugPrint("Couldn't find widget");
    }
}

// Like FocusNextWidget, but goes backward from the focused widget.
// With no focus the loop starts at 0 and visits only 1..count-1, so widget 0 is never picked.
void Window::FocusPrevWidget(void) {
    int i = focus ? FindWidgetIndex(focus) : 0;
    for (int n = 0; n < count - 1; n++) {
        i--;
        UIWidget* widget = widgets[(i + count) % count];
        if (Visible(widget) && widget->CanFocus() && widget->enabled) {
            UpdateFocus(widget);
            return;
        }
    }
}

// qsort order for the menu list: by entry id.
int CompareMenuEntryIds(const void* a, const void* b) { return *(const s32*)a - *(const s32*)b; }

// Add a menu item, keep the list sorted by id, put the cursor on the lowest id, and return the cursor's address.
int* Window::AddMenuEntry(s32 id, UIWidget* widget) {
    menu[menuCount].id = id;
    menu[menuCount].w = widget;
    menuCount++;
    qsort(menu, menuCount, sizeof(MenuEntry), CompareMenuEntryIds);
    menuCur = menu[0].id;
    return &menuCur;
}

// Step to the next visible, enabled entry. Refuse to wrap with three or fewer such entries.
void Window::MenuCursorNext(void) {
    int n = menuCount;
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
        if (menuCur == menu[j].id) {
            cur = j;
        }
        widget = menu[j].w;
        if (Visible(widget) && widget->enabled) {
            vis++;
        }
    }
    next = -1;
    for (i = 1; i < n; i++) {
        int idx = (cur + i) % n;
        UIWidget* widget = menu[idx].w;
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
    menuCur = menu[next].id;
}

// Same as MenuCursorNext but steps backward.
void Window::MenuCursorPrev(void) {
    UIWidget* widget;
    int n = menuCount;
    if (n < 1) {
        return;
    }
    int cur = -1;
    int vis = 0;
    int i = n;
    while (i-- > 0) {
        if (menuCur == menu[i].id) {
            cur = i;
        }
        widget = menu[i].w;
        if (Visible(widget) && widget->enabled) {
            vis++;
        }
    }
    int next = -1;
    for (int j = 1; j < n; j++) {
        int idx = (cur + n - j) % n;
        UIWidget* widget = menu[idx].w;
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
    menuCur = menu[next].id;
}

// Unused: reached only from SpinText::HandleKey (no spin control ships). Spatial cursor move: only entries more than
// 10 units away along the chosen axis count, scored by that distance plus 300 per unit of sideways offset past 10,
// and the lowest score wins.
void Window::MoveMenuCursor(int horizontal, int positive) {
    int n;
    int i;
    int cur;
    int best;
    int bestScore;
    int score;
    s32 dx;

    n = menuCount;

    if (n < 1) {
        return;
    }
    cur = -1;
    for (int first = 0; first < n; first++) {
        if (menuCur == menu[first].id) {
            cur = first;
        }
    }
    UIWidget* current_widget = menu[cur].w;
    best = cur;
    s32 pos[2] = {current_widget->left, current_widget->top};
    bestScore = 100000;
    for (i = 0; i < n; i++) {

        if (i == cur) {
            continue;
        }
        UIWidget* widget = menu[i].w;
        if (!Visible(widget) || !widget->enabled) {
            continue;
        }
        // dx and dy are how far the entry is to the left of or above the current one.
        dx = pos[0] - widget->left;
        s32 dy = pos[1] - widget->top;
        if (horizontal) {
            if (dx * Sign(positive) <= 10) {
                continue;
            }
        } else {
            if (dy * Sign(positive) <= 10) {
                continue;
            }
        }
        if (horizontal) {
            score = dx * Sign(positive) + Max0(abs(dy) - 10) * 300;
        } else {
            score = dy * Sign(positive) + Max0(abs(dx) - 10) * 300;
        }
        if (score < bestScore) {
            best = i;
            bestScore = score;
        }
    }
    if (best != -1) {
        menuCur = menu[best].id;
    }
}

// Unused: only SpinText::HandleKey calls it, and no spin control ships. Moves the menu cursor left.
void MoveMenuLeft(Window* win) { win->MoveMenuCursor(1, 0); }

// Unused: only SpinText::HandleKey calls it, and no spin control ships. Moves the menu cursor right.
void MoveMenuRight(Window* win) { win->MoveMenuCursor(1, 1); }

// Unused: only SpinText::HandleKey calls it, and no spin control ships. Moves the menu cursor up.
void MoveMenuUp(Window* win) { win->MoveMenuCursor(0, 0); }

// Unused: only SpinText::HandleKey calls it, and no spin control ships. Moves the menu cursor down.
void MoveMenuDown(Window* win) { win->MoveMenuCursor(0, 1); }

// Put the cursor on the i-th menu entry (list position, not id).
void Window::SetMenuIndex(int i) {
    if (i < 0 || i >= menuCount) {
        DebugPrint("SetMenuIndex(%d) out of range (%d)", i, menuCount);
        return;
    }
    menuCur = menu[i].id;
}

// The position in the menu list of the entry the cursor is on (0, with a message, if it is not found).
int Window::GetMenuIndex(void) {
    for (int i = 0; i < menuCount; i++) {
        if (menuCur == menu[i].id) {
            return i;
        }
    }
    DebugPrint("GetMenuIndex fails");
    return 0;
}

// Clear the menu cursor (menuCur = -1: none selected).
void Window::ResetMenuCursor(void) { menuCur = -1; }

// Moves focus to the widget (or none): blurs the old one and focuses the new one; nothing happens when it is the
// same.
void Window::UpdateFocus(UIWidget* widget) {
    if (widget != focus) {
        if (focus) {
            focus->Blur();
        }
        focus = widget;
        if (widget) {
            widget->Focus();
        }
    }
}

// Index of the last (topmost) enabled, visible widget that the point hits, or -1.
int Window::FindWidgetAtPosition(s32 px, s32 py) {
    for (int i = count - 1; i >= 0; i--) {
        UIWidget* widget = widgets[i];
        if (widget->enabled && Visible(widget) && widget->HitTest(px, py)) {
            return i;
        }
    }
    return -1;
}

// The widget's index in the window, or -1.
int Window::FindWidgetIndex(UIWidget* widget) {
    for (int i = 0; i < count; i++) {
        if (widgets[i] == widget) {
            return i;
        }
    }
    return -1;
}

// The cursor image of the pressed widget, else of the hovered one, else none.
gArtSet* Window::GetCursor(void) {
    if (pressed) {
        return pressed->CursorImage();
    }
    if (hover) {
        return hover->CursorImage();
    }
    return 0;
}

// Update every widget, then step the cursor backward if its current entry is hidden or disabled, or it is on no
// entry.
void Window::UpdateWidgets(void) {
    UIWidget* widget;
    for (int i = 0; i < count; i++) {
        widgets[i]->Update();
    }
    BOOL found = 0;
    for (int i = 0; i < menuCount; i++) {
        if (menuCur == menu[i].id) {
            widget = menu[i].w;
            if (widget->enabled && Visible(widget)) {
                found = 1;
                break;
            }
        }
    }
    if (!found) {
        MenuCursorPrev();
    }
}

// The tick for the open windows other than the active one (TickOpenWindows(0); with `all` set, the active one
// too): calls each widget's UpdateBackground, which by default only runs its fade.
void Window::TickWidgets(void) {
    for (int i = 0; i < count; i++) {
        widgets[i]->UpdateBackground();
    }
}

// Calls PreDraw on every visible widget.
void Window::PreDrawWidgets(void) {
    for (int i = 0; i < count; i++) {
        if (Visible(widgets[i])) {
            widgets[i]->PreDraw();
        }
    }
}

// Draw the background (image, or a black clear for the first layout unless it is a dialog window), then each visible
// widget under its animation context; a widget with alpha under 0.9 also gets the window's fadeStyle callback.
void Window::DrawContent(void) {
    if (image) {
        f32 screenX;
        f32 screenY;
        CalculateScreenPosition(&screenX, &screenY, 0, 0);
        DrawImageFrame(image, 0, screenX, screenY, 0.0f);
    } else if (IsFirstLayout() && !isDialog) {
        SetRenderClearColor(0xFF000000);
        ClearRenderScreen(3);
    }
    int current = -1;
    for (int i = 0; i < count; i++) {
        UIWidget* widget = widgets[i];
        if (!Visible(widget)) {
            continue;
        }
        int s = AnimIndexOf(widget);
        if (s != current) {
            if (current != -1) {
                PopUIContext();
            }
            current = s;
            AppendNodeToUIList(&animContexts[s]);
        }
        f32 alpha = Alpha(widget);
        BOOL pushed = 0;
        if (alpha < 0.9f && fadeStyle) {
            s32 widgetX;
            u32 mask;
            s32 widgetY;
            pushed = 1;
            UIContext tmp;
            tmp = *GetTopUIContext();
            f32 a = Alpha(widget);
            widgetY = widget->top;
            widgetX = widget->left;
            mask = widget->group;
            fadeStyle(&tmp, mask, widgetX, widgetY, widget->Width(), widget->bottom - widgetY, 0, a);
            AppendNodeToUIList(&tmp);
        }
        widget->Draw();
        if (pushed) {
            PopUIContext();
        }
    }
    if (current != -1) {
        PopUIContext();
    }
}

// 1 unless the group is hidden (group -1 counts as shown); WidgetWindowIsGroupVisible calls it.
int Window::IsGroupVisible(int group) { return (hiddenGroups & GetWidgetGroupMask(group)) == 0; }

// Mark the group hidden and fade out every widget in a hidden group over t.
void Window::HideGroup(int group, f32 t) {
    if (!(hiddenGroups & GetWidgetGroupMask(group))) {
        hiddenGroups |= GetWidgetGroupMask(group);
        int n = 0;
        for (int i = 0; i < count; i++) {
            if (hiddenGroups & widgets[i]->group) {
                widgets[i]->FadeOut(t);
                n++;
            }
        }
        if (n > 8) {
            b46C = 1;
        }
    }
}

// Unhide the group and fade in the widgets that no longer sit in a hidden group.
void Window::ShowGroup(int group, f32 t) {
    if (hiddenGroups & GetWidgetGroupMask(group)) {
        int n = 0;
        hiddenGroups &= ~GetWidgetGroupMask(group);
        for (int i = 0; i < count; i++) {
            if (!(hiddenGroups & widgets[i]->group)) {
                widgets[i]->FadeIn(t);
                n++;
            }
        }
        if (n >= 8) {
            b46C = 1;
        }
    }
}

// Re-enable the group's widgets (those left in no disabled group) and mark shown ones dirty for a redraw.
void Window::EnableGroup(int group) {
    if (disabledGroups & GetWidgetGroupMask(group)) {
        UIWidget* widget;
        disabledGroups &= ~GetWidgetGroupMask(group);
        for (int i = 0; i < count; i++) {
            widget = widgets[i];
            if (!(disabledGroups & widget->group)) {
                widget->enabled = 1;
                if (widget->shown) {
                    widget->dirty = 1;
                }
            }
        }
    }
}

// Disable every widget in the group and mark shown ones dirty for a redraw.
void Window::DisableGroup(int group) {
    if (!(disabledGroups & GetWidgetGroupMask(group))) {
        UIWidget* widget;
        disabledGroups |= GetWidgetGroupMask(group);
        for (int i = 0; i < count; i++) {
            widget = widgets[i];
            if (disabledGroups & widget->group) {
                widget->enabled = 0;
                if (widget->shown) {
                    widget->dirty = 1;
                }
            }
        }
    }
}

// Shift every widget in the group by (dx, dy).
void Window::MoveGroup(int group, int dx, int dy) {
    u32 group_mask = GetWidgetGroupMask(group);
    for (int i = 0; i < count; i++) {
        if (group_mask & widgets[i]->group) {
            widgets[i]->MoveBy(dx, dy);
        }
    }
}

// Copies a UI context into animation slot animIndex; UIUpdateAnimeContext calls it.
void Window::SetAnimContext(int animIndex, const UIContext* context) { animContexts[animIndex] = *context; }

// Append the widget and tag it with its group mask; in a "dialog" window the first focusable widget takes focus.
void Window::AddWidget(UIWidget* widget, int group) {
    widgets[count++] = widget;
    if (widget->CanFocus() && !focus && isDialog) {
        UpdateFocus(widget);
    }
    widget->group = GetWidgetGroupMask(group);
    widget->window = this;
    widget->OnAddedToWindow();
}

// Focus the first focusable widget whose FocusId matches.
void Window::FocusWidgetById(int id) {
    for (int i = 0; i < count; i++) {
        if (widgets[i]->CanFocus() && id == widgets[i]->FocusId()) {
            UpdateFocus(widgets[i]);
            return;
        }
    }
}

// Enter and Pause play UI sound 2, Escape sound 3, other keys sound 0, unless keys are muted.
void Window::PlayKeySound(int key) {
    if (gKeySoundSuppressed) {
        return;
    }
    if (key == kKeyEnter || key == kKeyPause) {
        PlayUISound(kUISoundAccept);
    } else if (key == kKeyEscape) {
        PlayUISound(kUISoundBack);
    } else {
        PlayUISound(kUISoundPress);
    }
}
