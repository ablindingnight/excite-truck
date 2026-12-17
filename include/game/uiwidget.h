#ifndef GAME_UIWIDGET_H
#define GAME_UIWIDGET_H

#include "game/image.h"
#include "game/optionvalue.h"
#include "game/menuwidget.h"

// Retail's mangled names use unsigned int (Ui). The u32 in types.h is unsigned long (Ul).

// The menu widget framework shared by uiapi.cpp and widgets.cpp.
// Class and slot names are unproven; the slot names follow the calls in widgets.cpp. Every widget
// vtable in the two units (uiapi lbl_8033D480/D590, widgets lbl_8033DD20..lbl_8033F90C) derives from UIWidget,
// whose own vtable (lbl_8033FB38) is emitted by widgets.cpp (its destructor, the key function, is defined there).
// The default slots are in-class inlines: every unit emits weak copies of the ones its tables need, and the linker
// keeps the first in link order, which are uiapi's (0x80215414.. and 0x80215BAC..). Slots 1C/20/24/64/7C/80, the
// constructors and the destructor are ordinary functions of widgets.cpp.

struct UIWidgetProperty {
    void* value;   // 0x0
    int key;       // 0x4
    int bytes;     // 0x8
    void* buffer;  // 0xC
};

class Window;
class UIWidget {  /* Class name unproven */
public:
    UIWidget(int left, int top, int right, int bottom, int kind);  // widgets fn_80218F34
    UIWidget(struct WidgetDesc* desc);                              // widgets fn_80218F80
    virtual ~UIWidget(void);                                         // widgets fn_8021915C
    virtual void Open(void) {}             // 0x0C
    virtual void Close(void) {}             // 0x10
    virtual void OnAddedToWindow(void) {}             // 0x14
    virtual int FocusId(void) { return -1; }  // 0x18
    virtual void MoveTo(int x, int y);       // 0x1C: move to (x, y)
    virtual void MoveBy(int dx, int dy);     // 0x20: move by (dx, dy)
    virtual void DrawCanvas(void* context);      // 0x24
    virtual void Draw(void) {}             // 0x28
    virtual void Slot2C(void) {}             // 0x2C
    virtual void Slot30(void) {}             // 0x30
    virtual void Focus(void) {              // 0x34
        focused = 1;
        if (shown != 0) {
            dirty = 1;
        }
    }
    virtual void Blur(void) {              // 0x38
        focused = 0;
        if (shown != 0) {
            dirty = 1;
        }
    }
    virtual void PressPrimary(int a, int b) {}     // 0x3C
    virtual void ReleasePrimary(int a, int b) {}     // 0x40
    virtual void PressSecondary(int x, int y) {}     // 0x44
    virtual void ReleaseSecondary(int x, int y) {}     // 0x48
    virtual void PointerMove(int x, int y) {}     // 0x4C
    virtual void ScrollUp(int x, int y) {}     // 0x50
    virtual void ScrollDown(int x, int y) {}     // 0x54
    virtual void Hover(void) { hovered = 1; }  // 0x58
    virtual void Unhover(void) { hovered = 0; }  // 0x5C
    virtual gArtSet* CursorImage(void) { return 0; }   // 0x60
    virtual int HandleKey(int key);             // 0x64
    virtual int CanFocus(void) { return 0; }   // 0x68
    virtual int Slot6C(int key) { return 0; }  // 0x6C
    virtual int HitTest(int x, int y) {       // 0x70: hit test
        int hit = 0;
        if (x >= left && x < right && y >= top && y < bottom) {
            hit = 1;
        }
        return hit;
    }
    virtual void PropertyChanged(int key, void* value) {  // 0x74: property changed
        if (shown != 0) {
            dirty = 1;
        }
    }
    virtual int Width(void) { return right - left; }  // 0x78: width
    virtual void Update(void);               // 0x7C: per-frame update
    virtual void UpdateBackground(void);               // 0x80

    int Left(void) const { return left; }
    int Top(void) const { return top; }

    int left, top, right, bottom, kind;           // 0x04
    unsigned char hovered, focused, shown, enabled;           // 0x18
    float fade_out_remaining, fade_in_remaining, fade_out_rate, fade_in_rate;       // 0x1C
    Window* window;                               // 0x2C
    UIWidgetProperty properties[32];              // 0x30
    int propertyCount;                            // 0x230
    unsigned char dirty, pad235[3];                          // 0x234
    unsigned int group;                                    // 0x238
    int style;                                    // 0x23C
    void* stylePtr;                               // 0x240
};

// A widget that drags its window by its stored offset (vtable lbl_8033FAB4; no constructor in widgets.cpp, so the
// table is emitted for its key function). Class name unproven; declared before UILabel (its vtable follows UILabel's).
class UIDragArea : public UIWidget {  /* Class name unproven */
public:
    virtual void PressPrimary(int x, int y);           // fn_80219510 (implicit dtor fn_802295AC)
    virtual void ReleasePrimary(int a, int b) { enabled = 0; }  // inline: TU-end copy fn_80229604
    virtual void PointerMove(int x, int y);           // fn_8021952C
    int offsetX, offsetY;        // 0x244
    unsigned char enabled;       // 0x24C
};

// Text label base of the "choice"/caption widgets (vtable lbl_8033FA28; abstract): draws Slot88()'s text with
// Slot84()'s frame. Class and slot names unproven; widgets call the native UILabel methods.
class UILabel : public UIWidget {  /* Class name unproven */
public:
    UILabel(int x, int y, int width, int style_id, int dx, int dy);  // fn_80219568
    virtual ~UILabel(void) {}                 // inline: out-of-line copy fn_80219900
    virtual void DrawCanvas(void* context);       // fn_802195DC
    virtual void Draw(void);                // fn_80219660
    virtual int Slot84(void);                 // fn_80219658: frame
    virtual const char* Slot88(void) = 0;     // text
    int textX, textY, background_depth, textStyle;   // 0x244: text x/y offsets, background depth, style ID
};

// uiapi's key binding widget (lbl_8033D590): calls its mapped action when the key is pressed. Declared before UIImage
// because its vtable follows UIImage's in uiapi .data (vtables come out in reverse declaration order).
// No declared destructor (implicit: 0x80215348, in uiapi's implicit-destructor run); HandleKey is an inline of uiapi.cpp.
class UIHotKey : public UIWidget {  /* Class name unproven */
public:
    virtual int HandleKey(int pressed);
    unsigned short key;            // 0x244
    void* action;       // 0x248
    void* param;        // 0x24C
    UIHotKey(void* p, unsigned short k, void* a) : UIWidget(0, 0, 0, 0, 0) {
        param = p;
        action = a;
        key = k;
    }
};

// Abstract base of the image drawers, all in-class inlines. uiapi is the first unit in link order to need them, so
// its weak copies are the ones kept; widgets' copy of the table is the zero-filled duplicate.
// The two draws are overloads of ONE name with the 6-argument one declared first: MWCC gives overloads their slots
// in declaration order (6-argument 0x0C, 4-argument 0x10) and emits their deferred copies in REVERSE order
// (4-argument 0x80215824, then 6-argument 0x80215828), which is what retail has. FACTS 2026-11-17 12:20.
class UIImage {  /* Class name unproven */
public:
    virtual inline ~UIImage(void);                                                  // fn_802121D4 (its copy follows make_image)

    virtual void Draw(int x, int y, int a, int b, int c, int frame) { Draw(x, y, a, frame); }  // 0x80215828
    virtual void Draw(int x, int y, int a, unsigned int frame) {}              // 0x80215824
    virtual void Rect(int x, int y, int* left, int* top, int* right, int* bottom) = 0;

    virtual int Hit(int x, int y, int testX, int testY) {                      // fn_8021583C: tests Rect
        int left, top, right, bottom;
        Rect(x, y, &left, &top, &right, &bottom);
        int result = 0;
        if (testX >= left && testX < right && testY >= top && testY < bottom) result = 1;
        return result;
    }
    virtual int Frames(void) { return 1; }                                     // fn_802154B8
};

struct Background;
struct MenuHitTableNew;
class NameList;
struct RollingRow;
class UIContext;
struct gArtSet;
struct GTextFont;

// widgets.cpp's image drawers (lbl_8033F998 / 9BC / 9E0). uiapi's make_image builds AnimationPrefix and ImagePrefix.
// Declared in reverse .data order: MWCC emits vtables in reverse class declaration order.
class ResourcePrefix : public UIImage {  /* Class name unproven */
public:
    ResourcePrefix(const char* path, const char* text);
    virtual ~ResourcePrefix(void);
    virtual void Draw(int x, int y, int unused, unsigned int frame);
    virtual void Rect(int first, int second, int* left, int* top, int* right, int* bottom);
    virtual void Extra(void) {}  /* Helper name unproven */
    virtual int Frames(void) { return 1; }

    GTextFont* resource;  // 0x4
    const char* text;     // 0x8
};

class ImagePrefix : public UIImage {  /* Class name unproven */
public:
    ImagePrefix(const char* path);  // "aimg"
    virtual ~ImagePrefix(void);
    virtual void Draw(int x, int y, int unused, unsigned int p_frame);
    virtual void Rect(int first, int second, int* left, int* top, int* right, int* bottom);
    virtual void Extra(void) {}  /* Helper name unproven */
    virtual int Frames(void) { return 1; }

    gArtSet* image;  // 0x4
};

class AnimationPrefix : public UIImage {  /* Class name unproven */
public:
    AnimationPrefix(const char* path, int width, int height);  // "iimg"
    virtual ~AnimationPrefix(void);
    virtual void Draw(int x, int y, int unused, unsigned int p_frame);
    virtual void Rect(int first, int second, int* left, int* top, int* right, int* bottom);
    virtual int Hit(int x, int y, int testX, int testY);
    virtual int Frames(void);
    virtual int PictureCount(void);  /* Helper name unproven */

    gArtSet* handle;  // 0x4
    float width;     // 0x8
    float height;    // 0xC
};

// A widget drawn by an owned child image (vtable lbl_8033F90C; class name unproven). Its MoveBy, Slot28 and HitTest and its
// subclasses' small slots are inline members defined in widgets.cpp (the TU-end copies).
class UIImageButton : public UIWidget {  /* Class name unproven; vtable lbl_8033F90C */
public:
    UIImageButton(int x, int y, int kind, int dx, int dy, UIImage* child);  // fn_80222340
    virtual ~UIImageButton(void);                // fn_802223C4: deletes the child
    virtual void MoveTo(int x, int y);           // fn_80222468
    virtual int HitTest(int x, int y);            // inline fn_80229AE4
    virtual void Draw(void);                   // inline fn_802299FC
    virtual void MoveBy(int dx, int dy);         // inline fn_80229B0C
    virtual void Slot84(void);                   // fn_80222450
    virtual int Slot88(void);                    // fn_8021AB88: the draw state
    UIImage* child;          // 0x244
    int posX, posY, kind;        // 0x248
};

class IButton : public UIImageButton {  /* Class name unproven (allocation tag "IButton"); vtable lbl_8033F880 */
public:
    IButton(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*), unsigned char a, unsigned char b);  // fn_802224B4
    virtual ~IButton(void) {}                    // inline: out-of-line copy fn_802266B0
    virtual void PressPrimary(int a, int b);           // inline fn_80229628
    virtual void ReleasePrimary(int a, int b);           // inline fn_80229640
    virtual int Slot88(void);                    // inline fn_802296C0
    virtual void Hover(void);                   // inline fn_80229750
    virtual void Unhover(void);                   // inline fn_80229790
    virtual void Update(void);                   // inline fn_802297D0
    unsigned char active, unknown255, flag256, activate_while_held;  // 0x254
    int (*callback)(void*);      // 0x258
    void* context;               // 0x25C
};

class MenuBtn : public IButton {  /* Class name unproven (allocation tag "MenuBtn"); vtable lbl_8033F7F4 */
public:
    MenuBtn(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*));  // fn_80226630 (implicit dtor fn_80229550)
    virtual void OnAddedToWindow(void);                   // fn_80226708
    virtual void PressPrimary(int a, int b);           // fn_80226758
    virtual void ReleasePrimary(int a, int b);           // fn_80226768
    virtual int HandleKey(int key);                 // fn_802267C4
    virtual int Slot6C(int key);                 // fn_802268A0
    virtual int Slot88(void);                    // fn_802268E8
    int token;                   // 0x260
    int* focus;                  // 0x264
};

// The first UILabel subclass; declared after the image prefixes so its vtable comes out before theirs.
class CheckBox : public UILabel {  /* Class name unproven (allocation tag "CheckBox"); vtable lbl_8033F768 */
public:
    CheckBox(int x, int y, const char* text, unsigned char* flag, int style_id);  // fn_80219870 (no dtor: implicit fn_802294F4)
    virtual void PressPrimary(int a, int b) { *(bool*)flag = !*(bool*)flag; }   // inline: fn_8022984C
    virtual void Hover(void) { if (shown) dirty = 1; hovered = 1; }      // inline: fn_80229864
    virtual void Unhover(void) { if (shown) dirty = 1; hovered = 0; }      // inline: fn_80229884
    virtual int HandleKey(int key);                                           // fn_80219958
    virtual const char* Slot88(void) { return text; }                      // inline: fn_802298A4
    virtual int Slot84(void) { int mode = 0; if (hovered) mode = 2; return (flag[0] != 0) | mode; }  // inline: fn_802298AC
    unsigned char* flag;         // 0x254
    char text[0x100];            // 0x258
};

struct FormattedChoiceDescriptor;
class UITable;

// Animated arrow/step button (vtable lbl_8033F6E0; abstract: Slot84 is the press action). Class name unproven.
// Its in-class-declared PressPrimary/40/58/5C/70 are inline, defined in widgets.cpp (TU-end copies fn_80229CB4..D3C).
class UIArrowButton : public UIWidget {  /* Class name unproven; vtable lbl_8033F6E0 */
public:
    UIArrowButton(int x, int y, gArtSet* handle);   // fn_8021AC24
    virtual ~UIArrowButton(void) {}              // inline: out-of-line copy fn_8021AF9C
    virtual void DrawCanvas(void* context);          // fn_8021ACC0
    virtual void Draw(void);                   // fn_8021AD10
    virtual void PressPrimary(int a, int b);           // inline fn_80229CB4
    virtual void ReleasePrimary(int a, int b);           // inline fn_80229CD8
    virtual void Hover(void);                   // inline fn_80229CF8
    virtual void Unhover(void);                   // inline fn_80229D1C
    virtual int HitTest(int x, int y);            // inline fn_80229D3C
    virtual void Update(void);                   // fn_8021AE18
    virtual void Slot84(void) = 0;               // the press action
    unsigned char active, pad245[3];             // 0x244
    float elapsed, period;                       // 0x248
    gArtSet* handle;                                // 0x250
};

class ArrowBtn : public UIArrowButton {  /* Class name unproven (allocation tag "ArrowBtn"); vtable lbl_8033F658 */
public:
    ArrowBtn(int x, int y, float* watched, int option, int mode, gArtSet* handle, float low, float high);  // fn_8021AF0C (implicit dtor fn_80229498)
    virtual void Slot84(void);                   // fn_8021AFF4
    float* watched;              // 0x254
    float low, high;             // 0x258
    int option, mode;            // 0x260
};

class IntArrowBtn : public UIArrowButton {  /* Class name unproven (allocation tag "IntArrowBtn"); vtable lbl_8033F5D0 */
public:
    IntArrowBtn(int x, int y, int* watched, int low, int high, int step, gArtSet* handle);  // fn_8021B0CC (implicit dtor fn_8022943C)
    virtual void Slot84(void);                   // fn_8021B134
    int* watched;                // 0x254
    int low, high, step;         // 0x258
};

struct ObservedScrollState;
class ScrollBtn : public UIArrowButton {  /* Class name unproven (allocation tag "ScrollBtn"); vtable lbl_8033F548 */
public:
    ScrollBtn(int x, int y, ObservedScrollState* state, int direction, gArtSet* handle);  // fn_8021B1C4 (implicit dtor fn_802293E0)
    virtual void Slot84(void);                   // fn_8021B224
    int direction;               // 0x254
    ObservedScrollState* state;  // 0x258
};

class gText : public UIImageButton {  /* Class name unproven (allocation tags "gText"/"imgstamproll"); vtable lbl_8033F4B8 */
public:
    gText(int x, int y, int width, UIImage* value, void* watched);  // fn_8021995C
    virtual ~gText(void);                        // fn_802199D0 (empty)
    virtual int Slot88(void);                    // inline fn_802298DC
#ifdef __MWERKS__
    // NOTE (user-approved 2026-12-02): slot 0x8C is pure in retail's table (it holds 0), yet retail's uiapi creates
    // gText objects with plain new-expressions, which MWCC refuses for an abstract class. So the unit that emits the
    // table saw `= 0` here and uiapi did not: uiapi.cpp defines GTEXT_SLOT8C_PURE empty before this header. That one
    // specifier is the whole difference (same size, layout and slots). The slot's meaning is unknown.
#ifndef GTEXT_SLOT8C_PURE
#define GTEXT_SLOT8C_PURE = 0
#endif
    virtual void Slot8C(void) GTEXT_SLOT8C_PURE;  // 0x8C
#else
    // PORT: a pure slot would make the class abstract and clang compiles its deleting destructor to a trap. Plain and
    // empty on the host (never called).
    virtual void Slot8C(void) {}
#endif
    int* watched;                // 0x254
};

class ArtWidget : public UIWidget {  /* Class name unproven (allocation tag "ArtWidget"); vtable lbl_8033F434 */
public:
    ArtWidget(struct WidgetDesc* desc, const char* text, void* value);  // fn_80219A28
    virtual ~ArtWidget(void);                    // fn_80219E44
    virtual void DrawCanvas(void* context) {}        // inline: TU-end copy fn_802298F8
    virtual void Draw(void);                   // fn_80219FE0
    virtual void Update(void);                   // fn_80219F14
    int mode;                    // 0x244
    union {                      // 0x248
        gArtSet* image;
        GTextFont* font;
    };
    int* watched;                // 0x24C
    int index;                   // 0x250
    unsigned int color;          // 0x254
    const char* text;            // 0x258
    char cached[32];             // 0x25C
    float scale;                 // 0x27C
    bool nativeSize;             // 0x280
};

class BackWidget : public UIWidget {  /* Class name unproven (allocation tag "BackWidget"); vtable lbl_8033F3B0 */
public:
    BackWidget(const char* textureName, unsigned char a, unsigned char b, int option, float amount);  // fn_8021A5B8
    virtual ~BackWidget(void);                   // fn_8021A650 (empty: no vptr store)
    virtual void Open(void);                   // fn_8021A6EC
    virtual void Close(void);                   // fn_8021A744
    virtual void DrawCanvas(void* context) {}        // inline: TU-end copy fn_802298FC
    virtual void Draw(void);                   // fn_8021A6A8
    Background* active;          // 0x244
    const char* textureName;     // 0x248
    float amount;                // 0x24C
    unsigned char flag250, flag251;  // 0x250
    int option;                  // 0x254
};

class RadioButton : public UIImageButton {  /* Class name unproven (allocation tags "RadioButton"/"BRadioButton"); vtable lbl_8033F324 */
public:
    RadioButton(int x, int y, int kind, void* watched, UIImage* child);  // fn_8021A77C (implicit dtor fn_80229388)
    virtual void Open(void);                   // inline fn_80229900
    virtual void Hover(void);                   // inline fn_80229918
    virtual void Unhover(void);                   // inline fn_80229958
    virtual void PressPrimary(int a, int b);           // inline fn_80229998
    virtual int HandleKey(int key);                 // fn_8021A804
    virtual int Slot88(void);                    // inline fn_802299B0
    int* watched;                // 0x254
    int value;                   // 0x258
};

class TabButton : public UIImageButton {  /* Class name unproven (allocation tags "TabButton"/"BTabButton"); vtable lbl_8033F298 */
public:
    TabButton(int x, int y, int kind, void* watched, UIImage* child);  // fn_8021A808 (implicit dtor fn_80229330)
    virtual void Open(void);                   // fn_8021A8A8
    virtual void Draw(void);                   // fn_8021AA18
    virtual void Focus(void);                   // inline fn_80229A94
    virtual void PressPrimary(int a, int b);           // inline fn_80229AC4
    virtual int HandleKey(int key);                 // fn_8021AB90
    virtual int CanFocus(void);                    // inline fn_80229ADC
    virtual void PropertyChanged(int key, void* data);    // fn_8021A910
    virtual int Slot88(void);                    // fn_8021A9A4
    int* watched;                // 0x254
    int value;                   // 0x258
};

class StaticText : public UILabel {  /* Class name unproven (allocation tag "StaticText"); vtable lbl_8033F20C */
public:
    StaticText(int x, int y, const char* label, int style_id, int* value, int width);  // fn_8021B2B0
    virtual ~StaticText(void) {}                          // inline: out-of-line copy fn_8021B404
    virtual void Update(void);                              // fn_8021B32C
    virtual int Slot84(void);                               // fn_8021B3A0
    virtual const char* Slot88(void) { return label; }      // inline: fn_80229B70
    const char* label;           // 0x254
    unsigned int unknown258, unknown25C, unknown260;
    int* value;                  // 0x264
    char text[0x100];            // 0x268
};

struct RotatingChoiceDescriptorNew;
class CustomText : public StaticText {  /* Class name unproven (allocation tag "CustomText"); vtable lbl_8033F180 */
public:
    CustomText(int x, int y, const char* label, int* value, int width);  // stripped
    CustomText(RotatingChoiceDescriptorNew* desc, const char* label, int* value);  // fn_8021B460
    virtual ~CustomText(void);                              // fn_8021B8AC
    virtual void Draw(void);                              // fn_8021B944
    virtual int Width(void) { return 0; }                  // inline: fn_80229B68
    int resource;                // 0x368
    unsigned char mode;          // 0x36C
    unsigned char pad36D[3];
    UIContext* pose;             // 0x370
};

// Concrete widgets defined in widgets.cpp and built by uiapi's factory. Names are the retail allocation tags
// passed to operator new (class names unproven). Declared in reverse retail .data order (vtables come out reversed).
class Column : public UIWidget {  /* Class name unproven (allocation tag "Column"); vtable lbl_8033F0FC */
public:
    Column(FormattedChoiceDescriptor* desc, UITable* provider, int column);  // fn_8021B9AC
    virtual ~Column(void);  // fn_8021BBA0
    virtual void Draw(void);  // fn_8021BC20
    int style_id;                    // 0x244
    unsigned char gap248[8];     // 0x248
    int rowHeight;               // 0x250
    UITable* list;               // 0x254
    gArtSet* image;                 // 0x258
    int column, iconOffset;      // 0x25C
};

class ColorRect : public UIWidget {  /* Class name unproven; vtable lbl_8033F078 (no constructor in widgets.cpp) */
public:
    virtual void DrawCanvas(void* context);          // fn_8021B3BC (implicit dtor fn_802292D8)
    int rectX, rectY, rectW, rectH;              // 0x244
    int color;                                   // 0x254
};

struct Font;
class RichCaption : public UIWidget {  /* Class name unproven; vtable lbl_8033EFF4 (no constructor in widgets.cpp) */
public:
    inline virtual ~RichCaption(void);           // defined in widgets.cpp: TU-end copy fn_80229B78
    virtual void DrawCanvas(void* context);          // fn_8021BD48
    inline virtual void Update(void);            // defined in widgets.cpp: TU-end copy fn_80229BE8
    const char* label;                           // 0x244
    char text[256];                              // 0x248
    Font* renderer;                              // 0x348
};

class Numeric : public UILabel {  /* Class name unproven (allocation tag "Numeric"); vtable lbl_8033EF68 */
public:
    Numeric(int x, int y, float* value, float scale, const char* format, float bias, int style_id);  // fn_8021BD98 (implicit dtor fn_8022927C)
    virtual void PropertyChanged(int key, void* data);              // fn_8021BEBC
    virtual const char* Slot88(void) { return text; }      // inline: fn_80229C9C
    float scale, bias;           // 0x254
    float* value;                // 0x25C
    const char* format;          // 0x260
    char text[0x50];             // 0x264
};

class SpinCtl : public UILabel {  /* Class name unproven (allocation tag "SpinCtl"); vtable lbl_8033EEDC */
public:
    SpinCtl(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY);  // fn_8021BEC0 (implicit dtor fn_80229220)
    virtual void OnAddedToWindow(void);                             // fn_8021BF90
    virtual void Draw(void);                             // fn_8021BFEC
    virtual int HandleKey(int key);                           // fn_8021C18C
    virtual void PropertyChanged(int key, void* data);              // fn_8021C128
    virtual int Slot84(void);                              // fn_8021C318
    virtual const char* Slot88(void) { return text; }      // inline: fn_80229CA4
    char text[80];               // 0x254
    OptionValue* target;  // 0x2A4
    int* focus;                  // 0x2A8
    int token, left, right, lineY;  // 0x2AC
};

class SpinText : public UILabel {  /* Class name unproven (allocation tag "SpinText"); vtable lbl_8033EE50 */
public:
    SpinText(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY, const char* label, int alignment);  // fn_8021C344 (implicit dtor fn_802291C4)
    virtual void OnAddedToWindow(void);                             // fn_8021C478
    virtual void Draw(void);                             // fn_8021C4D4
    virtual int HandleKey(int key);                           // fn_8021C730
    virtual void PropertyChanged(int key, void* data);              // fn_8021C6CC
    virtual int Slot84(void);                              // fn_8021C974
    virtual const char* Slot88(void) { return text; }      // inline: fn_80229CAC
    char text[80];               // 0x254
    OptionValue* target;  // 0x2A4
    int* focus;                  // 0x2A8
    int token, left, right, lineY;  // 0x2AC
    int labelLeft, labelRight, label_style_id;  // 0x2BC
    const char* label;           // 0x2C8
    int side;                    // 0x2CC
    bool showArrows;             // 0x2D0
};

class SpinArrow : public UIArrowButton {  /* Class name unproven (allocation tag "SpinArrow"); vtable lbl_8033EDC8 */
public:
    SpinArrow(int x, int y, gArtSet* handle, int direction, OptionValue* target);  // fn_8021C97C (implicit dtor fn_80229168)
    virtual void Slot84(void);                   // fn_8021C9D8
    OptionValue* target;        // 0x254
    int direction;               // 0x258
};

class SpinSldr : public UIWidget {  /* Class name unproven (allocation tag "SpinSldr"); vtable lbl_8033ED44 */
public:
    SpinSldr(int x, int y, int dx, int dy, OptionValue* provider);  // fn_8021CA0C
    virtual ~SpinSldr(void);  // fn_8021CAD4
    virtual void DrawCanvas(void* context);  // fn_8021CB4C
    virtual void Draw(void);  // fn_8021CBBC
    virtual void PressPrimary(int a, int b);  // fn_8021CD04
    virtual void ReleasePrimary(int a, int b);  // fn_8021CEAC
    virtual void PointerMove(int x, int y);  // fn_8021CE8C
    unsigned char active;        // 0x244
    OptionValue* provider;  // 0x248
    gArtSet* background;            // 0x24C
    gArtSet* marker;                // 0x250
    int markerWidth;             // 0x254
    float elapsed;               // 0x258
};

class IntNumeric : public UILabel {  /* Class name unproven (allocation tag "IntNumeric"); vtable lbl_8033ECB8 */
public:
    IntNumeric(int x, int y, int* value, float scale, const char* format, float bias, int style_id);  // fn_8021CEEC (implicit dtor fn_8022910C)
    virtual void PropertyChanged(int key, void* data);              // fn_8021D040
    virtual const char* Slot88(void) { return text; }      // inline: fn_80229D5C
    float scale, bias;           // 0x254
    int* value;                  // 0x25C
    const char* format;          // 0x260
    char text[0x50];             // 0x264
};

class MutableMulti : public UILabel {  /* Class name unproven (allocation tag "MutableMulti"); vtable lbl_8033EC2C */
public:
    MutableMulti(int x, int y, int dx, int dy, int text_style_id, MenuWidget* provider);  // fn_8021D7C8
    virtual ~MutableMulti(void) {}                         // inline: TU-end copy fn_80229D64
    virtual void OnAddedToWindow(void);                             // fn_8021D878
    virtual void Draw(void);                             // fn_8021DB58
    virtual int HandleKey(int key);                           // fn_8021D97C
    virtual int Slot84(void);                              // fn_8021D8D4
    virtual const char* Slot88(void);                      // fn_8021D864
    MenuWidget* provider;  // 0x254
    int* focus;                  // 0x258
    int token;                   // 0x25C
    float previousTime, nextTime;  // 0x260
    int style_id;            // 0x268
};

class Multi : public UILabel {  /* Class name unproven (allocation tag "Multi"); vtable lbl_8033EBA0 */
public:
    Multi(int x, int y, int* value, const char* list, int style_id, int first, int second, int arrow_y);  // fn_8021D044
    virtual ~Multi(void);                                   // fn_8021D300
    virtual void OnAddedToWindow(void);                              // fn_8021D154
    virtual void DrawCanvas(void* context);                     // fn_8021D568
    virtual void Draw(void);                              // fn_8021D378
    virtual void PressPrimary(int a, int b);                      // fn_8021D614
    virtual int HandleKey(int key);                            // fn_8021D1F0
    virtual void PropertyChanged(int key, void* data);               // fn_8021D618
    virtual int Slot84(void);                               // fn_8021D1B0
    virtual const char* Slot88(void) { return text; }       // inline: fn_80229DC0
    int* value;                  // 0x254
    int count;                   // 0x258
    int first, second, arrow_y;    // 0x25C
    char text[0x50];             // 0x268
    const char** choices;        // 0x2B8
    int* focus;                  // 0x2BC
    int token;                   // 0x2C0
};

class CustomMulti : public Multi {  /* Class name unproven (allocation tag "CustomMulti"); vtable lbl_8033EB14 */
public:
    CustomMulti(int x, int y, int* value, const char* list, const char* first, int second, int third, int fourth);  // fn_8021D6A0
    virtual ~CustomMulti(void);                             // fn_8021D758
    int resource;                // 0x2C4
};

class StringList;
struct ObservedListViewport;
class ListBox : public UIWidget {  /* Class name unproven (allocation tag "ListBox"); vtable lbl_8033EA90 */
public:
    ListBox(int x, int y, int width, int height, StringList* list, int* selected, ObservedListViewport* view);  // fn_8021E0C0
    virtual ~ListBox(void) {}                  // inline: out-of-line copy fn_8021E884
    virtual void DrawCanvas(void* context);          // fn_8021E3BC
    virtual void Draw(void);                   // fn_8021E51C
    virtual void PressPrimary(int x, int y);           // inline fn_80229DC8
    virtual void ScrollDown(int x, int y);                   // inline fn_80229E34
    virtual void PointerMove(int x, int y);           // fn_8021E1C8
    virtual void ScrollUp(int x, int y);                   // inline fn_80229E74
    virtual void ReleasePrimary(int x, int y);           // inline fn_80229EB4
    virtual int HandleKey(int key);                 // fn_8021E620
    virtual int CanFocus(void);                    // inline fn_80229EC4
    virtual void Update(void);                   // fn_8021E2A0
    StringList* list;            // 0x244
    ObservedListViewport* view;  // 0x248
    int unknown24C, columns, rows, rowHeight;  // 0x24C
    int* selected;               // 0x25C
    int direction;               // 0x260
    float elapsed;               // 0x264
    unsigned char active;        // 0x268
};

class DropdownList : public ListBox {  /* Class name unproven; vtable lbl_8033EA0C (no constructor in widgets.cpp) */
public:
    DropdownList(int x, int y, int w, int h, StringList* list, int* selected);  // stripped
    virtual void DrawCanvas(void* context);          // fn_8021E8DC (implicit dtor fn_802290B0)
    virtual void PressPrimary(int x, int y);           // inline fn_80229DE8
    virtual void PointerMove(int x, int y);           // inline fn_80229E1C
    int width, height;           // 0x26C
};

class Input : public UIWidget {  /* Class name unproven (allocation tag "Input"); vtable lbl_8033E988 */
public:
    Input(int x, int y, int width, int height, char* buffer, int capacity, int stride, int font, bool clear);  // fn_8021EA64
    virtual ~Input(void);                        // fn_8021EB9C
    virtual void DrawCanvas(void* context);          // fn_8021EC1C
    virtual void Draw(void);                   // fn_8021EDA4
    virtual void PressPrimary(int x, int y);           // fn_8021EFE0
    virtual int CanFocus(void);                    // inline fn_80229ECC
    virtual void Hover(void);                   // inline fn_80229ED4
    virtual void Unhover(void);                   // inline fn_80229EF4
    virtual gArtSet* CursorImage(void);                  // inline fn_80229F14
    virtual int HandleKey(int key);                 // fn_8021F06C
    virtual void PropertyChanged(int key, void* data);    // fn_8021F044
    int state, capacity, stride, cursor;  // 0x244
    char unknown254[0x800];      // 0x254
    char* buffer;                // 0xA54
    int font;                    // 0xA58
    gArtSet* first;                 // 0xA5C
    gArtSet* second;                // 0xA60
};

struct Binding;
class CDetect : public UILabel {  /* Class name unproven (allocation tag "CDetect"); vtable lbl_8033E8FC */
public:
    CDetect(int x, int y, const char* action, Binding* value, int style_id);  // fn_8021F394 (implicit dtor fn_80229054)
    virtual void ReleasePrimary(int x, int y);           // fn_8021F4F0
    virtual void Hover(void);                   // inline fn_80229F1C
    virtual void Unhover(void);                   // inline fn_80229F38
    virtual void PropertyChanged(int key, void* data);    // fn_8021F42C
    virtual const char* Slot88(void);            // inline fn_80229F58
    virtual int Slot84(void);                    // inline fn_80229F60
    char buffer[24];             // 0x254
    const char* action;          // 0x26C, what the control does
    Binding* value;              // 0x270
};

class Slider : public UIWidget {  /* Class name unproven (allocation tag "Slider"); vtable lbl_8033E878 */
public:
    Slider(int x, int y, int width, int height, float* value, float minimum, int rate, float maximum);  // fn_8021F678
    virtual ~Slider(void) { ReleaseImage(background); ReleaseImage(marker); }  // inline: TU-end copy fn_80229F78
    virtual void OnAddedToWindow(void);                        // fn_8021F7EC
    virtual void DrawCanvas(void* context);               // fn_8021FC40
    virtual void Draw(void);                        // fn_8021FD68
    virtual void PressPrimary(int x, int y) { dragging = 1; PointerMove(x, y); }  // inline: fn_80229FF0
    virtual void ReleasePrimary(int a, int b) { dragging = 0; }                // inline: fn_8022A008
    virtual void PointerMove(int x, int y);                // fn_8021FA98
    virtual void Hover(void) { if (shown) dirty = 1; hovered = 1; }   // inline: fn_8022A014
    virtual void Unhover(void) { if (shown) dirty = 1; hovered = 0; }   // inline: fn_8022A034
    virtual int HandleKey(int key);                      // fn_8021F848
    bool dragging;               // 0x244
    unsigned char gap245[3];
    float minimum, maximum;      // 0x248
    float* value;                // 0x250
    int rate;                    // 0x254
    bool negative;               // 0x258
    unsigned char gap259[3];
    gArtSet* background;            // 0x25C
    gArtSet* marker;                // 0x260
    int oldX, oldY, oldWidth, oldHeight;  // 0x264
    int* focus;                  // 0x274
    int token;                   // 0x278
};

class SimpleSlider : public UIWidget {  /* Class name unproven (allocation tag "SimpleSlider"); vtable lbl_8033E7F4 */
public:
    SimpleSlider(struct WidgetDesc* desc, float* value, int divisions, float minimum, float maximum);  // fn_8021FF34
    virtual ~SimpleSlider(void);   // fn_8022003C
    virtual void OnAddedToWindow(void);     // fn_8022071C
    virtual void Draw(void);     // fn_802200AC
    virtual int HandleKey(int key);   // fn_802205AC
    float* value;                // 0x244
    float minimum, maximum, step;  // 0x248
    gArtSet* image;                 // 0x254
    int* focus;                  // 0x258
    int token;                   // 0x25C
    float previousTime, nextTime;  // 0x260
};

class ScrollBar : public UIWidget {  /* Class name unproven (allocation tags "VScrollBar"/"HScrollBar"); vtable lbl_8033E770 */
public:
    ScrollBar(int x, int y, int width, int height, void* view, int horizontal);  // fn_80220E48
    virtual ~ScrollBar(void) { ReleaseImage(track); ReleaseImage(marker); }  // inline: TU-end copy fn_8022A054
    virtual void DrawCanvas(void* context);  // fn_80221544
    virtual void Draw(void);           // fn_80221970
    virtual void PressPrimary(int a, int b);   // fn_80220F90
    virtual void ReleasePrimary(int a, int b);   // fn_80221538
    virtual void PointerMove(int x, int y);   // fn_802213A4
    ObservedListViewport* view;  // 0x244
    gArtSet* track;                 // 0x248
    gArtSet* marker;                // 0x24C
    bool dragging;               // 0x250
    int horizontal;                // 0x254
    int grabX, grabY;            // 0x258
};

struct gxCanvas;
class CanvasWidget : public UIWidget {  /* Class name unproven; vtable lbl_8033E6EC (no constructor in widgets.cpp) */
public:
    virtual void DrawCanvas(void* context);          // fn_80220E08 (implicit dtor fn_80228FFC)
    gxCanvas* canvas;                            // 0x244
};

class IntSlider : public UIWidget {  /* Class name unproven (allocation tag "IntSlider"); vtable lbl_8033E668 */
public:
    IntSlider(int x, int y, int width, int height, int* value, int minimum, int maximum);  // fn_80220778
    virtual ~IntSlider(void);                    // fn_80220874
    virtual void OnAddedToWindow(void);                   // fn_802208EC
    virtual void DrawCanvas(void* context);          // fn_80220B5C
    virtual void Draw(void);                   // fn_80220C54
    virtual void PressPrimary(int x, int y);           // fn_80220A50
    virtual void ReleasePrimary(int x, int y);           // fn_80220AFC
    virtual void PointerMove(int x, int y);           // fn_80220B3C
    virtual int HandleKey(int key);                 // fn_80220948
    int Limit(void) const { return maximum - 1; }  // the highest value the slider can take
    int* value;                  // 0x244
    gArtSet* background;            // 0x248
    gArtSet* marker;                // 0x24C
    int minimum, maximum;        // 0x250
    bool dragging;               // 0x258
    unsigned char gap259[3];
    int* focus;                  // 0x25C
    int token;                   // 0x260
};

class MenuGrid : public UIWidget {  /* Class name unproven; vtable lbl_8033E5E4 (no constructor in widgets.cpp) */
public:
    virtual void DrawCanvas(void* context);          // fn_80221F9C (implicit dtor fn_80228FA4)
    virtual void PressPrimary(int x, int y);           // fn_80222120
    virtual void ReleasePrimary(int x, int y);           // fn_80222178
    virtual void PointerMove(int x, int y);           // fn_80222234
    MenuHitTableNew* table;      // 0x244
    unsigned char active;        // 0x248
    int row, column;             // 0x24C
};

class CircleList : public UIWidget {  /* Class name unproven (allocation tag "CircleList"); vtable lbl_8033E560 */
public:
    CircleList(struct WidgetDesc* desc, void* context);  // fn_80222BDC
    virtual ~CircleList(void);                   // fn_80222C8C
    virtual void Draw(void);                   // fn_80222CFC
    StringList* list;            // 0x244
    GTextFont* font;             // 0x248
    unsigned int color;          // 0x24C
    float radius, rate;          // 0x250
};

class StringList;
class BottomBar : public UIWidget {  /* Class name unproven (allocation tag "BottomBar"); vtable lbl_8033E4DC */
public:
    BottomBar(int x, int y, const StringList* list, int* selected);  // fn_802230A4
    virtual ~BottomBar(void);      // fn_80223208
    virtual void Draw(void);     // fn_80223280
    virtual int HandleKey(int key);   // fn_80223760
    virtual void Update(void);     // fn_80223728
    const char* labels[33];        // 0x244
    int count;                     // 0x2C8
    int* selected;                 // 0x2CC
    bool available[33];            // 0x2D0
    float widths[33];              // 0x2F4
    int icons[33];                 // 0x378
    GTextFont* font;               // 0x3FC
    float period, scale, speed;    // 0x400
    float first, second, pulse;    // 0x40C
    unsigned char gap418[4];       // 0x418
    bool locked;                   // 0x41C
};

class BarTab : public BottomBar {  /* Class name unproven (allocation tag "BarTab"); vtable lbl_8033E458 */
public:
    BarTab(int x, int y, void* model, int* watched);  // fn_80223800 (implicit dtor fn_80228F4C)
    virtual void Open(void);                   // fn_80223880
    virtual void Draw(void);                   // fn_80223A58
    virtual int HandleKey(int key);                 // fn_802239C8
    virtual int CanFocus(void);                    // fn_80223AAC
    virtual void PropertyChanged(int key, void* data);    // fn_802238D0
    int* watched;                // 0x420
};

class CycleList;
class MenuImage : public UIWidget {  /* Class name unproven (allocation tag "MenuImage"); vtable lbl_8033E3D4 */
public:
    MenuImage(WidgetDesc* desc, void* context);  // fn_80223AB4
    virtual ~MenuImage(void);  // fn_80223B94
    virtual void Draw(void);  // fn_80223C20
    virtual void Update(void);  // fn_80223CC4
    float x, y;                  // 0x244
    int selected;                // 0x24C
    gArtSet* image;                 // 0x250
    float width, height, alpha;  // 0x254
    UIContext* asset;            // 0x260
    CycleList* list;             // 0x264
};
struct MovieInfo;

class MovieWidget : public UIWidget {  /* Class name unproven (allocation tag "MovieWidget"); vtable lbl_8033E350 */
public:
    MovieWidget(struct WidgetDesc* desc, const char* name);  // fn_80223CF0
    virtual ~MovieWidget(void);                  // fn_80223FAC
    virtual void Draw(void);                   // fn_8022419C
    virtual void Update(void);                   // fn_80224028
    virtual void UpdateBackground(void);                   // fn_80224160
    float x, y, width, height;   // 0x244
    MovieInfo* movie;            // 0x254
    const char* name;            // 0x258
    bool notify;                 // 0x25C
    int (*callback)(void*);      // 0x260
    void* context;               // 0x264
};

class DynamicLoadBackground : public UIWidget {  /* Class name unproven (allocation tag "DynamicLoadBackground"); vtable lbl_8033E2CC */
public:
    DynamicLoadBackground(WidgetDesc* desc);  // fn_802241C8
    virtual ~DynamicLoadBackground(void);  // fn_802242A4
    virtual void Draw(void);  // fn_80224328
    float x, y, width, height;   // 0x244
    gArtSet* image;                 // 0x254
};
class FadeButton : public UIWidget {  /* Class name unproven (allocation tag "FadeButton"); vtable lbl_8033E248 */
public:
    FadeButton(void* context, WidgetDesc* desc, int (*callback)(void*) , int* frame);  // fn_8022435C
    virtual ~FadeButton(void);  // fn_802244C8
    virtual void OnAddedToWindow(void);  // fn_8022455C
    virtual void Draw(void);  // fn_802248FC
    virtual int HandleKey(int key);  // fn_80224A38
    virtual int Slot6C(int key);  // fn_80224B0C
    virtual void PropertyChanged(int key, void* value);  // fn_80224864
    virtual void Update(void);  // fn_802245C8
    int frame, mode;             // 0x244
    float elapsed;               // 0x24C
    void* context;               // 0x250
    int token;                   // 0x254
    int* focus;                  // 0x258
    int (*callback)(void*);      // 0x25C
    bool active, pressed;        // 0x260
    int speed;                   // 0x264
    float alpha, blend;          // 0x268
    float x, y, width, height;   // 0x270
    gArtSet* image;                 // 0x280
    UIContext* asset;            // 0x284
    UIContext* scope;            // 0x288
};

class TextBox : public UIWidget {  /* Class name unproven (allocation tag "TextBox"); vtable lbl_8033E1C4 */
public:
    TextBox(int context, WidgetDesc* desc);  // fn_80224B54
    virtual ~TextBox(void);  // fn_80224D40
    virtual void Draw(void);  // fn_80224E74
    int context;                 // 0x244
    GTextFont* font;             // 0x248
    int style, flags;            // 0x24C
    float scale;                 // 0x254
    unsigned char localized;     // 0x258
    char text[64];               // 0x259
    bool owned;                  // 0x299
    UIContext* asset;            // 0x29C
};

class ButtonList : public UIWidget {  /* Class name unproven (allocation tag "ButtonList"); vtable lbl_8033E140 */
public:
    ButtonList(CycleList* list, struct WidgetDesc* desc);  // fn_8022553C
    virtual ~ButtonList(void);     // fn_80225828
    virtual void OnAddedToWindow(void);     // fn_802258C8
    virtual void Draw(void);     // fn_80225B6C
    virtual int HandleKey(int key);   // fn_802263CC
    virtual int Slot6C(int key);   // fn_80226528
    virtual void Update(void);     // fn_80225918
    CycleList* list;       // 0x244
    GTextFont* font;             // 0x248
    int count;                   // 0x24C
    float stamp, x, y, lineHeight;  // 0x250
    float period, upper, lower;  // 0x260
    float elapsed, nextStamp;    // 0x26C
    int direction;               // 0x274
    RollingRow* rows;            // 0x278
    int* focus;                  // 0x27C
    int token;                   // 0x280
};

class RotImage : public UIWidget {  /* Class name unproven (allocation tag "RotImage"); vtable lbl_8033E0BC */
public:
    RotImage(WidgetDesc* desc);  // fn_802269A8
    virtual ~RotImage(void);  // fn_80226AD0
    virtual void Draw(void);  // fn_80226B6C
    gArtSet* image;                 // 0x244
    UIContext* asset;            // 0x248
    float x, y, height, width;   // 0x24C
    int value;                   // 0x25C
};
class ControlButton : public UIWidget {  /* Class name unproven (allocation tag "ControlButton"); vtable lbl_8033E038 */
public:
    ControlButton(struct WidgetDesc* desc);  // fn_80226CBC
    virtual ~ControlButton(void);            // fn_80226F00
    virtual void Draw(void);               // fn_80226F94
    gArtSet* image;              // 0x244
    float x, y, height, width;   // 0x248
    int mode;                    // 0x258
    UIContext* matrix;           // 0x25C
    bool owned;                  // 0x260
};

class ColorBackground : public UIWidget {  /* Class name unproven (allocation tag "ColorBackground"); vtable lbl_8033DFB4 */
public:
    ColorBackground(WidgetDesc* desc);  // fn_802270DC
    virtual ~ColorBackground(void);  // fn_80227244
    virtual void Draw(void);  // fn_802272D4
    float x, y, width, height;   // 0x244
    int texture;                 // 0x254
    float rate, stamp;           // 0x258
    UIContext* asset;            // 0x260
    bool increasing;             // 0x264
    float blend, angle;          // 0x268
    bool reverse;                // 0x270
};
class TopTabDisplay : public UIWidget {  /* Class name unproven (allocation tag "TopTabDisplay"); vtable lbl_8033DF30 */
public:
    TopTabDisplay(void* first, struct WidgetDesc* desc, void* second);  // fn_80227E84
    virtual ~TopTabDisplay(void);  // fn_80227F5C
    virtual void Draw(void);     // fn_80228010
    bool fixedOrigin;            // 0x244
    NameList* list;              // 0x248
    const char* title;           // 0x24C
    GTextFont* font;             // 0x250
    gArtSet* frame;              // 0x254
    gArtSet* panel;              // 0x258
};

class TabBox : public UIWidget {  /* Class name unproven (allocation tag "TabBox"); vtable lbl_8033DEAC */
public:
    TabBox(WidgetDesc* desc);  // fn_80227D00
    virtual ~TabBox(void);  // fn_80227D64
    virtual void Draw(void);  // fn_80227DE8
    gArtSet* image;              // 0x244
};

class SwfAnim;
class DynoTex;
class UISW2Movie : public UIWidget {  /* Class name unproven (allocation tag "UISW2Movie"); vtable lbl_8033DE28 */
public:
    UISW2Movie(struct WidgetDesc* desc, SwfAnim* movie);  // fn_80228418
    virtual ~UISW2Movie(void);   // fn_802284BC
    virtual void Draw(void);   // fn_8022854C
    virtual void Update(void);   // fn_80228554
    SwfAnim* animation;          // 0x244
    unsigned char owned;         // 0x248
};

class DynoTexWidget : public UIWidget {  /* Class name unproven (allocation tag "DynoTexWidget"); vtable lbl_8033DDA4 */
public:
    DynoTexWidget(struct WidgetDesc* desc, DynoTex* texture, int* frame);  // fn_8022855C
    virtual ~DynoTexWidget(void) {}  // inline: its copy fn_8022A0CC follows the TU's code
    virtual void Draw(void);       // fn_802285B8
    DynoTex* texture;                // 0x244
    int* frame;                      // 0x248
};

class MenuCustomView;
class ModelWidget : public UIWidget {  /* Class name unproven (allocation tag "ModelWidget"); vtable lbl_8033DD20 */
public:
    ModelWidget(struct WidgetDesc* desc, const char* name);                          // fn_802286E4: builds a default view
    ModelWidget(struct WidgetDesc* desc, MenuCustomView* target, const char* name);  // fn_8022886C
    virtual ~ModelWidget(void);  // fn_802288E0
    virtual void Open(void);   // fn_8022897C
    virtual void Close(void);   // fn_80228DAC
    virtual void Draw(void);   // fn_80228A84
    virtual void Slot2C(void);   // fn_80228A6C
    virtual int HandleKey(int key); // fn_80228D90
    virtual void Update(void);   // fn_80228994
    virtual void UpdateBackground(void);   // fn_80228A38
    const char* name;            // 0x244
    char lastName[32];           // 0x248
    MenuCustomView* target;      // 0x268
    unsigned char owned;         // 0x26C
    unsigned char pad26D[3];
    int viewX, viewY, viewWidth, viewHeight;  // 0x270: the widget's place in screen pixels
};

#endif
