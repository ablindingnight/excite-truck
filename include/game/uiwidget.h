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
    UIWidget(int l, int t, int r, int b, int k);
    UIWidget(struct UIDesc* desc);
    virtual ~UIWidget(void);
    virtual void Open(void) {}             // 0x0C
    virtual void Close(void) {}             // 0x10
    virtual void OnAddedToWindow(void) {}             // 0x14
    virtual int FocusId(void) { return -1; }  // 0x18
    virtual void MoveTo(int x, int y);       // 0x1C: move to (x, y)
    virtual void MoveBy(int x, int y);     // 0x20: move by (dx, dy)
    virtual void DrawCanvas(void* );      // 0x24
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
    virtual int HandleKey(int );             // 0x64
    virtual int CanFocus(void) { return 0; }   // 0x68
    virtual int Slot6C(int key) { return 0; }  // 0x6C
    virtual int HitTest(int x, int y) {       // 0x70: hit test
        return x >= left && x < right && y >= top && y < bottom;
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

// A widget that drags its window by its stored offset (no constructor in widgets.cpp, so the
// table is emitted for its key function). Class name unproven; declared before UILabel (its vtable follows UILabel's).
class UIDragArea : public UIWidget {  /* Class name unproven */
public:
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int a, int b) { enabled = 0; }
    virtual void PointerMove(int x, int y);
    int offsetX, offsetY;        // 0x244
    unsigned char enabled;       // 0x24C
};

// Text label base of the "choice"/caption widgets (abstract): draws Slot88()'s text with
// Slot84()'s frame. Class and slot names unproven; widgets call the native UILabel methods.
class UILabel : public UIWidget {  /* Class name unproven */
public:
    UILabel(int x, int y, int width, int style_id, int dx, int dy);
    virtual ~UILabel(void) {}
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual int Slot84(void);                 // frame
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

    virtual int Hit(int x, int y, int testX, int testY) {                      // tests Rect
        int left, top, right, bottom;
        Rect(x, y, &left, &top, &right, &bottom);
        return testX >= left && testX < right && testY >= top && testY < bottom;
    }
    virtual int Frames(void) { return 1; }
};

struct Background;
struct MenuHitTableNew;
class NameList;
struct RollingRow;
class UIContext;
struct GTextFont;

// widgets.cpp's image drawers (lbl_8033F998 / 9BC / 9E0). uiapi's make_image builds AnimationPrefix and ImagePrefix.
// Declared in reverse .data order: MWCC emits vtables in reverse class declaration order.
class ResourcePrefix : public UIImage {  /* Class name unproven */
public:
    ResourcePrefix(const char* path, const char* label);
    virtual ~ResourcePrefix(void);
    virtual void Draw(int x, int y, int , unsigned int );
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
    AnimationPrefix(const char* path, int w, int h);  // "iimg"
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

// A widget drawn by an owned child image (class name unproven). Its MoveBy, Slot28 and HitTest and its
// subclasses' small slots are inline members defined in widgets.cpp (the TU-end copies).
class UIImageButton : public UIWidget {  /* Class name unproven */
public:
    UIImageButton(int x, int y, int kind, int dx, int dy, UIImage* child);
    virtual ~UIImageButton(void);                // deletes the child
    virtual void MoveTo(int x, int y);
    virtual int HitTest(int x, int y);
    virtual void Draw(void);
    virtual void MoveBy(int dx, int dy);
    virtual void Slot84(void);
    virtual int Slot88(void);                    // the draw state
    UIImage* child;          // 0x244
    int posX, posY, kind;        // 0x248
};

class IButton : public UIImageButton {  /* Class name unproven (allocation tag "IButton") */
public:
    IButton(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*), unsigned char a, unsigned char b);
    virtual ~IButton(void) {}
    virtual void PressPrimary(int , int );
    virtual void ReleasePrimary(int , int );
    virtual int Slot88(void);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void Update(void);
    unsigned char active, unknown255, flag256, activate_while_held;  // 0x254
    int (*callback)(void*);      // 0x258
    void* context;               // 0x25C
};

class MenuBtn : public IButton {  /* Class name unproven (allocation tag "MenuBtn") */
public:
    MenuBtn(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*));
    virtual void OnAddedToWindow(void);
    virtual void PressPrimary(int , int );
    virtual void ReleasePrimary(int , int );
    virtual int HandleKey(int key);
    virtual int Slot6C(int key);
    virtual int Slot88(void);
    int token;                   // 0x260
    int* focus;                  // 0x264
};

// The first UILabel subclass; declared after the image prefixes so its vtable comes out before theirs.
class CheckBox : public UILabel {  /* Class name unproven (allocation tag "CheckBox") */
public:
    CheckBox(int x, int y, const char* text, unsigned char* flag, int style_id);
    virtual void PressPrimary(int a, int b) { *(bool*)flag = !*(bool*)flag; }
    virtual void Hover(void) { if (shown) dirty = 1; hovered = 1; }
    virtual void Unhover(void) { if (shown) dirty = 1; hovered = 0; }
    virtual int HandleKey(int key);
    virtual const char* Slot88(void) { return text; }
    virtual int Slot84(void) { int mode = 0; if (hovered) mode = 2; return (flag[0] != 0) | mode; }
    unsigned char* flag;         // 0x254
    char text[0x100];            // 0x258
};

struct FormattedChoiceDescriptor;
class UITable;

// Animated arrow/step button (abstract: Slot84 is the press action). Class name unproven.
// Its in-class-declared PressPrimary/40/58/5C/70 are inline, defined in widgets.cpp (TU-end copies fn_80229CB4..D3C).
class UIArrowButton : public UIWidget {  /* Class name unproven */
public:
    UIArrowButton(int x, int y, gArtSet* handle);
    virtual ~UIArrowButton(void) {}
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int , int );
    virtual void ReleasePrimary(int , int );
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual int HitTest(int x, int y);
    virtual void Update(void);
    virtual void Slot84(void) = 0;               // the press action
    unsigned char active, pad245[3];             // 0x244
    float elapsed, period;                       // 0x248
    gArtSet* handle;                                // 0x250
};

class ArrowBtn : public UIArrowButton {  /* Class name unproven (allocation tag "ArrowBtn") */
public:
    ArrowBtn(int x, int y, float* watched, int option, int mode, gArtSet* handle, float low, float high);
    virtual void Slot84(void);
    float* watched;              // 0x254
    float low, high;             // 0x258
    int option, mode;            // 0x260
};

class IntArrowBtn : public UIArrowButton {  /* Class name unproven (allocation tag "IntArrowBtn") */
public:
    IntArrowBtn(int x, int y, int* watched, int low, int high, int step, gArtSet* handle);
    virtual void Slot84(void);
    int* watched;                // 0x254
    int low, high, step;         // 0x258
};

struct ObservedScrollState;
class ScrollBtn : public UIArrowButton {  /* Class name unproven (allocation tag "ScrollBtn") */
public:
    ScrollBtn(int x, int y, ObservedScrollState* state, int direction, gArtSet* handle);
    virtual void Slot84(void);
    int direction;               // 0x254
    ObservedScrollState* state;  // 0x258
};

class gText : public UIImageButton {  /* Class name unproven (allocation tags "gText"/"imgstamproll") */
public:
    gText(int x, int y, int width, UIImage* value, void* watched);
    virtual ~gText(void);                        // empty
    virtual int Slot88(void);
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

class ArtWidget : public UIWidget {  /* Class name unproven (allocation tag "ArtWidget") */
public:
    ArtWidget(struct UIDesc* desc, const char* text, void* value);
    virtual ~ArtWidget(void);
    virtual void DrawCanvas(void* context) {}
    virtual void Draw(void);
    virtual void Update(void);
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

class BackWidget : public UIWidget {  /* Class name unproven (allocation tag "BackWidget") */
public:
    BackWidget(const char* textureName, unsigned char a, unsigned char b, int option, float amount);
    virtual ~BackWidget(void);                   // empty: no vptr store
    virtual void Open(void);
    virtual void Close(void);
    virtual void DrawCanvas(void* context) {}
    virtual void Draw(void);
    Background* active;          // 0x244
    const char* textureName;     // 0x248
    float amount;                // 0x24C
    unsigned char flag250, flag251;  // 0x250
    int option;                  // 0x254
};

class RadioButton : public UIImageButton {  /* Class name unproven (allocation tags "RadioButton"/"BRadioButton") */
public:
    RadioButton(int x, int y, int kind, void* watched, UIImage* child);
    virtual void Open(void);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void PressPrimary(int , int );
    virtual int HandleKey(int key);
    virtual int Slot88(void);
    int* watched;                // 0x254
    int value;                   // 0x258
};

class TabButton : public UIImageButton {  /* Class name unproven (allocation tags "TabButton"/"BTabButton") */
public:
    TabButton(int x, int y, int kind, void* watched, UIImage* child);
    virtual void Open(void);
    virtual void Draw(void);
    virtual void Focus(void);
    virtual void PressPrimary(int , int );
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void PropertyChanged(int mode, void* );
    virtual int Slot88(void);
    int* watched;                // 0x254
    int value;                   // 0x258
};

class StaticText : public UILabel {  /* Class name unproven (allocation tag "StaticText") */
public:
    StaticText(int x, int y, const char* label, int style_id, int* value, int width);
    virtual ~StaticText(void) {}
    virtual void Update(void);
    virtual int Slot84(void);
    virtual const char* Slot88(void) { return label; }
    const char* label;           // 0x254
    unsigned int unknown258, unknown25C, unknown260;
    int* value;                  // 0x264
    char text[0x100];            // 0x268
};

struct RotatingChoiceDescriptorNew;
class CustomText : public StaticText {  /* Class name unproven (allocation tag "CustomText") */
public:
    CustomText(int x, int y, const char* label, int* value, int width);  // stripped
    CustomText(RotatingChoiceDescriptorNew* desc, const char* label, int* value);
    virtual ~CustomText(void);
    virtual void Draw(void);
    virtual int Width(void) { return 0; }
    int resource;                // 0x368
    unsigned char mode;          // 0x36C
    unsigned char pad36D[3];
    UIContext* pose;             // 0x370
};

// Concrete widgets defined in widgets.cpp and built by uiapi's factory. Names are the retail allocation tags
// passed to operator new (class names unproven). Declared in reverse retail .data order (vtables come out reversed).
class Column : public UIWidget {  /* Class name unproven (allocation tag "Column") */
public:
    Column(FormattedChoiceDescriptor* desc, UITable* provider, int column);
    virtual ~Column(void);
    virtual void Draw(void);
    int style_id;                    // 0x244
    unsigned char gap248[8];     // 0x248
    int rowHeight;               // 0x250
    UITable* list;               // 0x254
    gArtSet* image;                 // 0x258
    int column, iconOffset;      // 0x25C
};

class ColorRect : public UIWidget {  /* Class name unproven (no constructor in widgets.cpp) */
public:
    virtual void DrawCanvas(void* context);
    int rectX, rectY, rectW, rectH;              // 0x244
    int color;                                   // 0x254
};

struct Font;
class RichCaption : public UIWidget {  /* Class name unproven (no constructor in widgets.cpp) */
public:
    inline virtual ~RichCaption(void);           // defined in widgets.cpp: TU-end copy fn_80229B78
    virtual void DrawCanvas(void* context);
    inline virtual void Update(void);            // defined in widgets.cpp: TU-end copy fn_80229BE8
    const char* label;                           // 0x244
    char text[256];                              // 0x248
    Font* renderer;                              // 0x348
};

class Numeric : public UILabel {  /* Class name unproven (allocation tag "Numeric") */
public:
    Numeric(int x, int y, float* value, float scale, const char* format, float bias, int style_id);
    virtual void PropertyChanged(int , void* );
    virtual const char* Slot88(void) { return text; }
    float scale, bias;           // 0x254
    float* value;                // 0x25C
    const char* format;          // 0x260
    char text[0x50];             // 0x264
};

class SpinCtl : public UILabel {  /* Class name unproven (allocation tag "SpinCtl") */
public:
    SpinCtl(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int , void* );
    virtual int Slot84(void);
    virtual const char* Slot88(void) { return text; }
    char text[80];               // 0x254
    OptionValue* target;  // 0x2A4
    int* focus;                  // 0x2A8
    int token, left, right, lineY;  // 0x2AC
};

class SpinText : public UILabel {  /* Class name unproven (allocation tag "SpinText") */
public:
    SpinText(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY, const char* label, int alignment);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int , void* );
    virtual int Slot84(void);
    virtual const char* Slot88(void) { return text; }
    char text[80];               // 0x254
    OptionValue* target;  // 0x2A4
    int* focus;                  // 0x2A8
    int token, left, right, lineY;  // 0x2AC
    int labelLeft, labelRight, label_style_id;  // 0x2BC
    const char* label;           // 0x2C8
    int side;                    // 0x2CC
    bool showArrows;             // 0x2D0
};

class SpinArrow : public UIArrowButton {  /* Class name unproven (allocation tag "SpinArrow") */
public:
    SpinArrow(int x, int y, gArtSet* handle, int direction, OptionValue* target);
    virtual void Slot84(void);
    OptionValue* target;        // 0x254
    int direction;               // 0x258
};

class SpinSldr : public UIWidget {  /* Class name unproven (allocation tag "SpinSldr") */
public:
    SpinSldr(int x, int y, int dx, int dy, OptionValue* provider);
    virtual ~SpinSldr(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    unsigned char active;        // 0x244
    OptionValue* provider;  // 0x248
    gArtSet* background;            // 0x24C
    gArtSet* marker;                // 0x250
    int markerWidth;             // 0x254
    float elapsed;               // 0x258
};

class IntNumeric : public UILabel {  /* Class name unproven (allocation tag "IntNumeric") */
public:
    IntNumeric(int x, int y, int* value, float scale, const char* format, float bias, int style_id);
    virtual void PropertyChanged(int , void* );
    virtual const char* Slot88(void) { return text; }
    float scale, bias;           // 0x254
    int* value;                  // 0x25C
    const char* format;          // 0x260
    char text[0x50];             // 0x264
};

class MutableMulti : public UILabel {  /* Class name unproven (allocation tag "MutableMulti") */
public:
    MutableMulti(int x, int y, int dx, int dy, int text_style_id, MenuWidget* provider);
    virtual ~MutableMulti(void) {}
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int Slot84(void);
    virtual const char* Slot88(void);
    MenuWidget* provider;  // 0x254
    int* focus;                  // 0x258
    int token;                   // 0x25C
    float previousTime, nextTime;  // 0x260
    int style_id;            // 0x268
};

class Multi : public UILabel {  /* Class name unproven (allocation tag "Multi") */
public:
    Multi(int x, int y, int* value, const char* list, int style_id, int first, int second, int arrow_y);
    virtual ~Multi(void);
    virtual void OnAddedToWindow(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int , int );
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int , void* );
    virtual int Slot84(void);
    virtual const char* Slot88(void) { return text; }
    int* value;                  // 0x254
    int count;                   // 0x258
    int first, second, arrow_y;    // 0x25C
    char text[0x50];             // 0x268
    const char** choices;        // 0x2B8
    int* focus;                  // 0x2BC
    int token;                   // 0x2C0
};

class CustomMulti : public Multi {  /* Class name unproven (allocation tag "CustomMulti") */
public:
    CustomMulti(int x, int y, int* value, const char* list, const char* first, int second, int third, int fourth);
    virtual ~CustomMulti(void);
    int resource;                // 0x2C4
};

class StringList;
struct ObservedListViewport;
class ListBox : public UIWidget {  /* Class name unproven (allocation tag "ListBox") */
public:
    ListBox(int x, int y, int width, int height, StringList* list, int* selected, ObservedListViewport* view);
    virtual ~ListBox(void) {}
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual void ScrollDown(int , int );
    virtual void PointerMove(int unusedX, int y);
    virtual void ScrollUp(int , int );
    virtual void ReleasePrimary(int , int );
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void Update(void);
    StringList* list;            // 0x244
    ObservedListViewport* view;  // 0x248
    int unknown24C, columns, rows, rowHeight;  // 0x24C
    int* selected;               // 0x25C
    int direction;               // 0x260
    float elapsed;               // 0x264
    unsigned char active;        // 0x268
};

class DropdownList : public ListBox {  /* Class name unproven (no constructor in widgets.cpp) */
public:
    DropdownList(int x, int y, int w, int h, StringList* list, int* selected);  // stripped
    virtual void DrawCanvas(void* context);
    virtual void PressPrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    int width, height;           // 0x26C
};

class Input : public UIWidget {  /* Class name unproven (allocation tag "Input") */
public:
    Input(int x, int y, int width, int height, char* buffer, int capacity, int stride, int font, bool clear);
    virtual ~Input(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual int CanFocus(void);
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual gArtSet* CursorImage(void);
    virtual int HandleKey(int key);
    virtual void PropertyChanged(int , void* );
    int state, capacity, stride, cursor;  // 0x244
    char unknown254[0x800];      // 0x254
    char* buffer;                // 0xA54
    int font;                    // 0xA58
    gArtSet* first;                 // 0xA5C
    gArtSet* second;                // 0xA60
};

struct Binding;
class CDetect : public UILabel {  /* Class name unproven (allocation tag "CDetect") */
public:
    CDetect(int x, int y, const char* action, Binding* value, int style_id);
    virtual void ReleasePrimary(int , int );
    virtual void Hover(void);
    virtual void Unhover(void);
    virtual void PropertyChanged(int , void* );
    virtual const char* Slot88(void);
    virtual int Slot84(void);
    char buffer[24];             // 0x254
    const char* action;          // 0x26C, what the control does
    Binding* value;              // 0x270
};

class Slider : public UIWidget {  /* Class name unproven (allocation tag "Slider") */
public:
    Slider(int x, int y, int width, int height, float* value, float minimum, int rate, float maximum);
    virtual ~Slider(void) { ReleaseImage(background); ReleaseImage(marker); }
    virtual void OnAddedToWindow(void);
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y) { dragging = 1; PointerMove(x, y); }
    virtual void ReleasePrimary(int a, int b) { dragging = 0; }
    virtual void PointerMove(int x, int y);
    virtual void Hover(void) { if (shown) dirty = 1; hovered = 1; }
    virtual void Unhover(void) { if (shown) dirty = 1; hovered = 0; }
    virtual int HandleKey(int key);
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

class SimpleSlider : public UIWidget {  /* Class name unproven (allocation tag "SimpleSlider") */
public:
    SimpleSlider(struct UIDesc* desc, float* value, int divisions, float minimum, float maximum);
    virtual ~SimpleSlider(void);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    float* value;                // 0x244
    float minimum, maximum, step;  // 0x248
    gArtSet* image;                 // 0x254
    int* focus;                  // 0x258
    int token;                   // 0x25C
    float previousTime, nextTime;  // 0x260
};

class ScrollBar : public UIWidget {  /* Class name unproven (allocation tags "VScrollBar"/"HScrollBar") */
public:
    ScrollBar(int x, int y, int width, int height, void* view, int horizontal);
    virtual ~ScrollBar(void) { ReleaseImage(track); ReleaseImage(marker); }
    virtual void DrawCanvas(void* context);
    virtual void Draw(void);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int , int );
    virtual void PointerMove(int x, int y);
    ObservedListViewport* view;  // 0x244
    gArtSet* track;                 // 0x248
    gArtSet* marker;                // 0x24C
    bool dragging;               // 0x250
    int horizontal;                // 0x254
    int grabX, grabY;            // 0x258
};

struct gxCanvas;
class CanvasWidget : public UIWidget {  /* Class name unproven (no constructor in widgets.cpp) */
public:
    virtual void DrawCanvas(void* context);
    gxCanvas* canvas;                            // 0x244
};

class IntSlider : public UIWidget {  /* Class name unproven (allocation tag "IntSlider") */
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

class MenuGrid : public UIWidget {  /* Class name unproven (no constructor in widgets.cpp) */
public:
    virtual void DrawCanvas(void* context);
    virtual void PressPrimary(int x, int y);
    virtual void ReleasePrimary(int x, int y);
    virtual void PointerMove(int x, int y);
    MenuHitTableNew* table;      // 0x244
    unsigned char active;        // 0x248
    int row, column;             // 0x24C
};

class CircleList : public UIWidget {  /* Class name unproven (allocation tag "CircleList") */
public:
    CircleList(struct UIDesc* desc, void* list);
    virtual ~CircleList(void);
    virtual void Draw(void);
    StringList* list;            // 0x244
    GTextFont* font;             // 0x248
    unsigned int color;          // 0x24C
    float radius, rate;          // 0x250
};

class BottomBar : public UIWidget {  /* Class name unproven (allocation tag "BottomBar") */
public:
    BottomBar(int x, int y, const StringList* list, int* selectedInput);
    virtual ~BottomBar(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual void Update(void);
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

class BarTab : public BottomBar {  /* Class name unproven (allocation tag "BarTab") */
public:
    BarTab(int x, int y, void* model, int* watched);
    virtual void Open(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int CanFocus(void);
    virtual void PropertyChanged(int mode, void* );
    int* watched;                // 0x420
};

class CycleList;
class MenuImage : public UIWidget {  /* Class name unproven (allocation tag "MenuImage") */
public:
    MenuImage(UIDesc* desc, void* context);
    virtual ~MenuImage(void);
    virtual void Draw(void);
    virtual void Update(void);
    float x, y;                  // 0x244
    int selected;                // 0x24C
    gArtSet* image;                 // 0x250
    float width, height, alpha;  // 0x254
    UIContext* asset;            // 0x260
    CycleList* list;             // 0x264
};
struct MovieInfo;

class MovieWidget : public UIWidget {  /* Class name unproven (allocation tag "MovieWidget") */
public:
    MovieWidget(struct UIDesc* desc, const char* name);
    virtual ~MovieWidget(void);
    virtual void Draw(void);
    virtual void Update(void);
    virtual void UpdateBackground(void);
    float x, y, width, height;   // 0x244
    MovieInfo* movie;            // 0x254
    const char* name;            // 0x258
    bool notify;                 // 0x25C
    int (*callback)(void*);      // 0x260
    void* context;               // 0x264
};

class DynamicLoadBackground : public UIWidget {  /* Class name unproven (allocation tag "DynamicLoadBackground") */
public:
    DynamicLoadBackground(UIDesc* desc);
    virtual ~DynamicLoadBackground(void);
    virtual void Draw(void);
    float x, y, width, height;   // 0x244
    gArtSet* image;                 // 0x254
};
class FadeButton : public UIWidget {  /* Class name unproven (allocation tag "FadeButton") */
public:
    FadeButton(void* context, UIDesc* desc, int (*callback)(void*) , int* frame);
    virtual ~FadeButton(void);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int Slot6C(int key);
    virtual void PropertyChanged(int , void* );
    virtual void Update(void);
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

class TextBox : public UIWidget {  /* Class name unproven (allocation tag "TextBox") */
public:
    TextBox(int context, UIDesc* desc);
    virtual ~TextBox(void);
    virtual void Draw(void);
    int context;                 // 0x244
    GTextFont* font;             // 0x248
    int style, flags;            // 0x24C
    float scale;                 // 0x254
    unsigned char localized;     // 0x258
    char text[64];               // 0x259
    bool owned;                  // 0x299
    UIContext* asset;            // 0x29C
};

class ButtonList : public UIWidget {  /* Class name unproven (allocation tag "ButtonList") */
public:
    ButtonList(CycleList* list, struct UIDesc* desc);
    virtual ~ButtonList(void);
    virtual void OnAddedToWindow(void);
    virtual void Draw(void);
    virtual int HandleKey(int key);
    virtual int Slot6C(int key);
    virtual void Update(void);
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

class RotImage : public UIWidget {  /* Class name unproven (allocation tag "RotImage") */
public:
    RotImage(UIDesc* desc);
    virtual ~RotImage(void);
    virtual void Draw(void);
    gArtSet* image;                 // 0x244
    UIContext* asset;            // 0x248
    float x, y, height, width;   // 0x24C
    int value;                   // 0x25C
};
class ControlButton : public UIWidget {  /* Class name unproven (allocation tag "ControlButton") */
public:
    ControlButton(struct UIDesc* desc);
    virtual ~ControlButton(void);
    virtual void Draw(void);
    gArtSet* image;              // 0x244
    float x, y, height, width;   // 0x248
    int mode;                    // 0x258
    UIContext* matrix;           // 0x25C
    bool owned;                  // 0x260
};

class ColorBackground : public UIWidget {  /* Class name unproven (allocation tag "ColorBackground") */
public:
    ColorBackground(UIDesc* desc);
    virtual ~ColorBackground(void);
    virtual void Draw(void);
    float x, y, width, height;   // 0x244
    int texture;                 // 0x254
    float rate, stamp;           // 0x258
    UIContext* asset;            // 0x260
    bool increasing;             // 0x264
    float blend, angle;          // 0x268
    bool reverse;                // 0x270
};
class TopTabDisplay : public UIWidget {  /* Class name unproven (allocation tag "TopTabDisplay") */
public:
    TopTabDisplay(void* list, struct UIDesc* desc, void* title);
    virtual ~TopTabDisplay(void);
    virtual void Draw(void);
    bool fixedOrigin;            // 0x244
    NameList* list;              // 0x248
    const char* title;           // 0x24C
    GTextFont* font;             // 0x250
    gArtSet* frame;              // 0x254
    gArtSet* panel;              // 0x258
};

class TabBox : public UIWidget {  /* Class name unproven (allocation tag "TabBox") */
public:
    TabBox(UIDesc* desc);
    virtual ~TabBox(void);
    virtual void Draw(void);
    gArtSet* image;              // 0x244
};

class SwfAnim;
class DynoTex;
class UISW2Movie : public UIWidget {  /* Class name unproven (allocation tag "UISW2Movie") */
public:
    UISW2Movie(struct UIDesc* desc, SwfAnim* movie);
    virtual ~UISW2Movie(void);
    virtual void Draw(void);
    virtual void Update(void);
    SwfAnim* animation;          // 0x244
    unsigned char owned;         // 0x248
};

class DynoTexWidget : public UIWidget {  /* Class name unproven (allocation tag "DynoTexWidget") */
public:
    DynoTexWidget(struct UIDesc* desc, DynoTex* texture, int* frame);
    virtual ~DynoTexWidget(void) {}
    virtual void Draw(void);
    DynoTex* texture;                // 0x244
    int* frame;                      // 0x248
};

class MenuCustomView;
class ModelWidget : public UIWidget {  /* Class name unproven (allocation tag "ModelWidget") */
public:
    ModelWidget(struct UIDesc* desc, const char* name);                          // builds a default view
    ModelWidget(struct UIDesc* desc, MenuCustomView* target, const char* name);
    virtual ~ModelWidget(void);
    virtual void Open(void);
    virtual void Close(void);
    virtual void Draw(void);
    virtual void Slot2C(void);
    virtual int HandleKey(int );
    virtual void Update(void);
    virtual void UpdateBackground(void);
    const char* name;            // 0x244
    char lastName[32];           // 0x248
    MenuCustomView* target;      // 0x268
    unsigned char owned;         // 0x26C
    unsigned char pad26D[3];
    int viewX, viewY, viewWidth, viewHeight;  // 0x270: the widget's place in screen pixels
};

#endif
