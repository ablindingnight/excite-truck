// These are the Wii save prompts. The application installs one dialog manager before setting up saves.
// rmemcard.cpp chooses the question and translates a copy of its message and button labels. It opens
// the manager on the first request and closes it when the last nested request ends.
// The manager returns the chosen button's result. The save code decides what that means, for example
// whether to delete a damaged file, disable saving or return to the Wii Menu.
// Opening checks whether mc_dialog.lyt is available. The menu resource set supplies it. The questions
// about creating a save and turning saving off use mc_savefile.lyt with left and right navigation.
// The other prompts use mc_dialog.lyt with up and down. Each starts on the first of one or two choices.
// The menu hides and disables unused groups. None of the eight prompts supplies a polling callback.
// Without the main layout the manager would draw the prompt itself and use up and down for either layout.
// Unused: ShowMsg, the separate progress display. The save code asks the manager for choices only.
// Talks to: app, rmemcard, mcdialog.h, uiapi, widgetwin, res, gtext, gart, image.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/mcstatus.h"
#include "game/mcdialog.h"
#include "game/gtext.h"
#include "game/image.h"
#include "game/uidraw.h"
#include "game/uiapi.h"
#include "game/joy.h"
#include "game/vidsetup.h"
#include "game/kernel.h"
#include "game/res.h"
#include "game/window.h"
#include "game/widgetwin.h"
#include "game/uianime.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/mathutil.h"
#include "game/menustate.h"
#include <math.h>
#include "game/keycode.h"
#include "game/keybd.h"

int RunMemCardMenuCheck(int* p);
int PollMemCardStatus(int*);
inline void SetupMemCardMenuItems(void);

  // key

namespace {

// The choice control starts on the first option. The layout selects up and down or left and right.
// The other direction pair consumes the key and silences its sound.
class McChoiceState : public UICustomControl {
public:
    // Defaults to accept and vertical navigation. A supplied dialog layout immediately switches to horizontal.
    McChoiceState(void) {
        accept = 1;
        vertical = 1;
    }
    // Adds no cleanup when the local choice control goes out of scope after a layout-based card dialog.
    virtual ~McChoiceState(void) {}
    // Requests menu index zero on entry because accept stays set. Menu setup also selects the configured index.
    virtual void Enter(void) { UISetMenuIndex(accept == 0); }
    // Unused slot. Would switch choice navigation to left and right. A custom layout clears vertical directly.
    virtual void Unfocus(void) { vertical = 0; }  // 0x60
    // Memory card key handler for UICustom. The dialog orientation selects
    // which pair of arrows moves between the two choices.
    virtual int Key(int key) {
        switch (key) {
        case kKeyLeft:
            if (!vertical) {
                UISetMenuIndex(0);
                UpdateUIPulse(0);
            } else {
                SuppressKeySound();
            }
            break;
        case kKeyRight:
            if (!vertical) {
                UISetMenuIndex(1);
                UpdateUIPulse(0);
            } else {
                SuppressKeySound();
            }
            break;
        case kKeyUp:
            if (vertical) {
                UISetMenuIndex(0);
                UpdateUIPulse(0);
            } else {
                SuppressKeySound();
            }
            break;
        case kKeyDown:
            if (vertical) {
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

    // Stays set, so the control asks for the first choice on entry.
    u8 accept;    // offset 0x18
    u8 vertical;  // offset 0x19: up and down pick the choice; left and right once clear
};

// Unused: the progress bar for ShowMsg.
class MemBar : public UICustomControl {
public:
    // Stores the fill fraction and requests mem_bar.art. Only the unused ShowMsg path constructs this bar.
    MemBar(f32 fraction) {
        frac = fraction;
        art = gArtGet("mem_bar.art");
    }
    // Releases the memory bar's reference to mem_bar.art if it was acquired.
    virtual ~MemBar(void) {
        if (art) {
            gArtForget(art);
        }
    }
    // Unused: crop the fill across the left, middle and right pictures, then draw the frame over it.
    // Without art this would draw a solid bar.
    virtual void Draw(void) {
        f32 sx;
        f32 sy;
        CalculateScreenPosition(&sx, &sy, x, y);
        f32 fw = (f32)w;
        f32 fh = (f32)h;
        if (art) {
            f32 lw = GetPictureWidth(art, 0);
            f32 rw = GetPictureWidth(art, 2);
            f32 mid = fw - lw - rw;
            f32 total = lw + mid + rw;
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
                DrawCroppedPicture(art, 5, mid + (sx + lw), sy, (fill - lw) - mid, ah, 0.0f, 0.0f,
                                   ((fill - lw) - mid) / rw, 1.0f, -1);
            }
            DrawArtPictureAtPosition(art, 0, sx, sy, 0.0f);
            DrawArtPictureRect(art, sx + lw, sy, 0.0f, mid, ah, 1, -1);
            DrawArtPictureAtPosition(art, 2, mid + (sx + lw), sy, 0.0f);
        } else {
            DrawColoredQuad(-1, sx, sy, sx + fw * frac, sy - fh, 0.0f);
        }
    }

    // Filled fraction, 0 to 1. No caller reaches ShowMsg, so no bar is made.
    f32 frac;  // offset 0x18
    gArtSet* art;  // offset 0x1C
};
}  // namespace

// A memory card message: title, text and progress.
struct McMsg {
    const char* title;  // offset 0x0
    const char* text;   // offset 0x4
    // Unused: nothing calls ShowMsg. Progress, 0 to 1: the fraction of the bar or of the 30 dots; 0 draws no dots.
    f32 frac;           // offset 0x8
};

// A dialog: title, message, layout (0 = "mc_dialog.lyt"), the selection check, the default choice and the
// choices.

// The fallback background ("*uibig.res/backsplt.img") with its two fonts.
// Four shared dialog slots. The all-pure base table is zero-filled.

namespace {
// Fallback for a missing mc_dialog.lyt. The menu resource set contains that layout.
class MemCardDialogBg : public IMcDialog {
public:
    // Starts the memory card dialog background with both images and both fonts cleared and textX at zero.
    MemCardDialogBg(void) {
        image = 0;
        image2 = 0;
        font = 0;
        font2 = 0;
        textX = 0.0f;
    }
    // The background image name is too long for gxGetImage, so the fallback would draw black.
    // Both text slots request uifnt.gtx.
    virtual void Open(void) {
        if ((image = gxGetImage("*uibig.res/backsplt.img")) == 0) {
            DebugPrint("MemCardDialogMgr couldn't get background image backgnd1.img");
        }
        image2 = 0;
        font2 = gTextGetFont("uifnt.gtx");
        font = gTextGetFont("uifnt.gtx");
        textX = 0.0f;
    }
    // MemCardDialogMgr closes this background when there is no layout.
    // It releases the images and fonts and clears all four handles.
    virtual void Close(void) {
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
    // Draws the background: the picture when it is loaded, else black.
    void DrawBackground(void) {
        f32 w = gLayoutWidth + 1;
        f32 h = gLayoutHeight + 1;
        f32 x0 = -1.0f * gLayoutWidth / 2.0f - 1.0f;
        f32 y0 = 1.0f + gLayoutHeight / 2.0f;
        if (image) {
            DrawImageWithParams(image, 0, x0, y0, 0.0f, w, h);
        } else {
            Begin2DUntexturedDraw();
            DrawFilledRect(0, 0, (int)w, (int)h, 0xFF000000);
            End2DDraw();
        }
    }
    // Draws the title and, below it, the message broken into lines of at most 480 units. p is the title first,
    // then the place in our own copy of the message; only the copy is written to.
    void DrawMessage(char* p, const char* message) {
        char text[0x200];
        f32 y = 145.0f;
        if (strlen(p)) {
            DrawColoredText(p, font, 2.0f + textX, y - 2.0f, 0xFF000000, 0xC, 1.0f, 0.0f, 1.0f);
            DrawColoredText(p, font, textX, y, 0xFFFFFFFF, 0xC, 1.0f, 0.0f, 1.0f);
        }
        y -= 40.0f;
        strcpy(text, message);
        p = text;
        while (strlen(p)) {
            char* brk = 0;
            char line[0x200] = {0};
            char* d = line;
            u32 i = 0;
            while (i < strlen(p) && CalculateTextWidth(font, line, 1.0f) < 480.0f) {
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
                *brk = 0;
            } else {
                brk = &p[(int)i - 1];
            }
            DrawColoredText(p, font, 2.0f + textX, y - 2.0f, 0xFF000000, 0xC, 0.9f, 0.0f, 1.0f);
            DrawColoredText(p, font, textX, y, 0xFFFFFFFF, 0xC, 0.9f, 0.0f, 1.0f);
            if (!keep) {
                p = brk + 1;
            } else {
                *brk = keep;
                p = brk;
            }
            y -= 20.0f;
        }
    }
    // The choice dialog without a layout: draws the message and the choices (the selected one pulses) until
    // one is accepted or the check callback reports a result.
    virtual int Run(const McDialogCfg* cfg) {
        int choiceIndex;
        int sel = cfg->select;
        f32 ay;
        f32 ax;
        for (;;) {
            f32 y;
            int r;
            ValMatrix cam;
            // Render the memory-card prompt background, pulsing choice list, and accept footer each frame.
            BeginRenderFrame();
            SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
            ClearRenderScreen(2);
            ResetTransformMatrix(&cam);
            SetRenderCamera(&cam);
            SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
            DrawBackground();
            DrawMessage(const_cast<char*>(cfg->title), cfg->text);
            y = -70.0f;
            for (choiceIndex = 0; choiceIndex < cfg->count; choiceIndex++) {
                f32 angle = 3.0f * (f32)GetMilliseconds() / 1000.0f;
                f32 pulse = 255.0f * (0.75f + 0.25f * (f32)sin(angle));
                DrawColoredText(cfg->entries[choiceIndex].title, font, 2.0f + textX, y - 2.0f, 0xFF000000, 0xC, 1.0f,
                                0.0f, 1.0f);
                u32 color;
                if (sel == choiceIndex) {
                    const u32 selected = ((u32)(int)pulse << 24) | 0xFFD03F;
                    color = selected;
                } else {
                    color = 0xC8646464;
                }
                DrawColoredText(cfg->entries[choiceIndex].title, font, textX, y, color, 0xC, 1.0f, 0.0f, 1.0f);
                y -= 20.0f;
            }
            ay = -140.0f;
            ax = 155.0f;
            const char* label = "Accept";
            if (image2) {
                DrawImageFrame(image2, 0, 4.0f + (ax + 0.5f * CalculateTextWidth(font2, label, 1.0f)), 3.0f + ay, 0.0f);
                PrintFormattedText(font2, 0xFFFFFFFF, 9, ax, ay, 0.0f, 0.5f, 1.0f, "%s", label);  // align top left
            } else {
                PrintFormattedText(font2, 0xFFFFFFFF, 0xC, ax, ay, 0.0f, 0.5f, 1.0f, "%s - Accept", "A");
            }
            DrawLetterboxBars(1);
            FinishRenderFrame();
            FinishVideoFrame();
            // Handle up/down/confirm pad input and poll the optional background status callback.
            UpdateMenuJoyPads();
            if (IsKeyWaiting()) {
                u16 key = ReadKey();
                switch (key) {
                case kKeyUp:
                    if (sel > 0) {
                        PlayUISound(kUISoundPress);
                        sel--;
                    }
                    break;
                case kKeyDown:
                    if (sel + 1 < cfg->count) {
                        PlayUISound(kUISoundPress);
                        sel++;
                    }
                    break;
                case kKeyEnter:
                    PlayUISound(kUISoundAccept);
                    return cfg->entries[sel].result;
                }
            }
            int (*check)(int* p) = cfg->check;
            if (check) {
                r = -1;
                if (check(&r) == 1) {
                    return r;
                }
            }
            BusyWaitMilliseconds(5);
        }
    }
    // Draws the plain dialog and its progress dots.
    virtual void ShowMsg(const McMsg* message) {
        ValMatrix cam;
        BeginRenderFrame();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        ClearRenderScreen(2);
        ResetTransformMatrix(&cam);
        SetRenderCamera(&cam);
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
        DrawBackground();
        DrawMessage(const_cast<char*>(message->title), message->text);
        f32 frac = message->frac;
        if (!(FAbs(frac) <= FLT_EPSILON)) {
            char dots[0x40];
            strcpy(dots, "");
            for (int n = 0; n < (int)(30.0f * frac); n++) {
                strcat(dots, ".");
            }
            gTextDraw(dots, font2, -270.0f, -138.0f);
        }
        DrawLetterboxBars(1);
        FinishRenderFrame();
        FinishVideoFrame();
    }
    // Empty destructor for the manager's fallback background. Close releases its images and fonts.
    virtual ~MemCardDialogBg(void) {}

    // The image request exceeds the name limit, leaving the background black.
    gArtSet* image;   // offset 0x4
    // Never loaded (always 0), so no picture is drawn by the Accept label.
    gArtSet* image2;  // offset 0x8
    // Both are "uifnt.gtx": font for the message and choices, font2 for the accept line.
    GTextFont* font;    // offset 0xC
    GTextFont* font2;   // offset 0x10
    // The x position the centred text is drawn at; always 0.
    f32 textX;   // offset 0x14
};

class MemCardDialogMgr;
MemCardDialogMgr* gMemCardDialogMgr;  // the instance

class MemCardDialogMgr : public IMcDialog {
public:
    // Registers this object in gMemCardDialogMgr and clears open, layout and cfg.
    MemCardDialogMgr(void) {
        gMemCardDialogMgr = this;
        open = 0;
        layout = 0;
        cfg = 0;
    }
    // The memory card dialog host opens the background dialog only when the layout resource is absent.
    virtual void Open(void) {
        open = 1;
        layout = ResourceExists("mc_dialog.lyt");
        if (!layout) {
            bg.Open();
        }
        bgShown = 1;
    }
    // Both paths clear open and request kUISoundUnprsnt.
    // Only the path without a layout closes the background.
    virtual void Close(void) {
        open = 0;
        if (!layout) {
            bg.Close();
        }
        PlayUISound(kUISoundUnprsnt);
    }
    // Runs a memory card choice dialog (up to four options) on the layout, or on the plain background.
    virtual int Run(const McDialogCfg* cfg) {
        if (!layout) {
            return bg.Run(cfg);
        }
        this->cfg = cfg;
        McChoice choices[4];
        s32 i;
        for (i = 0; i < cfg->count; i++) {
            choices[i] = cfg->entries[i];
        }
        for (; i < 4; i++) {
            choices[i].title = 0;
            choices[i].result = 0;
        }
        McChoiceState state;
        if (cfg->layout) {
            state.vertical = 0;
        }
        MenuItem items[] = {
            MenuItem("__first", UIMAP_CONTROL, &state, 0, 0),
            MenuItem(SetupMemCardMenuItems),
            CaptionItem("#title", cfg->title, strlen(cfg->title)),
            CaptionItem("#msg", cfg->text, strlen(cfg->text)),
            MenuItem("#option_1", UIMAP_BUTTON, 0, choices[0].result, 0),
            CaptionItem("#option_1", choices[0].title, 0),
            MenuItem("#option_2", UIMAP_BUTTON, 0, choices[1].result, 0),
            CaptionItem("#option_2", choices[1].title, 0),
            MenuItem("#option_3", UIMAP_BUTTON, 0, choices[2].result, 0),
            CaptionItem("#option_3", choices[2].title, 0),
            MenuItem("#option_4", UIMAP_BUTTON, 0, choices[3].result, 0),
            CaptionItem("#option_4", choices[3].title, 0),
            sMenuEnd,
        };
        MenuDesc desc = {0, 0, RunMemCardMenuCheck, 0, 0};
        desc.layout = cfg->layout ? cfg->layout : "mc_dialog.lyt";
        desc.items = items;
        SkipWindowCloseSound();
        if (cfg->layout) {
            PlayUISound(kUISoundPopup);
        }
        int result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
        this->cfg = 0;
        return result;
    }
    // Unused: would show progress in mc_status.lyt, or dots on the plain background.
    virtual void ShowMsg(const McMsg* message) {
        if (!layout) {
            bg.ShowMsg(message);
            return;
        }
        MemBar bar(message->frac);
        MenuItem items[] = {
            CaptionItem("#title", message->title, strlen(message->title)),
            CaptionItem("#msg", message->text, strlen(message->text)),
            MenuItem("progress", UIMAP_CONTROL, &bar, 0, 0),
            sMenuEnd,
        };
        numPolls = 0;
        MenuDesc desc = {"mc_status.lyt", 0, PollMemCardStatus, 0, 0};
        desc.items = items;
        SkipWindowCloseSound();
        UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    }
    // Clears the manager pointer used by dialog polls at static teardown, beyond the normal menu loop.
    virtual ~MemCardDialogMgr(void) { gMemCardDialogMgr = 0; }

    // The plain dialog for a missing "mc_dialog.lyt"; the US disc has it, so this one is never opened.
    MemCardDialogBg bg;  // offset 0x4
    // Set by Open and cleared by Close; never read.
    u8 open;             // offset 0x1C
    u8 layout;           // offset 0x1D: "mc_dialog.lyt" loaded
    // Never read.
    u8 bgShown;          // offset 0x1E
    // Run's dialog settings (choices, check callback, selection) while it is up, else 0.
    const McDialogCfg* cfg;    // offset 0x20
    // Unused: the status poll would keep the window open for eight calls and end it on the ninth.
    s32 numPolls;        // offset 0x24
};

}  // namespace

static MemCardDialogMgr gMemCardDialogs;

// Returns 0 for all eight NAND dialogs. Each has a null check callback. A callback would have to return 1.
int RunMemCardMenuCheck(int* p) {
    int (*check)(int* p) = gMemCardDialogMgr->cfg->check;
    return check && check(p) == 1;
}

// Keeps mc_status.lyt running in forward animation until eight polls
// have elapsed, then returns 1 to let the dialog finish.
int PollMemCardStatus(int*) {
    SetUiAnimeForward();
    MemCardDialogMgr* m = gMemCardDialogMgr;
    if (m->numPolls > 7) {
        return 1;
    }
    m->numPolls++;
    return 0;
}

// Registers the static dialog manager as the NAND host before the memory card system is prepared.
void InstallMemCardDialogs(void) { SetNandDialogHost(&gMemCardDialogs); }

// Clears the NAND host without destroying the manager. The normal menu loop never reaches this shutdown call.
void RemoveMemCardDialogs(void) { SetNandDialogHost(0); }

// Open callback of MemCardDialogMgr::Run's dialog: shows a UI group for each of cfg's choices, disables and hides the
// rest of 0-3, and selects cfg->select.
// "mc_dialog.lyt" numbers its option groups from 0 ("#option_1" is group 0).
void SetupMemCardMenuItems(void) {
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
