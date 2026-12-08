// The memory card dialog (0x80245080-0x8024683C): its messages, choices and save progress, and installing/removing it as
// the active dialog. When "mc_dialog.lyt" loads, the dialog is a layout menu; otherwise it falls back to a plain
// background drawn by the MemCardDialogBg member. Class and field names are inferred from the retail callers and
// resource names. The classes are file-local: their inline methods come out after the static initializer, and their
// strings share the file's pool.
#include "game/common.h"
#include "game/gart.h"
#include "game/mathutil.h"
#include "game/menu.h"
#include "game/menustate.h"

ModuleTag lbl_8055F238;
UnkStatic123s lbl_80498890;  // menu end tag
u32 lbl_8055F240 = ARGB(0x7F, 0, 0, 0);

extern "C" {
size_t strlen(const char* s);
char* strcpy(char* d, const char* s);
char* strcat(char* d, const char* s);
}

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

extern "C" {
u8 ResourceExists(const char* lyt);
void PlayUISound(int s);
void UISetMenuIndex(int a);
void SuppressKeySound(void);
void UpdateUIPulse(int a);
void UIShowGroup(int s);
void UIDisableGroup(int i);
void UIHideGroup(int s);
void ReleaseImage(u8* p);
void ReleaseGTextFont(u8* p);
u8* gxGetImage(const char* name);
void DebugPrint(const char* fmt, ...);
u8* gTextGetFont(const char* name);
void BeginRenderFrame(void);
void SetRenderViewport(int a, int b, s32 w, s32 h);
void ClearRenderScreen(int a);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void DrawImageWithParams(u8* img, int a, f32 x, f32 y, f32 z, f32 w, f32 h);
void Begin2DUntexturedDraw(void);
void DrawFilledRect(int x0, int y0, int x1, int y1, u32 color);
void End2DDraw(void);
void DrawColoredText(const char* text, u8* font, f32 x, f32 y, u32 color, int align, f32 scale, f32 z, f32 xs);
f32 CalculateTextWidth(u8* font, const char* text, f32 scale);
void fn_802335F0(const char* text, u8* font, f32 x, f32 y);
void DrawLetterboxBars(int a);
void FinishRenderFrame(void);
void FinishVideoFrame(void);
extern s32 gScreenWidth;
extern s32 gScreenHeight;
extern s32 gLayoutWidth;  // screen width
extern s32 gLayoutHeight;  // screen height
extern f32 __float_epsilon[];  // FLT_EPSILON
void DrawImageFrame(u8* img, int a, f32 x, f32 y, f32 z);
void PrintFormattedText(u8* font, u32 color, int flags, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 alpha, ...);
s32 GetMilliseconds(void);  // milliseconds
void BusyWaitMilliseconds(int ms);
u16 HandleScreenshotInput(void);  // key
int IsKeyWaiting(void);
void UpdateMenuJoyPads(void);
double sin(double x);
}

namespace {

/* Class name unproven */
// The choice dialog's focus state: accept is focused first; without a custom layout the alternative choice
// starts focused too.
class McChoiceState : public MenuState {
public:
    McChoiceState(void) {
        accept = 1;
        alt = 1;
    }
    virtual ~McChoiceState(void) {}
    virtual void Enter(void);
    virtual void Unfocus(void);  // 0x60 /* name unproven */
    virtual int Key(int key);

    u8 accept;  // offset 0x18
    u8 alt;     // offset 0x19
};

// The save progress bar ("mem_bar.art").
class MemBar : public MenuState {
public:
    MemBar(f32 f) {
        frac = f;
        art = gArtGet("mem_bar.art");
    }
    virtual ~MemBar(void) {
        if (art) {
            gArtForget(art);
        }
    }
    virtual void Draw(void);

    f32 frac;  // offset 0x18
    gArtSet* art;  // offset 0x1C
};
}  // namespace

// A memory card message: title, text and progress.
struct McMsg {
    const char* title;  // offset 0x0
    const char* text;   // offset 0x4
    f32 frac;           // offset 0x8
};

// One dialog choice: its title and text.
struct McChoice {
    const char* title;  // offset 0x0
    const char* text;   // offset 0x4
};

// A dialog: title, message, layout (0 = "mc_dialog.lyt"), the selection check, the default choice and the
// choices.
struct McDialogCfg {
    const char* title;     // offset 0x0
    const char* text;      // offset 0x4
    const char* layout;    // offset 0x8
    int (*check)(u8* p);   // offset 0xC
    s32 select;            // offset 0x10
    s32 count;             // offset 0x14
    McChoice entries[1];   // offset 0x18
};

// The fallback background ("*uibig.res/backsplt.img") with its two fonts.
// Four shared dialog slots. The all-pure base table is zero-filled.
class IMcDialog {  /* Class name unproven */
public:
    virtual void Open(void) = 0;
    virtual void Close(void) = 0;
    virtual int Setup(const McDialogCfg* cfg) = 0;
    virtual void ShowMsg(const McMsg* msg) = 0;
};

namespace {
class MemCardDialogBg : public IMcDialog {
public:
    MemCardDialogBg(void) {
        image = 0;
        image2 = 0;
        font = 0;
        font2 = 0;
        fade = 0.0f;
    }
    virtual void Open(void);
    virtual void Close(void);
    virtual int Setup(const McDialogCfg* cfg);
    virtual void ShowMsg(const McMsg* m);
    virtual ~MemCardDialogBg(void) {}

    u8* image;   // offset 0x4
    u8* image2;  // offset 0x8
    u8* font;    // offset 0xC
    u8* font2;   // offset 0x10
    f32 fade;    // offset 0x14
};

class MemCardDialogMgr;
MemCardDialogMgr* gMemCardDialogMgr;  // the instance

class MemCardDialogMgr : public IMcDialog {
public:
    MemCardDialogMgr(void) {
        gMemCardDialogMgr = this;
        open = 0;
        layout = 0;
        cfg = 0;
    }
    virtual void Open(void);
    virtual void Close(void);
    virtual int Setup(const McDialogCfg* cfg);
    virtual void ShowMsg(const McMsg* m);
    virtual ~MemCardDialogMgr(void);

    MemCardDialogBg bg;  // offset 0x4
    u8 open;             // offset 0x1C
    u8 layout;           // offset 0x1D: "mc_dialog.lyt" loaded
    u8 bgShown;          // offset 0x1E
    const McDialogCfg* cfg;    // offset 0x20
    s32 retries;         // offset 0x24
};

}  // namespace

// Camera: common.h's PlainValMatrix.
extern "C" {
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
}

void operator delete(void* p);

extern "C" {
void fn_80236900(void);
void SetNandDialogHost(MemCardDialogMgr* dialog);  // sets the active memory card dialog
}

static MemCardDialogMgr lbl_804988B0;

extern "C" {

int RunMemCardMenuCheck(u8* p) {
    int (*check)(u8* p) = gMemCardDialogMgr->cfg->check;
    return check && check(p) == 1;
}

int CheckMemCardRetries(void) {
    fn_80236900();
    MemCardDialogMgr* m = gMemCardDialogMgr;
    if (m->retries > 7) {
        return 1;
    }
    m->retries++;
    return 0;
}

void fn_80245118(void) { SetNandDialogHost(&lbl_804988B0); }

void fn_80245124(void) { SetNandDialogHost(0); }

}  // extern "C"

inline MemCardDialogMgr::~MemCardDialogMgr(void) { gMemCardDialogMgr = 0; }

inline void MemCardDialogBg::Open(void) {
    if ((image = gxGetImage("*uibig.res/backsplt.img")) == 0) {
        DebugPrint("MemCardDialogMgr couldn't get background image backgnd1.img");
    }
    image2 = 0;
    font2 = gTextGetFont("uifnt.gtx");
    font = gTextGetFont("uifnt.gtx");
    fade = 0.0f;
}

inline void MemCardDialogBg::Close(void) {
    if (image) {
        ReleaseImage(image);
    }
    image = 0;
    if (image2) {
        ReleaseImage(image2);
    }
    image2 = 0;
    ReleaseGTextFont(font);
    ReleaseGTextFont(font2);
    font = 0;
    font2 = 0;
}

// The "Accept" hint at (x, y): the A button art when loaded, else "A - Accept".
static inline void DrawAccept(MemCardDialogBg* bg, f32 x, f32 y) {
    const char* label = "Accept";
    if (bg->image2) {
        DrawImageFrame(bg->image2, 0, 4.0f + (x + 0.5f * CalculateTextWidth(bg->font2, label, 1.0f)), 3.0f + y, 0.0f);
        PrintFormattedText(bg->font2, 0xFFFFFFFF, 9, "%s", x, y, 0.0f, 0.5f, 1.0f, label);
    } else {
        PrintFormattedText(bg->font2, 0xFFFFFFFF, 0xC, "%s - Accept", x, y, 0.0f, 0.5f, 1.0f, "A");
    }
}

// The choice dialog without a layout: draws the message and the choices (the selected one pulses) until
// one is accepted or the check callback reports a result.
static inline int RunChoices(MemCardDialogBg* bg, const McDialogCfg* cfg, int& choiceIndex) {
    int sel = cfg->select;
    f32 ax;
    f32 ay;
    char* p;
    for (;;) {
        f32 y;
        int r;
        const char* brk;
        PlainValMatrix cam;
        char text[0x200];
        BeginRenderFrame();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        ClearRenderScreen(2);
        ResetTransformMatrix(&cam);
        SetRenderCamera(&cam);
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
        f32 w = gLayoutWidth + 1;
        f32 h = gLayoutHeight + 1;
        f32 x0 = -1.0f * gLayoutWidth / 2.0f - 1.0f;
        f32 y0 = 1.0f + gLayoutHeight / 2.0f;
        if (bg->image) {
            DrawImageWithParams(bg->image, 0, x0, y0, 0.0f, w, h);
        } else {
            Begin2DUntexturedDraw();
            DrawFilledRect(0, 0, (int)w, (int)h, 0xFF000000);
            End2DDraw();
        }

        // Read the title, then walk the mutable message copy with the same cursor.
        p = const_cast<char*>(cfg->title);
        brk = cfg->text;
        y = 145.0f;
        if (strlen(p)) {
            DrawColoredText(p, bg->font, 2.0f + bg->fade, y - 2.0f, 0xFF000000, 0xC, 1.0f, 0.0f, 1.0f);
            DrawColoredText(p, bg->font, bg->fade, y, 0xFFFFFFFF, 0xC, 1.0f, 0.0f, 1.0f);
        }
        y = y - 40.0f;
        strcpy(text, brk);
        p = text;
        // Break positions in this loop always refer to the local copy.
        while (strlen(p)) {
            brk = 0;
            char line[0x200] = {0};
            char* d = line;
            u32 i = 0;
            while (i < strlen(p) && CalculateTextWidth(bg->font, line, 1.0f) < 480.0f) {
                char* c = &p[i];
                if (*c == ' ') {
                    brk = c;
                } else if (*c == '^') {
                    *c = ' ';
                }
                i++;
                *d++ = *c;
                *d = 0;
            }
            char keep = 0;
            if (i != strlen(p)) {
                if (!brk) {
                    brk = &p[i];
                    keep = p[i];
                }
                *const_cast<char*>(brk) = 0;
            } else {
                brk = &p[(int)i - 1];
            }
            DrawColoredText(p, bg->font, 2.0f + bg->fade, y - 2.0f, 0xFF000000, 0xC, 0.9f, 0.0f, 1.0f);
            DrawColoredText(p, bg->font, bg->fade, y, 0xFFFFFFFF, 0xC, 0.9f, 0.0f, 1.0f);
            char* split = const_cast<char*>(brk);
            if (!keep) {
                p = split + 1;
            } else {
                *split = keep;
                p = split;
            }
            y -= 20.0f;
        }
        y = -70.0f;
        for (choiceIndex = 0; choiceIndex < cfg->count; choiceIndex++) {
            f32 angle = 3.0f * (f32)GetMilliseconds() / 1000.0f;
            f32 pulse = 255.0f * (0.75f + 0.25f * (f32)sin(angle));
            DrawColoredText(cfg->entries[choiceIndex].title, bg->font, 2.0f + bg->fade, y - 2.0f, 0xFF000000, 0xC, 1.0f, 0.0f, 1.0f);
            u32 color;
            if (sel == choiceIndex) {
                const u32 selected = ((u32)(int)pulse << 24) | 0xFFD03F;
                color = selected;
            } else {
                color = 0xC8646464;
            }
            DrawColoredText(cfg->entries[choiceIndex].title, bg->font, bg->fade, y, color, 0xC, 1.0f, 0.0f, 1.0f);
            y -= 20.0f;
        }
        ay = -140.0f;
        ax = 155.0f;
        DrawAccept(bg, ax, ay);
        DrawLetterboxBars(1);
        FinishRenderFrame();
        FinishVideoFrame();
        UpdateMenuJoyPads();
        if (IsKeyWaiting()) {
            switch (HandleScreenshotInput()) {
            case 0x126:
                if (sel > 0) {
                    PlayUISound(0);
                    sel--;
                }
                break;
            case 0x128:
                if (sel + 1 < cfg->count) {
                    PlayUISound(0);
                    sel++;
                }
                break;
            case 0xD:
                PlayUISound(2);
                return (int)cfg->entries[sel].text;
            }
        }
        int (*check)(u8* p) = cfg->check;
        if (check) {
            r = -1;
            if (check((u8*)&r) == 1) {
                return r;
            }
        }
        BusyWaitMilliseconds(5);
    }
}

#pragma push
#pragma opt_lifetimes off  /* Pragma unproven: helps but not exact (PRAGMA_AUDIT_2026-11-15) */
inline int MemCardDialogBg::Setup(const McDialogCfg* cfg) {
    int choiceIndex;
    return RunChoices(this, cfg, choiceIndex);
}
#pragma pop

/* Helper name unproven */
static inline void DrawMessageProgress(MemCardDialogBg* bg, const McMsg* m, char* dots, int& n, f32& frac) {
    frac = m->frac;
    if (!(FAbs(frac) <= __float_epsilon[0])) {
        strcpy(dots, "");
        for (n = 0; n < (int)(30.0f * frac); n++) {
            strcat(dots, ".");
        }
        fn_802335F0(dots, bg->font2, -270.0f, -138.0f);
    }
}

/* Helper name unproven */
static inline void DrawDialog(MemCardDialogBg* bg, const McMsg* m, char*& p, int& n, f32& y, f32& frac) {
    f32 w;
    char dots[0x40];
    PlainValMatrix cam;
    char text[0x200];
    BeginRenderFrame();
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    ClearRenderScreen(2);
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    f32 h;
    f32 x0;
    f32 y0;
    w = gLayoutWidth + 1;
    h = gLayoutHeight + 1;
    x0 = -1.0f * gLayoutWidth / 2.0f - 1.0f;
    y0 = 1.0f + gLayoutHeight / 2.0f;
    if (bg->image) {
        DrawImageWithParams(bg->image, 0, x0, y0, 0.0f, w, h);
    } else {
        Begin2DUntexturedDraw();
        DrawFilledRect(0, 0, (int)w, (int)h, 0xFF000000);
        End2DDraw();
    }
    const char* msg = m->text;
    const char* title = m->title;
    y = 145.0f;
    if (strlen(title)) {
        DrawColoredText(title, bg->font, 2.0f + bg->fade, y - 2.0f, 0xFF000000, 0xC, 1.0f, 0.0f, 1.0f);
        DrawColoredText(title, bg->font, bg->fade, y, 0xFFFFFFFF, 0xC, 1.0f, 0.0f, 1.0f);
    }
    y -= 40.0f;
    strcpy(text, msg);
    p = text;
    while (strlen(p)) {
        struct {
            char* brk;
            u32 used;
            char* dest;
            char keep;
        } lineState;
        lineState.brk = 0;
        char line[0x200] = {0};
        lineState.dest = line;
        lineState.used = 0;
        while (lineState.used < strlen(p) && CalculateTextWidth(bg->font, line, 1.0f) < 480.0f) {
            char* c = &p[lineState.used];
            if (*c == ' ') {
                lineState.brk = c;
            } else if (*c == '^') {
                *c = ' ';
            }
            lineState.used++;
            *lineState.dest++ = *c;
            *lineState.dest = 0;
        }
        lineState.keep = 0;
        if (lineState.used != strlen(p)) {
            if (!lineState.brk) {
                lineState.brk = &p[lineState.used];
                lineState.keep = p[lineState.used];
            }
            *lineState.brk = 0;
        } else {
            lineState.brk = &p[(int)lineState.used - 1];
        }
        DrawColoredText(p, bg->font, 2.0f + bg->fade, y - 2.0f, 0xFF000000, 0xC, 0.9f, 0.0f, 1.0f);
        DrawColoredText(p, bg->font, bg->fade, y, 0xFFFFFFFF, 0xC, 0.9f, 0.0f, 1.0f);
        if (!lineState.keep) {
            p = lineState.brk + 1;
        } else {
            *lineState.brk = lineState.keep;
            p = lineState.brk;
        }
        y -= 20.0f;
    }
    DrawMessageProgress(bg, m, dots, n, frac);
    DrawLetterboxBars(1);
    FinishRenderFrame();
    FinishVideoFrame();
}

// Draws the plain dialog and its progress dots.
inline void MemCardDialogBg::ShowMsg(const McMsg* m) {
    char* p;
    int n;
    f32 y;
    f32 frac;
    DrawDialog(this, m, p, n, y, frac);
}

inline void MemCardDialogMgr::Open(void) {
    open = 1;
    layout = ResourceExists("mc_dialog.lyt");
    if (!layout) {
        bg.Open();
    }
    bgShown = 1;
}

inline void MemCardDialogMgr::Close(void) {
    open = 0;
    if (!layout) {
        bg.Close();
    }
    PlayUISound(4);
}

extern "C" void fn_80216CA8(void);
extern const char lbl_8055BAC0[8];  // ""
extern "C" inline void SetupMemCardMenuItems(void);

// Shows a memory card message with its progress bar (on the plain background without the layout).
inline void MemCardDialogMgr::ShowMsg(const McMsg* m) {
    if (!layout) {
        bg.ShowMsg(m);
        return;
    }
    MemBar bar(m->frac);
    MenuItem items[] = {
        MenuItem("#title", m->title, CaptionContext(strlen(m->title))),
        MenuItem("#msg", m->text, CaptionContext(strlen(m->text))),
        MenuItem("progress", 5, &bar, 0, 0),
        MenuItem(lbl_80498890),
    };
    retries = 0;
    MenuDesc desc = {"mc_status.lyt", 0, (int (*)(int*))CheckMemCardRetries, 0, 0};
    desc.items = items;
    fn_80216CA8();
    UIDoMappedDialog(&desc, -999, -999, 1);
}

// Runs a memory card choice dialog (up to four options) on the layout, or on the plain background.

// cfg is a pointer to const (retail loads through it float above the stores to this->cfg and the choice copies).
inline int MemCardDialogMgr::Setup(const McDialogCfg* cfg) {
    if (!layout) {
        return bg.Setup(cfg);
    }
    this->cfg = cfg;
    McChoice choices[4];
    s32 i;
    for (i = 0; i < cfg->count; i++) {
        choices[i] = cfg->entries[i];
    }
    for (; i < 4; i++) {
        choices[i].title = 0;
        choices[i].text = 0;
    }
    McChoiceState state;
    if (cfg->layout) {
        state.alt = 0;
    }
    MenuItem items[] = {
        MenuItem("__first", 5, &state, 0, 0),
        MenuItem(lbl_8055BAC0, 8, (const void*)SetupMemCardMenuItems, 0, 0),
        MenuItem("#title", cfg->title, CaptionContext(strlen(cfg->title))),
        MenuItem("#msg", cfg->text, CaptionContext(strlen(cfg->text))),
        MenuItem("#option_1", 0, 0, (int)choices[0].text, 0),
        MenuItem("#option_1", choices[0].title),
        MenuItem("#option_2", 0, 0, (int)choices[1].text, 0),
        MenuItem("#option_2", choices[1].title),
        MenuItem("#option_3", 0, 0, (int)choices[2].text, 0),
        MenuItem("#option_3", choices[2].title),
        MenuItem("#option_4", 0, 0, (int)choices[3].text, 0),
        MenuItem("#option_4", choices[3].title),
        MenuItem(lbl_80498890),
    };
    MenuDesc desc = {0, 0, (int (*)(int*))RunMemCardMenuCheck, 0, 0};
    desc.layout = cfg->layout ? cfg->layout : "mc_dialog.lyt";
    desc.items = items;
    fn_80216CA8();
    if (cfg->layout) {
        PlayUISound(5);
    }
    int result = UIDoMappedDialog(&desc, -999, -999, 1);
    this->cfg = 0;
    return result;
}

extern "C" {

inline void SetupMemCardMenuItems(void) {
    gMemCardDialogMgr->bgShown = 0;
    s32 n = gMemCardDialogMgr->cfg->count;
    for (int i = 0; i < n; i++) {
        UIShowGroup(i);
    }
    for (; n < 4; n++) {
        UIDisableGroup(n);
        UIHideGroup(n);
    }
    UISetMenuIndex(gMemCardDialogMgr->cfg->select);
}

}  // extern "C"

inline void McChoiceState::Enter(void) { UISetMenuIndex(accept == 0); }

inline void McChoiceState::Unfocus(void) { alt = 0; }

inline int McChoiceState::Key(int key) {
    switch (key) {
    case 0x125:
        if (!alt) {
            UISetMenuIndex(0);
            UpdateUIPulse(0);
        } else {
            SuppressKeySound();
        }
        break;
    case 0x127:
        if (!alt) {
            UISetMenuIndex(1);
            UpdateUIPulse(0);
        } else {
            SuppressKeySound();
        }
        break;
    case 0x126:
        if (alt) {
            UISetMenuIndex(0);
            UpdateUIPulse(0);
        } else {
            SuppressKeySound();
        }
        break;
    case 0x128:
        if (alt) {
            UISetMenuIndex(1);
            UpdateUIPulse(0);
        } else {
            SuppressKeySound();
        }
        break;
    default:
        return 0;
    }
    return 1;
}

extern "C" {
void CalculateScreenPosition(f32* x, f32* y, s32 lx, s32 ly);
void DrawColoredQuad(u32 color, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
}

// Left cap, stretched middle and right cap, the filled part drawn over them; a plain bar without art.
inline void MemBar::Draw(void) {
    f32 sx;
    f32 sy;
    CalculateScreenPosition(&sx, &sy, x, y);
    f32 fw = (f32)w;
    f32 fh = (f32)h;
    if (art) {
        f32 lw = GetPictureWidth(art, 0);
        f32 rw = GetPictureWidth(art, 2);
        f32 mid = fw - lw - rw;
        f32 total = rw + (lw + mid);
        f32 ah = GetArtHeight(art, 0);
        sx = (sx + 0.5f * fw) - 0.5f * total;
        sy = (sy + 0.5f * fh) - 0.5f * ah;
        f32 fill = total * frac;
        if (fill < lw) {
            DrawCroppedPicture(art, 3, sx, sy, fill, ah, 0.0f, 0.0f, fill / lw, 1.0f, -1);
        } else if (fill < lw + mid) {
            DrawArtPictureAtPosition(art, 3, sx, sy, 0.0f);
            DrawCroppedPicture(art, 4, sx + lw, sy, fill - lw, ah, 0.0f, 0.0f, (fill - lw) / mid, 1.0f, -1);
        } else {
            DrawArtPictureAtPosition(art, 3, sx, sy, 0.0f);
            DrawArtPictureRect(art, sx + lw, sy, 0.0f, mid, ah, 4, -1);
            DrawCroppedPicture(art, 5, mid + (sx + lw), sy, (fill - lw) - mid, ah, 0.0f, 0.0f, ((fill - lw) - mid) / rw, 1.0f,
                        -1);
        }
        DrawArtPictureAtPosition(art, 0, sx, sy, 0.0f);
        DrawArtPictureRect(art, sx + lw, sy, 0.0f, mid, ah, 1, -1);
        DrawArtPictureAtPosition(art, 2, mid + (sx + lw), sy, 0.0f);
    } else {
        DrawColoredQuad(-1, sx, sy, sx + fw * frac, sy - fh, 0.0f);
    }
}
