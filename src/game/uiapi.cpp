// Menus and message boxes turn screen layouts into pictures, text and controls the player can use.
// Each menu supplies the words, values and actions that go with names in its layout. The same system
// runs the main menu, truck selection, records, options and save prompts.
// At startup the game loads the menu artwork, fonts and sounds. It releases them before loading a race
// and sets them up again on return to the menus. Retry, Restart and replay skip this menu setup.
// Unused: a lighter setup would skip the main menu pack and request just two arrows. Both images are missing,
// so both requests would get the same substitute artwork.
// Opening a dialog clears queued input. The window waits for a result. A menu can check each frame whether to
// close the dialog without a button press. Unused: a separate abort could close it, but the game never asks for one.
// Afterwards the game restores the previous dialog's check and remembers which layout just closed.
// The next menu startup resets that history.
// OK and Yes/No boxes ask the window underneath to hide one group of controls, if present,
// then show that group on return. In a Yes/No box, Left moves the selection to Yes and Right
// moves it to No. Neither confirms the choice. Back answers No.
// Talks to: app, gamedo, widgetwin, window, widgets, autolyt, uianime, keybd, eventq, garage, uioptions, mcstatus.
// Adapted from upstream (github.com/orangedude27/excite-truck, CC0).
#include "game/namedcam.h"
#include "game/bink.h"
#include "game/keybd.h"
#include "game/joy.h"

class UIWidget;
#include "game/gx.h"
#include "game/movieinfo.h"

#include "game/eventq.h"
#include "game/uitext.h"
#include "game/musicplr.h"
#include "game/vidsetup.h"
#include "game/ptrint.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/floatops.h"
#include "game/sound.h"
#include "game/image.h"
#include "game/res.h"
#include "game/strfunc.h"
#include "game/uiapi.h"
#include "game/mixer.h"
#include "game/file.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/loadtimer.h"
#include "game/homebtn.h"
#include "game/widgetwin.h"
#include "game/uistyle.h"
#include "game/uianime.h"
#include "game/uidraw.h"
#include "game/log.h"
#include "game/moduletag.h"

#include <types.h>
#include "game/red.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/stringlist.h"
#include "game/gart.h"
#include "game/menustate.h"
#include "game/uilists.h"
#include "game/menuwidget_inl.h"
#include "game/gxcanvas.h"
// This unit creates gText objects, so it sees gText's last virtual without the pure specifier (see uiwidget.h).
#define GTEXT_SLOT8C_PURE
#include "game/uiwidget.h"
// Does nothing; base destructor of the widget images, which UIImageButton's destructor deletes with their buttons.
inline UIImage::~UIImage(void) {}

#include "game/locstring.h"
#include "game/binding.h"
#include "game/uitable.h"
#include "game/strcopy.h"
#include "game/keycode.h"
#include "game/optionvalue.h"
#include "game/floatvalue.h"
#include "game/window.h"
#include "game/strlist.h"

void UIPlayVideo(const char* movie);

class Window;


gArtSet* GetUIArrowImage(int dir, int set);
s32 StartsWithDollar(u8* text);
// Name of the last dialog layout to close. Menu startup marks the next layout as the first.
char gLastLayoutName[100] = "__OOPS_NO_LAST_LAYOUT__";
// Layout names that are copied and compared: the first layout and the "no layout" name.
char* gFirstLayoutName = "__first";
const char* gNullLayoutName = "__null";
void ShowOkDialogWithPoll(const char* title, const char* message, int (*poll)(int*));
int ShowYesNoDialog(const char* title, const char* message, int (*poll)(int*), int defaultYes);
extern int gUISoundVoiceIndex;

extern s32 (*gUIDialogPoll)(s32 *);
// Would fetch left or right arrow art from set 2. No shipped layout reaches these spin or choice calls.
gArtSet* UIGetArrowImage(int dir, int set) {
    return GetUIArrowImage(dir, set);
}

extern gArtSet* gBlinkerLeftArt;
extern gArtSet* gBlinkerRightArt;
// Return the left blinking arrow for side zero and the right arrow for any other side.
// Versus uses both at roll call. Unused: the lighter setup would skip both pieces of roll call artwork.
gArtSet* GetBlinkerArt(s32 side) {
    return side == 0 ? gBlinkerLeftArt : gBlinkerRightArt;
}

// Tests for a leading $, which marks a layout built in memory. Only the unreachable garage tuning menu names one.
s32 StartsWithDollar(u8 *text) {
    return (s8)*text == '$';
}

// Deletes the object, if there is one, and clears the pointer.
template <class T>
static inline void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

void UIBeginMode(int mode);
void UIEndMode(int mode);
extern int gUILastFrameTime;
extern float gUIFrameTime;
extern int gUIMode;

// One button-sound slot with four voices for overlapping plays.
struct UISoundSlot {
    // The .sfx to load: a_press, a_back, a_error and so on (UIBegin passes mode 1); null leaves the slot silent.
    const char* bank;
    // 0.8, or 0.48 for a_error and a_popup; times the effects volume at each play.
    float volume;
    // Keep four copies of each sound so plays can overlap. All menu sounds share one count
    // that chooses which copy plays next.
    GameSound* voices[4];
};
extern UISoundSlot gUISounds[8];
extern gArtSet* gUIArrowImages[3][4];
extern StringList* gGenericList;
extern StringList* gGenericMenuList;
extern UITable* gGenericUITable;
extern CycleList* gGenericButtonList;
extern NameList* gGenericTabList;
extern int gUIStartMemory;

extern int gUIBegun;
extern int lbl_8055EF3C;
extern int gUIWidgetAnimIndex;

// Stores the bank pointer and volume and zeros the voice slots before voice creation.
static inline void SetSound(UISoundSlot* slot, const char* bank, float volume) {
    slot->bank = bank;
    slot->volume = volume;
    memset(slot->voices, 0, sizeof(slot->voices));
}

// Set up the music player, menu text, arrows, windows and button sounds. The game always uses
// the full setup with the standard menu sounds. Unused: other setups would change the sound list.
// The lighter setup would also skip the menu font and load just the left and right arrows.
void UIBeginMode(int mode) {
    bool lite;
    int i;
    InitBinkMemory();
    gUIMode = mode;
    lite = mode == 0;
    bool timer = !lite;
    gUIStartMemory = GetHeapUsedBytes(0);
    gUIBegun = 1;
    if (!lite) {
        LoadResourceSetNow("uiaction.res");
        if (timer) {
            LoadTimerProgress();
        }
    }
    InitializeMusicPlayer();
    if (!lite) {
        LoadUiFont();
    }
    const char* art[3][4] = {
        {"a_lslide.img", "a_rslide.img", "a_uscroll.img", "a_dscroll.img"},
        {"blinkerlt.img", "blinkerrt.img", "blinkerup.img", "blinkerdn.img"},
        {"blinkerlt.img", "blinkerrt.img", "blinkerup.img", "blinkerdn.img"},
    };
    static const char* sItemNames[8] = {"Item 0", "Item 1", "Item 2", "Item 3",
                                        "Item 4", "Item 5", "Item 6", "Item 7"};
    static long sItemValues[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    // In lite mode keep only the third row's left and right blinkers
    for (i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            const char* name = art[i][j];
            if (lite) {
                if (i == 2 && (j == 0 || j == 1)) {
                    gUIArrowImages[i][j] = gxGetImage(name);
                } else {
                    gUIArrowImages[i][j] = 0;
                }
            } else {
                gUIArrowImages[i][j] = gxGetImage(name);
            }
        }
    }
    if (!lite) {
        gBlinkerLeftArt = gArtGet("blinkerlt2.art");
        gBlinkerRightArt = gArtGet("blinkerrt2.art");
    }
    gUIFrameTime = 0.0f;
    InitUIStyles();
    InitWidgetWindows();
    if (!lite) {
        gGenericList = new ("generic_list") StringList(0x20, 0x40);
        gGenericMenuList = new ("generic_menu_list") StringList(8, 0x40);
        for (i = 0; i < 32; i++) {
            char name[0x40];
            sprintf(name, "Generic %d", i + 1);
            int value = i % 4 - 1;
            if (value < 0) {
                value = 0;
            }
            gGenericList->Add(name, value);
        }
        for (i = 0; i < 8; i++) {
            char option[0x20];
            sprintf(option, "Option%d", i);
            gGenericMenuList->Add(option, i * 4);
        }
        int widths[1] = {32};
        gGenericUITable = new ("generic_table") UITable(20, 1, widths);
        for (i = 0; i < gGenericUITable->rows; i++) {
            char entry[0x20];
            sprintf(entry, "Entry %d", i + 1);
            gGenericUITable->Set(i, 0, entry, i % 3);
        }
        gGenericButtonList = new ("generic_button_list") CycleList(sItemNames, sItemValues, 8, 0);
        const char* tabs[3] = {"Menu1", "Menu2", "Menu3"};
        gGenericTabList = new ("generic_tab_list") NameList(tabs, 3, 0);
    } else {
        gGenericList = 0;
        gGenericMenuList = 0;
    }
    // Choose sounds by mode, then create four voices per slot with a bank
    memset(gUISounds, 0, sizeof(gUISounds));
    if (mode == 1) {
        const char* accept = "a_accept.sfx";
        SetSound(&gUISounds[0], "a_press.sfx", 0.8f);
        SetSound(&gUISounds[2], accept, 0.8f);
        SetSound(&gUISounds[3], "a_back.sfx", 0.8f);
        SetSound(&gUISounds[1], "a_error.sfx", 0.8f * 0.6f);
        SetSound(&gUISounds[4], "a_unprsnt.sfx", 0.8f);
        SetSound(&gUISounds[5], "a_popup.sfx", 0.8f * 0.6f);
        SetSound(&gUISounds[6], accept, 0.8f);
        SetSound(&gUISounds[7], accept, 0.8f);
    } else {
        SetSound(&gUISounds[0], "rd_press.sfx", 0.8f);
        SetSound(&gUISounds[2], "rd_accept.sfx", 0.8f);
        SetSound(&gUISounds[3], "rd_accept.sfx", 0.8f);
        SetSound(&gUISounds[1], "rd_accept.sfx", 0.8f);
        SetSound(&gUISounds[4], "rd_unprsnt.sfx", 0.8f);
        SetSound(&gUISounds[5], 0, 0.8f);
        SetSound(&gUISounds[6], "repair.sfx", 0.8f);
        SetSound(&gUISounds[7], "register.sfx", 0.8f);
    }
    for (i = 0; i < 8; i++) {
        if (gUISounds[i].bank) {
            for (int j = 0; j < 4; j++) {
                gUISounds[i].voices[j] = CreateSound2D(gUISounds[i].bank, kSndClassUi);
            }
        }
    }
    lbl_8055EF3C = -1;
    gUIWidgetAnimIndex = -1;
    if (timer) {
        LoadTimerEnd("-UIBegin", 0);
    }
    SafeStrCopy(gLastLayoutName, gFirstLayoutName, 100);
    const char* label = lite ? "UIBeginLite" : "UIBegin";
    DebugPrint("%s: overhead = %dK", label, (GetHeapUsedBytes(0) - gUIStartMemory) / 1024);
    SetUIActive(1);
}

// Close the menu system. Release its sounds, lists, windows, styles, arrows and text, then the movie memory.
void UIEndMode(int mode) {
    int j;
    bool lite;
    int i;
    SetUIActive(0);
    lite = mode == 0;
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 4; j++) {
            if (gUISounds[i].voices[j]) {
                delete gUISounds[i].voices[j];
            }
        }
    }
    memset(gUISounds, 0, sizeof(gUISounds));
    SafeDelete(gGenericList);
    SafeDelete(gGenericMenuList);
    SafeDelete(gGenericUITable);
    SafeDelete(gGenericButtonList);
    SafeDelete(gGenericTabList);
    WidgetWindowsEnd();
    UIStyleEnd();
    ReleaseMusicPlayer();
    if (!lite) {
        if (gBlinkerLeftArt) {
            gArtForget(gBlinkerLeftArt);
        }
        gBlinkerLeftArt = 0;
        if (gBlinkerRightArt) {
            gArtForget(gBlinkerRightArt);
        }
        gBlinkerRightArt = 0;
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 4; j++) {
                ReleaseImage(gUIArrowImages[i][j]);
                gUIArrowImages[i][j] = 0;
            }
        }
        FreeUIText();
        ResourceSetForget("uiaction.res");
    } else {
        ReleaseImage(gUIArrowImages[2][0]);
        gUIArrowImages[2][0] = 0;
        ReleaseImage(gUIArrowImages[2][1]);
        gUIArrowImages[2][1] = 0;
    }
    int mem = GetHeapUsedBytes(0);
    if (mem != gUIStartMemory) {
        DebugPrint("UI overlap: %d K vs %d K", mem, gUIStartMemory);
    }
    FreeBinkMemory();
}

// Begins the full UI (UIBeginMode 1); AppInit and ReturnFromRace call it.
void UIBegin(void) { UIBeginMode(1); }

// Ends the full UI (UIEndMode 1); SetupGameDo, before a race loads, and AppShutdown call it.
void UIEnd(void) { UIEndMode(1); }

// Check whether the menus use the lighter setup. The answer is yes before the first menu startup.
// Starting the full menus changes the answer to no, and closing them leaves it at no.
int UIIsLite(void) { return gUIMode == 0; }

// Caps the UI step at a quarter second. HOME sets the step to zero
// but still advances the time stamp used by the next frame.
void UpdateUIFrameTime(void) {
    int now = GetMilliseconds();
    if (IsHomeButtonActive() == 0) {
        // frame time in seconds, capped at a quarter second
        float dt = 0.001f * (now - gUILastFrameTime);
        gUIFrameTime = 0.25f < dt ? 0.25f : dt;
    } else {
        gUIFrameTime = 0.0f;
    }
    gUILastFrameTime = now;
}

// Each frame, ask the menu whether to close the dialog. If the menu says yes without choosing
// a result, the window takes that as OK (Yes for a question). A race abort can still cancel the dialog.
void PollMappedDialog(Window*) {
    s32 result;
    s32 (*cb)(s32 *);
    cb = gUIDialogPoll;
    result = -2;
    if (cb != 0) {
        if (cb(&result) != 0) {
            SetWidgetWindowResult(result);
        }
    }
}

// A button's label: text drawn in a UI text style ("StyleImage", "rimg", "timg").
class UIImageRef : public UIImage {
public:
    // Stores the text style and the original label pointer without copying the text.
    UIImageRef(const char* label, int text_style) {
        style = text_style;
        text = label;
    }
    virtual ~UIImageRef(void);
    virtual void Extra(void);
    virtual void Draw(int x, int y, int kind, int width, int height, int frame);
    virtual void Rect(int x, int y, int* left, int* top, int* right, int* bottom);
    virtual int Frames(void);

    // The label, not copied: a "#" style's text or the widget name; drawn in style.
    const char* text;  // 0x4
    // Text style index: the widget's flags.
    int style;         // 0x8
};

// Unused: stamp and canvas button pictures would have their own frame drawing routines.
// The ordinary picture draw would do nothing for either kind.
class StpImage : public UIImage {
public:
    // Unused: no .stp file ships and no layout names one, so make_image never builds this. Loads the named stamp.
    StpImage(const char* name) { value = LoadStampWithVersionCheck(name); }
    virtual ~StpImage(void);
    virtual void DrawFrame(int x, int y, int frame);
    virtual void Rect(int x, int y, int* left, int* top, int* right, int* bottom);
    virtual int Frames(void);
    // Unused: the stamp; no shipped widget makes an StpImage.
    gxStamp* value;  // 0x4
};

class CvsImage : public UIImage {
public:
    // Unused: would divide the canvas height by the frame count. A missing resource would leave the count
    // intact but clear the canvas and frame height.
    CvsImage(char* name, s32 frames) {
        gxCanvas* c;
        if (ResourceExists(name)) {
            c = gxCanvasGet(name);
            value = c;
            frameHeight = c->h / frames;
        } else {
            value = 0;
            frameHeight = 0;
        }
        frameCount = frames;
    }
    virtual ~CvsImage(void);
    virtual void DrawFrame(int x, int y, unsigned int frame);
    virtual void Rect(int x, int y, int* left, int* top, int* right, int* bottom);
    virtual int Frames(void);
    // Unused: the canvas, or null if the resource is missing; no shipped widget makes a CvsImage.
    gxCanvas* value;  // 0x4
    // Unused: the canvas height over the frame count, 0 without a canvas.
    s32 frameHeight;  // 0x8
    // Unused: frames stacked in the canvas (2 for a radio button, 1 for a tab).
    s32 frameCount;   // 0xC
};

// Unused: would choose a picture for an image radio button or tab by the last extension, ignoring case.
// It would accept stp, cvs, img and art and stop the game for an unknown extension.
UIImage* make_image(char *path, s32 frames, s32 width, s32 height) {
    char *name = strrchr(path, 0x2e);
    static char canvasSuffix[] = "cvs";
    if (strcasecmp(name + 1, "stp") == 0) {
        return new ("simg") StpImage(path);
    }
    if (strcasecmp(name + 1, canvasSuffix) == 0) {
        return new ("cimg") CvsImage(path, frames);
    }
    if (strcasecmp(name + 1, "img") == 0) {
        return new ("iimg") ImgImage(path, width, height);
    }
    if (strcasecmp(name + 1, "art") == 0) {
        return new ("aimg") ArtImage(path);
    }
    GamePanic("make_image: unknown extension %s", name + 1);
    return 0;
}



extern s32 (*gUIDialogPoll)(s32 *);
// Unused because no US styled text selects CustomMulti. Copies the four bytes of an argument word unchanged.
s32 UICopyArgumentWord(s32 word) {
    s32 value;
    memcpy(&value, &word, 4);
    return value;
}

// Interprets the four bytes of the signed argument as a float by copying the bit pattern.
float IntBitsToFloat(s32 bits) {
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

// Find the first menu item of the requested kind and name. Ignore case and an optional leading #
// on either name. Return no item if the search reaches the end of the list.
void *FindMenuItemByName(void *entry, const char *name, s32 type) {
    char buf[0x100];
    if (*name == '#') {
        name = name + 1;
    }
    sprintf(buf, "#%s", name);
    for (MenuItem* item = (MenuItem*)entry; item->type != UIMAP_END; item++) {
        if (item->type == type && item->name != 0 &&
            (strcasecmp(item->name, name) == 0 ||
             strcasecmp(item->name, buf) == 0)) return item;
    }
    return 0;
}

// Does nothing and returns 0: the action CreateWidgetFromDesc gives a Button or FadeButton with no button style.
s32 default_button_action(void) { return 0; }

// Releases the mapping's back layout when set and clears it. When the mapping has a name, frees its layout (FreeLytFile
// when the name starts with '$', else ReleaseLytFile) and clears it.
void FreeMappedLayouts(const MenuDesc* map) {
    if (map->backLayout) {
        ReleaseLytFile(map->backLayout);
        map->backLayout = 0;
    }
    if (map->layout) {
        if (StartsWithDollar((u8*)map->layout) == 0) {
            ReleaseLytFile(map->foreLayout);
        } else {
            FreeLytFile(map->foreLayout);
        }
        map->foreLayout = 0;
    }
}

// Widget factory: builds the widget(s) for one parsed UI descriptor and adds them to the window.
// Styles are looked up by name and kind in the window's style table (FindMenuItemByName).
extern StringList* gGenericList;
extern StringList* gGenericMenuList;
extern int gUIWidgetAnimIndex;
extern int gUIDefaultCheckValue;
extern int gUIDefaultIntValue;
extern float gUIDefaultFloatValue;
extern int gUIDefaultTabValue;
extern int gUICustomHandlerIndex;
// Default option list (NUL-separated) for Multi widgets without a style.
const char* gUIDefaultChoices = "MIN\0LOW\0MEDIUM\0HIGH\0MAX\0";

gArtSet* GetUIArrowImage(int dir, int set);
void GetSpinCtlLayout(s32 * left, s32 * centre, s32 * right, s32 * textY, s32 x, s32 y, s32 width);


// The placeholder two-choice widget ("OPTION 1" / "OPTION 2").
class OptionPair : public MenuWidget {
public:
    // Starts the fallback choice at 0 (OPTION 1); its one object is sDefaultMulti.
    OptionPair(void) { value = 0; }
    // Does nothing; the destructor of the static sDefaultMulti.
    virtual ~OptionPair(void) {}
    // Returns OPTION 2 for a nonzero value and OPTION 1 for zero.
    virtual const char* Current(void) {
        if (value) {
            return "OPTION 2";
        }
        return "OPTION 1";
    }
    // Unused: only democtl.lyt and carchoose2.lyt give a MutableChoice no list, and neither loads. Toggles value 0/1.
    virtual void Prev(void) { value ^= 1; }
    // Unused: only democtl.lyt and carchoose2.lyt give a MutableChoice no list, and neither loads. Toggles like Prev.
    virtual void Next(void) { value ^= 1; }
    // 0 or 1, toggled by both arrows; it backs sDefaultMulti, a MutableChoice's list when its style has none.
    u32 value;  // offset 0x10
};

// Handler state a "Custom" widget reports its rectangle to: x, y, w, h, with the associated widget.
// Its DrawCanvas fills that rectangle on the canvas in the custom-widget colour.

class UICustomHandler : public UICustomControl {
public:
    // Adds nothing to the base constructor; builds gUICustomHandlers, the 16 fallbacks for unstyled Custom widgets.
    UICustomHandler(void) {}
    // Does nothing; the destructor of the static gUICustomHandlers array.
    virtual ~UICustomHandler(void) {}
    // Unused fallback canvas hook. Selects the canvas and fills the control rectangle gray.
    virtual void DrawCanvas(gxCanvas* canvas) {
        SetCurrentCanvas(canvas);
        FillCanvasRect(x, y, x + w, y + h, gColorGray);
    }
};

class UICustom : public UIWidget {
public:
    virtual void Open(void);
    virtual void Close(void);
    virtual void OnAddedToWindow(void);
    virtual void Update(void);
    virtual void UpdateBackground(void);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int x, int y);
    virtual void PressSecondary(int x, int y);
    virtual void ReleaseSecondary(int x, int y);
    virtual gArtSet* CursorImage(void);
    virtual void PropertyChanged(int key, void* value);
    virtual void PointerMove(int x, int y);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void Focus(void);
    virtual void Blur(void);
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void Slot30(void);
    virtual void MoveTo(int x, int y);

    // The custom handler this widget forwards every event to; its widget points back here.
    UICustomControl* handler;  // 0x244
    // Links the custom widget and handler to each other and copies position and size to the handler.
    UICustom(int x, int y, int dx, int dy, int kind, UICustomHandler* h) : UIWidget(x, y, x + dx, y + dy, kind) {
        handler = h;
        h->widget = this;
        h->x = x;
        h->y = y;
        h->w = dx;
        h->h = dy;
    }
};


struct DefaultBinding : Binding {
    // Sets the default binding's pad to zero and clears its latch.
    DefaultBinding() {
        pad = 0;
        latched = 0;
    }
};

struct DefaultListViewport : ListViewport {
    // Zeros total, page size and start on the default viewport. No US layout builds a list box or scroll bar.
    DefaultListViewport() {
        total = 0;
        page = 0;
        start = 0;
    }
    u32 pad[5];
};

gArtSet* gUIArrowImages[3][4];
UISoundSlot gUISounds[8];
LocString sOk("UI:Ok");
LocString sCancel("UI:Cancel");
LocString sYes("UI:Yes");
LocString sNo("UI:No");
LocString sDrat("UI:Drat");
LocString sReturn("UI:Return");
static FloatValue sDefaultSpin(&gUIDefaultFloatValue, 0.0f, 100.0f, 1.0f, 0.0f, 1.0f);
static OptionPair sDefaultMulti;
static char sDefaultInput[0x40];
static DefaultBinding sDefaultControl;
UICustomHandler gUICustomHandlers[16];
static DefaultListViewport sDefaultView;

// Gives the style entry's viewport, or a shared default with no entry. No US layout has a list box or scrollbar.
static inline ListViewport* GetListViewport(MenuItem* style) {
    return style ? static_cast<ListViewport*>(style->data) : &sDefaultView;
}

// Finds the first style of the requested kind by case-insensitive name, accepting a leading # on either side.
static inline MenuItem* FindStyle(void* styles, const char* name, s32 kind) {
    return (MenuItem*)FindMenuItemByName(styles, name, kind);
}

// Build the controls for one layout entry and add them to the window. The type decides which menu
// settings to use and which defaults to supply. An unknown type stops the game. For an animation
// override, a match on the style takes priority over a match on the name.
// Unused: a range, spin control or scroll bar could produce up to three controls including its arrows.
void CreateWidgetFromDesc(Window* window, UIDesc* desc, void* styles) {
    MenuItem* value = 0;
    int count = 0;
    UIWidget* widgets[4] = {0, 0, 0, 0};
    UIWidget* p;
    gUIWidgetAnimIndex = desc->animIndex;
    switch (desc->type) {
    // Text labels, styled text/images, and table columns.
    case kWidgetStaticText: {
        MenuItem* text = FindStyle(styles, desc->style, UIMAP_TEXT);
        if (text) {
            value = FindStyle(styles, desc->style, UIMAP_INT);
            p = new ("StaticText") StaticText(desc->x, desc->y, (const char*)text->data, desc->flags,
                                              (int*)(value ? value->data : 0), 0);
            widgets[count++] = p;
            break;
        }
        MenuItem* multi = FindStyle(styles, desc->style, UIMAP_CHOICES);
        if (multi) {
            p = new ("Multi")
                Multi(desc->x, desc->y, (int*)multi->data, (const char*)multi->arg0, desc->flags, 0, 0, 0);
            widgets[count++] = p;
            break;
        }
        value = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("StaticText")
            StaticText(desc->x, desc->y, desc->name, desc->flags, (int*)(value ? value->data : 0), 0);
        widgets[count++] = p;
        break;
    }
    case kWidgetStyledText: {
        MenuItem* text;
        if (desc->name[0] == '#') {
            text = FindStyle(styles, desc->name + 1, UIMAP_TEXT);
            if (!text) {
                text = FindStyle(styles, desc->name + 1, UIMAP_CHOICES);
                if (text) {
                    int first = UICopyArgumentWord(desc->param0);
                    int second = UICopyArgumentWord(desc->param1);
                    p = new ("CustomMulti") CustomMulti(desc->x, desc->y, (int*)text->data, (const char*)text->arg0,
                                                        desc->style, desc->flags, first, second);
                    widgets[count++] = p;
                    break;
                }
            }
            value = FindStyle(styles, desc->name + 1, UIMAP_INT);
        } else {
            text = 0;
        }
        if (!text || !text->data || !strstr((const char*)text->data, ".gtx")) {
            p = new ("CustomText") CustomText(desc,
                                              (text && text->data) ? (const char*)text->data : desc->name,
                                              (int*)(value ? value->data : 0));
            widgets[count++] = p;
            break;
        }
        UIImage* image = new ("gTextImage") gTextImage(desc->style, (const char*)text->data);
        p = new ("gText") gText(desc->x, desc->y, desc->kind, image, 0);
        widgets[count++] = p;
        break;
    }
    case kWidgetColumn: {
        MenuItem* column = FindStyle(styles, desc->name, 0xd);
        p = new ("Column")
            Column(desc, (UITable*)(column ? column->data : gGenericUITable),
                   (int)(PtrInt)(column ? column->arg0 : 0));
        widgets[count++] = p;
        break;
    }
    // Buttons and pictures. The shipped button layouts all use menu selection.
    case kWidgetButton: {
        MenuItem* button = FindStyle(styles, desc->style, UIMAP_BUTTON);
        MenuItem* text = desc->name[0] == '#' ? FindStyle(styles, desc->name + 1, UIMAP_TEXT) : 0;
        void* context = button ? (void*)button->arg0 : 0;
        const char* label = text ? (const char*)text->data : desc->name;
        void* handler = button ? button->data : (void*)default_button_action;
        UIImage* ref = new ("StyleImage") UIImageRef(label, desc->flags);
        if (desc->param0 == 1 || !JoyUsesMenuFocus()) {
            p = new ("IButton") IButton(context, desc->x, desc->y, desc->dx, desc->dy, ref, (int (*)(void*))handler, 0,
                                        desc->param0 != 0);
            widgets[count++] = p;
            break;
        }
        p = new ("MenuBtn") MenuBtn(context, desc->x, desc->y, desc->dx, desc->dy, ref, (int (*)(void*))handler);
        widgets[count++] = p;
        break;
    }
    case kWidgetFadeButton: {
        MenuItem* button = FindStyle(styles, desc->style, UIMAP_BUTTON);
        value = FindStyle(styles, desc->style, UIMAP_INT);
        void* context = button ? (void*)button->arg0 : 0;
        void* handler;
        if (button) handler = button->data;
        else handler = (void*)default_button_action;
        void* watched = value ? value->data : 0;
        p = new ("FadeButton") FadeButton(context, desc, (int (*)(void*))handler, (int*)watched);
        widgets[count++] = p;
        break;
    }
    case kWidgetUnsupportedBButton:
        DebugPrint("BButtons aren't supported anymore.  If you want one, talk to Chris");
        break;
    case kWidgetBack:
        p = new ("BackWidget") BackWidget(desc->name, 1, 1, 1, desc->kind);
        widgets[count++] = p;
        break;
    case kWidgetUnsupportedStamproll:
        DebugPrint("Stamprolls are not supported anymore, talk to Chris if you think you want one.");
        // Unused: a stamp roll would use the picture rules below, including the separate path for .img files.
    case kWidgetArt: {
        int useStyle = desc->flags == 2 || desc->flags == 4 || desc->flags == 5;
        value = FindStyle(styles, desc->style, UIMAP_INT);
        MenuItem* text = FindStyle(styles, desc->style, UIMAP_TEXT);
        const char* path = text ? (const char*)text->data : desc->name;
        void* watched = useStyle ? desc->style : (value ? value->data : 0);
        if (strstr(path, ".img")) {
            p = new ("imgstamproll")
                gText(desc->x, desc->y, desc->kind, new ("imgimg") ImgImage(path, desc->dx, desc->dy), watched);
            widgets[count++] = p;
            break;
        }
        p = new ("ArtWidget") ArtWidget(desc, path, watched);
        widgets[count++] = p;
        break;
    }
    case kWidgetCheckBox: {
        MenuItem* flag = FindStyle(styles, desc->style, UIMAP_BOOL);
        p = new ("CheckBox") CheckBox(desc->x, desc->y, desc->name,
                                      (bool*)(flag ? flag->data : &gUIDefaultCheckValue), desc->flags);
        widgets[count++] = p;
        break;
    }
    case kWidgetRadioButton: {
        MenuItem* style = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("RadioButton") RadioButton(desc->x, desc->y, desc->param0, style ? style->data : &gUIDefaultIntValue,
                                            new ("rimg") UIImageRef(desc->name, desc->flags));
        widgets[count++] = p;
        break;
    }
    case kWidgetBRadioButton: {
        MenuItem* style = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("BRadioButton")
            RadioButton(desc->x, desc->y, desc->param0, style ? style->data : &gUIDefaultIntValue,
                        make_image(desc->name, 2, -1, -1));
        widgets[count++] = p;
        break;
    }
    // Unused: a decimal range with effectively equal limits or zero positions would add nothing.
    // Other decimal ranges and all integer ranges would add two arrows and, above 47 layout units
    // wide, a slider. Separate number displays would show integer or decimal values.
    case kWidgetIntRange: {
        int* value;
        int low;
        int high;
        MenuItem* range = FindStyle(styles, desc->style, UIMAP_INT);
        if (range) {
            value = (int*)range->data;
            low = (int)(PtrInt)range->arg0;
            high = range->arg1;
        } else {
            MenuItem* list = FindStyle(styles, desc->style, UIMAP_CHOICES);
            if (list) {
                value = (int*)list->data;
                low = 0;
                high = CountNullTerminatedStrings((const char*)list->arg0);
            } else {
                value = &gUIDefaultIntValue;
                low = 0;
                high = 5;
            }
        }
        p = new ("IntArrowBtn")
            IntArrowBtn(desc->x, desc->y + 1, value, low, high, -1, GetUIArrowImage(0, 1));
        widgets[count++] = p;
        if (desc->dx - 37 > 10) {
            p = new ("IntSlider")
                IntSlider(desc->x + 21, desc->y, desc->dx - 37, desc->dy, value, low, high);
            widgets[count++] = p;
        }
        p = new ("IntArrowBtn") IntArrowBtn(desc->x + desc->dx - 14, desc->y + 1, value, low, high, 1,
                                            GetUIArrowImage(1, 1));
        widgets[count++] = p;
        break;
    }
    case kWidgetFloatRange: {
        MenuItem* range = FindStyle(styles, desc->style, UIMAP_FLOAT_RANGE);
        float low = 0.0f;
        float high = 1.0f;
        if (range) {
            low = IntBitsToFloat((s32)(PtrInt)range->arg0);
            high = IntBitsToFloat((s32)range->arg1);
        }
        if (FAbs(low - high) <= FLT_EPSILON) {
            break;
        }
        if (!desc->param0) {
            break;
        }
        if (desc->dx - 37 > 10) {
            p = new ("Slider") Slider(desc->x + 21, desc->y, desc->dx - 37, desc->dy,
                                   range ? range->FloatValue() : &gUIDefaultFloatValue, low, desc->param0, high);
            widgets[count++] = p;
        }
        p = new ("ArrowBtn") ArrowBtn(desc->x, desc->y + 1, range ? range->FloatValue() : &gUIDefaultFloatValue,
                                                       abs((int)desc->param0), -1, GetUIArrowImage(0, 1), low, high);
        widgets[count++] = p;
        p = new ("ArrowBtn")
            ArrowBtn(desc->x + desc->dx - 14, desc->y + 1, range ? range->FloatValue() : &gUIDefaultFloatValue,
                     abs((int)desc->param0), 1, GetUIArrowImage(1, 1), low, high);
        widgets[count++] = p;
        break;
    }
    case kWidgetFloatNumber: {
        value = FindStyle(styles, desc->style, UIMAP_FLOAT_RANGE);
        p = new ("Numeric") Numeric(desc->x, desc->y, value ? value->FloatValue() : &gUIDefaultFloatValue, 100.0f,
                                    desc->name, 0.0f, desc->flags);
        widgets[count++] = p;
        break;
    }
    case kWidgetIntNumber: {
        value = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("IntNumeric") IntNumeric(desc->x, desc->y, (int*)(value ? value->data : &gUIDefaultIntValue), 1.0f,
                                          desc->name, 0.0f, desc->flags);
        widgets[count++] = p;
        break;
    }
    // Spin controls, multi-choice selectors, tab buttons, and text input.
    case kWidgetSpinControl: {
        MenuItem* spin = FindStyle(styles, desc->style, 0xc);
        void* target = spin ? spin->data : &sDefaultSpin;
        s32 left, x, right, line;
        switch (desc->flags) {
        case 0:
        default:
            GetSpinCtlLayout(&left, &x, &right, &line, desc->x, desc->y, desc->dx);
            p = new ("SpinCtl") SpinCtl(x, desc->y, (OptionValue*)target, 15, left, right, line);
            widgets[count++] = p;
            break;
        case 1:
            GetSpinCtlLayout(&left, &x, &right, &line, desc->x, desc->y, desc->dx);
            p = new ("SpinCtl") SpinCtl(x, desc->y, (OptionValue*)target, 20, left, right, line);
            widgets[count++] = p;
            break;
        case 4:
            p = new ("SpinSldr") SpinSldr(desc->x + 15, desc->y, desc->dx - 30, desc->dy, (OptionValue*)target);
            widgets[count++] = p;
            p = new ("SpinArrow") SpinArrow(desc->x + 1, desc->y + 2, GetUIArrowImage(0, 2), -1, (OptionValue*)target);
            widgets[count++] = p;
            p = new ("SpinArrow")
                SpinArrow(desc->x + desc->dx - 15, desc->y + 2, GetUIArrowImage(1, 2), 1, (OptionValue*)target);
            widgets[count++] = p;
            break;
        case 5:
            GetSpinCtlLayout(&left, &x, &right, &line, desc->x, desc->y, desc->dx);
            p = new ("SpinText")
                SpinText(x, desc->y, (OptionValue*)target, 15, left, right, line, desc->name, desc->param0);
            widgets[count++] = p;
            break;
        }
        break;
    }
    case kWidgetMutableChoice: {
        MenuItem* list = FindStyle(styles, desc->style, 0x10);
        s32 left, x, right, line;
        // Runs but does nothing: the menu calculates positions for two arrows and their text,
        // then builds this choice using the layout's original position and size instead.
        GetSpinCtlLayout(&left, &x, &right, &line, desc->x, desc->y, desc->dx);
        p = new ("MutableMulti") MutableMulti(desc->x, desc->y, desc->dx, desc->dy, desc->flags,
                               (MenuWidget*)(list ? (void*)list->arg0 : &sDefaultMulti));
        widgets[count++] = p;
        break;
    }
    case kWidgetStringChoice: {
        MenuItem* multi = FindStyle(styles, desc->style, UIMAP_CHOICES);
        void* value = &gUIDefaultIntValue;
        const char* list = gUIDefaultChoices;
        if (multi) {
            value = multi->data;
            list = (const char*)multi->arg0;
        }
        if (desc->dx > 0) {
            // The count is not used.
            CountNullTerminatedStrings(list);
            if (desc->dx - 37 <= 10) {
                break;
            }
            s32 left, x, right, line;
            GetSpinCtlLayout(&left, &x, &right, &line, desc->x, desc->y, desc->dx);
            p = new ("Multi") Multi(x, desc->y, (int*)value, list, desc->flags, left, right, line);
            widgets[count++] = p;
            break;
        }
        p = new ("Multi") Multi(desc->x, desc->y, (int*)value, list, desc->flags, 0, 0, 0);
        widgets[count++] = p;
        break;
    }
    case kWidgetTabButton: {
        MenuItem* style = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("TabButton") TabButton(desc->x, desc->y, desc->param0,
                                           style ? style->data : &gUIDefaultTabValue,
                                            new ("timg") UIImageRef(desc->name, desc->flags));
        widgets[count++] = p;
        break;
    }
    case kWidgetBTabButton: {
        MenuItem* style = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("BTabButton") TabButton(desc->x, desc->y, desc->param0,
                                           style ? style->data : &gUIDefaultTabValue,
                                                         make_image(desc->name, 1, -1, -1));
        widgets[count++] = p;
        break;
    }
    case kWidgetTextInput: {
        MenuItem* input = FindStyle(styles, desc->style, UIMAP_TEXT);
        void* buffer = sDefaultInput;
        int capacity = 0x40;
        if (input) {
            buffer = input->data;
            capacity = (int)(PtrInt)input->arg0;
        }
        p = new ("Input") Input(desc->x, desc->y, desc->dx, 10, (char*)buffer, capacity, 1, desc->flags, 0);
        widgets[count++] = p;
        break;
    }
    // Custom widgets, lists, scrollbars, and control-binding detectors.
    case kWidgetCustom: {
        MenuItem* custom = FindStyle(styles, desc->style, UIMAP_CONTROL);
        if (custom) {
            widgets[count++] = new ("Custom")
                UICustom(desc->x, desc->y, desc->dx, desc->dy, desc->kind, (UICustomHandler*)custom->data);
        } else {
            gUICustomHandlerIndex = (gUICustomHandlerIndex + 1) & 0xF;
            widgets[count++] = new ("Custom")
                UICustom(desc->x, desc->y, desc->dx, desc->dy, desc->kind,
                         &gUICustomHandlers[gUICustomHandlerIndex]);
        }
        break;
    }
    case kWidgetCircleList: {
        MenuItem* list = FindStyle(styles, desc->style, UIMAP_STRING_LIST);
        p = new ("CircleList") CircleList(desc, list ? (StringList*)list->data : gGenericList);
        widgets[count++] = p;
        break;
    }
    case kWidgetListBox: {
        MenuItem* selected = FindStyle(styles, desc->style, UIMAP_INT);
        MenuItem* list = FindStyle(styles, desc->style, UIMAP_STRING_LIST);
        MenuItem* view = FindStyle(styles, desc->style, UIMAP_LIST_VIEW);
        p = new ("ListBox")
            ListBox(desc->x, desc->y, desc->dx, desc->dy, list ? (StringList*)list->data : gGenericList,
                    (int*)(selected ? selected->data : &gUIDefaultIntValue),
                    GetListViewport(view));
        widgets[count++] = p;
        break;
    }
    case kWidgetVerticalScrollBar: {
        MenuItem* view = FindStyle(styles, desc->style, UIMAP_LIST_VIEW);
        p = new ("VScrollBar") ScrollBar(desc->x - 3, desc->y + 21, desc->dx, desc->dy - 40,
                               GetListViewport(view), 0);
        widgets[count++] = p;
        p = new ("ScrollBtn") ScrollBtn(desc->x, desc->y, GetListViewport(view),
                                        -1, GetUIArrowImage(2, 0));
        widgets[count++] = p;
        p = new ("ScrollBtn")
            ScrollBtn(desc->x, desc->y + desc->dy - 18, GetListViewport(view), 1,
                      GetUIArrowImage(3, 0));
        widgets[count++] = p;
        break;
    }
    case kWidgetHorizontalScrollBar: {
        MenuItem* view = FindStyle(styles, desc->style, UIMAP_LIST_VIEW);
        p = new ("HScrollBar") ScrollBar(desc->x + 21, desc->y, desc->dx - 40, desc->dy,
                               GetListViewport(view), 1);
        widgets[count++] = p;
        p = new ("ScrollBtn")
            ScrollBtn(desc->x, desc->y + 3, GetListViewport(view), -1,
                      GetUIArrowImage(0, 0));
        widgets[count++] = p;
        p = new ("ScrollBtn")
            ScrollBtn(desc->x + desc->dx - 18, desc->y + 3, GetListViewport(view),
                      1, GetUIArrowImage(1, 0));
        widgets[count++] = p;
        break;
    }
    case kWidgetControlBinding: {
        MenuItem* control = FindStyle(styles, desc->style, UIMAP_BINDING);
        p = new ("CDetect") CDetect(desc->x, desc->y, control ? (const char*)control->arg0 : "Unmapped control",
                               (Binding*)(control ? control->data : &sDefaultControl), 6);
        widgets[count++] = p;
        break;
    }
    // Navigation bars, media/model views, backgrounds, and animated/texture widgets.
    case kWidgetBottomBar: {
        MenuItem* selected = FindStyle(styles, desc->style, UIMAP_INT);
        MenuItem* list = FindStyle(styles, desc->style, UIMAP_STRING_LIST);
        p = new ("BottomBar") BottomBar(desc->x, desc->y, list ? (StringList*)list->data : gGenericMenuList,
                               (int*)(selected ? selected->data : &gUIDefaultIntValue));
        widgets[count++] = p;
        break;
    }
    case kWidgetBarTab: {
        MenuItem* selected = FindStyle(styles, desc->style, UIMAP_INT);
        MenuItem* list = FindStyle(styles, desc->style, UIMAP_STRING_LIST);
        p = new ("BarTab") BarTab(desc->x, desc->y, list ? (StringList*)list->data : gGenericMenuList,
                               (int*)(selected ? selected->data : &gUIDefaultTabValue));
        widgets[count++] = p;
        break;
    }
    case kWidgetMenuImage: {
        MenuItem* menu = FindStyle(styles, desc->style, UIMAP_CYCLE_LIST);
        p = new ("MenuImage") MenuImage(desc, menu ? menu->data : gGenericButtonList);
        widgets[count++] = p;
        break;
    }
    case kWidgetMovie: {
        MenuItem* movie = FindStyle(styles, desc->style, UIMAP_TEXT);
        if (movie) {
            p = new ("MovieWidget") MovieWidget(desc, (const char*)movie->data);
            widgets[count++] = p;
        } else {
            p = new ("MovieWidget") MovieWidget(desc, (const char*)0);
            widgets[count++] = p;
        }
        break;
    }
    case kWidgetModel: {
        MenuItem* model = FindStyle(styles, desc->style, UIMAP_MODEL_VIEW);
        MenuItem* name = FindStyle(styles, desc->style, UIMAP_TEXT);
        if (model) {
            p = new ("ModelWidget")
                ModelWidget(desc, (MenuCustomView*)model->data, (const char*)(name ? name->data : 0));
            widgets[count++] = p;
        } else {
            p = new ("ModelWidget") ModelWidget(desc, (const char*)(name ? name->data : 0));
            widgets[count++] = p;
        }
        break;
    }
    case kWidgetDynamicBackground:
        p = new ("DynamicLoadBackground") DynamicLoadBackground(desc);
        widgets[count++] = p;
        break;
    case kWidgetTextBox: {
        MenuItem* text = FindStyle(styles, desc->style, UIMAP_TEXT);
        p = new ("TextBox") TextBox((const char*)(text ? text->data : 0), desc);
        widgets[count++] = p;
        break;
    }
    case kWidgetButtonList: {
        MenuItem* menu = FindStyle(styles, desc->style, UIMAP_CYCLE_LIST);
        p = new ("ButtonList") ButtonList((CycleList*)(menu ? menu->data : gGenericButtonList), desc);
        widgets[count++] = p;
        break;
    }
    case kWidgetRotatingImage:
        p = new ("RotImage") RotImage(desc);
        widgets[count++] = p;
        break;
    case kWidgetControlButton:
        p = new ("ControlButton") ControlButton(desc);
        widgets[count++] = p;
        break;
    case kWidgetColorBackground:
        p = new ("ColorBackground") ColorBackground(desc);
        widgets[count++] = p;
        break;
    case kWidgetTopTabDisplay: {
        MenuItem* tabs = FindStyle(styles, desc->style, UIMAP_TAB_NAMES);
        MenuItem* text = FindStyle(styles, desc->style, UIMAP_TEXT);
        void* first = tabs ? tabs->data : gGenericTabList;
        p = new ("TopTabDisplay") TopTabDisplay(first, desc, text ? text->data : 0);
        widgets[count++] = p;
        break;
    }
    case kWidgetTabBox:
        p = new ("TabBox") TabBox(desc);
        widgets[count++] = p;
        break;
    case kWidgetSimpleSlider: {
        MenuItem* range = FindStyle(styles, desc->style, UIMAP_FLOAT_RANGE);
        MenuItem* steps = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("SimpleSlider") SimpleSlider(
            desc, (float*)(range ? range->data : 0), steps ? *(int*)steps->data : 10,
            range ? IntBitsToFloat((s32)(PtrInt)range->arg0) : 0.0f, range ? IntBitsToFloat((s32)range->arg1) : 1.0f);
        widgets[count++] = p;
        break;
    }
    case kWidgetSwfMovie: {
        MenuItem* movie = FindStyle(styles, desc->style, UIMAP_SWF);
        p = new ("UISW2Movie") UISW2Movie(desc, (SwfAnim*)(movie ? movie->data : 0));
        widgets[count++] = p;
        break;
    }
    case kWidgetDynamicTexture: {
        MenuItem* texture = FindStyle(styles, desc->style, UIMAP_DYNO_TEXTURE);
        MenuItem* frame = FindStyle(styles, desc->style, UIMAP_INT);
        p = new ("DynoTexWidget")
            DynoTexWidget(desc, (DynoTex*)(texture ? texture->data : 0), (int*)(frame ? frame->data : 0));
        widgets[count++] = p;
        break;
    }
    default:
        GamePanic("Unknown type: %d", desc->type);
        break;
    }
    // Use the menu's animation number when supplied. Add each control to the group named by the layout.
    MenuItem* animOverride = FindStyle(styles, desc->style, UIMAP_ANIM_INDEX);
    if (!animOverride) {
        animOverride = FindStyle(styles, desc->name, UIMAP_ANIM_INDEX);
    }
    for (int i = 0; i < count; i++) {
        if (animOverride) {
            widgets[i]->animIndexPtr = animOverride->data;
        }
        WidgetWindowAddWidget(window, widgets[i], desc->group);
    }
    gUIWidgetAnimIndex = -1;
}

extern const char* gLastMappedLayoutName;



// Build a window from the layout and the menu's controls, key actions and fades. The game uses
// the screen dimensions for all 83 shipped layout files. None asks for a second layout behind it.
void OpenMappedWindow(Window** out, const MenuDesc* map, int x, int y, int flags, int bareWindow) {
    MenuItem* styles = map->items;
    UILayout* layout;
    // Load the layout. Unused: only the lighter menu setup would honour a camera request.
    // An available .img background with positive dimensions would set the window size.
    if (map->layout) {
        if (StartsWithDollar((u8*)map->layout)) {
            layout = BuildMenuLayout(map);
        } else {
            layout = LoadLayoutFile(map->layout);
        }
        map->foreLayout = layout;
        gLastMappedLayoutName = map->layout;
    } else {
        layout = map->foreLayout;
    }
    map->backLayout = 0;
    if (layout->hasCamera) {
        if (!gUIMode) {
            ActivateNamedCamera(layout->camera, 1);
        } else {
            DebugPrint("UI: Not in Lite Mode, can't use camera %s", layout->camera);
        }
    }
    int w = gScreenWidth;
    int h = gScreenHeight;
    const char* background = map->foreLayout->name;
    if (background && strstr(background, ".img") && ResourceExists(background)) {
        gArtSet* image = gxGetImage(background);
        if (GetImageWidth(image) > 0 && GetImageHeight(image) > 0) {
            w = GetImageWidth(image);
            h = GetImageHeight(image);
        }
        ReleaseImage(image);
    }
    if (x == kUICentred) {
        x = (gScreenWidth - w) / 2;
    }
    if (y == kUICentred) {
        y = (gScreenHeight - h) / 2;
    }
    Window* win;
    if (bareWindow) {
        win = new ("WidgetTWindow") Window("", x, y, w, h, flags);
    } else {
        win = CreateWidgetWindow(map->foreLayout->name, x, y, w, h, flags);
    }
    *out = win;
    UIDesc* d;
    // Runs but does nothing: the game counts past the layout entries without using the result.
    for (d = layout->descs; d->type != kWidgetEnd; d++) {
    }
    if (layout->hasBack) {
        map->backLayout = LoadLayoutFile("back.lyt");
        // Unused: would skip past the second layout's entries without using the result.
        for (d = map->backLayout->descs; d->type != kWidgetEnd; d++) {
        }
    }
    // Insert "__first" custom widgets before the optional back layout and the main layout.
    int i;
    for (i = 0; styles[i].type != UIMAP_END; i++) {
        MenuItem* s = &styles[i];
        switch (s->type) {
        case UIMAP_CONTROL:
            if (s->name && !strcmp(s->name, "__first")) {
                gUIWidgetAnimIndex = 0;
                UICustom* custom = new ("Custom") UICustom(0, 0, 0, 0, 0, (UICustomHandler*)s->data);
                WidgetWindowAddWidget(win, custom, -1);
                gUIWidgetAnimIndex = -1;
            }
            break;
        }
    }
    if (layout->hasBack) {
        for (d = map->backLayout->descs; d->type != kWidgetEnd; d++) {
            CreateWidgetFromDesc(win, d, styles);
        }
    }
    for (d = layout->descs; d->type != kWidgetEnd; d++) {
        CreateWidgetFromDesc(win, d, styles);
    }
    // Wire up hotkeys, window lifecycle/fade callbacks, and trailing custom handlers.
    int haveFade = 0;
    for (i = 0; styles[i].type != UIMAP_END; i++) {
        MenuItem* s = &styles[i];
        switch (s->type) {
        case UIMAP_KEY: {
            gUIWidgetAnimIndex = 0;
            UIHotKey* key = new ("HotKey") UIHotKey((void*)s->arg0, (u16)s->arg1, s->data);
            WidgetWindowAddWidget(win, key, -1);
            gUIWidgetAnimIndex = -1;
            break;
        }
        case UIMAP_FUNC:
            switch ((int)(PtrInt)s->arg0) {
            case kMenuCallbackOpen:
                win->open = (void (*)(void))s->data;
                break;
            case kMenuCallbackClose:
                win->close = (void (*)(Window*))s->data;
                break;
            case kMenuCallbackFade:
                haveFade = 1;
                win->fade = (void (*)(int, f32*, f32))s->data;
                break;
            case kMenuCallbackStyleFade:
                win->fadeStyle = (void (*)(UIContext*, u32, s32, s32, s32, s32, int, f32))s->data;
                break;
            default:
                GamePanic("UIMAP_FUNC: bad func %d", (int)s->arg0);
                break;
            }
            break;
        case UIMAP_CONTROL:
            if (!s->name) {
                gUIWidgetAnimIndex = 0;
                UICustom* custom = new ("Custom") UICustom(0, 0, 0, 0, 0, (UICustomHandler*)s->data);
                WidgetWindowAddWidget(win, custom, -1);
                gUIWidgetAnimIndex = -1;
            }
            break;
        case UIMAP_CHOICES:
            break;
        }
    }
    if (!haveFade) {
        win->fade = UiAnimeTick;
    }
}



// Open the dialog, clear queued input and run the window. Restore the previous menu's check,
// release the dialog's layouts, remember the layout name and return the window's result.
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int windowFlags) {
    int result;
    fn_802D08C4(1);
    int mem = GetHeapUsedBytes(0);
    Window* win;
    const MenuDesc* map = (const MenuDesc*)desc;
    OpenMappedWindow(&win, map, x, y, windowFlags, 0);
    ResetEventQueue();
    ClearKeyQueue();
    s32 (*savedPoll)(s32*) = gUIDialogPoll;
    win->FocusWidgetById(0);
    gUIDialogPoll = (s32 (*)(s32*))desc->poll;
    const char* layout = desc->layout;
    win->update = PollMappedDialog;
    LoadUiAnimsForLayout(layout);
    result = RunWindow(win);
    if (gUIMode) {
        fn_802E3D00();
    }
    FinishUiAnimsForLayout();
    DeleteUnmanagedWindow(win);
    gUIDialogPoll = savedPoll;
    FreeMappedLayouts(map);
    int now = GetHeapUsedBytes(0);
    if (now != mem) {
        DebugPrint("UIDoMappedDialog overlap %s, %d != %d", desc->layout, now, mem);
    }
    fn_802D08C4(0);
    SafeStrCopy(gLastLayoutName, desc->layout ? desc->layout : gNullLayoutName, 100);
    return result;
}

// Plays a movie inside the playvid layout (skipped while a movie is on the movie stack).
void UIPlayVideo(const char* movie) {
    if (HasPushedMovie() == 0) {
        DebugPrint("UI: playing video '%s' in a layout", movie);
        MenuItem items[] = {
            MenuItem("#movie_file", UIMAP_TEXT, movie, 0, 0),
            MenuItem(kKeyEnter, kUIDialogOk),
            sMenuEnd,
        };
        MenuDesc desc = {"playvid.lyt", items, NULL, 0, 0};
        UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
        DebugPrint("UI: finished playing video '%s'", movie);
    }
}

// Joins the directory and filename with a backslash, omitting the last dot and any suffix after it.
void MakeTransitionName(const char *directory, const char* filename, char *dest, s32 capacity) {
    const char* end = strrchr(filename, 0x2e);
    if (end == 0) {
        end = filename + strlen(filename);
    }
    SafeSprintf(dest, capacity, "%s\\%.*s", directory, end - filename, filename);
}

// Unused: would build the entrance movie name and ask to play it. Profile selection never enables the entrance.
void UIPlayTransitionIn(const char* filename) {
    char transition_name[0x64];
    MakeTransitionName("transin", filename, transition_name, 0x64);
    UIPlayVideo(transition_name);
}
// Runs but does nothing: going Back from profile selection asks for an exit movie. The game
// builds the movie name from the layout name up to its last dot, then skips playback because
// the menu movie is already open.
void UIPlayTransitionOut(const char* filename) {
    char transition_name[0x64];
    MakeTransitionName("transout", filename, transition_name, 0x64);
    UIPlayVideo(transition_name);
}

// Queries group visibility in the active widget window. Calls GamePanic if there is no active window.
s32 UIGroupIsVisible(s32 group) {
    s32 result = 0;
    Window* check = GetActiveWidgetWindow();
    if (check != 0) result = WidgetWindowIsGroupVisible(check, group);
    else GamePanic("UIGroupIsVisible(): No active window");
    return result;
}

// Requests a zero-time group fade-out on the active window. Calls GamePanic if none is active.
void UIHideGroup(s32 group) {
    Window* temp = GetActiveWidgetWindow();
    if (temp != 0) {
        HideWidgetGroup(temp, group, 0.0f);
    } else {
        GamePanic("UIHideGroup(): No active window");
    }
}
// Shows the group with zero fade time. Widgets in other hidden groups stay hidden.
// Calls GamePanic without an active window.
void UIShowGroup(s32 group) {
    Window* temp = GetActiveWidgetWindow();
    if (temp != 0) {
        ShowWidgetGroup(temp, group, 0.0f);
    } else {
        GamePanic("UIShowGroup(): No active window");
    }
}

// Disables a group on the active window. Calls GamePanic if none is active.
void UIDisableGroup(s32 group) {
    Window* temp = GetActiveWidgetWindow();
    if (temp != 0) {
        WidgetWindowDisableGroup(temp, group);
    } else {
        GamePanic("UIDisableGroup(): No active window");
    }
}
// Clears the group's disabled bit. Widgets in other disabled groups stay disabled.
// Calls GamePanic without an active window.
void UIEnableGroup(s32 group) {
    Window* temp = GetActiveWidgetWindow();
    if (temp != 0) {
        WidgetWindowEnableGroup(temp, group);
    } else {
        GamePanic("UIEnableGroup(): No active window");
    }
}

// Moves a group of the active window by (dx, dy); panics when no window is active.
void UIMoveGroup(s32 group, s32 dx, s32 dy) {
    Window* temp = GetActiveWidgetWindow();
    if (temp != 0) {
        WidgetWindowMoveGroup(temp, group, dx, dy);
    } else {
        GamePanic("UIMoveGroup(): No active window");
    }
}

// Unused: nothing calls this focus routine. Only a message for a missing window survives in the game.
// What the routine would have done with an open window is unknown.
static void UIUnfocus(void) {
    if (GetActiveWidgetWindow() == 0) {
        GamePanic("UIUnfocus(): No active window");
    }
}

// Unused: only the missing-window message survives. What this would do with a window is unknown.
static void UIRefocus(void) {
    if (GetActiveWidgetWindow() == 0) {
        GamePanic("UIRefocus(): No active window");
    }
}

// Copies the animation context into the active window's indexed slot. Calls GamePanic without a window.
void UIUpdateAnimeContext(s32 animIndex, const UIContext* context) {
    Window* w = GetActiveWidgetWindow();
    if (w != 0) {
        w->SetAnimContext(animIndex, context);
    } else {
        GamePanic("UIUpdateAnimeContext: No active Window");
    }
}

// Move the cursor to a position in the menu list. A position outside the list leaves the cursor alone.
// The game stops if there is no active window.
void UISetMenuIndex(s32 menu_index) {
    Window* temp = GetActiveWidgetWindow();
    if (temp != 0) {
        temp->SetMenuIndex(menu_index);
    } else {
        GamePanic("UISetMenuIndex: No active window");
    }
}

// Return the cursor's position in the menu list, counting from zero, or zero if no entry matches.
// The game stops if there is no active window.
s32 UIGetMenuIndex(void) {
    Window* w = GetActiveWidgetWindow();
    if (w != 0) {
        return w->GetMenuIndex();
    }
    GamePanic("UIGetMenuIndex: No active window");
    return 0;
}

// Returns the UI frame interval in seconds, capped at 0.25 and held at zero while HOME is active.
f32 GetUIFrameTime(void) {
    return gUIFrameTime;
}

// With sound active, advance the shared counter to the next of four copies. Play that copy if loaded,
// multiplying the menu sound's volume by the effects volume.
void PlayUISound(s32 sound_index) {
    s32 index;
    GameSound *obj;
    float value;
    if (IsSoundActive() == 0) return;
    index = gUISoundVoiceIndex + 1;
    gUISoundVoiceIndex = index;
    if (index >= 4) {
        index = 0;
        gUISoundVoiceIndex = 0;
    }
    obj = gUISounds[sound_index].voices[index];
    if (obj != 0) {
        value = gUISounds[sound_index].volume * GetEffectsVolume();
        obj->SetVolume(value);
        obj->Play();
    }
}

int default_ok_dialog_poll(int*);

// Show a title, message and Continue prompt. The layout has no OK button. Confirm or Back can dismiss it.
// Hide the prompt group in any window underneath and ask to show that group again on return.
void ShowOkDialogWithPoll(const char* title, const char* message, int (*poll)(int*)) {
    int result = 2;
    const char* caption = "Button - OK";
    Window* active = GetActiveWidgetWindow();
    if (active) {
        UIHideGroup(kUIGroupBehindPopup);
    }
    MenuItem items[] = {
        MenuItem("ok", UIMAP_INT, &result, 0, 0),
        MenuItem("ok", UIMAP_BUTTON, NULL, kUIDialogOk, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(kKeyEnter, kUIDialogOk),
        CaptionItem("buttonok", caption, 4),
        CaptionItem("title", title, 0x20),
        MenuItem("message", message, 4),
        sMenuEnd,
    };
    MenuDesc desc = {"ok.lyt", items, NULL, 0, 0};
    if (!poll) {
        poll = default_ok_dialog_poll;
    }
    desc.poll = poll;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (active) {
        UIShowGroup(kUIGroupBehindPopup);
    }
}

// Shows the OK popup with its default poll routine and discards the dismissal choice.
void ShowOkDialog(const char* title, const char* message) {
    ShowOkDialogWithPoll(title, message, 0);
}

// Custom handler of the yes/no box: remembers which answer starts selected.
class UIYesNoHandler : public UICustomControl {
public:
    // Stores whether Yes starts selected; ShowYesNoDialog makes one on its stack as the dialog's control.
    UIYesNoHandler(u8 default_yes) { defaultYes = default_yes; }
    // Does nothing; runs as ShowYesNoDialog returns.
    virtual ~UIYesNoHandler(void) {}
    virtual void Enter(void);
    virtual int Key(int key);
    // Selects Yes (row 0) when the box opens if set, else No (row 1).
    u8 defaultYes;  // 0x18
};

// Ask for confirmation. Return one for Yes and zero for any other result, including Back.
int ShowYesNoDialog(const char* title, const char* message, int (*poll)(int*), int defaultYes) {
    Window* active = GetActiveWidgetWindow();
    if (active) {
        UIHideGroup(kUIGroupBehindPopup);
    }
    UIYesNoHandler handler(defaultYes);
    MenuItem items[] = {
        MenuItem("__first", UIMAP_CONTROL, &handler, 0, 0),
        CaptionItem("title", title, 4),
        MenuItem("message", message, 4),
        MenuItem("yes", UIMAP_BUTTON, NULL, kUIDialogYes, 0),
        MenuItem("no", UIMAP_BUTTON, NULL, kUIDialogNo, 0),
        MenuItem(kKeyEscape, kUIDialogNo),
        sMenuEnd,
    };
    MenuDesc desc = {"yesno.lyt", items, poll, 0, 0};
    int yes = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogYes;
    if (active) {
        UIShowGroup(kUIGroupBehindPopup);
    }
    return yes;
}



// Starts on Yes and returns true only for Yes. All three callers pass a null poll callback.
int ShowYesNoDialogWithPoll(const char* title, const char* message, int (*poll)(int*)) {
    return ShowYesNoDialog(title, message, poll, 1);
}

// Runs the confirmation without a poll callback. Both callers request No as the initial choice.
int ShowYesNoDialogSimple(const char* title, const char* message, int defaultYes) {
    return ShowYesNoDialog(title, message, 0, defaultYes);
}

// Returns nonzero if gLastLayoutName still equals gFirstLayoutName ("__first", before any dialog layout).
int IsFirstLayout(void) { return strcasecmp(gLastLayoutName, gFirstLayoutName) == 0; }

extern int gUIWidgetAnimIndex;
// Returns the animation index for the widget under construction, or -1 outside the setup interval.
int GetUIWidgetAnimIndex(void) {
    return gUIWidgetAnimIndex;
}

// Returns the previous dialog's layout name or startup marker for choosing the next UI animation.
const char* GetLastLayoutName(void) {
    return gLastLayoutName;
}

// Return the requested arrow from one of three sets, numbered from zero. Any set number
// above two gives the arrow from the second set.
gArtSet* GetUIArrowImage(int dir, int set) {
    if (set >= 3) {
        set = 1;
    }
    return gUIArrowImages[set][dir];
}

// Sets left to x, centre to x plus half the integer width, right to x plus width minus 26 and text Y to y plus 4.
void GetSpinCtlLayout(s32 *left, s32 *centre, s32 *right, s32 *textY, s32 x, s32 y, s32 width) {
    *left = x;
    *right = x + width - 0x1A;
    *centre = x + width / 2;
    *textY = y + 4;
}

// Runs but does nothing: without a special check from the menu, the OK box keeps waiting for input.
void OnDefaultOkDialogPoll(void) {
}

void OnDefaultOkDialogPoll(void);
// Calls the empty OnDefaultOkDialogPoll hook and returns zero.
int default_ok_dialog_poll(int*) {
    OnDefaultOkDialogPoll();
    return 0;
}


// A matching shortcut takes the key press even if the menu refuses to close. Give the window
// the shortcut's result if the menu has no extra test or the test passes.
// The button pictures, custom controls, Yes/No keys and shared menu data follow below.
inline int UIHotKey::HandleKey(int pressed) {
    if ((u32)pressed == key) {
        s32 (*callback)(s32) = (s32 (*)(s32))action;
        if (callback == 0 || callback((s32)(PtrInt)result) != 0) {
            SetWidgetWindowResult((s32)(PtrInt)result);
        }
        return 1;
    }
    return 0;
}

// Does nothing, as the label is not owned; UIImageButton's destructor deletes the image with its button.
inline UIImageRef::~UIImageRef(void) {}

// Unused virtual hook on text images. It leaves the label and style untouched.
inline void UIImageRef::Extra(void) {

}

// Draws the button label in its stored style and the supplied frame, using the widget size and ignoring kind.
inline void UIImageRef::Draw(int x, int y, int kind, int width, int height, int frame) {
    DrawStyledText(style, x, y, 0, width, height, text, frame, 0, 1.0f);
}

// Computes the styled label bounds at the button origin for the image hit test.
inline void UIImageRef::Rect(int x, int y, int* left, int* top, int* right, int* bottom) {
    ConvertTextRect(style, text, x, y, left, top, right, bottom);
}

// Reports four frames so an enabled, selected MenuBtn keeps frame 3 on hover. Disabled buttons use frame 4.
inline int UIImageRef::Frames(void) {
    return 4;
}

// Frees the stamp loaded for a bitmap radio button or tab. Shipped layouts create neither control.
inline StpImage::~StpImage(void) {
    FreeStamp(value);
}

// Unused virtual method. Draws a stamp using the signed remainder of frame divided by the frame count.
inline void StpImage::DrawFrame(int x, int y, int frame) {
    s32 rem = frame % GetStampFrameCount(value);
    DrawStampFrame(value, x, y, rem, 0);
}

// Screen rectangle of an image drawn at (x, y), allowing for the image's origin.
inline void StpImage::Rect(int x, int y, int* left, int* top, int* right, int* bottom) {
    s32 ox = 0;
    s32 oy = 0;
    GetStampOffset(value, &ox, &oy);
    *left = x - ox;
    *top = y - oy;
    *right = *left + GetStampWidth(value);
    *bottom = *top + GetStampHeight(value);
}

// Returns the stamp frame count. Bitmap radios and tabs never ask for it and no US layout creates them.
inline int StpImage::Frames(void) {
    return GetStampFrameCount(value);
}

// Releases the canvas only if acquired. The bitmap radio and tab paths are unused in shipped layouts.
inline CvsImage::~CvsImage(void) {
    if (value != 0) ReleaseCanvas(value);
}

// Unused virtual method. Blits a nonnull canvas shifted up by (frame % frameCount) frame heights.
inline void CvsImage::DrawFrame(int x, int y, unsigned int frame) {
    unsigned int rem = frame % (unsigned int)frameCount;
    if (value != 0) AlphaBlitCanvasToCurrent(value, x, y - frameHeight * rem);
}

// Uses canvas width and one frame's height for the hit rectangle at (x, y).
// Both are zero with no canvas.
inline void CvsImage::Rect(int x, int y, int* left, int* top, int* right, int* bottom) {
    int width;
    *left = x;
    *top = y;
    width = value != 0 ? value->w : 0;
    *right = *left + width;
    *bottom = *top + frameHeight;
}

// Returns the requested count even without a canvas. Unused bitmap radios and tabs never query it.
inline int CvsImage::Frames(void) {
    return frameCount;
}


// Calls the custom control's Enter hook when the window opens its widgets.
inline void UICustom::Open(void) {
    handler->Enter();
}

// Gives the custom control its Exit callback before the previous window becomes active again.
inline void UICustom::Close(void) {
    handler->Exit();
}

// Notifies the custom control once its widget has a window and group.
inline void UICustom::OnAddedToWindow(void) {
    handler->OnAddedToWindow();
}

// Updates the base widget's properties and fade before calling the handler's Update method.
inline void UICustom::Update(void) {
    UIWidget::Update();
    handler->Update();
}

// Runs the base widget's background fade update before calling the handler's UpdateBackground method.
inline void UICustom::UpdateBackground(void) {
    UIWidget::UpdateBackground();
    handler->UpdateBackground();
}

// Unused: would pass a primary press in window coordinates to the control. No pointer presses are queued.
inline void UICustom::PressPrimary(int x, int y) {
    handler->PressPrimary(x, y);
}

// Unused: would send the release position to the control that took the primary press before
// the window lets go of that control. The game queues no pointer releases.
inline void UICustom::ReleasePrimary(int x, int y) {
    handler->ReleasePrimary(x, y);
}

// Unused: would pass a secondary press in window coordinates to the control. No pointer presses are queued.
inline void UICustom::PressSecondary(int x, int y) {
    handler->PressSecondary(x, y);
}

// Unused: would send the release position to the control that took the secondary press.
// The game queues no pointer releases.
inline void UICustom::ReleaseSecondary(int x, int y) {
    handler->ReleaseSecondary(x, y);
}

// Asks the control for cursor art. The inherited null result and null default leave no cursor to draw.
inline gArtSet* UICustom::CursorImage(void) {
    return handler->CursorImage();
}

// Relays a changed watch key and value to the handler. Only the unused sound options screen registers watches.
inline void UICustom::PropertyChanged(int key, void* value) {
    handler->Changed(key, value);
}

// Passes the window-relative pointer position to the control, including refreshes when a window becomes active.
inline void UICustom::PointerMove(int x, int y) {
    handler->PointerMove(x, y);
}

// Sets the widget's hovered flag and then calls the empty OnHover hook.
inline void UICustom::Hover(void) {
    UIWidget::Hover();
    handler->OnHover();
}

// Clears the widget's hovered flag and then calls the empty OnUnhover hook.
inline void UICustom::Unhover(void) {
    UIWidget::Unhover();
    handler->OnUnhover();
}

// Sets focus, marks the widget dirty if shown and then calls the empty OnFocus hook.
inline void UICustom::Focus(void) {
    UIWidget::Focus();
    handler->OnFocus();
}

// Clears focus, marks the widget dirty if shown and then calls the empty OnBlur hook.
inline void UICustom::Blur(void) {
    UIWidget::Blur();
    handler->OnBlur();
}
// Returns 1 for any nonzero handler key result. The base fallback always returns zero.
inline int UICustom::HandleKey(int key) {
    if (handler->Key(key) != 0) return 1;
    return UIWidget::HandleKey(key);
}

// Asks whether the control accepts widget focus. The shipped handlers inherit the negative answer.
inline int UICustom::CanFocus(void) {
    return handler->CanFocus();
}

// Unused canvas callback that passes the generic drawing context to the handler as a gxCanvas.
inline void UICustom::DrawCanvas(void* context) {
    handler->DrawCanvas((gxCanvas*)context);
}

// Draws the control in the current animation context. A separate fade needs a style callback and alpha below 0.9.
inline void UICustom::Draw(void) {
    handler->Draw();
}

// Unused widget slot that forwards to the control's empty Unk2C hook.
inline void UICustom::Slot30(void) {
    handler->Unk2C();
}

// Moves the widget bounds first, then copies the new x and y into the custom handler.
inline void UICustom::MoveTo(int x, int y) {
    UIWidget::MoveTo(x, y);
    handler->x = x;
    handler->y = y;
}

// Select the starting answer when the box opens. The menu asking the question chooses Yes or No.
inline void UIYesNoHandler::Enter(void) {
    UISetMenuIndex(defaultYes == 0);
}

// Left selects Yes and Right selects No. Either restarts the highlight pulse. Up and Down leave
// the answer unchanged. The box handles all four directions and passes other keys on to the window.
inline int UIYesNoHandler::Key(int key) {
    switch (key) {
    case kKeyLeft:
        UISetMenuIndex(0);
        UpdateUIPulse(0);
        break;
    case kKeyRight:
        UISetMenuIndex(1);
        UpdateUIPulse(0);
        break;
    case kKeyUp:
    case kKeyDown:
        break;
    default:
        return 0;
    }
    return 1;
}

int gUIBegun;
s32 (*gUIDialogPoll)(s32 *);
float gUIFrameTime;
int gUILastFrameTime;
int gUIStartMemory;
gArtSet* gBlinkerLeftArt;
gArtSet* gBlinkerRightArt;
StringList* gGenericList;
StringList* gGenericMenuList;
UITable* gGenericUITable;
CycleList* gGenericButtonList;
NameList* gGenericTabList;
int gUIWidgetAnimIndex;
int lbl_8055EF3C;  // written, never read
int gUIMode;
const char* gLastMappedLayoutName;
int gUIDefaultCheckValue;
int gUIDefaultIntValue;
float gUIDefaultFloatValue;
int gUIDefaultTabValue;
int gUICustomHandlerIndex;
int gUISoundVoiceIndex;
