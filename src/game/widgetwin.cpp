// Widget windows (0x802160AC-0x80216D14, "WidgetWindow"): the table of up to 16 open menu windows,
// the pointer position in 640x480 screen space and its button dispatch to the active window,
// drawing every window with the pointer on top, and the modal run loop that fades a window in,
// runs it until it reports a result and fades it out again. Names are guesses apart from the strings.
// RunWindow is the modal loop. Talks to: window, uianime, mrender, uidraw, eventq, keybd.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/gxcanvas.h"
#include <math.h>

void* operator new(size_t size, const char* tag);
void OptE3Demo(void);

#include "game/uicontext.h"
#include "game/plainvec.h"
#include "game/mathutil.h"

// Fade timing a window reports for its open and close.
struct WinFade {
    f32 in;   // offset 0x0
    f32 out;  // offset 0x4
};

struct PadPos {
    s32 button;  // offset 0x0
    s32 x;       // offset 0x4
    s32 y;       // offset 0x8
    s32 fC;      // offset 0xC
    s32 f10;     // offset 0x10
    s32 f14;     // offset 0x14
};

class Window;
class Widget;

#include "game/window.h"

extern "C" {

Window* GetWindowCursor(Window* w);
void SetupCameraProjection(f32 nearPlane, f32 farPlane, f32 fov);
void ResetTransformMatrix(UIXform* m);
void SetRenderCamera(UIXform* m);
void DrawImageFrame(Window* w, int a, f32 x, f32 y, f32 z);
void ProcessWidgetWindowUpdate(void);
void TickWindowWidgets(Window* w);
void DrawVisibleWidgets(Window* w);
void SetRenderClearColor(u32 color);
void SetRenderViewport(s32 x, s32 y, s32 w, s32 h);
void ClearRenderScreen(int a);
void SetUIPulseEnabled(int active);
void DrawWindowContent(Window* w);
int PollQueuedEvent(PadPos* p);
void HandleWindowPressRelease(Window* w, s32 x, s32 y);
void HandleWindowRelease(Window* w, s32 x, s32 y);
void HandleWindowPress(Window* w, s32 x, s32 y);
void WindowPressB(Window* w, s32 x, s32 y);
void UpdateWindowPointer(Window* w, s32 x, s32 y);
void fn_80217834(Window* w, s32 x, s32 y);
void ForwardPointerToHover(Window* w, s32 x, s32 y);
int IsKeyWaiting(void);
u32 ReadKey(void);
void ProcessWindowInput(Window* w, u16 key);
void UpdateUIFrameTime(void);
void UpdateMenuJoyPads(void);
void UpdateWindowWidgets(Window* w);
void HandleMemcardAsyncError(void);
void BeginRenderFrame(void);
void RenderWidgetWindows(void);
void DrawWindowCursor(void);
int UIIsLite(void);
void fn_80230DA0(void);
void FinishRenderFrame(void);
void FinishVideoFrame(void);
void GamePanic(const char* fmt, ...);
void HideWindowGroup(Window* win, int g, f32 t);
void ShowWindowGroup(Window* win, int g, f32 t);
int IsWidgetGroupVisible(Window* win, int g);
void EnableWidgetGroup(Window* win, int g);
void DisableWidgetGroup(Window* win, int g);
void fn_80218B88(Window* win, int g, int a, int b);
void AddWidgetToWindow(Window* w, Widget* widget, int group);
#ifdef __MWERKS__
int IsRaceAbortRequested(void);  // defined char in unk_80127398.cpp; MWCC callees extend r3, retail callers read it whole
#else
char IsRaceAbortRequested(void);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void PlayUISound(int sound);
void ResumeGameTime(void);
void SetScanlineEffect(int a);
void GetMouseState(s32* x, s32* y, s32* b);
void PushUiAnimeState(void);
void OpenWindowWidgets(Window* w);
void CallWindowFade(Window* w, int phase, WinFade* fade, f32 t);
void fn_801282E8(void);
void UpdateGlobalTime(void);
void UpdateUIPulse(int a);
void RunWidgetWindowFrame(void);
f32 GetUIFrameTime(void);
void SetUiAnimeForward(void);
void SetUiAnimeReverse(void);
void fn_80216194(void);
void CloseWindowWidgets(Window* w);
void fn_80217478(Window* w);
void PopAnimState(void);
void PauseGameTime(void);
extern s32 gScreenWidth;
extern s32 gScreenHeight;
extern u8 lbl_8055F024;
}

extern f32 __float_epsilon[];  // FLT_EPSILON

static Window* gOpenWindows[16];
u8 gWidgetWindowHasResult;   // the active window reported a result
s32 gWidgetWindowResult;  // that result
s32 gWidgetWindowDepth;  // run depth
Window* gDefaultWindowCursor;
s32 gPointerX;  // pointer x
s32 gPointerY;  // pointer y
Window* gActiveWindow;  // the active window
void (*gWindowDrawCallback)(void);
void (*gWindowUpdateCallback)(void);
f32 gWidgetWindowFade;  // fade
u8 gUiWindowOpened;
u8 gSkipWindowCloseSound;

// Projection helper names unproven.
static inline f32 TransformCoordinate(const VecP& in, f32 x, f32 y, f32 z) {
    return in.x * x + in.y * y + in.z * z;
}

static inline void XformVec(const UIXform* m, const VecP* in, VecP* out) {
    if (out == in) {
        f32 x = TransformCoordinate(*in, m->basis.x.x, m->basis.y.x, m->basis.z.x);
        f32 y = TransformCoordinate(*in, m->basis.x.y, m->basis.y.y, m->basis.z.y);
        f32 z = TransformCoordinate(*in, m->basis.x.z, m->basis.y.z, m->basis.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = TransformCoordinate(*in, m->basis.x.x, m->basis.y.x, m->basis.z.x);
        out->y = TransformCoordinate(*in, m->basis.x.y, m->basis.y.y, m->basis.z.y);
        out->z = TransformCoordinate(*in, m->basis.x.z, m->basis.y.z, m->basis.z.z);
    }
}

// The empty item name the menus give their hotkey rows (MenuItem(gEmptyKeyItemName, 6, ...)). It is all zero yet sits
// in .sdata, so it was explicitly initialised; it follows uiapi's __sinit strings, so it is not uiapi's. It is
// this unit's whole .sdata (0x8055B860, 8-aligned unit start; window's .sdata begins at 0x8055B868).
#pragma explicit_zero_data on
extern "C" char gEmptyKeyItemName[8] = "";
#pragma explicit_zero_data off

/* Helper unproven: retail creates 0.0f and the int-to-float bias BEFORE the other constants of DrawWindowCursor, so an
   unused static function with those two was compiled here (dead static functions keep their constants). */
static f32 CursorCoord(int n) { if (n < 0) return 0.0f; return (f32)n; }


extern "C" {

void DrawWindowCursor(void) {
    Window* w = gActiveWindow ? GetWindowCursor(gActiveWindow) : 0;
    if (w || gDefaultWindowCursor) {
        UIXform m;
        f32 x;
        f32 y;
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
        ResetTransformMatrix(&m);
        SetRenderCamera(&m);
        x = (f32)gPointerX - 320.0f;
        y = 240.0f - (f32)gPointerY;
        if (w) {
            DrawImageFrame(w, 0, x, y, 0.0f);
        } else {
            DrawImageFrame(gDefaultWindowCursor, 0, x, y, 0.0f);
        }
    }
}

void fn_80216194(void) {
    int i = 1;
    do {
        ProcessWidgetWindowUpdate();
    } while (i++ < 3);
}

void TickOpenWindows(int all) {
    int i;
    for (i = 0; i < 16; i++) {
        if (gOpenWindows[i] && (all || gOpenWindows[i] != gActiveWindow)) {
            TickWindowWidgets(gOpenWindows[i]);
        }
    }
}

void RenderWidgetWindows(void) {
    for (int i = 0; i < 16; i++) {
        if (gOpenWindows[i]) {
            DrawVisibleWidgets(gOpenWindows[i]);
        }
    }
    if (gWindowDrawCallback) {
        gWindowDrawCallback();
    }
    SetRenderClearColor(0xFF0000FF);
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    ClearRenderScreen(2);
    for (int i = 0; i < 16; i++) {
        Window* w = gOpenWindows[i];
        if (w) {
            UIXform m;
            VecP v;
            VecP t;
            SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
            ResetTransformMatrix(&m);
            SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
            v.Set(-(f32)w->x, (f32)w->y, 0.0f);
            XformVec(&m, &v, &t);
            m.translation.v[0] += t.x;
            m.translation.v[1] += t.y;
            m.translation.v[2] += t.z;
            SetRenderCamera(&m);
            SetUIPulseEnabled(w == gActiveWindow);
            DrawWindowContent(w);
        }
    }
    SetUIPulseEnabled(1);
}

void PollWindowInput(void) {
    PadPos p;
    if (PollQueuedEvent(&p)) {
        gPointerX = (s32)(640.0f * (f32)p.x / (f32)gScreenWidth);
        gPointerY = (s32)(480.0f * (f32)p.y / (f32)gScreenHeight);
        if (gActiveWindow) {
            switch (p.button) {
            case 1:
                HandleWindowPressRelease(gActiveWindow, gPointerX, gPointerY);
                break;
            case 3:
                HandleWindowRelease(gActiveWindow, gPointerX, gPointerY);
                break;
            case 0:
                HandleWindowPress(gActiveWindow, gPointerX, gPointerY);
                break;
            case 2:
                WindowPressB(gActiveWindow, gPointerX, gPointerY);
                break;
            case 8:
                UpdateWindowPointer(gActiveWindow, gPointerX, gPointerY);
                break;
            case 6:
                fn_80217834(gActiveWindow, gPointerX, gPointerY);
                break;
            case 7:
                ForwardPointerToHover(gActiveWindow, gPointerX, gPointerY);
                break;
            }
        }
    }
    if (IsKeyWaiting()) {
        u32 key = ReadKey();
        if (gActiveWindow) {
            ProcessWindowInput(gActiveWindow, key);
        }
    }
}

void RunWidgetWindowFrame(void) {
    s32 depth = gWidgetWindowDepth;
    UpdateUIFrameTime();
    if (gWindowUpdateCallback) {
        gWindowUpdateCallback();
    }
    PollWindowInput();
    if (gActiveWindow) {
        UpdateMenuJoyPads();
    }
    TickOpenWindows(0);
    if (gActiveWindow) {
        UpdateWindowWidgets(gActiveWindow);
    }
    if (depth == gWidgetWindowDepth) {
        if (!gWidgetWindowHasResult) {
            ProcessWidgetWindowUpdate();
        }
        HandleMemcardAsyncError();
    }
}

void ProcessWidgetWindowUpdate(void) {
    BeginRenderFrame();
    RenderWidgetWindows();
    DrawWindowCursor();
    if (!UIIsLite()) {
        OptE3Demo();
    }
    if (lbl_8055F024) {
        fn_80230DA0();
    }
    FinishRenderFrame();
    FinishVideoFrame();
}

u8* GetUiWindowOpenedFlag(void) { return &gUiWindowOpened; }

void InitWidgetWindows(void) {
    int i;
    gActiveWindow = 0;
    for (i = 0; i < 16; i++) {
        gOpenWindows[i] = 0;
    }
    gDefaultWindowCursor = 0;
    gWindowDrawCallback = 0;
    gWindowUpdateCallback = 0;
}

void fn_8021676C(void) {}

Window* CreateWidgetWindow(const char* a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    Window* w = new ("WidgetWindow") Window(a, b, c, d, e, f);
    int i;
    for (i = 0; i < 16; i++) {
        if (!gOpenWindows[i]) {
            gOpenWindows[i] = w;
            return w;
        }
    }
    GamePanic("Can't allocate another window (increase MAX_WINDOWS)");
    return 0;
}

void DeleteUnmanagedWindow(Window* w) {
    int i;
    for (i = 0; i < 16; i++) {
        if (gOpenWindows[i] == w) {
            delete w;
            gOpenWindows[i] = 0;
            return;
        }
    }
    GamePanic("Deleting unmanaged window");
}

void SetWidgetWindowResult(s32 result) {
    gWidgetWindowResult = result;
    gWidgetWindowHasResult = 1;
}

void HideWidgetGroup(Window* w, int g, f32 t) { HideWindowGroup(w, g, t); }

void ShowWidgetGroup(Window* w, int g, f32 t) { ShowWindowGroup(w, g, t); }

int fn_802168D4(Window* w, int g) { return IsWidgetGroupVisible(w, g); }

void fn_802168D8(Window* w, int g) { EnableWidgetGroup(w, g); }

void fn_802168DC(Window* w, int g) { DisableWidgetGroup(w, g); }

void fn_802168E0(Window* w, int g, int a, int b) { fn_80218B88(w, g, a, b); }

Window* GetActiveWidgetWindow(void) { return gActiveWindow; }

void fn_802168EC(Window* w, Widget* widget, int group) { AddWidgetToWindow(w, widget, group); }

s32 RunWindow(Window* w) {
    Window* prev;
    BOOL started;
    f32 tOut;
    f32 zero;
    f32 rate;
    f32 t;
    f32 rateOut;
    s32 b;
    WinFade fade;
    gWidgetWindowDepth++;
    if (IsRaceAbortRequested()) {
        return -1;
    }
    if (w->noSound) {
        PlayUISound(5);
    } else {
        ResumeGameTime();
    }
    SetScanlineEffect(0);
    gUiWindowOpened = 1;
    GetMouseState(&gPointerX, &gPointerY, &b);
    fade.in = 0.0f;
    prev = gActiveWindow;
    gActiveWindow = w;
    fade.out = 0.0f;
    PushUiAnimeState();
    OpenWindowWidgets(w);
    CallWindowFade(w, 0, &fade, 0.0f);
    fn_801282E8();
    gWidgetWindowHasResult = 0;
    if (prev) {
        gWidgetWindowResult = 0;
    }
    UpdateWindowPointer(gActiveWindow, gPointerX, gPointerY);
    UpdateUIFrameTime();
    UpdateUIFrameTime();
    rate = 1.0f / MaxF(fade.in, 0.01f);
    t = (f32)__fabs(fade.in) <= __float_epsilon[0] ? 1.0f : 0.0f;
    started = 0;
    gWidgetWindowFade = t;
    while (!gWidgetWindowHasResult) {
        UpdateGlobalTime();
        if (gActiveWindow) {
            if (gActiveWindow->update) {
                gActiveWindow->update(gActiveWindow);
            }
            if (t < 1.0f) {
                CallWindowFade(gActiveWindow, 1, &fade, t);
            } else {
                if (!started) {
                    started = 1;
                    UpdateUIPulse(0);
                }
                CallWindowFade(gActiveWindow, 2, &fade, 1.0f);
            }
        }
        if (t < 0.65f) {
            while (IsKeyWaiting()) {
                ReadKey();
            }
        }
        RunWidgetWindowFrame();
        t += rate * GetUIFrameTime();
        gWidgetWindowFade = MinF(t, 1.0f);
        if (IsRaceAbortRequested()) {
            gWidgetWindowResult = -1;
            break;
        }
    }
    IsRaceAbortRequested();
    if (gWidgetWindowResult == -1) {
        SetUiAnimeForward();
    } else {
        SetUiAnimeReverse();
    }
    CallWindowFade(w, 0, &fade, 0.0f);
    rateOut = 1.0f / MaxF(fade.out, 0.01f);
    tOut = 1.0f;
    if ((f32)__fabs(fade.out) <= __float_epsilon[0]) {
        tOut = 0.0f;
    }
    gWidgetWindowFade = tOut;
    if (!gSkipWindowCloseSound) {
        PlayUISound(4);
    } else {
        gSkipWindowCloseSound = 0;
    }
    zero = 0.0f;
    for (;;) {
        tOut = MaxF(zero, tOut);
        gWidgetWindowFade = tOut;
        if (IsRaceAbortRequested()) {
            gWidgetWindowResult = -1;
            break;
        }
        if (fade.out > zero) {
            UpdateGlobalTime();
            if (gActiveWindow) {
                CallWindowFade(gActiveWindow, 3, &fade, tOut);
            }
        }
        TickOpenWindows(1);
        ProcessWidgetWindowUpdate();
        if (zero == tOut) {
            break;
        }
        tOut -= rateOut * GetUIFrameTime();
        UpdateUIFrameTime();
    }
    fn_80216194();
    gWidgetWindowHasResult = 0;
    CloseWindowWidgets(w);
    gActiveWindow = prev;
    if (prev) {
        UpdateWindowPointer(prev, gPointerX, gPointerY);
        if (!w->noSound) {
            fn_80217478(gActiveWindow);
        }
    }
    PopAnimState();
    if (!w->noSound) {
        PauseGameTime();
    }
    return gWidgetWindowResult;
}

void SkipWindowCloseSound(void) { gSkipWindowCloseSound = 1; }

f32 GetWidgetWindowFade(void) { return gWidgetWindowFade; }
}
