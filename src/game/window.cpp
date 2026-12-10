// Menu window (0x80216D14-0x80218E98): a window holds up to 256 widgets, its background (".img" or
// the plain "dialog" frame), 31 text styles, the pointer press/release/move routing with hover,
// press and keyboard focus, the menu cursor over registered menu items (next/previous/spatial
// moves), widget groups that fade or disable together, and drawing the widgets with their styles.
// Names are guesses apart from the strings.
// Main type: Window, built from a .lyt layout. Talks to: widgets, uiapi, uianime, uictx, image, res.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"

extern "C" {
char* strstr(const char* s, const char* t);
int strcasecmp(const char* a, const char* b);
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
int abs(int x);
}

#include "game/window.h"
#include "game/keycode.h"

class Window;

class Widget {
public:
    virtual ~Widget(void);
    virtual void Open(void);                // 0x0C
    virtual void Close(void);               // 0x10
    virtual void Attach(void);              // 0x14
    virtual int Id(void);                   // 0x18
    virtual void Unk1C(void);
    virtual void Group(int a, int b);       // 0x20
    virtual void Unk24(void);
    virtual void Draw(void);                // 0x28
    virtual void DrawText(void);            // 0x2C
    virtual void Unk30(void);
    virtual void Focus(void);               // 0x34
    virtual void Blur(void);                // 0x38
    virtual void PressA(s32 x, s32 y);      // 0x3C
    virtual void ReleaseA(s32 x, s32 y);    // 0x40
    virtual void PressB(s32 x, s32 y);      // 0x44
    virtual void ReleaseB(s32 x, s32 y);    // 0x48
    virtual void Move(s32 x, s32 y);        // 0x4C
    virtual void Unk50(s32 x, s32 y);
    virtual void Unk54(s32 x, s32 y);
    virtual void Hover(void);               // 0x58
    virtual void Unhover(void);             // 0x5C
    virtual int Cursor(void);               // 0x60
    virtual int Key(u32 key);               // 0x64
    virtual int Focusable(void);            // 0x68
    virtual void Unk6C(void);
    virtual int Hit(s32 x, s32 y);          // 0x70
    virtual void Unk74(void);
    virtual s32 Height(void);               // 0x78
    virtual void Tick(void);                // 0x7C
    virtual void Tick2(void);               // 0x80

    s32 x;          // offset 0x4
    s32 y;          // offset 0x8
    s32 fC;         // offset 0xC
    s32 bottom;     // offset 0x10
    u8 pad14[0x1A - 0x14];
    u8 shown;       // offset 0x1A
    u8 enabled;     // offset 0x1B
    f32 fadeIn;     // offset 0x1C
    f32 fadeOut;    // offset 0x20
    u8 pad24[0x2C - 0x24];
    Window* window; // offset 0x2C
    u8 pad30[0x234 - 0x30];
    u8 dirty;       // offset 0x234
    u32 mask;       // offset 0x238
    s32 style;      // offset 0x23C
    s32* stylePtr;  // offset 0x240
};


extern "C" {
u32 GetWidgetGroupMask(int i);
void SuppressKeySound(void);
void AllowKeySound(void);
void SetCanvasSize(void* p, int a, int b);
void FreeCanvasPixels(void* p);
int ResourceExists(const char* name);
void* gxGetImage(const char* name);
void DebugPrint(const char* fmt, ...);
const Style* CreateIdentityUIContext(void);
void DeleteUIContext(const Style*);  // UIContext* (uictx.cpp); deletes what CreateIdentityUIContext made
void FreeStamp(void* p);
void ReleaseCanvas(void* p);
void ReleaseImage(void* p);
void fn_802368B4(s32 style);
int FindWidgetAtPosition(Window* w, s32 x, s32 y);
void UpdateWindowFocus(Window* w, Widget* wd);
void PlayWindowKeySound(Window* w, int key);
int FindWindowWidgetIndex(Window* w, Widget* wd);
void UpdateMenuSelection(Window* w);
void UpdateWindowMenuSelection(Window* w);
void MoveWindowMenuCursor(Window* w, int horizontal, int negative);
void CalculateScreenPosition(f32* x, f32* y, int a, int b);
void DrawImageFrame(void* p, int a, f32 x, f32 y, f32 z);
int IsFirstLayout(void);
void SetRenderClearColor(u32 color);
void ClearRenderScreen(int a);
void PopUIContext(void);
void AppendNodeToUIList(const Style* s);
const Style* GetTopUIContext(void);
void AnimateWidgetFadeOut(Widget* w, f32 t);
void FadeInWidget(Widget* w, f32 t);
void PlayUISound(int sound);
}

u8 gKeySoundSuppressed;  // keys muted

static inline BOOL Visible(const Widget* w) {
    BOOL r = FALSE;
    if (w->shown || w->fadeOut >= 0.0f) {
        r = TRUE;
    }
    return r;
}

static inline s32 StyleOf(const Widget* w) { return w->stylePtr ? *w->stylePtr : w->style; }

static inline f32 Alpha(const Widget* w) {
    if (w->fadeOut >= 0.0f) {
        return 1.0f - w->fadeOut;
    }
    if (w->fadeIn >= 0.0f) {
        return w->fadeIn;
    }
    if (w->shown) {
        return 1.0f;
    }
    return 0.0f;
}

static inline int Sign(int negative) { return negative ? -1 : 1; }

static inline int Max0(int x) { return x < 0 ? 0 : x; }

extern "C" {

u32 GetWidgetGroupMask(int i) { return i < 0 ? 0 : 1 << i; }

void SuppressKeySound(void) { gKeySoundSuppressed = 1; }

void AllowKeySound(void) { gKeySoundSuppressed = 0; }
}

Window::Window(const char* bg, s32 x, s32 y, s32 w, s32 h, s32 f) {
    const Style* s;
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
    SetCanvasSize(fC, 4, 4);
    noSound = 0;
    f0 = 0;
    f4 = 0;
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

Window::~Window(void) {
    for (int i = count - 1; i >= 0; i--) {
        delete widgets[i];
    }
    FreeCanvasPixels(fC);
    if (f0) {
        FreeStamp(f0);
    }
    if (f4) {
        ReleaseCanvas(f4);
    }
    if (image) {
        ReleaseImage(image);
    }
}

extern "C" {

void OpenWindowWidgets(Window* win) {
    for (int i = 0; i < win->count; i++) {
        win->widgets[i]->Open();
        if (win->fade) {
            fn_802368B4(StyleOf(win->widgets[i]));
        }
    }
    if (win->open) {
        win->open();
    }
}

void CloseWindowWidgets(Window* win) {
    if (win->close) {
        win->close();
    }
    for (int i = win->count - 1; i >= 0; i--) {
        win->widgets[i]->Close();
    }
    SuppressKeySound();
}

void fn_80217478(Window* win) {}

void CallWindowFade(Window* win, int phase, void* fade, f32 t) {
    if (win->fade) {
        win->fade(phase, fade, t);
    }
}

void HandleWindowPress(Window* win, s32 x, s32 y) {
    if (!win->pressed) {
        s32 lx = x - win->x;
        s32 ly = y - win->y;
        int i = FindWidgetAtPosition(win, lx, ly);
        Widget* wd = 0;
        if (i >= 0) {
            wd = win->widgets[i];
        }
        win->pressed = wd;
        if (wd && wd->Focusable()) {
            if (win->focus != wd) {
                UpdateWindowFocus(win, wd);
            }
        } else {
            UpdateWindowFocus(win, 0);
        }
        if (wd) {
            wd->PressA(lx, ly);
        }
    }
}

void HandleWindowPressRelease(Window* win, s32 x, s32 y) {
    Widget* wd = win->pressed;
    x -= win->x;
    y -= win->y;
    if (wd) {
        wd->ReleaseA(x, y);
    }
    win->pressed = 0;
}

void WindowPressB(Window* win, s32 x, s32 y) {
    if (!win->pressed) {
        s32 lx = x - win->x;
        s32 ly = y - win->y;
        int i = FindWidgetAtPosition(win, lx, ly);
        Widget* wd = 0;
        if (i >= 0) {
            wd = win->widgets[i];
        }
        win->pressed = wd;
        if (wd && win->focus != wd && wd->Focusable()) {
            UpdateWindowFocus(win, wd);
        }
        if (wd) {
            wd->PressB(lx, ly);
        }
    }
}

void HandleWindowRelease(Window* win, s32 x, s32 y) {
    Widget* wd = win->pressed;
    x -= win->x;
    y -= win->y;
    if (wd) {
        wd->ReleaseB(x, y);
    }
    win->pressed = 0;
}

void UpdateWindowPointer(Window* win, s32 x, s32 y) {
    s32 lx = x - win->x;
    s32 ly = y - win->y;
    int i = FindWidgetAtPosition(win, lx, ly);
    Widget* wd = 0;
    if (i >= 0) {
        wd = win->widgets[i];
    }
    if (win->pressed && wd != win->pressed) {
        wd = 0;
    }
    if (wd != win->hover) {
        if (win->hover) {
            win->hover->Unhover();
        }
        win->hover = wd;
        if (wd) {
            wd->Hover();
        }
    }
    if (!wd) {
        wd = win->pressed;
    }
    if (wd) {
        wd->Move(lx, ly);
    }
}

void fn_80217834(Window* win, s32 x, s32 y) {
    if (win->hover) {
        win->hover->Unk50(x, y);
    }
}

void ForwardPointerToHover(Window* win, s32 x, s32 y) {
    if (win->hover) {
        win->hover->Unk54(x, y);
    }
}

void ProcessWindowInput(Window* win, u32 key) {
    AllowKeySound();
    if (!win->pressed) {
        if (win->focus && win->focus->Key(key)) {
            PlayWindowKeySound(win, key);
            return;
        }
        for (int i = 0; i < win->count; i++) {
            Widget* wd = win->widgets[i];
            if (wd != win->focus && Visible(wd) && wd->enabled && wd->Key(key)) {
                PlayWindowKeySound(win, key);
                return;
            }
        }
    }
}

void FocusNextWidget(Window* win) {
    int i = win->focus ? FindWindowWidgetIndex(win, win->focus) : 0;
    if (i >= 0) {
        for (int n = 0; n < win->count - 1; n++) {
            i++;
            Widget* wd = win->widgets[i % win->count];
            if (Visible(wd) && wd->Focusable() && wd->enabled) {
                UpdateWindowFocus(win, wd);
                return;
            }
        }
    } else {
        DebugPrint("Couldn't find widget");
    }
}

void FocusPrevWidget(Window* win) {
    int i = win->focus ? FindWindowWidgetIndex(win, win->focus) : 0;
    for (int n = 0; n < win->count - 1; n++) {
        i--;
        Widget* wd = win->widgets[(i + win->count) % win->count];
        if (Visible(wd) && wd->Focusable() && wd->enabled) {
            UpdateWindowFocus(win, wd);
            return;
        }
    }
}

int CompareMenuEntryIds(const void* a, const void* b) { return *(const s32*)a - *(const s32*)b; }

s32* UpdateMenuEntries(Window* win, s32 id, Widget* wd) {
    win->menu[win->menuCount].id = id;
    win->menu[win->menuCount].w = wd;
    win->menuCount++;
    qsort(win->menu, win->menuCount, sizeof(MenuEntry), CompareMenuEntryIds);
    win->menuCur = win->menu[0].id;
    return &win->menuCur;
}

void UpdateMenuSelection(Window* win) {
    int n = win->menuCount;
    int next;
    int i;
    int cur;
    Widget* wd;
    if (n < 1) {
        return;
    }
    cur = -1;
    int vis = 0;
    for (int j = 0; j < n; j++) {
        if (win->menuCur == win->menu[j].id) {
            cur = j;
        }
        wd = win->menu[j].w;
        if (Visible(wd) && wd->enabled) {
            vis++;
        }
    }
    next = -1;
    for (i = 1; i < n; i++) {
        int idx = (cur + i) % n;
        Widget* wd = win->menu[idx].w;
        if (Visible(wd) && wd->enabled) {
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

void UpdateWindowMenuSelection(Window* win) {
    Widget* wd;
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
        wd = win->menu[i].w;
        if (Visible(wd) && wd->enabled) {
            vis++;
        }
    }
    int next = -1;
    for (int j = 1; j < n; j++) {
        int idx = (cur + n - j) % n;
        Widget* wd = win->menu[idx].w;
        if (Visible(wd) && wd->enabled) {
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
    Widget* cw = win->menu[cur].w;
    best = cur;
    s32 pos[2] = {cw->x, cw->y};
    bestScore = 100000;
    for (i = 0; i < n; i++) {

        if (i == cur) {
            continue;
        }
        Widget* wd = win->menu[i].w;
        if (!Visible(wd) || !wd->enabled) {
            continue;
        }
        dx = pos[0] - wd->x;
        s32 dy = pos[1] - wd->y;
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

void SetMenuIndex(Window* win, int i) {
    if (i < 0 || i >= win->menuCount) {
        DebugPrint("SetMenuIndex(%d) out of range (%d)", i, win->menuCount);
        return;
    }
    win->menuCur = win->menu[i].id;
}

int GetWindowMenuIndex(Window* win) {
    for (int i = 0; i < win->menuCount; i++) {
        if (win->menuCur == win->menu[i].id) {
            return i;
        }
    }
    DebugPrint("GetMenuIndex fails");
    return 0;
}

void ResetMenuCursor(Window* win) { win->menuCur = -1; }

void UpdateWindowFocus(Window* win, Widget* wd) {
    if (wd != win->focus) {
        if (win->focus) {
            win->focus->Blur();
        }
        win->focus = wd;
        if (wd) {
            wd->Focus();
        }
    }
}

int FindWidgetAtPosition(Window* win, s32 x, s32 y) {
    for (int i = win->count - 1; i >= 0; i--) {
        Widget* wd = win->widgets[i];
        if (wd->enabled && Visible(wd) && wd->Hit(x, y)) {
            return i;
        }
    }
    return -1;
}

int FindWindowWidgetIndex(Window* win, Widget* wd) {
    for (int i = 0; i < win->count; i++) {
        if (win->widgets[i] == wd) {
            return i;
        }
    }
    return -1;
}

int GetWindowCursor(Window* win) {
    if (win->pressed) {
        return win->pressed->Cursor();
    }
    if (win->hover) {
        return win->hover->Cursor();
    }
    return 0;
}

void UpdateWindowWidgets(Window* win) {
    Widget* wd;
    for (int i = 0; i < win->count; i++) {
        win->widgets[i]->Tick();
    }
    BOOL found = 0;
    for (int i = 0; i < win->menuCount; i++) {
        if (win->menuCur == win->menu[i].id) {
            wd = win->menu[i].w;
            if (wd->enabled && Visible(wd)) {
                found = 1;
                break;
            }
        }
    }
    if (!found) {
        UpdateWindowMenuSelection(win);
    }
}

void TickWindowWidgets(Window* win) {
    for (int i = 0; i < win->count; i++) {
        win->widgets[i]->Tick2();
    }
}

void DrawVisibleWidgets(Window* win) {
    for (int i = 0; i < win->count; i++) {
        if (Visible(win->widgets[i])) {
            win->widgets[i]->DrawText();
        }
    }
}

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
        Widget* wd = win->widgets[i];
        if (!Visible(wd)) {
            continue;
        }
        int s = StyleOf(wd);
        if (s != style) {
            if (style != -1) {
                PopUIContext();
            }
            style = s;
            AppendNodeToUIList(&win->styles[s]);
        }
        f32 al = Alpha(wd);
        BOOL pushed = 0;
        if (al < 0.9f && win->fadeStyle) {
            pushed = 1;
            Style tmp = *GetTopUIContext();
            f32 a = Alpha(wd);
            {
                s32 x;
                u32 mask;
                s32 y;
                y = wd->y;
                x = wd->x;
                mask = wd->mask;
                win->fadeStyle(&tmp, mask, x, y, wd->Height(), wd->bottom - y, 0, a);
            }
            AppendNodeToUIList(&tmp);
        }
        wd->Draw();
        if (pushed) {
            PopUIContext();
        }
    }
    if (style != -1) {
        PopUIContext();
    }
}

int IsWidgetGroupVisible(Window* win, int g) { return (win->hiddenGroups & GetWidgetGroupMask(g)) == 0; }

void HideWindowGroup(Window* win, int g, f32 t) {
    if (!(win->hiddenGroups & GetWidgetGroupMask(g))) {
        win->hiddenGroups |= GetWidgetGroupMask(g);
        int n = 0;
        for (int i = 0; i < win->count; i++) {
            if (win->hiddenGroups & win->widgets[i]->mask) {
                AnimateWidgetFadeOut(win->widgets[i], t);
                n++;
            }
        }
        if (n > 8) {
            win->b46C = 1;
        }
    }
}

void ShowWindowGroup(Window* win, int g, f32 t) {
    if (win->hiddenGroups & GetWidgetGroupMask(g)) {
        int n = 0;
        win->hiddenGroups &= ~GetWidgetGroupMask(g);
        for (int i = 0; i < win->count; i++) {
            if (!(win->hiddenGroups & win->widgets[i]->mask)) {
                FadeInWidget(win->widgets[i], t);
                n++;
            }
        }
        if (n >= 8) {
            win->b46C = 1;
        }
    }
}

void EnableWidgetGroup(Window* win, int g) {
    if (win->disabledGroups & GetWidgetGroupMask(g)) {
        Widget* wd;
        win->disabledGroups &= ~GetWidgetGroupMask(g);
        for (int i = 0; i < win->count; i++) {
            wd = win->widgets[i];
            if (!(win->disabledGroups & wd->mask)) {
                wd->enabled = 1;
                if (wd->shown) {
                    wd->dirty = 1;
                }
            }
        }
    }
}

void DisableWidgetGroup(Window* win, int g) {
    if (!(win->disabledGroups & GetWidgetGroupMask(g))) {
        Widget* wd;
        win->disabledGroups |= GetWidgetGroupMask(g);
        for (int i = 0; i < win->count; i++) {
            wd = win->widgets[i];
            if (win->disabledGroups & wd->mask) {
                wd->enabled = 0;
                if (wd->shown) {
                    wd->dirty = 1;
                }
            }
        }
    }
}

void fn_80218B88(Window* win, int g, int a, int b) {
    u32 m = GetWidgetGroupMask(g);
    for (int i = 0; i < win->count; i++) {
        if (m & win->widgets[i]->mask) {
            win->widgets[i]->Group(a, b);
        }
    }
}

void SetWindowStyle(Window* win, int i, const Style* s) { win->styles[i] = *s; }

void AddWidgetToWindow(Window* win, Widget* wd, int g) {
    win->widgets[win->count++] = wd;
    if (wd->Focusable() && !win->focus && win->noSound) {
        UpdateWindowFocus(win, wd);
    }
    wd->mask = GetWidgetGroupMask(g);
    wd->window = win;
    wd->Attach();
}

void FocusWindowWidgetById(Window* win, int id) {
    for (int i = 0; i < win->count; i++) {
        if (win->widgets[i]->Focusable() && id == win->widgets[i]->Id()) {
            UpdateWindowFocus(win, win->widgets[i]);
            return;
        }
    }
}

void PlayWindowKeySound(Window* win, int key) {
    if (gKeySoundSuppressed) {
        return;
    }
    if (key == kKeyEnter || (u32)key == kKeyPause) {
        PlayUISound(2);
    } else if ((u32)key == kKeyEscape) {
        PlayUISound(3);
    } else {
        PlayUISound(0);
    }
}
}
