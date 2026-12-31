#ifndef GAME_UIWIDGET_H
#define GAME_UIWIDGET_H

#include "game/image.h"
#include "game/optionvalue.h"
#include "game/menuwidget.h"
#include "game/ptrint.h"

// The game's mangled names use unsigned int (Ui). The u32 in types.h is unsigned long (Ul).

// The menu widget framework shared by uiapi.cpp and widgets.cpp.
// The allocation tags noted below are the game's; the slot names follow the
// calls in widgets.cpp. Every widget vtable in the two units derives from UIWidget. The default slots are in-class
// inlines; slots 1C/20/24/64/7C/80, the constructors and the destructor are ordinary functions of widgets.cpp.

struct UIWidgetProperty {
    // Watched bytes. When they change, Update refreshes the saved copy and passes this pointer to PropertyChanged.
    void* value;   // 0x0
    // The widget receives this identifier with the live address after a watched value changes.
    int key;       // 0x4
    // Sets the size of the saved copy and the number of bytes compared and refreshed on each change.
    int bytes;     // 0x8
    // Saved copy of the watched bytes (AddNotify allocates it); Update compares and refreshes it, ~UIWidget frees it.
    void* buffer;  // 0xC
};

class Window;
// Base for window controls. Window registers each widget and its group,
// while the widget tracks bounds, focus, visibility and fades.
class UIWidget {
public:
    UIWidget(int l, int t, int r, int b, int k);
    UIWidget(struct UIDesc* desc);
    virtual ~UIWidget(void);
    // Does no widget setup on open. The window can still mark the widget's animation for a fade.
    virtual void Open(void) {}             // 0x0C
    // Leaves the widget's resources intact when the window closes its widgets in reverse order.
    virtual void Close(void) {}             // 0x10
    // Leaves the assigned window and group unchanged after the widget joins the window.
    virtual void OnAddedToWindow(void) {}             // 0x14
    // Unused focus id. No shipped widget passes CanFocus here, and -1 would miss the sole request for zero.
    virtual int FocusId(void) { return -1; }  // 0x18
    virtual void MoveTo(int x, int y);       // 0x1C: move to (x, y)
    virtual void MoveBy(int x, int y);     // 0x20: move by (dx, dy)
    virtual void DrawCanvas(void*);       // 0x24
    // Draws nothing for widgets such as UIHotKey. The window still handles any fade around the call.
    virtual void Draw(void) {}             // 0x28
    // Does no preparation in the visible-widget pass before the window draw callback.
    virtual void PreDraw(void) {}             // 0x2C
    // Unused widget slot. Returns without changing the widget or notifying its window.
    virtual void Slot30(void) {}             // 0x30
    // Sets focused even when hidden. Marks the widget dirty only when shown.
    virtual void Focus(void) {              // 0x34
        focused = 1;
        if (shown != 0) {
            dirty = 1;
        }
    }
    // Clears focused even when hidden. Marks the widget dirty only when shown.
    virtual void Blur(void) {              // 0x38
        focused = 0;
        if (shown != 0) {
            dirty = 1;
        }
    }
    // Ignores the primary press after the window picks a widget. The event queue never supplies that press.
    virtual void PressPrimary(int a, int b) {}     // 0x3C
    // Would leave the widget unchanged on primary release. The queue never supplies a release event.
    virtual void ReleasePrimary(int a, int b) {}     // 0x40
    // Takes no action at the secondary press position. The queue never supplies event 2.
    virtual void PressSecondary(int x, int y) {}     // 0x44
    // Ignores secondary release coordinates. No queued event reaches this hook to end a press.
    virtual void ReleaseSecondary(int x, int y) {}     // 0x48
    // Ignores the local pointer position on window open or restoration. The screen pointer stays at (0, 0).
    virtual void PointerMove(int x, int y) {}     // 0x4C
    // Unused scroll-up hook. Would ignore the pointer coordinates without changing the scroll position.
    virtual void ScrollUp(int x, int y) {}     // 0x50
    // Ignores downward scrolling at the supplied point. No event 7 reaches the hovered widget.
    virtual void ScrollDown(int x, int y) {}     // 0x54
    // Sets the hover flag, before any custom control callback. Opening a window can hover a widget at (0, 0).
    virtual void Hover(void) { hovered = 1; }  // 0x58
    // Clears the old target's hover flag if a window refresh changes the target at the fixed pointer position.
    virtual void Unhover(void) { hovered = 0; }  // 0x5C
    // Returns no cursor art. The default cursor also stays null, so the window has no cursor to draw.
    virtual gArtSet* CursorImage(void) { return 0; }   // 0x60
    virtual int HandleKey(int);              // 0x64
    // Declines focus, so the window skips this widget when looking for a focus target.
    virtual int CanFocus(void) { return 0; }   // 0x68
    // Unused key query. Claims no key, regardless of its code.
    virtual int WantsKey(int key) { return 0; }  // 0x6C
    // Tests the widget bounds directly, including left and top but excluding right and bottom.
    virtual int HitTest(int x, int y) {       // 0x70: hit test
        return x >= left && x < right && y >= top && y < bottom;
    }
    // Marks a shown widget dirty for any property change, ignoring the key and value.
    virtual void PropertyChanged(int key, void* value) {  // 0x74: property changed
        if (shown != 0) {
            dirty = 1;
        }
    }
    // Computes the horizontal span from the two edges without adding a pixel or clamping reversed bounds.
    virtual int Width(void) { return right - left; }  // 0x78: width
    virtual void Update(void);               // 0x7C: per-frame update
    virtual void UpdateBackground(void);               // 0x80

    int Left(void) const { return left; }
    int Top(void) const { return top; }
    // Subtracts the top edge from the bottom edge for label and image drawing, with no inclusive endpoint.
    int Height(void) const { return bottom - top; }

    void InitializeFragment(int newLeft, int newTop, int newRight, int newBottom, int newKind);
    void UpdateFadeAnimation(void);
    void SetSize(int width, int height);
    void FadeIn(float duration);
    void FadeOut(float duration);
    int AddNotify(int key, void* value, int bytes);
    void FocusNext(void);
    void ClearWindowFocus(void);
    void FocusPrev(void);
    int left, top, right, bottom, kind;           // 0x04: bounds in layout pixels; kind is the constructor's last argument
    unsigned char hovered, focused, shown, enabled;           // 0x18: pointer over it, has keyboard focus, drawn, accepts input
    float fade_out_remaining, fade_in_remaining, fade_out_rate, fade_in_rate;       // 0x1C: fade timers run 1 to 0; -1 means no fade is running
    // The Window holding it: Window::AddWidget sets it, 0 before. Focus moves go through it.
    Window* window;                               // 0x2C
    UIWidgetProperty properties[32];              // 0x30: values watched for change (AddNotify)
    // Number of watched properties. AddNotify stores a watch in the next slot and returns its index by post-increment.
    int propertyCount;                            // 0x230
    unsigned char dirty, pad235[3];                          // 0x234: needs redrawing
    unsigned int group;                                    // 0x238: the window group mask this widget belongs to
    int animIndex;                                // 0x23C: which of the window's animation contexts it is drawn in
    void* animIndexPtr;                           // 0x240: when set, points at the number to use instead
};

// A widget that drags its window by its stored offset.
class UIDragArea : public UIWidget {
public:
    virtual void PressPrimary(int x, int y);
    // Unused drag-area release. Clears dragging without applying a final pointer move.
    virtual void ReleasePrimary(int a, int b) { dragging = 0; }
    virtual void PointerMove(int x, int y);
    // The unused drag area would subtract the press X from the pointer X and add the difference to the window X.
    int offsetX, offsetY;        // 0x244
    // A press would allow pointer motion to move the window until release. The pointer queue stays empty.
    unsigned char dragging;      // 0x24C
};

// Text label base of the "choice"/caption widgets (abstract): draws Text() with
// Frame()'s frame. Widgets call the native UILabel methods.
class UILabel : public UIWidget {
public:
    UILabel(int x, int y, int width, int style_id, int dx, int dy);
    // Leaves label text and style cleanup to derived widgets. UIWidget frees the property buffers.
    virtual ~UILabel(void) {}
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual int Frame(void);                 // frame
    virtual const char* Text(void) = 0;     // text
    void FitToText(void);
    int textX, textY, background_depth, textStyle;   // 0x244: text x/y offsets, background depth, style ID
};

// uiapi's key binding widget: calls its mapped action when the key is pressed.
// No declared destructor (implicit); HandleKey is an inline of uiapi.cpp.
class UIHotKey : public UIWidget {
public:
    virtual int HandleKey(int pressed);
    // Mapping and input both use the low 16 bits. A match consumes the key even if the callback rejects the result.
    unsigned short key;            // 0x244
    // Optional callback on a key match. Returning zero prevents the window from taking the mapped result.
    void* action;       // 0x248
    // A matching key passes this code to the action. A missing action or a nonzero return sets it as the window result.
    void* result;       // 0x24C
    // Stores the hot key, the window result it posts (an int passed as p) and the optional callback a.
    UIHotKey(void* p, unsigned short k, void* a) : UIWidget(0, 0, 0, 0, 0) {
        result = p;
        action = a;
        key = k;
    }
};

// Abstract base of the image drawers, all in-class inlines.
// The two draws are overloads of one name with the 6-argument one declared first, which decides their slots
// (6-argument 0x0C, 4-argument 0x10).
class UIImage {
public:
    virtual inline ~UIImage(void);

    // Drops the supplied width and height and forwards position, kind and the frame as unsigned to the shorter draw.
    virtual void Draw(int x, int y, int a, int b, int c, int frame) { Draw(x, y, a, frame); }
    // Empty four-argument draw. The unused stamp and canvas images inherit it because DrawFrame is a separate slot.
    virtual void Draw(int x, int y, int a, unsigned int frame) {}
    virtual void Rect(int x, int y, int* left, int* top, int* right, int* bottom) = 0;

    // Tests the point against Rect, including the left and top edges and excluding the right and bottom.
    virtual int Hit(int x, int y, int testX, int testY) {                      // tests Rect
        int left, top, right, bottom;
        Rect(x, y, &left, &top, &right, &bottom);
        return testX >= left && testX < right && testY >= top && testY < bottom;
    }
    // Unused one-frame default. Every concrete image drawer supplies its own frame count.
    virtual int Frames(void) { return 1; }
};

struct Background;
struct MenuHitTableNew;
class NameList;
struct RollingRow;
class UIContext;
struct GTextFont;

// widgets.cpp's image drawers. uiapi's make_image builds ImgImage and ArtImage. The names follow their allocation tags:
// "gTextImage", "aimg" for .art files and "iimg" for .img files. The declaration order matters.
class gTextImage : public UIImage {
public:
    gTextImage(const char* path, const char* label);
    virtual ~gTextImage(void);
    virtual void Draw(int x, int y, int, unsigned int);
    virtual void Rect(int first, int second, int* left, int* top, int* right, int* bottom);
    // Unused text image hook. Neither prints the string nor releases its font.
    virtual void Extra(void) {}
    // Unused one-frame reply for a text image. Neither button that counts frames takes this image as its child.
    virtual int Frames(void) { return 1; }

    // Style font. Unused: only mapped text containing .gtx builds this image, and none does. Rect adds its height to x.
    GTextFont* resource;  // 0x4
    // No known mapping supplies this label. A value containing .gtx would provide text to print and measure.
    const char* text;     // 0x8
};

// UI image backed by an art set. Without art its rectangle is 10 by 10.
// With art, the bottom is x plus the first picture's height.
class ArtImage : public UIImage {
public:
    ArtImage(const char* path);  // "aimg"
    virtual ~ArtImage(void);
    virtual void Draw(int x, int y, int unused, unsigned int p_frame);
    virtual void Rect(int first, int second, int* left, int* top, int* right, int* bottom);
    // Unused art image hook. Leaves the stored art handle untouched.
    virtual void Extra(void) {}
    // Unused art image count. Returns one without looking up the number of pictures in the art.
    virtual int Frames(void) { return 1; }

    // Unused: make_image builds ArtImage only for kinds 15 and 27, which no US layout has. The .art set (gArtGet).
    gArtSet* image;  // 0x4
};

// A menu image drawn at the supplied dimensions or at its own size.
class ImgImage : public UIImage {
public:
    ImgImage(const char* path, int w, int h);  // "iimg"
    virtual ~ImgImage(void);
    virtual void Draw(int x, int y, int unused, unsigned int p_frame);
    virtual void Rect(int first, int second, int* left, int* top, int* right, int* bottom);
    virtual int Hit(int x, int y, int testX, int testY);
    virtual int Frames(void);
    virtual int PictureCount(void);

    // Image acquired from the path and released on destruction. Drawing wraps the integer frame by the picture count.
    gArtSet* handle;  // 0x4
    // Draw width. Both requested dimensions must be positive to override the image size. Bounds use its integer value.
    float width;     // 0x8
    // Draw height. A nonpositive width or height selects the image's own height. Bounds add it to the top.
    float height;    // 0xC
};

// Owns the child image used for drawing and hit testing. MoveBy, Draw and HitTest are inline
// near the end of widgets.cpp.
class UIImageButton : public UIWidget {
public:
    UIImageButton(int x, int y, int kind, int dx, int dy, UIImage* child);
    virtual ~UIImageButton(void);                // deletes the child
    virtual void MoveTo(int x, int y);
    virtual int HitTest(int x, int y);
    virtual void Draw(void);
    virtual void MoveBy(int dx, int dy);
    virtual void Refresh(void);
    virtual int Frame(void);                    // the draw state
    // Owned image for draw and hit tests. IButton and MenuBtn map state 3 to 1 for 3 frames; disabled MenuBtn uses 4.
    UIImage* child;          // 0x244
    // Image origin (moved with the button, also used for hit tests) and kind, passed to the child image when drawing.
    int posX, posY, kind;        // 0x248
};

// An image button that can call the menu handler on release or while held.
class IButton : public UIImageButton {  // allocation tag "IButton"
public:
    IButton(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*), unsigned char a,
            unsigned char b);
    // Leaves deletion of the button's child image to the UIImageButton destructor.
    virtual ~IButton(void) {}
    virtual void PressPrimary(int, int);
    virtual void ReleasePrimary(int, int);
    virtual int Frame(void);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void Update(void);
    // Stays clear. The empty cursor queue prevents a primary press, so the held action never fires.
    unsigned char active, unknown255, flag256, activate_while_held;  // 0x254
    // Optional check on context. Where activation is allowed, a zero return blocks setting the window result.
    int (*callback)(void*);      // 0x258
    // Argument to the button callback. With no callback or a true result, the same value can become the window result.
    void* context;               // 0x25C
};

// A menu button that takes focus on press. A release over it or Enter while focused
// can call its handler.
class MenuBtn : public IButton {  // allocation tag "MenuBtn"
public:
    MenuBtn(void* context, int x, int y, int dx, int dy, UIImage* child,
            int (*callback)(void*));
    virtual void OnAddedToWindow(void);
    virtual void PressPrimary(int, int);
    virtual void ReleasePrimary(int, int);
    virtual int HandleKey(int key);
    virtual int WantsKey(int key);
    virtual int Frame(void);
    // Menu ID from x + 1000 * y. HandleKey checks it against focus. No pointer press reaches PressPrimary.
    int token;                   // 0x260
    // Points to the window's menu cursor. A primary press selects this button by writing its token through the pointer.
    int* focus;                  // 0x264
};

// The first UILabel subclass; declared after the image prefixes so its vtable comes out before theirs.
class CheckBox : public UILabel {  // allocation tag "CheckBox"
public:
    CheckBox(int x, int y, const char* text, bool* flag,
             int style_id);
    // Unused checkbox press. Would invert the caller's flag once, regardless of the press coordinates.
    virtual void PressPrimary(int a, int b) { *flag = !*flag; }
    // Sets hovered for bit 1 of the check box frame. Marks the widget dirty only when shown.
    virtual void Hover(void) {
        if (shown) dirty = 1;
        hovered = 1;
    }
    // Clears hovered without touching the checked flag. Only a shown check box is marked dirty.
    virtual void Unhover(void) {
        if (shown) dirty = 1;
        hovered = 0;
    }
    virtual int HandleKey(int key);
    virtual const char* Text(void) { return text; }
    // Returns a frame with bit 0 set for a nonzero flag and bit 1 set while hovered.
    virtual int Frame(void) {
        int mode = 0;
        if (hovered) mode = 2;
        return (flag[0] != 0) | mode;
    }
    // The unused checkbox would watch this boolean and combine it with hover for its frame. No press reaches it.
    bool* flag;                  // 0x254
    // No US layout builds this checkbox. It would copy the widget descriptor's name here and size its label to fit.
    char text[0x100];            // 0x258
};

class UITable;

// Animated arrow/step button (abstract: Step is the press action).
// Its in-class-declared PressPrimary/40/58/5C/70 are inline, defined in widgets.cpp.
class UIArrowButton : public UIWidget {
public:
    UIArrowButton(int x, int y, gArtSet* handle);
    // Unused arrow button destructor. Leaves the supplied art handle alone.
    virtual ~UIArrowButton(void) {}
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int, int);
    virtual void ReleasePrimary(int, int);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual int HitTest(int x, int y);
    virtual void Update(void);
    virtual void Step(void) = 0;               // the press action
    // No US layout builds a range, spin or scroll arrow. A press would start repeating Step while hovered.
    unsigned char active, pad245[3];             // 0x244
    // elapsed counts down while pressed and hovered. A negative value triggers Step and the repeat period shortens.
    float elapsed, period;                       // 0x248
    // Arrow art. HitTest always uses picture 0. Draw maps pressed hover to 1 for three pictures, then wraps by count.
    gArtSet* handle;                                // 0x250
};

// Float range arrow that moves the watched value by a step, snaps it to a step multiple and clamps it.
class ArrowBtn : public UIArrowButton {  // allocation tag "ArrowBtn"
public:
    ArrowBtn(int x, int y, float* watched, int option, int mode, gArtSet* handle, float low,
             float high);
    virtual void Step(void);
    // Points to the float stepped by mode. Step snaps it to a multiple of the step size and clamps to low through high.
    float* watched;              // 0x254
    // Unused: no US layout has a float range (kind 18). low, high: Step's clamp; step = (high - low) / (option - 1).
    float low, high;             // 0x258
    // Unused float arrows request one interval left or right, then round to a step and clamp to the range.
    int option, mode;            // 0x260
};

// Integer range arrow. Wraps only when high minus low is two, otherwise clamps between low and high minus one.
class IntArrowBtn : public UIArrowButton {  // allocation tag "IntArrowBtn"
public:
    IntArrowBtn(int x, int y, int* watched, int low, int high, int step,
                gArtSet* handle);
    virtual void Step(void);
    // Points to the integer stepped in the range low through high minus one. Only a two-value range wraps.
    int* watched;                // 0x254
    // Lower bound for the unused arrow step. It wraps only for a two-value range and otherwise clamps.
    int low, high, step;         // 0x258
};

// ListBox, ScrollBtn and ScrollBar share this row count, page size and first visible row.
struct ListViewport {
    // start is the first visible row. SetListViewport keeps it at least zero even when page exceeds total.
    // page is the number of whole rows that fit. End() is one past the last row of the page.
    // ListBox copies list->used into total. SetListViewport caps start at total - page, then floors it at zero.
    int total, page, start;

    int Total() const { return total; }
    // Returns the first row past the page without clamping it to total. The unused list drag subtracts one.
    int End() const { return start + page; }
};

// List viewport arrow. Step moves the start by one within the list and page limits.
class ScrollBtn : public UIArrowButton {  // allocation tag "ScrollBtn"
public:
    ScrollBtn(int x, int y, ListViewport* state, int direction,
              gArtSet* handle);
    virtual void Step(void);
    // Unused scroll button. Direction 1 steps forward, otherwise back. The viewport clamps the starting row.
    int direction;               // 0x254
    // Viewport for the unused pointer arrow. Step would move one row forward for direction 1 or back otherwise.
    ListViewport* state;  // 0x258
};

// Image button whose frame is the watched integer, or zero without one.
class gText
    : public UIImageButton {  // allocation tags "gText"/"imgstamproll"
public:
    gText(int x, int y, int kind, UIImage* value, void* watched);
    virtual ~gText(void);                        // empty
    virtual int Frame(void);
#ifdef __MWERKS__
    // Slot 0x8C is pure in the game's table (it holds 0), yet uiapi creates gText objects with plain new. So uiapi.cpp
    // defines GTEXT_SLOT8C_PURE empty before this header. The slot's meaning is unknown.
#ifndef GTEXT_SLOT8C_PURE
#define GTEXT_SLOT8C_PURE = 0
#endif
    virtual void Slot8C(void) GTEXT_SLOT8C_PURE;  // 0x8C
#else
    // PORT: a pure slot would make the class abstract and clang compiles its deleting destructor to a trap. Plain and
    // empty on the host (never called).
    virtual void Slot8C(void) {}
#endif
    // Optional frame source watched as four bytes. The styled text path passes null, so its frame stays zero.
    int* watched;                // 0x254
};

// ArtWidget::mode: how the widget draws (ArtWidget::Draw). Mode 6 draws as kArtImage does and stays a number.
enum ArtMode {
    kArtStripsY = 0,     // solid strips scrolling in y
    kArtStripsX = 1,     // solid strips scrolling in x
    kArtTextX = 2,       // text scrolling in x
    kArtImage = 3,       // static art
    kArtMarquee = 4,     // marquee text
    kArtTextY = 5,       // text scrolling in y
    kArtFill = 7,        // a filled rectangle
    kArtPulse = 8,       // icons pulsing in size
    kArtBar = 9          // a bar with end caps
};
// Window widget whose mode selects art, bars, strips, text or a fill.
// Its image and font share storage.
class ArtWidget : public UIWidget {  // allocation tag "ArtWidget"
public:
    ArtWidget(struct UIDesc* desc, const char* text, void* value);
    virtual ~ArtWidget(void);
    // Unused canvas hook. The art widget draws through its separate Draw method.
    virtual void DrawCanvas(void* context) {}
    virtual void Draw(void);
    virtual void Update(void);
    void Initialize(int initMode, const char* initText, int initIndex, void* value, int initColor, bool initNativeSize);
    // Selects drawing and cleanup. Image modes reload on a case-insensitive change in the first 31 name characters.
    int mode;                    // 0x244
    union {                      // 0x248
        gArtSet* image;  // The union holds art for kArtImage, mode 6, kArtPulse and kArtBar.
        GTextFont* font;  // The union holds a font for kArtTextX, kArtMarquee and kArtTextY.
    };
    // Optional frame pointer for pulse and image drawing. Without it both branches use the fixed image index.
    int* watched;                // 0x24C
    // Fallback frame for pulse and image modes, scrolling speed for strips and text.
    int index;                   // 0x250
    // Color from param1 for scrolling strips and solid fills. No US art widget uses a moving text mode.
    unsigned int color;          // 0x254
    // Text to scroll or an art name. Image changes compare only the first 31 characters, ignoring case.
    const char* text;            // 0x258
    // Image, pulse and bar modes reload art only when the first 31 name characters differ ignoring case.
    char cached[32];             // 0x25C
    // Starts at 1. With a font, use the smaller text fit ratio. Marquee swaps the width and height constraints.
    float scale;                 // 0x27C
    // All US art widgets leave this clear, so image modes 3 and 6 stretch the selected frame to the widget bounds.
    bool nativeSize;             // 0x280
};

// Unused window widget (no shipped layout has widget kind 34): creates a named background on Open, updates and
// draws it in Draw and frees it on Close.
class BackWidget : public UIWidget {  // allocation tag "BackWidget"
public:
    BackWidget(const char* textureName, unsigned char a, unsigned char b, int option, float amount);
    virtual ~BackWidget(void);                   // empty: no vptr store
    virtual void Open(void);
    virtual void Close(void);
    // Leaves the canvas untouched. No shipped layout requests this background widget.
    virtual void DrawCanvas(void* context) {}
    virtual void Draw(void);
    // Unused: background created on Open. Draw updates it before drawing the layer and Close frees it.
    Background* active;          // 0x244
    // The unused background widget would borrow the layout name and open that texture when the window opens.
    const char* textureName;     // 0x248
    // Unused background amount. Open would overwrite it with 30 and pass a separate literal 30 to the texture creator.
    float amount;                // 0x24C
    // Unused even within the dormant background widget. Open stores 1 here and passes a literal 1.
    unsigned char flag250, flag251;  // 0x250
    // Open overwrites the constructor value with 1 and passes a literal 1 to the background call. Nothing reads this
    // field.
    int option;                  // 0x254
};

// A menu button that writes its value on press and shows whether that value is selected.
class RadioButton
    : public UIImageButton {  // allocation tags "RadioButton"/"BRadioButton"
public:
    RadioButton(int x, int y, int value, void* watched, UIImage* child);
    virtual void Open(void);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void PressPrimary(int, int);
    virtual int HandleKey(int key);
    virtual int Frame(void);
    // No US layout builds a radio button. A matching value would set frame flag 1.
    int* watched;                // 0x254
    // Unused radio choice. A press would store it through watched and equality would add flag 1 to the frame.
    int value;                   // 0x258
};

// A menu tab that takes focus on open when the watched value matches its own.
class TabButton
    : public UIImageButton {  // allocation tags "TabButton"/"BTabButton"
public:
    TabButton(int x, int y, int value, void* watched, UIImage* child);
    virtual void Open(void);
    virtual void Draw(void);
    virtual void Focus(void);
    virtual void PressPrimary(int, int);
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void PropertyChanged(int mode, void*);
    virtual int Frame(void);
    // Points to the selected tab value. Press writes this tab's value. A match shows its group and takes focus on open.
    int* watched;                // 0x254
    // Unused: no US layout has a tab button (kinds 16, 27). Its tab value: a press writes it, a match shows its group.
    int value;                   // 0x258
};

// Window label that refits changed text and reads its frame from an optional integer, or zero.
class StaticText : public UILabel {  // allocation tag "StaticText"
public:
    StaticText(int x, int y, const char* label, int style_id, int* value, int width);
    // Leaves the supplied label and watched integer alone when a static text widget is destroyed.
    virtual ~StaticText(void) {}
    virtual void Update(void);
    virtual int Frame(void);
    // Returns the original label pointer. The separate text buffer holds the last copy used to detect changes.
    virtual const char* Text(void) { return label; }
    // Drawing reads the live string. A change from the saved copy refits the widget and marks it for redraw.
    const char* label;           // 0x254
    // unknown258, unknown25C, unknown260: never read or written by name; meaning unknown (three words).
    unsigned int unknown258, unknown25C, unknown260;
    // The label draws with the current integer as its style frame, or frame zero when there is no binding.
    int* value;                  // 0x264
    // Copy of the last label. A case-sensitive change refits the text and marks the widget dirty.
    char text[0x100];            // 0x268
};

// StaticText whose descriptor constructor allocates a style and, for nonzero rotation,
// a pose that Draw combines with the current UI context.
class CustomText : public StaticText {  // allocation tag "CustomText"
public:
    CustomText(int x, int y, const char* label, int* value, int width);  // stripped
    CustomText(struct UIDesc* desc, const char* label, int* value);
    virtual ~CustomText(void);
    virtual void Draw(void);
    // Reports zero width for text fitting and drawing. A window fade style also receives zero when alpha is below 0.9.
    virtual int Width(void) { return 0; }
    // The label uses the style allocated from its descriptor and releases that same style on destruction.
    int resource;                // 0x368
    // The unused copy of the top flag bit is zero in all US styled text records. The style gets the full flags.
    unsigned char mode;          // 0x36C
    unsigned char pad36D[3];
    // Optional rotation context. Draw combines it with the top UI context for the label and then pops the result.
    UIContext* pose;             // 0x370
};

// Concrete widgets defined in widgets.cpp and built by uiapi's factory. Names are the allocation tags
// passed to operator new. Declared in reverse order (vtables come out reversed).
class Column : public UIWidget {  // allocation tag "Column"
public:
    Column(UIDesc* desc, UITable* provider, int column);
    virtual ~Column(void);
    virtual void Draw(void);
    void InitWidget(int width, int height, UITable* table, int columnIndex, const char* font, int flags, int value,
                    int unused, int first, int second, int lineHeight, int third);
    // Label style. Half the difference between its text height and 23 offsets the 25 by 25 icon vertically.
    int style_id;                    // 0x244
    unsigned char gap248[8];     // 0x248
    // Vertical step per row. InitWidget stores the descriptor scale converted to int. Draw adds it to y after each row.
    int rowHeight;               // 0x250
    // Table supplying this column's rows. The page starts at page times visible and stops at used if shorter.
    UITable* list;               // 0x254
    // Always null: InitWidget clears it and nothing loads one, so rows flagged above 2 draw no icon.
    gArtSet* image;                 // 0x258
    // The multiplayer track menu reads column 0 for stat names and column 1 for their values on the current page.
    int column, iconOffset;      // 0x25C
};

// No construction site found in game code. DrawCanvas selects the supplied canvas and fills with the color,
// passing rectW and rectH as x1 and y1.
class ColorRect : public UIWidget {  // no constructor in widgets.cpp
public:
    virtual void DrawCanvas(void* context);
    // The unused rectangle widget would pass both corners directly. rectW and rectH are the far coordinates.
    int rectX, rectY, rectW, rectH;              // 0x244
    // The unused rectangle widget would pass this fill color to the routine selected by the canvas format.
    int color;                                   // 0x254
};

struct Font;
// UI widget that draws a formatted label. Updates can widen it and preserve the old width for shorter text.
class RichCaption : public UIWidget {  // no constructor in widgets.cpp
public:
    inline virtual ~RichCaption(void);           // defined in widgets.cpp
    virtual void DrawCanvas(void* context);
    inline virtual void Update(void);            // defined in widgets.cpp
    // Unused RichCaption source string for formatted drawing and measuring changed text. No instance is built.
    const char* label;                           // 0x244
    // An unused caption would copy a changed label and grow to fit it without shrinking the previous width.
    char text[256];                              // 0x248
    // Unused font pointer. No RichCaption is created. Its methods would draw and measure text and delete this font.
    Font* renderer;                              // 0x348
};

// UI label that watches a float and formats it with scale and bias when the value changes.
class Numeric : public UILabel {  // allocation tag "Numeric"
public:
    Numeric(int x, int y, float* value, float scale, const char* format, float bias,
            int style_id);
    virtual void PropertyChanged(int, void*);
    virtual const char* Text(void) { return text; }
    void UpdateText(void);
    // The unused float readout would multiply by 100 before adding a zero bias.
    float scale, bias;           // 0x254
    // The readout would watch four bytes here and format the current float on each change. No US menu builds it.
    float* value;                // 0x25C
    // The unused float readout would take its print format from the layout name and localize the decimal point.
    const char* format;          // 0x260
    // Unused float readout. Would format value times scale plus bias, then replace periods with the separator.
    char text[0x50];             // 0x264
};

// A menu label that displays an OptionValue and steps it with the left and right keys.
class SpinCtl : public UILabel {  // allocation tag "SpinCtl"
public:
    SpinCtl(int x, int y, OptionValue* target, int style_id, int left, int right,
            int lineY);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int, void*);
    virtual int Frame(void);
    virtual const char* Text(void) { return text; }
    void UpdateText(void);
    // The unused spin control would format its option here and resize to the new text on each change.
    char text[80];               // 0x254
    // Option formatted for the label. Right and Left mute the key sound for a fraction change within FLT_EPSILON.
    OptionValue* target;  // 0x2A4
    // Points to the window's current menu ID. Only a match with token selects the frame and allows key handling.
    int* focus;                  // 0x2A8
    // No US layout builds a spin control. This menu ID would gate keys and select the arrow frames.
    int token, arrowLeftX, arrowRightX, lineY;  // 0x2AC
};

// OptionValue label. With focus, Enter toggles the arrows. Left and right adjust the value
// only while the arrows are shown.
class SpinText : public UILabel {  // allocation tag "SpinText"
public:
    SpinText(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY, const char* label,
             int alignment);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int, void*);
    virtual int Frame(void);
    virtual const char* Text(void) { return text; }
    void UpdateText(void);
    // The unused spin widget would format the current value here and keep the fixed label separately.
    char text[80];               // 0x254
    // Formats the text. With arrows shown, Right and Left step this option. Otherwise they can move the menu cursor.
    OptionValue* target;  // 0x2A4
    // The window's menu ID selects the label and any visible arrows. Keys require a pointer and a match with token.
    int* focus;                  // 0x2A8
    // No US layout builds spin text. This menu ID would gate keys and highlight the focused label.
    int token, arrowLeftX, arrowRightX, lineY;  // 0x2AC
    // Alignment 1 would put the label at the left arrow X and three pixels above the line. No spin control is built.
    int labelLeft, labelRight, label_style_id;  // 0x2BC
    // No US layout builds spin text. Its optional label would sit at lineY - 3, left for side 0 or right for 1.
    const char* label;           // 0x2C8
    // Label placement. Alignment 1 selects the left position (0). Other values select the right (1).
    int side;                    // 0x2CC
    // Enter toggles editing and Escape ends it. While editing, Right calls Inc and Left calls Dec on the target.
    bool showArrows;             // 0x2D0
};

// Spin control arrow that calls Inc on its OptionValue for a positive direction and Dec otherwise.
class SpinArrow : public UIArrowButton {  // allocation tag "SpinArrow"
public:
    SpinArrow(int x, int y, gArtSet* handle, int direction,
              OptionValue* target);
    virtual void Step(void);
    // Unused spin control. Step would increment this target for positive direction and decrement it otherwise.
    OptionValue* target;        // 0x254
    // A positive step would advance the option and any other step would go back. US menus build no spin arrows.
    int direction;               // 0x258
};

// A menu slider for an OptionValue. Dragging more than 32 units past an edge
// restores the fraction saved on press.
class SpinSldr : public UIWidget {  // allocation tag "SpinSldr"
public:
    SpinSldr(int x, int y, int dx, int dy, OptionValue* provider);
    virtual ~SpinSldr(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    // No US layout builds a spin slider. This flag would track a primary drag until release.
    unsigned char active;        // 0x244
    // Option behind the slider. Draw reads its fraction. PressPrimary writes a clamped fraction or restores the saved
    // one.
    OptionValue* provider;  // 0x248
    // Unused spin slider. Would draw frame 0 of HGSlider.img eight units below the origin and release it on teardown.
    gArtSet* background;            // 0x24C
    // Unused: no spin slider is built (no spin control is built). HGTab.img: the marker; Draw shows frame 0.
    gArtSet* marker;                // 0x250
    // Marker width subtracted from the slider width for drawing. The matching pointer drag calculation is unused.
    int markerWidth;             // 0x254
    // Unused spin slider. The first press saves the fraction to restore beyond a 32-pixel margin around the slider.
    float savedFrac;             // 0x258
};

// UI label that watches an integer. Adds 0.5 to the scaled and biased value before converting to int for display.
class IntNumeric : public UILabel {  // allocation tag "IntNumeric"
public:
    IntNumeric(int x, int y, int* value, float scale, const char* format, float bias,
               int style_id);
    virtual void PropertyChanged(int, void*);
    virtual const char* Text(void) { return text; }
    void UpdateText(void);
    // The unused integer readout would convert to float and apply unit scale with zero bias.
    float scale, bias;           // 0x254
    // No US layout builds this readout. It would watch four bytes and reread the integer when they change.
    int* value;                  // 0x25C
    // The unused readout would add 0.5 and truncate before applying the descriptor's print format.
    const char* format;          // 0x260
    // Unused integer readout. Would add 0.5 to the scaled and biased value before truncation and formatting.
    char text[0x50];             // 0x264
};

// Window label showing a MenuWidget's current choice. Left and right step available choices
// when selected by the provider's key channel or by window focus.
class MutableMulti : public UILabel {  // allocation tag "MutableMulti"
public:
    MutableMulti(int x, int y, int dx, int dy, int text_style_id, MenuWidget* provider);
    // Leaves the choice provider and menu cursor intact when the widget is destroyed.
    virtual ~MutableMulti(void) {}
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int Frame(void);
    virtual const char* Text(void);
    // Supplies the current text and choices. With its own selection it can reject input from another channel.
    MenuWidget* provider;  // 0x254
    // Points to the menu cursor. A provider with its own selection uses IsSelectedForKeyChannel instead for keys.
    int* focus;                  // 0x258
    // Menu ID compared with focus unless the provider handles selection. In that case keys use its channel check.
    int token;                   // 0x25C
    // Times of allowed Prev and Next actions. Both animate the arrows. Only unavailable directions use the fade.
    float previousTime, nextTime;  // 0x260
    // Style offsets and alignment place arrows around the widget span. The measured choice width is discarded.
    int style_id;            // 0x268
};

// A menu label that displays the choice selected by an integer setting.
class Multi : public UILabel {  // allocation tag "Multi"
public:
    Multi(int x, int y, int* value, const char* list, int style_id, int first, int second, int arrow_y);
    virtual ~Multi(void);
    virtual void OnAddedToWindow(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int, int);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int, void*);
    virtual int Frame(void);
    virtual const char* Text(void) { return text; }
    void UpdateText(void);
    // Points to the choice index. Focused Left and Right wrap at the ends. An invalid index displays "???".
    int* value;                  // 0x254
    // Choices split from the packed, zero-ended list (constructor); Left and Right wrap at it, UpdateText checks it.
    int count;                   // 0x258
    // Unused arrows. Only unequal first and second X positions would draw the two images at their shared arrow_y.
    int first, second, arrow_y;    // 0x25C
    // An unused choice label would show three question marks for an invalid index and refit after either copy.
    char text[0x50];             // 0x268
    // Owned array of pointers into the supplied list of consecutive strings. The strings stay in the original buffer.
    const char** choices;        // 0x2B8
    // Window menu cursor. A matching token lets the control handle keys and gives its canvas a black background.
    int* focus;                  // 0x2BC
    // Unused in US menus. Multi would compare this ID with focus for keys and arrow frames.
    int token;                   // 0x2C0
};

// Multi widget that allocates a text style for the supplied font, alignment and colors and releases it on destruction.
class CustomMulti : public Multi {  // allocation tag "CustomMulti"
public:
    CustomMulti(int x, int y, int* value, const char* list, const char* first, int second, int third,
                int fourth);
    virtual ~CustomMulti(void);
    // A styled choice would own this style until destruction. No US styled label matches a choices entry.
    int resource;                // 0x2C4
};

class StringList;
// Scrollable window control backed by a string list and selection pointer.
// Shares the row count and list size with an optional viewport.
class ListBox : public UIWidget {  // allocation tag "ListBox"
public:
    ListBox(int x, int y, int width, int height, StringList* list, int* selected,
            ListViewport* view);
    // Unused list box destructor. Leaves the list, selection pointer and viewport with their providers.
    virtual ~ListBox(void) {}
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual void ScrollDown(int, int);
    virtual void PointerMove(int unusedX, int y);
    virtual void ScrollUp(int, int);
    virtual void ReleasePrimary(int, int);
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void Update(void);
    void ScrollToSelection(void);
    // Unused: no US layout has a list box (kind 23), and nothing makes a DropdownList. The rows' StringList.
    StringList* list;            // 0x244
    // Row picking starts at view->start when a view is present. ScrollUp and ScrollDown move only the viewport.
    ListViewport* view;  // 0x248
    // Only the unused dropdown reads this count. It pads the selected label to at least one character per eight pixels.
    int unknown24C, columns, rows, rowHeight;  // 0x24C
    // Points to the caller's row index. Mouse and key changes write the selection back through it.
    int* selected;               // 0x25C
    // Scroll request. -1 selects the first row after scrolling up, 1 the last after scrolling down. Zero stops it.
    int direction;               // 0x260
    // No US layout builds a list box. This timer would pace pointer scrolling in Update.
    float elapsed;               // 0x264
    // No US layout builds a list box. A primary press would start pointer selection until release.
    unsigned char active;        // 0x268
};

// ListBox that shows the selected label and draws the list below it only when active.
class DropdownList : public ListBox {  // no constructor in widgets.cpp
public:
    DropdownList(int x, int y, int w, int h, StringList* list, int* selected);  // stripped
    virtual void DrawCanvas(void* context);
    virtual void PressPrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    // An open dropdown would draw the list at its original width and then restore the current width. None is built.
    int width, height;           // 0x26C
};

// A menu text field that tracks the cursor and watches the supplied buffer for changes.
class Input : public UIWidget {  // allocation tag "Input"
public:
    Input(int x, int y, int width, int height, char* buffer, int capacity, int stride, int font,
          bool clear);
    virtual ~Input(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual int CanFocus(void);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual gArtSet* CursorImage(void);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int, void*);
    // cursor is the insertion index, initially the string length. Backspace moves it left before shifting the text.
    int state, capacity, stride, cursor;  // 0x244
    // Unused: no US layout has a text input (kind 11). Never read or written by name; meaning unknown (2 KiB).
    char unknown254[0x800];      // 0x254
    // Edits change the supplied string in place. Insertion leaves room for the trailing zero.
    char* buffer;                // 0xA54
    // Unused: no US layout has a text input (kind 11). Text style from the layout flags; drawing and cursor use it.
    int font;                    // 0xA58
    // Unused text input cursor. Would hold ibeam.img for CursorImage until the widget releases it.
    gArtSet* first;                 // 0xA5C
    // Slider image requested only for stride 1 and positive capacity. Its height sets the input height when present.
    gArtSet* second;                // 0xA60
};

struct Binding;
// Binding label that opens the key detection dialog on primary release.
class CDetect : public UILabel {  // allocation tag "CDetect"
public:
    CDetect(int x, int y, const char* action, Binding* value, int style_id);
    virtual void ReleasePrimary(int, int);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void PropertyChanged(int, void*);
    virtual const char* Text(void);
    virtual int Frame(void);
    // Unused: no US layout has a control binding (kind 12). The binding's text (24 bytes); Text returns it.
    char buffer[24];             // 0x254
    const char* action;          // 0x26C, what the control does
    // Unused binding pointer. Would watch 16 bytes for label changes and pass the binding to key detection on release.
    Binding* value;              // 0x270
};

// A menu slider for a floating-point setting. Dragging snaps to steps across
// the range and can reach either endpoint.
class Slider : public UIWidget {  // allocation tag "Slider"
public:
    Slider(int x, int y, int width, int height, float* value, float minimum, int rate, float maximum);
    // Drops the slider's background and marker image references, skipping null images.
    virtual ~Slider(void) {
        ReleaseImage(background);
        ReleaseImage(marker);
    }
    virtual void OnAddedToWindow(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    // Unused pointer press. Starts dragging and passes the press coordinates to PointerMove for the drag area test.
    virtual void PressPrimary(int x, int y) {
        dragging = 1;
        PointerMove(x, y);
    }
    // Unused float slider release. Stops dragging without changing the value at the release coordinates.
    virtual void ReleasePrimary(int a, int b) { dragging = 0; }
    virtual void PointerMove(int x, int y);
    // Sets hovered and marks a shown slider dirty. Drawing ignores hovered and highlights by focus.
    virtual void Hover(void) {
        if (shown) dirty = 1;
        hovered = 1;
    }
    // Clears hovered, leaving dragging alone. Marks the slider dirty only when shown.
    virtual void Unhover(void) {
        if (shown) dirty = 1;
        hovered = 0;
    }
    virtual int HandleKey(int key);
    int InDragArea(int x, int y);
    // Unused slider. A press would enable updates from pointer X until release, but the pointer queue stays empty.
    bool dragging;               // 0x244
    unsigned char gap245[3];
    // First slider value. The step calculation divides the range into rate minus one intervals.
    float minimum, maximum;      // 0x248
    // Float supplied by the caller. Key steps and pointer drags write the clamped result through this address.
    float* value;                // 0x250
    // Absolute rate from the constructor. Keys and drags divide the range into rate minus one steps.
    int rate;                    // 0x254
    // The unused float slider would save the sign of the step here and its magnitude in rate. The sign goes unread.
    bool negative;               // 0x258
    unsigned char gap259[3];
    // Track image whose height sets the minimum slider height. Draw uses it. The DrawCanvas path is unused.
    gArtSet* background;            // 0x25C
    // Unused: no US layout has a float range (kind 18). slider2.img: the fill, cropped to the value's width.
    gArtSet* marker;                // 0x260
    // Unused slider drag: bounds saved at construction, used to map X to a value and, padded by 20, to test the drag.
    int oldX, oldY, oldWidth, oldHeight;  // 0x264
    // Pointer to the menu ID. A token match enables slider keys and selects the background and marker pictures.
    int* focus;                  // 0x274
    // No US layout builds this float slider. Its menu ID would select it for drawing and key handling.
    int token;                   // 0x278
};

// Window slider with an optional float. With focus, left and right adjust it by one
// division at a time, stopping at the limits.
class SimpleSlider : public UIWidget {  // allocation tag "SimpleSlider"
public:
    SimpleSlider(struct UIDesc* desc, float* value, int divisions, float minimum, float maximum);
    virtual ~SimpleSlider(void);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    // Points to the caller's setting. The slider draws its fraction of the range and steps it toward either limit.
    float* value;                // 0x244
    // Value limits and step (range / divisions). Focused left or right moves the bound value by one clamped step.
    float minimum, maximum, step;  // 0x248
    // slider2.img (constructor); Draw centres it and shows its left fraction of the range, frame 1 when focused.
    gArtSet* image;                 // 0x254
    // Points to the window's menu cursor. A token match enables keys and lets each arrow show frame 1 or 2.
    int* focus;                  // 0x258
    // Menu entry made from the slider's x and y. Only the matching focus lets the arrow keys change the value.
    int token;                   // 0x25C
    // Arrow times. With focus, Left stamps previousTime if the value pointer is set and the value differs from minimum.
    float previousTime, nextTime;  // 0x260
};

// The name is the game's: widgets.cpp prints "_wid: ScrollBar, no slider(thumb), using 2D Draw".
class ScrollBar
    : public UIWidget {  // allocation tags "VScrollBar"/"HScrollBar"
public:
    ScrollBar(int x, int y, int width, int height, ListViewport* view, int horizontal);
    // Drops the scroll bar's track and thumb image references, leaving the viewport alone.
    virtual ~ScrollBar(void) {
        ReleaseImage(track);
        ReleaseImage(marker);
    }
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int, int);
    virtual void PointerMove(int x, int y);
    // Dragging moves the viewport start. The thumb uses start and page when page is less than total.
    ListViewport* view;  // 0x244
    // Unused: no US layout has a scroll bar (kinds 20, 21). The track art: vscroll.img or hscroll.img by direction.
    gArtSet* track;                 // 0x248
    // Thumb image chosen by scroll direction. The clipped draw path falls back to a beveled rectangle without one.
    gArtSet* marker;                // 0x24C
    // No US layout builds a scroll bar. A thumb press would start a drag until release.
    bool dragging;               // 0x250
    // No US layout builds a scroll bar. Zero would use y and height, nonzero x and width.
    int horizontal;                // 0x254
    // A horizontal thumb grab would preserve the pointer offset as X maps back to a row. No US scroll bar is built.
    int grabX, grabY;            // 0x258
};

struct gxCanvas;
class CanvasWidget : public UIWidget {  // no constructor in widgets.cpp
public:
    virtual void DrawCanvas(void* context);
    // The unused widget would request a copy at its top left. The destination clips the copy. Display blits do nothing.
    gxCanvas* canvas;                            // 0x244
};

// An integer menu slider. Both the arrow keys and dragging treat maximum as exclusive.
class IntSlider : public UIWidget {  // allocation tag "IntSlider"
public:
    IntSlider(int x, int y, int width, int height, int* value, int minimum, int maximum);
    virtual ~IntSlider(void);
    virtual void OnAddedToWindow(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int unused);
    virtual void ReleasePrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    virtual int HandleKey(int key);
    // Returns maximum minus one for the unused integer slider's drag clamp. The upper bound is exclusive.
    int Limit(void) const { return maximum - 1; }  // the highest value the slider can take
    // Keys and dragging use minimum through maximum minus one. The marker fills its span at that upper limit.
    int* value;                  // 0x244
    // Unused: no US layout has an integer range (kind 8). slider1.img: the track art; its height sizes the slider.
    gArtSet* background;            // 0x248
    // Unused: no US layout has an integer range (kind 8). slider2.img: the fill, drawn as wide as the value.
    gArtSet* marker;                // 0x24C
    // No US layout builds an integer slider. The highest selectable value would be maximum - 1.
    int minimum, maximum;        // 0x250
    // Stays zero. No queued pointer press starts a drag, so motion and release cannot change the slider value.
    bool dragging;               // 0x258
    unsigned char gap259[3];
    // Pointer to the current menu ID. A token match selects the slider art and lets keys step the integer value.
    int* focus;                  // 0x25C
    // No US layout builds an integer slider. Its menu ID would gate key handling and select the image.
    int token;                   // 0x260
};

// UI widget that tracks a menu and item in a hit table. On release, a valid selection sets the window result
// only if the callback is absent or succeeds.
class MenuGrid : public UIWidget {  // no constructor in widgets.cpp
public:
    virtual void DrawCanvas(void* context);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    // Unused: nothing makes a MenuGrid. The menus and their entries; drawing, picking and release index it.
    MenuHitTableNew* table;      // 0x244
    // Unused menu grid. Press would enable pointer tracking through the final hit test on release.
    unsigned char active;        // 0x248
    // Unused: nothing makes a MenuGrid. menu: picked header (50 px each); item: its entry (10 px rows); -1 for none.
    int menu, item;              // 0x24C
};

// UI widget that spaces the supplied string list around a circle and rotates the text over time.
// Uses the generic list when the style is missing.
class CircleList : public UIWidget {  // allocation tag "CircleList"
public:
    CircleList(struct UIDesc* desc, void* list);
    virtual ~CircleList(void);
    virtual void Draw(void);
    // Strings arranged around the circle. The widget measures and draws column zero of the used rows.
    StringList* list;            // 0x244
    // Unused: no US layout has a circle list (kind 35). The layout's font (missing is fatal); Draw measures and prints.
    GTextFont* font;             // 0x248
    // The unused circular list would draw every character in the same color from the second layout parameter.
    unsigned int color;          // 0x24C
    // Unused circle: radius (parameter 0) sets the spacing and text offset; the ring turns at rate, fixed at 0.2094.
    float radius, rate;          // 0x250
};

// Navigation widget built from a string list and a shared selection pointer.
// Keeps labels, widths, groups and availability for up to 33 entries.
class BottomBar : public UIWidget {  // allocation tag "BottomBar"
public:
    BottomBar(int x, int y, const StringList* list, int* selectedInput);
    virtual ~BottomBar(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual void Update(void);
    void SelectNext(void);
    void SelectPrev(void);
    u32 GetSelectionColor(int index);
    void Lock(void);
    void Unlock(void);
    void RefreshNavSelection(void);
    int Count(void);
    int GetGroup(int index);
    // No US layout builds a bottom bar or bar tab. These label pointers would come from the list.
    const char* labels[33];        // 0x244
    // Unused: no US layout has a bottom bar or bar tab. Labels in use (list's used, 33 slots); loops stop there.
    int count;                     // 0x2C8
    // Unused: no US layout has a bottom bar or bar tab (kinds 36, 37). The selected index it shows and moves.
    int* selected;                 // 0x2CC
    // Selectable slots. Entries with low flag bits equal to 1 and slots past the list stay false. Navigation skips
    // them.
    bool available[33];            // 0x2D0
    // Scaled label widths, zero in unused slots. The selection spans the chosen label's width plus spacing.
    float widths[33];              // 0x2F4
    // Unused bottom bar. Would take a six-bit group from flags shifted right two, or -1 for a missing label slot.
    int groups[33];                 // 0x378
    // Unused: no US layout has a bottom bar or bar tab (kinds 36, 37). uifnt.gtx: labels are measured and drawn in it.
    GTextFont* font;               // 0x3FC
    // No US layout builds a bottom bar or bar tab. The 18-unit label gap would also widen the selection box.
    float spacing, scale, startX;  // 0x400
    // Unused bottom bar. All three start at 0. Update changes only pulse, to 1: unless locked, the selection is gold.
    float unused40C, unused410, pulse;  // 0x40C
    unsigned char gap418[4];       // 0x418
    // No US layout builds a bottom bar or bar tab. A lock would block Left and Right and gray the labels.
    bool locked;                   // 0x41C
};

// Bottom bar that watches the selected tab and shows its window group while hiding the other tab groups.
class BarTab : public BottomBar {  // allocation tag "BarTab"
public:
    BarTab(int x, int y, void* model, int* watched);
    virtual void Open(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void PropertyChanged(int mode, void*);
    // The unused tab bar would show just the selected group immediately on open and fade changes over 0.3 seconds.
    int* watched;                // 0x420
};

class CycleList;
// Window widget that draws its image only for the current CycleList choice.
// It releases the image and UI context on destruction.
class MenuImage : public UIWidget {  // allocation tag "MenuImage"
public:
    MenuImage(UIDesc* desc, void* context);
    virtual ~MenuImage(void);
    virtual void Draw(void);
    virtual void Update(void);
    // The unused menu image would draw frame zero at the layout X measured from screen center.
    float x, y;                  // 0x244
    // The unused image would keep the parent opacity at the selected cycle index and disappear at other indices.
    int choice;                  // 0x24C
    // Unused: no US layout has a menu image (kind 38). The image the layout names; Draw shows it while visible.
    gArtSet* image;                 // 0x250
    // The unused image would be square. Both dimensions come from the layout width.
    float width, height, fade;   // 0x254
    // No US layout builds a menu image. Update would set fade to 0 for the selected choice and 1 otherwise.
    UIContext* asset;            // 0x260
    // This unused widget would follow the mapped list or the generic button list to decide whether to draw.
    CycleList* list;             // 0x264
};
struct MovieInfo;

// MovieWidget opens the top stacked movie or a movie by name. With the stack empty,
// a base name change reopens the movie and destruction frees it.
class MovieWidget : public UIWidget {  // allocation tag "MovieWidget"
public:
    MovieWidget(struct UIDesc* desc, const char* name);
    virtual ~MovieWidget(void);
    virtual void Draw(void);
    virtual void Update(void);
    virtual void UpdateBackground(void);
    // In 4:3, width > 600 and height > 460 scale the movie's left offset from screen center by 4/3 before rounding.
    float x, y, width, height;   // 0x244
    // Active playback handle opened lazily in Update, reloaded if name changes, and freed in the destructor.
    MovieInfo* movie;            // 0x254
    // Borrowed name. With no stacked movie, a base name mismatch frees the old movie and attempts a new open.
    const char* name;            // 0x258
    // Set from param2 != 0. Neither notification runs. File failure still returns a movie and finish stays false.
    bool notify;                 // 0x25C
    // Always null. Update never reaches either callback check. Opening returns an object and finish stays false.
    int (*callback)(void*);      // 0x260
    // Fixed at (void*)-2. Only the unreachable open-failure and playback-end branches use this value.
    void* context;               // 0x264
};

// Background widget that loads an image by descriptor name and draws it at the specified position and size if found.
class DynamicLoadBackground
    : public UIWidget {  // allocation tag "DynamicLoadBackground"
public:
    DynamicLoadBackground(UIDesc* desc);
    virtual ~DynamicLoadBackground(void);
    virtual void Draw(void);
    // The unused background would draw frame zero from uibig.res at the stored position only if loading succeeded.
    float x, y, width, height;   // 0x244
    // Unused: no US layout has a dynamic background (kind 41). The uibig.res image, loaded by the constructor.
    gArtSet* image;                 // 0x254
};
// A menu button that tracks focus to animate the opacity of its image.
class FadeButton : public UIWidget {  // allocation tag "FadeButton"
public:
    FadeButton(void* context, UIDesc* desc, int (*callback)(void*) , int* frame);
    virtual ~FadeButton(void);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int WantsKey(int key);
    virtual void PropertyChanged(int, void*);
    virtual void Update(void);
    // An unused fade button would snapshot the bound integer or zero and take its remainder by the image frame count.
    int frame, mode;             // 0x244
    // Fade start in elapsed seconds. PropertyChanged resets it, as does an update when the clock falls below it.
    float fadeStart;             // 0x24C
    // Unused fade button. Enter would pass this argument to the callback and use it as the result unless vetoed.
    void* context;               // 0x250
    // No US layout builds a fade button. This menu ID would gate key handling and track focus changes.
    int token;                   // 0x254
    // Losing the menu ID starts a fade. HandleKey needs a match, but WantsKey accepts a null focus pointer.
    int* focus;                  // 0x258
    // Unused fade button. A false callback return would consume Enter and suppress the window result.
    int (*callback)(void*);      // 0x25C
    // fadingOut starts on focus loss and clears on focus gain or near the mode's alpha floor.
    bool active, fadingOut;      // 0x260
    // Fade speed is the magnitude of param0. Mode 0 adds one. Mode 1 negates the speed only for the pulse wave.
    int speed;                   // 0x264
    // Fade-out starts from the saved alpha. Mode 0 fades toward zero and mode 1 toward 0.1.
    float alpha, fadeFromAlpha;  // 0x268
    // The unused button would keep its initial screen position but read the current bounds for its draw size.
    float x, y, width, height;   // 0x270
    // Unused: no US layout has a fade button (kind 42). Its art (gxGetImage); Draw shows frame modulo its count.
    gArtSet* image;                 // 0x280
    // No US layout builds a fade button. Draw would combine this local UI context with the top one.
    UIContext* asset;            // 0x284
    // Draw combines the top context and the asset into this owned context, then pushes it.
    UIContext* scope;            // 0x288
};

// Wraps supplied or localized text to the box width. Unless drawing all lines, stops at
// the first line below the box and draws the overflow label there if it has text.
class TextBox : public UIWidget {  // allocation tag "TextBox"
public:
    TextBox(const char* body, UIDesc* desc);
    virtual ~TextBox(void);
    virtual void Draw(void);
    void InitRotation(float x, float y, float z);
    const char* body;            // 0x244 the text it draws
    // The font the layout names (desc->name); scale is the layout scale over its height. Released by the destructor.
    GTextFont* font;             // 0x248
    // Text color and layout flags: 16 centers lines vertically, 4 adds half the width to X; no US box sets 2 (justify).
    int color, flags;            // 0x24C
    // Descriptor scale divided by font height. Both wrapping passes use it. The overflow text draws at scale minus 0.1.
    float scale;                 // 0x254
    // Set when parameter 1 is 0 (10 of 15 US boxes): all lines draw. Else drawing stops at the box's bottom.
    unsigned char drawAllLines;  // 0x258
    // Empty in US layouts. Only param1 = 1 would build a continuation note for the first line below the box.
    char overflowText[64];       // 0x259
    // InitRotation sets this flag. It pairs the rotated context's push and pop and makes the destructor delete it.
    bool owned;                  // 0x299
    // Rotation context created from identity. Draw combines it with the top context when owned is set.
    UIContext* asset;            // 0x29C
};

// A menu that scrolls the rows of a CycleList and wraps them at either end.
class ButtonList : public UIWidget {  // allocation tag "ButtonList"
public:
    ButtonList(CycleList* list, struct UIDesc* desc);
    virtual ~ButtonList(void);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int WantsKey(int key);
    virtual void Update(void);
    void UpdateRows(void);
    void ScrollRows(int delta);
    // Unused: no US layout has a button list (kind 44). The rows' source list (a CycleList), from the constructor;
    // the destructor drops it.
    CycleList* list;       // 0x244
    // Unused: no US layout has a button list (kind 44). uifnt.gtx: rows are drawn in it, spaced by its height + 5.
    GTextFont* font;             // 0x248
    // Unused: no US layout has a button list (kind 44). Rows lit each side, param0 held to 1-3; sets Draw's fades.
    int count;                   // 0x24C
    // Unused: no US layout has a button list (kind 44). stamp: scroll start; x, y: centre row; lineHeight: font + 5.
    float stamp, x, y, lineHeight;  // 0x250
    // period is the full row span in pixels. Current and target positions wrap by that span outside upper and lower.
    float period, upper, lower;  // 0x260
    // Last time sampled in seconds. Draw uses the difference to raise elapsed when disabled and lower it when enabled.
    float elapsed, nextStamp;    // 0x26C
    // No US layout builds a button list. Up would set 1 and Down 2 until the rows finish moving.
    int direction;               // 0x274
    // Each row keeps previous, current and target Y. ScrollRows wraps targets that cross either limit.
    RollingRow* rows;            // 0x278
    // Points to the window menu ID. Only a non-null mismatch selects the unfocused colors and blocks list keys.
    int* focus;                  // 0x27C
    // No US layout builds a button list. Its menu ID would gate key handling once focus is registered.
    int token;                   // 0x280
};

// UI widget that rotates an image about its center using elapsed time and the descriptor speed.
class RotImage : public UIWidget {  // allocation tag "RotImage"
public:
    RotImage(UIDesc* desc);
    virtual ~RotImage(void);
    virtual void Draw(void);
    // The layout's image (DebugPrint when missing); Draw centres it and turns it about z.
    gArtSet* image;                 // 0x244
    // Its own UI transform: each Draw turns it by elapsed seconds / 30 x speed about z, centred on the widget.
    UIContext* asset;            // 0x248
    // Saved screen corner. Draw restores the rotation center at x plus half the width and y minus half the height.
    float x, y, height, width;   // 0x24C
    // Z rotation uses elapsed seconds times this value divided by 30. US layouts supply 30 or 21.
    int speed;                   // 0x25C
};
// Window widget that draws a control picture from a 15-picture art set. Modes 0 and 1 map
// to 4 and 7, and only indices 0 through 14 draw.
class ControlButton : public UIWidget {  // allocation tag "ControlButton"
public:
    ControlButton(struct UIDesc* desc);
    virtual ~ControlButton(void);
    virtual void Draw(void);
    void SetRotation(float xDeg, float yDeg, float zDeg);
    // controlwii.art, dropped unless it has 15 pictures; Draw shows picture number mode in the widget's box.
    gArtSet* image;              // 0x244
    // Every draw recomputes X from the current left edge. The image needs a frame from 0 through 14.
    float x, y, height, width;   // 0x248
    // Picture: the layout's param0, with 0 and 1 turned into 4 and 7; the 7 shipped buttons draw 4 once, 7 six times.
    int mode;                    // 0x258
    // SetRotation creates this context. Draw combines it with the current context and pushes the result while owned.
    UIContext* matrix;           // 0x25C
    // Stays clear. All US control buttons have zero rotation, so none creates its own rotation matrix.
    bool owned;                  // 0x260
};

// UI background that rotates four textured quads and varies their alpha. Skips textures -1 and -2.
class ColorBackground
    : public UIWidget {  // allocation tag "ColorBackground"
public:
    ColorBackground(UIDesc* desc);
    virtual ~ColorBackground(void);
    virtual void Draw(void);
    // Unused: no US layout has a color background (kind 47). Screen x, y and size; Draw lays four quads by them.
    float x, y, width, height;   // 0x244
    // Unused: no US layout has a color background (kind 47). Texture by name (-1 without one), drawn tiled.
    int texture;                 // 0x254
    // No US layout builds a color background. With a texture, elapsed time would drive blending and rotation.
    float rate, stamp;           // 0x258
    // Unused: no US layout has a color background (kind 47). Own UI context; Draw resets, turns and fades it (0.3-1).
    UIContext* asset;            // 0x260
    // Direction of the color blend. A step past either end clamps the blend and reverses direction.
    bool increasing;             // 0x264
    // blend rises and falls between zero and one. Alpha is 0.3 plus 0.7 times blend, with rate in seconds per fade.
    float blend, angle;          // 0x268
    // Unused color background. Nonzero parameter 5 subtracts frame delta / 30 from angle. Zero adds frame delta / 25.
    bool reverse;                // 0x270
};
// Window widget that draws a tab strip only for multiple names. The title uses supplied text
// or the selected tab's name.
class TopTabDisplay : public UIWidget {  // allocation tag "TopTabDisplay"
public:
    TopTabDisplay(void* list, struct UIDesc* desc, void* title);
    virtual ~TopTabDisplay(void);
    virtual void Draw(void);
    // Parameter 5 equal to 1 would keep the tab origin at (-259, 207). No US layout builds the top tabs.
    bool fixedOrigin;            // 0x244
    // No US layout builds a top tab display. The selected tab name would supply the default title.
    NameList* list;              // 0x248
    // Unused top tabs. A supplied title would replace the selected tab's name even when the title is an empty string.
    const char* title;           // 0x24C
    // Unused: no US layout has top tabs (kind 48). uifnt.gtx, from the constructor; Draw needs it for names and title.
    GTextFont* font;             // 0x250
    // Unused: no US layout has a top tab display (widget kind 48). top_tab.art, got by the constructor.
    gArtSet* frame;              // 0x254
    // The tab_box.art set used for the panel frame. Without it the entire tab draw returns early.
    gArtSet* panel;              // 0x258
};

// UI widget holding the tab box art. Draw passes the image and widget bounds to DrawTabBox.
class TabBox : public UIWidget {  // allocation tag "TabBox"
public:
    TabBox(UIDesc* desc);
    virtual ~TabBox(void);
    virtual void Draw(void);
    // Unused: no US layout has a tab box (kind 51). tab_box.art; Draw puts its frame over the box background.
    gArtSet* image;              // 0x244
};

class SwfAnim;
class DynoTex;
// Window widget that loads and unloads a supplied or newly allocated SwfAnim.
// It deletes only its own allocation.
class UISW2Movie : public UIWidget {  // allocation tag "UISW2Movie"
public:
    UISW2Movie(struct UIDesc* desc, SwfAnim* movie);
    virtual ~UISW2Movie(void);
    virtual void Draw(void);
    virtual void Update(void);
    // The widget loads and unloads even a supplied animation. It deletes only the animation it allocated.
    SwfAnim* animation;          // 0x244
    // Unused SW2 widget. Would unload either animation but delete only the one it allocates itself.
    unsigned char owned;         // 0x248
};

// Draws the DynoTex at the selected frame, defaulting to zero without a frame pointer.
// Draws a colored quad when the DynoTex pointer is null.
class DynoTexWidget : public UIWidget {  // allocation tag "DynoTexWidget"
public:
    DynoTexWidget(struct UIDesc* desc, DynoTex* texture, int* frame);
    // Leaves the track map and the event id it reads with their menu; the widget only borrows both pointers.
    virtual ~DynoTexWidget(void) {}
    virtual void Draw(void);
    // Track map renderer from the layout binding. Without one, a translucent block covers the widget's rectangle.
    DynoTex* texture;                // 0x244
    // Optional pointer to the track map frame number. Read on every draw, with frame zero as the fallback.
    int* frame;                      // 0x248
};

class MenuCustomView;
// A menu widget that draws a custom view. It owns only the ModelView it creates.
class ModelWidget : public UIWidget {  // allocation tag "ModelWidget"
public:
    ModelWidget(struct UIDesc* desc, const char* name);                          // builds a default view
    ModelWidget(struct UIDesc* desc, MenuCustomView* target, const char* name);
    virtual ~ModelWidget(void);
    virtual void Open(void);
    virtual void Close(void);
    virtual void Draw(void);
    virtual void PreDraw(void);
    virtual int HandleKey(int);
    virtual void Update(void);
    virtual void UpdateBackground(void);
    void UpdateViewportDimensions(float dt);
    // On a non-null name change ignoring case, Update loads a copy limited to 31 bytes plus the terminator.
    const char* name;            // 0x244
    // Model name passed to Load. A name longer than 31 characters keeps differing from the saved copy.
    char lastName[32];           // 0x248
    // The view it drives: the style's model view, else a ModelView of its own (owned); load, draw and keys go to it.
    MenuCustomView* target;      // 0x268
    // Set for a ModelView created by the widget. Only then does the destructor delete the target.
    unsigned char owned;         // 0x26C
    unsigned char pad26D[3];
    int viewX, viewY, viewWidth, viewHeight;  // 0x270: the widget's place in screen pixels
};

class UICustomControl;

#endif
