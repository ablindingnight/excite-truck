// Widget windows ("WidgetWindow"): the table of up to 16 open menu windows,
// the pointer position in 640x480 screen space and its button dispatch to the active window,
// drawing every window with the pointer on top, and the modal run loop that fades a window in,
// runs it until it reports a result and fades it out again.
// RunWindow is the modal loop. Talks to: window, uianime, mrender, uidraw, eventq, keybd.
#include "game/gtime.h"
#include "game/sysupdate.h"
#include "game/rmemcard.h"
#include "game/vec3_inl.h"

// An empty hook in mem.cpp, called once a window is open.
#include "game/mem.h"
#include "game/common.h"
#include "game/image.h"
#include "game/mrender.h"
#include "game/uiapi.h"
#include "game/joy.h"
#include "game/keybd.h"
#include "game/eventq.h"
#include "game/vidsetup.h"
#include "game/cmdline.h"
#include "game/widgetwin.h"
#include "game/uianime.h"
#include "game/uidraw.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/gxcanvas.h"
#include <math.h>


#include "game/uicontext.h"
#include "game/plainvec.h"
#include "game/mathutil.h"

// Fade timing a window reports for its open and close.
class Window;
class UIWidget;

#include "game/window.h"
#include "game/vecmul.h"

void ProcessWidgetWindowUpdate(void);


void RenderWidgetWindows(void);
void DrawWindowCursor(void);
void RunWidgetWindowFrame(void);
void PresentWindowCloseFrames(void);


static Window* gOpenWindows[16];
u8 gWidgetWindowHasResult;   // the active window reported a result
s32 gWidgetWindowResult;  // that result
s32 gWidgetWindowDepth;  // run depth
gArtSet* gDefaultWindowCursor;
s32 gPointerX;  // pointer x
s32 gPointerY;  // pointer y
Window* gActiveWindow;  // the active window
void (*gWindowDrawCallback)(void);
void (*gWindowUpdateCallback)(void);
f32 gWidgetWindowFade;  // fade
u8 gUiWindowOpened;
u8 gSkipWindowCloseSound;

// The game has 0.0f and the int-to-float bias before the other constants of DrawWindowCursor, so
// this unused function used them here.
static f32 CursorCoord(int n) {
    if (n < 0) return 0.0f;
    return (f32)n;
}


// Takes the active window's cursor art, else gDefaultWindowCursor; when there is one, sets up a camera with
// DegToRad(kDefaultFovDeg) and draws its frame 0 at (gPointerX - 320.0f, 240.0f - gPointerY).
void DrawWindowCursor(void) {
    gArtSet* cursor = gActiveWindow ? gActiveWindow->GetCursor() : 0;
    if (cursor || gDefaultWindowCursor) {
        ValMatrix m;
        f32 x;
        f32 y;
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
        ResetTransformMatrix(&m);
        SetRenderCamera(&m);
        x = gPointerX - 320.0f;
        y = 240.0f - gPointerY;
        if (cursor) {
            DrawImageFrame(cursor, 0, x, y, 0.0f);
        } else {
            DrawImageFrame(gDefaultWindowCursor, 0, x, y, 0.0f);
        }
    }
}

// Runs three window updates before RunWindow closes the widgets.
void PresentWindowCloseFrames(void) {
    int i = 1;
    do {
        ProcessWidgetWindowUpdate();
    } while (i++ < 3);
}

// Ticks the open windows, skipping the active one unless all is nonzero.
void TickOpenWindows(int all) {
    int i;
    for (i = 0; i < 16; i++) {
        if (gOpenWindows[i] && (all || gOpenWindows[i] != gActiveWindow)) {
            gOpenWindows[i]->TickWidgets();
        }
    }
}

// Calls PreDraw on every open window's visible widgets and runs gWindowDrawCallback, then clears the depth only
// (ClearRenderScreen(2) leaves the colour) and draws each open window with the camera moved by its x and y; only the
// active window gets the UI pulse, which is switched back on at the end.
void RenderWidgetWindows(void) {
    for (int i = 0; i < 16; i++) {
        if (gOpenWindows[i]) {
            gOpenWindows[i]->PreDrawWidgets();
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
            ValMatrix m;
            ValVec3 v;
            ValVec3 t;
            SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
            ResetTransformMatrix(&m);
            SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
            v.Set(-(f32)w->x, w->y, 0.0f);
            MulVecM(&t, &v, &m.rot);
            AddVec3(&m.pos, m.pos, t);
            SetRenderCamera(&m);
            SetUIPulseEnabled(w == gActiveWindow);
            w->DrawContent();
        }
    }
    SetUIPulseEnabled(1);
}

// Takes one queued pointer event, scales it to 640x480 in gPointerX/gPointerY and passes it to the active window by
// op (0 press, 1 release, 2 and 3 secondary press and release, 8 move, 6 and 7 scroll up and down); then reads one
// waiting key and gives it to the active window (Window::ProcessInput).
void PollWindowInput(void) {
    CursorState p;
    if (PollQueuedEvent(&p)) {
        gPointerX = (s32)(640.0f * p.x / gScreenWidth);
        gPointerY = (s32)(480.0f * p.y / gScreenHeight);
        if (gActiveWindow) {
            switch (p.op) {
            case 1:
                gActiveWindow->ReleasePrimary(gPointerX, gPointerY);
                break;
            case 3:
                gActiveWindow->ReleaseSecondary(gPointerX, gPointerY);
                break;
            case 0:
                gActiveWindow->PressPrimary(gPointerX, gPointerY);
                break;
            case 2:
                gActiveWindow->PressSecondary(gPointerX, gPointerY);
                break;
            case 8:
                gActiveWindow->UpdatePointer(gPointerX, gPointerY);
                break;
            case 6:
                gActiveWindow->ScrollHoverUp(gPointerX, gPointerY);
                break;
            case 7:
                gActiveWindow->ScrollHoverDown(gPointerX, gPointerY);
                break;
            }
        }
    }
    if (IsKeyWaiting()) {
        u32 key = ReadKey();
        if (gActiveWindow) {
            gActiveWindow->ProcessInput(key);
        }
    }
}

// One frame of a window run: updates the UI frame time, runs gWindowUpdateCallback, polls input, updates the menu
// pads (with an active window), updates the other open windows' backgrounds and the active window's widgets. Unless
// the run depth changed meanwhile, it renders a frame while no result is set and calls HandleMemcardAsyncError.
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
        gActiveWindow->UpdateWidgets();
    }
    if (depth == gWidgetWindowDepth) {
        if (!gWidgetWindowHasResult) {
            ProcessWidgetWindowUpdate();
        }
        HandleMemcardAsyncError();
    }
}

// Runs one display frame: BeginRenderFrame, RenderWidgetWindows, DrawWindowCursor, then FinishRenderFrame and
// FinishVideoFrame (UIDrawStrippedOverlay is called before them when gUIStrippedOverlayEnabled is set).
void ProcessWidgetWindowUpdate(void) {
    BeginRenderFrame();
    RenderWidgetWindows();
    DrawWindowCursor();
    if (!UIIsLite()) {
        OptE3Demo();
    }
    if (gUIStrippedOverlayEnabled) {
        UIDrawStrippedOverlay();
    }
    FinishRenderFrame();
    FinishVideoFrame();
}

// Unused: only TabButton and BarTab use it, and no shipped layout has either. Address of the window-opened flag.
u8* GetUiWindowOpenedFlag(void) { return &gUiWindowOpened; }

// Clears gActiveWindow, the 16 open window slots, gDefaultWindowCursor and the window draw and update callbacks.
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

// Does nothing; UIEndMode calls it.
void WidgetWindowsEnd(void) {}

// Makes a Window from the background, position, size and f, stores it in the first free of the 16 open window slots
// and returns it; panics "Can't allocate another window (increase MAX_WINDOWS)" when none is free.
Window* CreateWidgetWindow(const char* background, s32 x, s32 y, s32 width, s32 height, s32 f) {
    Window* window = new ("WidgetWindow") Window(background, x, y, width, height, f);
    int i;
    for (i = 0; i < 16; i++) {
        if (!gOpenWindows[i]) {
            gOpenWindows[i] = window;
            return window;
        }
    }
    GamePanic("Can't allocate another window (increase MAX_WINDOWS)");
    return 0;
}

// Deletes the window and clears its slot in the 16 open windows; panics "Deleting unmanaged window" if it is not there.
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

// Stores the widget window result and signals that the window loop has a result.
void SetWidgetWindowResult(s32 result) {
    gWidgetWindowResult = result;
    gWidgetWindowHasResult = 1;
}

// Hides a window's widget group with fade time t; UIHideGroup calls it with 0.
void HideWidgetGroup(Window* window, int group, f32 t) { window->HideGroup(group, t); }

// Shows a window's widget group with fade time t; UIShowGroup calls it with 0.
void ShowWidgetGroup(Window* window, int group, f32 t) { window->ShowGroup(group, t); }

// Whether a window's widget group is shown; UIGroupIsVisible calls it.
int WidgetWindowIsGroupVisible(Window* window, int group) { return window->IsGroupVisible(group); }

// Enables a window's widget group; UIEnableGroup calls it.
void WidgetWindowEnableGroup(Window* window, int group) { window->EnableGroup(group); }

// Disables a window's widget group; UIDisableGroup calls it.
void WidgetWindowDisableGroup(Window* window, int group) { window->DisableGroup(group); }

// Moves a window's widget group by dx, dy; UIMoveGroup calls it.
void WidgetWindowMoveGroup(Window* window, int group, int dx, int dy) { window->MoveGroup(group, dx, dy); }

// The active widget window; 15 callers: 13 in uiapi.cpp (groups, focus, menus, animation, dialogs) and 2 menus.
Window* GetActiveWidgetWindow(void) { return gActiveWindow; }

// Adds a widget to a window group; CreateWidgetFromDesc and OpenMappedWindow (3 calls, group -1) call it.
void WidgetWindowAddWidget(Window* w, UIWidget* widget, int group) { w->AddWidget(widget, group); }

// Runs window w until a widget sets a result: makes it the active window, fades it in, runs frames, then fades it out
// (with UI sound 4 unless skipped), closes its widgets and restores the previous window. Returns the result, or -1
// when the race is aborting.
s32 RunWindow(Window* w) {
    Window* prev;
    BOOL started;
    f32 tOut;
    f32 zero;
    f32 rate;
    f32 t;
    f32 rateOut;
    s32 b;
    f32 fade[2];
    gWidgetWindowDepth++;
    if (IsRaceAbortRequested()) {
        return -1;
    }
    if (w->isDialog) {
        PlayUISound(kUISoundPopup);
    } else {
        ResumeGameTime();
    }
    SetScanlineEffect(0);
    gUiWindowOpened = 1;
    GetMouseState(&gPointerX, &gPointerY, &b);
    // Open the window, save the previous active window, and configure its fade-in rate.
    fade[0] = 0.0f;
    prev = gActiveWindow;
    gActiveWindow = w;
    fade[1] = 0.0f;
    PushUiAnimeState();
    w->OpenWidgets();
    w->CallFade(0, fade, 0.0f);
    OnWindowOpened();
    gWidgetWindowHasResult = 0;
    if (prev) {
        gWidgetWindowResult = 0;
    }
    gActiveWindow->UpdatePointer(gPointerX, gPointerY);
    UpdateUIFrameTime();
    UpdateUIFrameTime();
    rate = 1.0f / MaxF(fade[0], 0.01f);
    t = FAbs(fade[0]) <= FLT_EPSILON ? 1.0f : 0.0f;
    started = 0;
    gWidgetWindowFade = t;
    // Run the active update/fade-in loop until a widget sets a result or the race aborts.
    while (!gWidgetWindowHasResult) {
        UpdateGlobalTime();
        if (gActiveWindow) {
            if (gActiveWindow->update) {
                gActiveWindow->update(gActiveWindow);
            }
            if (t < 1.0f) {
                gActiveWindow->CallFade(1, fade, t);
            } else {
                if (!started) {
                    started = 1;
                    UpdateUIPulse(0);
                }
                gActiveWindow->CallFade(2, fade, 1.0f);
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
    // Reverse UI animations, play the fade-out loop, then close widgets and restore the prior window.
    w->CallFade(0, fade, 0.0f);
    rateOut = 1.0f / MaxF(fade[1], 0.01f);
    tOut = 1.0f;
    if (FAbs(fade[1]) <= FLT_EPSILON) {
        tOut = 0.0f;
    }
    gWidgetWindowFade = tOut;
    if (!gSkipWindowCloseSound) {
        PlayUISound(kUISoundUnprsnt);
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
        if (fade[1] > zero) {
            UpdateGlobalTime();
            if (gActiveWindow) {
                gActiveWindow->CallFade(3, fade, tOut);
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
    PresentWindowCloseFrames();
    gWidgetWindowHasResult = 0;
    w->CloseWidgets();
    gActiveWindow = prev;
    if (prev) {
        prev->UpdatePointer(gPointerX, gPointerY);
        if (!w->isDialog) {
            gActiveWindow->PlayOpenSound();
        }
    }
    PopAnimState();
    if (!w->isDialog) {
        PauseGameTime();
    }
    return gWidgetWindowResult;
}

// Skips the close sound of the next window to close; 11 calls in achview, credits, mcstatus and popwarn.cpp.
void SkipWindowCloseSound(void) { gSkipWindowCloseSound = 1; }

// The open or close fade of the current window (0 to 1); the garage car and colour strips draw with it.
f32 GetWidgetWindowFade(void) { return gWidgetWindowFade; }
