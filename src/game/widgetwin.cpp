// Widget windows ("WidgetWindow"): the table of up to 16 open menu windows,
// the pointer position in 640x480 screen space and its button dispatch to the active window,
// drawing every window with the pointer on top, and the modal run loop that fades a window in,
// runs it until it reports a result and fades it out again. Names are guesses apart from the strings.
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

// Helper unproven: the game has 0.0f and the int-to-float bias before the other constants of DrawWindowCursor, so
// this unused function used them here.
static f32 CursorCoord(int n) {
    if (n < 0) return 0.0f;
    return (f32)n;
}


void DrawWindowCursor(void) {
    gArtSet* cursor = gActiveWindow ? GetWindowCursor(gActiveWindow) : 0;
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

void PresentWindowCloseFrames(void) {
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

// Calls PreDraw on every open window's visible widgets and runs gWindowDrawCallback, then clears the depth only
// (ClearRenderScreen(2) leaves the colour) and draws each open window with the camera moved by its x and y; only the
// active window gets the UI pulse, which is switched back on at the end.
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
            DrawWindowContent(w);
        }
    }
    SetUIPulseEnabled(1);
}

// Takes one queued pointer event, scales it to 640x480 in gPointerX/gPointerY and passes it to the active window by
// op (0 press, 1 release, 2 and 3 secondary press and release, 8 move, 6 and 7 scroll up and down); then reads one
// waiting key and gives it to the active window (ProcessWindowInput).
void PollWindowInput(void) {
    CursorState p;
    if (PollQueuedEvent(&p)) {
        gPointerX = (s32)(640.0f * p.x / gScreenWidth);
        gPointerY = (s32)(480.0f * p.y / gScreenHeight);
        if (gActiveWindow) {
            switch (p.op) {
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
                ScrollWindowHoverUp(gActiveWindow, gPointerX, gPointerY);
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
        UIDrawStrippedOverlay();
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

void WidgetWindowsEnd(void) {}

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

void HideWidgetGroup(Window* window, int group, f32 t) { HideWindowGroup(window, group, t); }

void ShowWidgetGroup(Window* window, int group, f32 t) { ShowWindowGroup(window, group, t); }

int WidgetWindowIsGroupVisible(Window* window, int group) { return IsWidgetGroupVisible(window, group); }

void WidgetWindowEnableGroup(Window* window, int group) { EnableWidgetGroup(window, group); }

void WidgetWindowDisableGroup(Window* window, int group) { DisableWidgetGroup(window, group); }

void WidgetWindowMoveGroup(Window* window, int group, int a, int b) { MoveWindowGroup(window, group, a, b); }

Window* GetActiveWidgetWindow(void) { return gActiveWindow; }

void WidgetWindowAddWidget(Window* w, UIWidget* widget, int group) { AddWidgetToWindow(w, widget, group); }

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
    if (w->noSound) {
        PlayUISound(5);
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
    OpenWindowWidgets(w);
    CallWindowFade(w, 0, fade, 0.0f);
    OnWindowOpened();
    gWidgetWindowHasResult = 0;
    if (prev) {
        gWidgetWindowResult = 0;
    }
    UpdateWindowPointer(gActiveWindow, gPointerX, gPointerY);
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
                CallWindowFade(gActiveWindow, 1, fade, t);
            } else {
                if (!started) {
                    started = 1;
                    UpdateUIPulse(0);
                }
                CallWindowFade(gActiveWindow, 2, fade, 1.0f);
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
    CallWindowFade(w, 0, fade, 0.0f);
    rateOut = 1.0f / MaxF(fade[1], 0.01f);
    tOut = 1.0f;
    if (FAbs(fade[1]) <= FLT_EPSILON) {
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
        if (fade[1] > zero) {
            UpdateGlobalTime();
            if (gActiveWindow) {
                CallWindowFade(gActiveWindow, 3, fade, tOut);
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
    CloseWindowWidgets(w);
    gActiveWindow = prev;
    if (prev) {
        UpdateWindowPointer(prev, gPointerX, gPointerY);
        if (!w->noSound) {
            PlayWindowOpenSound(gActiveWindow);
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
