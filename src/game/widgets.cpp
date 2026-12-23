// Menu widgets (0x80218E98-0x8022A5E4): the widget classes a Window holds - buttons, sliders (SpinSldr),
// multi-choice (Multi), list boxes, text input, art and 3D model views, MovieWidget (menu movies,
// "SW2Movie") - and their fade animations and notifications. Names are guesses apart from the strings.
// Talks to: window, uiapi, uistyle, gtext, gart, image, gxcanvas, swfanim, movieinfo.
#include "game/argb.h"
#include "game/movieinfo.h"
#include "game/res.h"
#include "game/joy.h"
#include "game/vec3_inl.h"

struct gArtSet;
#include "game/mem.h"

struct MovieInfo;

class UIWidget;
class Window;
#include "game/menustate.h"
#include "game/vidsetup.h"
#include "game/locale.h"
#include <string.h>
#include <stddef.h>
#include "game/common.h"
#include "game/texture.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/uiapi.h"
#include "game/keybd.h"
#include "game/gtime.h"
#include "game/widgetwin.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rvec.h"
#include "game/menucustomview.h"
#include "game/window.h"
#include "game/uiwidget.h"
#include "game/stringlist.h"
#include "game/uitable.h"
#include "game/gart.h"
#include "game/gxcanvas.h"
#include "game/image.h"
#include "game/uicontext.h"
#include "game/gtext.h"
#include "game/fonttext.h"
#include "game/uidraw.h"
#include "game/ptrint.h"
#include <math.h>
#include "game/clamp01.h"
#include "game/round.h"
#include "game/random.h"
  // uiapi.cpp
// Saves the viewport and sets a new one; the destructor restores it (mrender.cpp).
#include "game/viewport.h"
#include "game/floatops.h"

struct RotatingChoiceDescriptorNew;
// value as a fraction of span, kept between 0 and 1, times screen.
static inline float MapScopeNew(float screen, float value, float span) {
    float fraction = InvLerp(0.0f, span, value);
    fraction = MinF(1.0f, fraction);
    fraction = MaxF(fraction, 0.0f);
    return Lerp(0.0f, screen, fraction);
}
// Anonymous widget-class fragment; no recovered TU or data ownership claim.
#include "game/binding.h"
typedef char BindingSize16[sizeof(Binding) == 16 ? 1 : -1];

// Observed canvas member only; this prefix does not establish the complete widget size.
struct gxCanvas;
// Prefix only. Factory allocation is 0x368 for StaticText and 0x374 for CustomText.
// String storage starts at +0x268; its declared capacity and the unknown fields remain unproved.
extern "C" {
void DrawTabBoxBackground(float x, float y, float width, float height);
void SelectNextNavItem(UIWidget* self);
void UpdateNavigationSelection(UIWidget* self);

void InitializeWidgetFragment(UIWidget* self, int left, int top, int right, int bottom, int kind);
void UpdateWidgetBounds(UILabel* self);

void InitializeWidgetFragment(UIWidget* self, int left, int top, int right, int bottom, int kind);

void UpdateWidgetFadeAnimation(UIWidget* self);
int memcmp(const void*, const void*, size_t);

void SetWidgetSize(UIWidget* self, int width, int height);
int AddWidgetNotify(UIWidget* self, int key, void* value, int bytes);
void FocusNextFromWidget(UIWidget* self);
void ClearWidgetWindowFocus(UIWidget* self);
void FocusPrevFromWidget(UIWidget* self);

inline void WidgetMarkDirty(UIWidget* self) {
    if (self->shown) self->dirty = 1;
}
// Shows the widget and marks it dirty, if it was hidden.
inline void WidgetShow(UIWidget* self) {
    if (!self->shown) {
        self->shown = 1;
        WidgetMarkDirty(self);
    }
}
// Marks the widget dirty and hides it, if it was shown.
inline void WidgetHide(UIWidget* self) {
    if (self->shown) {
        WidgetMarkDirty(self);
        self->shown = 0;
    }
}
void UpdateWidgetFadeAnimation(UIWidget* self);
void FadeInWidget(UIWidget* self, float duration);
void AnimateWidgetFadeOut(UIWidget* self, float duration);


void UpdateWidgetBounds(UILabel* self);

// Window completion takes a signed result; the void* contexts passed to it hold small int results, never pointers.




}


extern "C" {
// Opaque method identities only; held bodies are not reconstructed.

}


struct Background;
extern "C" {

void UpdateBackgroundWidgets(Background* bg);
void DrawBackgroundLayer(Background* bg);
void FreeBackground(Background* bg);
}


extern "C" {

}


extern "C" {
}


extern "C" {
Background* CreateBackgroundWithTexture(const char*, unsigned char, unsigned char, int, float);
}




extern "C" {


}



#include "game/swfanim.h"
#include "game/dynotex.h"
#include "game/keycode.h"


extern "C" {
void CopyClipBounds(const gxCanvas* self, gxClipRect* out);
void SetBoundsFromRect(gxCanvas* self, const gxClipRect* in);
void ClampBoundsToRegion(gxCanvas* self, int left, int top, int right, int bottom);
}

extern "C" {

int sprintf(char*, const char*, ...);
void UpdateNumericDisplay(IntNumeric* self);
void UpdateNumericDisplay(IntNumeric* self);
}


extern "C" {

}


extern "C" {
}


extern "C" {

unsigned int CountNullTerminatedStrings(const char*);
int MakeWidgetToken(int x, int y);
void UpdateChoiceWidgetText(Multi* self);
}


extern "C" {
void UpdateChoiceWidgetText(Multi* self);
}


extern "C" {

}

// Console layout witness: pointer fields are typed; prefix ownership and a 64-bit layout remain open.
extern "C" {
}


#include "game/uistyle.h"
extern "C" {
}


// Moves the first shown row to position, kept between 0 and total - page.
static inline void SetListViewport(ListViewport* view, int position) {
    view->start = position;
    int limit = view->total - view->page;
    if (position > limit) view->start = limit;
    if (view->start < 0) view->start = 0;
}
static inline void SetListViewportValue(int position, ListViewport* view) {
    SetListViewport(view, position);
}
extern "C" {
void UpdateListSelection(ListBox* self);

void UpdateListSelection(ListBox* self);
}


extern "C" {


}


extern "C" {
int MakeWidgetToken(int x, int y);
}

extern "C" {

// Initialize a widget resource from its kind, name and style options.
}

struct RotatingChoiceDescriptorNew {
    u32 first;
    int flags, x, y, width, height, kind;
    float scale;
    char name[0x64];
    u32 option84, gap88, gap8c, option90, option94, gap98, gap9c, gapa0;
    float rx, ry, rz;
};

extern "C" {
// Adds the input vector, turned by the pose's rotation, to the pose's position.
static inline void ChoiceApplyOffsetNew(ValMatrix* pose, const Vec* input) {
    ValVec3 translated;
    MulVecM(&translated, input, pose->rot);
    AddVec3(&pose->pos, pose->pos, translated);
}
}

extern "C" {

}
// 10 times a fraction that falls from 1 to 0 over the 0.3 seconds after the stamp time.
static inline float ObservedArrowOffset(const float* stamp) {
    float now = GetElapsedSeconds();
    float fraction = Ramp(0.3f + *stamp - now, 0.0f, 0.3f);
    return Lerp(0.0f, 10.0f, fraction);
}
// White whose alpha falls from 255 to 0 over the 0.15 seconds after the stamp time.
static inline u32 ObservedArrowColor(const float* stamp) {
    float now = GetElapsedSeconds();
    float fraction = Ramp(now - *stamp, 0.0f, 0.15f);
    int alpha = (int)Lerp(255.0f, 0.0f, fraction);
    return ((u32)alpha << 24) | 0x00ffffffu;
}
extern "C" {

void DrawClippedImageV(gxCanvas* context, gArtSet* image, int x, int y, int height, int);
void DrawClippedImageH(gxCanvas* context, gArtSet* image, int x, int y, int width, int);

typedef UIContext CircularPoseTypedNew;


extern "C" {
u32 GetSelectionColor(BottomBar* self, int index);
}
extern "C" {
// Selection half widths use ordinary load-before-product locals.
}

void RefreshNavSelection(UIWidget*);



struct RollingRow;
#include "game/uilists.h"
#include "game/math_types.h"
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CycleListSize28_391[sizeof(CycleList) == 28 ? 1 : -1];
#endif

// Observed initialized foreign address view only; no storage or original container ownership.


extern "C" {
static inline unsigned int PackArgb(int r, int g, int b, int a) {
    return ARGB(a, r, g, b);
}
}

extern "C" {void UpdateRollingRows(ButtonList* self);
// How far current is from low, as a fraction of the distance from low to high (absolute values).
static inline float BandFraction(float current, float low, float high) {
    float extent = high - low;
    float offset = current - low;
    return (float)AbsD(offset) / (float)AbsD(extent);
}
}


void DrawTabFrame(gArtSet* image, float x, float y, float width, float height);
void UpdateViewportDimensions(ModelWidget* widget, float dt);
}
struct ModelAxisRangeNew {
    float minimum, maximum;
    inline float Span() const { return maximum - minimum; }
    inline float Lerp(float fraction) const {
        float span = maximum - minimum;
        return minimum + span * fraction;
    }
};
struct ModelFitBoundsNew {
    ModelAxisRangeNew x, y, z;
    inline float RadiusNew() const;
};
extern "C" {
}
inline float ModelFitBoundsNew::RadiusNew() const {
    return 0.5f * (float)sqrt(Sq(z.Span()) + Len2(x.Span(), y.Span()));
}


extern "C" {

}


extern "C" {

void SetCanvasClip(void*, int, int, int, int);
void DrawClippedImageH(gxCanvas* context, gArtSet* image, int x, int y, int width, int);
void ResetCanvasClip(void*);
extern const u32 gColorYellow;
}




extern "C" {
void UpdateViewportDimensions(ModelWidget* widget, float dt);
}



extern "C" {


void MenuStateWatchValue(MenuState* self, int key, void* value, int size);
void LockSelectionPrefix(BottomBar* self);
void UnlockSelectionPrefix(BottomBar* self);
int GetSelectionCount(BottomBar* self);
int GetSelectionGroup(BottomBar* self, int index);
}

extern "C" {

int sprintf(char*, const char*, ...);
void UpdateFloatWidgetText(Numeric* self);
void RefreshSpinCtlText(SpinCtl* self);
void UpdateFormatWidgetText(SpinText* self);
u32 GetSelectionColor(BottomBar* self, int index);
}


extern "C" {

int CheckHitAreaBounds(Slider* self, int x, int y);
}




extern "C" {
}

extern "C" {

}

struct KeyDetect {
    char label[24];
    Binding* binding;
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char KeyDetectSize28[sizeof(KeyDetect) == 28 ? 1 : -1];
#endif
extern "C" {
extern KeyDetect gKeyDetect;
int UpdateKeyDetect(int* result);
void DrawTabBox(gArtSet* self, float x, float y, float width, float height);
}


struct RollingRow {
    float current, previous, target;
};
extern "C" {

void ScrollRollingRows(ButtonList* self, int delta);
}


extern "C" {
void InitTextBoxRotation(TextBox* self, float x, float y, float z);
void SetAssetRotation(ControlButton* self, float x, float y, float z);
void DrawTabBoxBackground(float x, float y, float width, float height);
}

typedef UIContext FullDrawStatePrefix;
typedef char DrawContextSize60_Normal392[sizeof(FullDrawStatePrefix) == 60 ? 1 : -1];

extern "C" {
}

extern "C" {
}

extern "C" {

}

extern "C" {

void DrawClippedImageV(gxCanvas* context, gArtSet* image, int x, int y, int height, int);
}

extern "C" {
void DrawClippedImageH(gxCanvas* context, gArtSet* image, int x, int y, int width, int);
}



extern "C" {
void InitColumnWidget(Column* self, int width, int height, UITable* list, int column, const char* font, int flags,
                      int value, int unused, int first, int second, int rowHeight, int third);
static inline int InlineWidgetAbsolute(int value) {
    return value < 0 ? -value : value;
}
}


static inline float InlineWidgetInterpolate(float first, float last, float position, float duration) {
    return first + (position / duration) * (last - first);
}
extern "C" {
void UpdateRollingRows(ButtonList* self);
}



extern "C" {
}





// The default "def_ui_model" view a ModelWidget builds when its style names no model (class name unproven): spins a
// model about Y and fits it to the widget's rectangle. Every member is inline, so the copies follow the TU's code.
class ModelView : public MenuCustomView { // Class name unproven (allocation tag "def_ui_model")
public:
    ModelView(UIDesc* desc) {
        resource = -1;
        angle = (0.0f);
        speed = (0.0f);
        if (ResourceExists(desc->name)) resource = mrModelLoad(desc->name, 0, 0);
        if (desc->field9c) speed = (6.2831855f) / (float)desc->field9c;
        matrix.Identity();
    }
    virtual ~ModelView(void) {
        if (resource != -1) {
            mrModelUnload(resource);
            resource = -1;
        }
    }
    virtual void Load(const char* name) {
        if (resource != -1) {
            mrModelUnload(resource);
            resource = -1;
        }
        if (ResourceExists(name)) resource = mrModelLoad(name, 0, 0);
    }
    virtual void Update(int x, int y, int width, int height, float delta) {

        if (resource != (-1)) {
            angle += speed * delta;
            matrix = *GetCameraMatrix();
            ValVec3 center;
            TurnEuler(&matrix.rot, RVec3(0.0f, angle, 0.0f));
            ModelFitBoundsNew bounds;
            GetModelBox(resource, &bounds.x.minimum);
            float radius = bounds.RadiusNew();
            float nearPlane;
            float unused;
            float horizontal;
            float vertical;
            GetProjectionParams(&horizontal, &nearPlane, &unused, &vertical);
            float minimum = radius / vertical;
            float sine = (float)sin((float)atan((horizontal * ((float)height)) / ((float)width)));
            float candidate = radius + (1.1f * nearPlane);
            float distance = radius / sine;
            distance = (distance > candidate) ? (distance) : (candidate);
            minimum = (minimum > distance) ? (minimum) : (distance);
            matrix.pos.z += minimum;
            center.z = bounds.z.Lerp(0.5f);
            center.y = bounds.y.Lerp(0.5f);
            center.x = bounds.x.Lerp(0.5f);
            MulVecM(&center, &center, &matrix.rot);
            matrix.pos.x -= center.x;
            matrix.pos.y -= center.y;
            matrix.pos.z -= center.z;
        }
}
virtual void Draw(void) {
    if (resource != -1) DrawWholeModel(resource, &matrix);
}

    int resource;               // 0x4
    ValMatrix matrix;   // 0x8
    float angle, speed;         // 0x38
};

// Observed timed-image prefix: byte 0x264 is the fade direction, and 0x270 reverses angular motion.

extern "C" {
extern unsigned char gControlButtonHackWarned;
}


extern "C" {
void DrawTabFrame(gArtSet* image, float x, float y, float width, float height);
}

extern "C" {

void InitializeArtWidget(ArtWidget* self, int mode, const char* text, int index, void* value, int color,
                         bool nativeSize);
}




extern "C" {
void SetAssetRotation(ControlButton* self, float x, float y, float z);
}

extern "C" {
void InitTextBoxRotation(TextBox* self, float x, float y, float z);
}




extern "C" {
void InitColumnWidget(Column* self, int width, int height, UITable* list, int column, const char* font, int flags,
                      int value, int unused, int first, int second, int rowHeight, int third);
}



extern "C" {
int GetControlGroup(MenuState* self);

}

// A menu bar: the drop-down menus side by side, each with its label.
struct MenuHitEntryNew {
    EntryList* list;
    char label[32];
};
struct MenuHitTableNew {
    MenuHitEntryNew entries[8];
    int count;
};

extern "C" {
void UpdateViewportDimensions(ModelWidget* widget, float dt);
}

extern "C" {
// Shared UIDraw declarations use one consistent source contract.
// Remaining opaque graphics imports are bounded views, not recovered original headers.
}



extern "C" {

}


extern "C" {
void CopyClipBounds(const gxCanvas* self, gxClipRect* out) {
    *out = self->bounds;
}

void SetBoundsFromRect(gxCanvas* self, const gxClipRect* in) {
    self->bounds = *in;
}
// Narrows the canvas's bounds to their overlap with the rectangle.
void ClampBoundsToRegion(gxCanvas* self, int left, int top, int right, int bottom) {
    if (self->bounds.left > left) left = self->bounds.left;
    self->bounds.left = left;
    if (self->bounds.top > top) top = self->bounds.top;
    self->bounds.top = top;
    if (self->bounds.right < right) right = self->bounds.right;
    self->bounds.right = right;
    if (self->bounds.bottom < bottom) bottom = self->bounds.bottom;
    self->bounds.bottom = bottom;
}
// Base of every menu widget: a rectangle, shown and enabled flags, fade timers, and a list of watched values.
UIWidget::UIWidget(int l, int t, int r, int b, int k) {
    InitializeWidgetFragment(this, l, t, r, b, k);
    style = GetUIWidgetGroup();
    stylePtr = 0;
}
// Sets the widget's rectangle and kind from the description, takes the current widget group as its style and no style
// pointer.
UIWidget::UIWidget(UIDesc* desc) {
    InitializeWidgetFragment(this, desc->x, desc->y, desc->x + desc->dx, desc->y + desc->dy, desc->kind);
    style = GetUIWidgetGroup();
    stylePtr = 0;
}
// A new widget is shown and enabled, needs a first draw, and has no fade running (-1).
void InitializeWidgetFragment(UIWidget* self, int left, int top, int right, int bottom, int kind) {
    self->shown = 1;
    self->enabled = 1;
    self->fade_out_remaining = (-1.0f);
    self->fade_in_remaining = (-1.0f);
    self->fade_out_rate = (1.0f);
    self->fade_in_rate = (1.0f);
    self->dirty = 1;
    self->group = 0;
    self->hovered = 0;
    self->propertyCount = 0;
    self->left = left;
    self->right = right;
    self->top = top;
    self->bottom = bottom;
    self->kind = kind;
    self->focused = 0;
    self->window = 0;
}
// Count the fade timers down by the UI frame time; at 0.01 a fade out hides the widget and a fade in shows it.
void UpdateWidgetFadeAnimation(UIWidget* self) {
    if (self->shown) {
        if (self->fade_out_remaining >= (0.0f)) {
            self->fade_out_remaining -= self->fade_out_rate * GetUIFrameTime();
            if (self->fade_out_remaining <= (0.01f)) {
                WidgetHide(self);
                self->fade_out_remaining = (-1.0f);
            }
        }
    } else
        self->fade_out_remaining = (-1.0f);
    if (!self->shown) {
        if (self->fade_in_remaining >= (0.0f)) {
            self->fade_in_remaining -= self->fade_in_rate * GetUIFrameTime();
            if (self->fade_in_remaining <= (0.01f)) {
                WidgetShow(self);
                self->fade_in_remaining = (-1.0f);
            }
        }
    } else
        self->fade_in_remaining = (-1.0f);
}
UIWidget::~UIWidget(void) {
    for (int i = 0; i < propertyCount; i++)
        operator delete[](properties[i].buffer);
}
// Moves the rectangle's top left corner to (x, y), keeping its size.
void UIWidget::MoveTo(int x, int y) {
    int r = x + Width();
    int b = y + (bottom - top);
    left = x;
    right = r;
    top = y;
    bottom = b;
}
void UIWidget::MoveBy(int x, int y) {
    MoveTo(left + x, top + y);
}
void SetWidgetSize(UIWidget* self, int width, int height) {
    self->right = self->left + width;
    self->bottom = self->top + height;
}
void UIWidget::DrawCanvas(void*) {}
int UIWidget::HandleKey(int) {return 0;}
// Compare each watched value with its saved copy and call PropertyChanged for any that changed, then run the fades.
void UIWidget::Update(void) {
    int bytes;
    void* value;
    void* previous;
    for (int i = 0; i < propertyCount; i++) {
        bytes = properties[i].bytes;
        previous = properties[i].buffer;
        value = properties[i].value;
        if (memcmp(value, previous, bytes) != 0) {
            memcpy(previous, value, bytes);
            PropertyChanged(properties[i].key, properties[i].value);
        }
    }
    UpdateWidgetFadeAnimation(this);
}
void UIWidget::UpdateBackground(void) {
    UpdateWidgetFadeAnimation(this);
}
// Under 0.1 s the widget is shown at once; otherwise a fade-in timer starts at 1 and runs out in duration seconds.
void FadeInWidget(UIWidget* self, float duration) {
    if (duration < (0.1f)) {
        WidgetShow(self);
        return;
    }
    if (!self->shown && self->fade_in_remaining < (-0.1f)) {
        self->fade_in_remaining = (1.0f);
        duration = duration > (0.1f) ? duration : (0.1f);
        self->fade_in_rate = (1.0f) / duration;
    }
    self->fade_out_remaining = (-1.0f);
}
// Same as FadeInWidget, for hiding.
void AnimateWidgetFadeOut(UIWidget* self, float duration) {
    if (duration < (0.1f)) {
        WidgetHide(self);
        return;
    }
    if (self->shown && self->fade_out_remaining < (-0.1f)) {
        self->fade_out_remaining = (1.0f);
        duration = duration > (0.1f) ? duration : (0.1f);
        self->fade_out_rate = (1.0f) / duration;
    }
    self->fade_in_remaining = (-1.0f);
}
// Watch bytes at value: keep a copy under a key. UIWidget::Update calls PropertyChanged(key, value) when they differ.
int AddWidgetNotify(UIWidget* self, int key, void* value, int bytes) {
    void* previous = operator new[](bytes, "WidgetNotify::old_data");
    self->properties[self->propertyCount].key = key;
    self->properties[self->propertyCount].value = value;
    self->properties[self->propertyCount].bytes = bytes;
    self->properties[self->propertyCount].buffer = previous;
    memcpy(previous, value, bytes);
    return self->propertyCount++;
}
// Never called (stripped from the game); kept because the game has its message. Helper name and body unproven.
void WidgetNotifyRemoveUnknown(void) { GamePanic("Widget: Removing unknown notification"); }

void FocusNextFromWidget(UIWidget* self) {
    FocusNextWidget(self->window);
}
void ClearWidgetWindowFocus(UIWidget* self) {
    UpdateWindowFocus(self->window, 0);
}
void FocusPrevFromWidget(UIWidget* self) {
    FocusPrevWidget(self->window);
}
// Remembers the press point and starts dragging.
void UIDragArea::PressPrimary(int x, int y) {
    offsetX = -x;
    enabled = 1;
    offsetY = -y;
}
// While dragging, moves the window by the pointer's move since the press.
void UIDragArea::PointerMove(int x, int y) {

    Window* window = this->window;
    if (enabled) {
        int dx = offsetX + x;
        int dy = offsetY + y;
        int wx = window->x;
        int wy = window->y;
        window->x = dx + wx;
        window->y = wy + dy;
    }
}
// A text label drawn in a UI style (style_id); the subclasses supply the text and the frame to use.
UILabel::UILabel(int x, int y, int width, int style_id, int dx, int dy) : UIWidget(x, y, x + dx, y + dy, width) {
    textX = 0;
    textY = 0;
    background_depth = width;
    textStyle = style_id;
}
// Draws the label's styled text on the canvas given.
void UILabel::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    int frame = Frame();
    const char* text = Text();
    DrawStyledTextWithEffects(textStyle, textX, textY, text, frame);
}
int UILabel::Frame(void) {
    return 0;
}
void UILabel::Draw(void) {
    DrawStyledText(textStyle, textX + Left(), textY + Top(), background_depth, Width(), Height(), Text(), Frame(), 0,
                   1.0f);
}
// Grows the label's rectangle to fit its text and moves the text position to match.
void UpdateWidgetBounds(UILabel* self) {
    int left, top, right, bottom;
    const char* text = self->Text();
    ConvertTextRect(self->textStyle, text, self->textX + self->left, self->textY + self->top, &left, &top, &right,
                    &bottom);
    left = MinI(left, self->left);
    int oldLeft = self->left;
    right = MaxI(right, oldLeft + self->Width());
    top = MinI(top, self->top);
    bottom = MaxI(bottom, self->bottom);
    self->textX += self->left - left;
    self->textY += self->top - top;
    self->MoveTo(left, top);
    SetWidgetSize(self, right - left, bottom - top);
}
CheckBox::CheckBox(int x, int y, const char* text, unsigned char* flag, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0) {
    strcpy(this->text, text);
    this->flag = flag;
    AddWidgetNotify(this, 0, flag, 1);
    UpdateWidgetBounds(this);
}

int CheckBox::HandleKey(int key) {
    return UIWidget::HandleKey(key);
}
gText::gText(int x, int y, int width, UIImage* value, void* watched) : UIImageButton(x, y, width, 0, 0, value) {
    this->watched = (int*)watched;
    if (watched) AddWidgetNotify(this, 0, watched, 4);
}
gText::~gText(void) {}
ArtWidget::ArtWidget(UIDesc* desc, const char* text, void* value) : UIWidget(desc) {
    InitializeArtWidget(this, desc->flags, text, desc->field9c, value, desc->fielda0, desc->fielda4 != 0);
}
void InitializeArtWidget(ArtWidget* self, int mode, const char* text, int index, void* value, int color,
                         bool nativeSize) {
    self->watched = (int*)value;
    self->text = text;
    self->color = color;
    self->index = index;
    self->mode = mode;
    SafeStrCopy(self->cached, text, 32);
    self->nativeSize = nativeSize;
    self->font = 0;
    self->scale = (1.0f);
    const char* font = 0;
    if (mode != 6 && mode != 3) font = (const char*)value;
    float sharedWidth;
    switch (mode) {
        case 0:case 1:case 7:break;
        case 4:
            if (font) {
                self->font = gTextGetFont(font);
                int height = GetGTextFontHeight(self->font);
                height = MaxI(1, height);
                sharedWidth = (float)self->Width() / (float)height;
                float width = CalculateTextWidth(self->font, text, (1.0f));
                width = width > (1.0f) ? width : (1.0f);
                float other = (float)(self->bottom - self->top) / width;
                self->scale = MinF(sharedWidth, other);
            }
            break;
        case 2:
            if (font) {
                self->font = gTextGetFont(font);
                int h = GetGTextFontHeight(self->font);
                float height = (float)(self->bottom - self->top);
                h = MaxI(1, h);
                float scale = height / (float)h;
                float width = CalculateTextWidth(self->font, text, (1.0f));
                sharedWidth = (1.0f);
                if (width > sharedWidth) sharedWidth = width;
                float other = (float)self->Width() / sharedWidth;
                self->scale = MinF(scale, other);
            }
            break;
        case 9:
            self->image = gArtGet(text);
            break;
        case 3:
        case 6:
        case 8:
            self->image = gArtGet(text);
            if (value) AddWidgetNotify(self, 0, value, 4);
            break;
        case 5:
            if (font) {
                self->font = gTextGetFont(font);
                int h = GetGTextFontHeight(self->font);
                float height = (float)(self->bottom - self->top);
                h = MaxI(1, h);
                float scale = height / (float)h;
                float width = CalculateTextWidth(self->font, text, (1.0f));
                sharedWidth = (1.0f);
                if (width > sharedWidth) sharedWidth = width;
                float other = (float)self->Width() / sharedWidth;
                self->scale = MinF(scale, other);
            }
            break;
        default:
            GamePanic("ArtWidget: unknown type %d", mode);
            break;
    }
}
// Releases the image (modes 3, 6, 8, 9) or the font (modes 2, 4, 5).
ArtWidget::~ArtWidget(void) {
    switch (mode) {
        case 3:
        case 6:
        case 8:
        case 9:
            if (image) gArtForget(image);
            break;
        case 2:
        case 4:
        case 5:
            if (font) ReleaseGTextFont(font);
            break;
    }
    image = 0;
}
// For the image modes (3, 6, 8, 9), when the first 31 characters of the text changed (ignoring case), releases the
// old image and loads the new one.
void ArtWidget::Update(void) {
    UIWidget::Update();
    switch (mode) {
        case 3:
        case 6:
        case 8:
        case 9:
            if (strncasecmp(cached, text, 31) != 0) {
                if (image) gArtForget(image);
                image = gArtGet(text);
                SafeStrCopy(cached, text, 32);
            }
            break;
    }
}
// Draws the widget according to its mode: scrolling strips, a bordered bar, pulsing or static art, scrolling text
// (modes 2 and 5), a marquee (mode 4), or a filled rectangle (mode 7).
// Art modes need an image and text modes need a font; without one the mode draws nothing.
void ArtWidget::Draw(void) {
    float x;
    float y;
    int mode;
    GTextFont *shaderImage;
    GTextFont *stretchImage;
    GTextFont *gradientImage;
    int frameCount;
    int solidFlags;
    int pulseFrame;
    int imageFrame;
    int *pulseWatch;
    int *imageWatch;
    int solidHeight;
    gArtSet* borderImage;
    gArtSet* pulseImage;
    gArtSet* image;
    float time;
    float borderWidth;
    float nativeHeight;
    float zero;
    float borderHeight;
    float pulseSpan;
    float extra;
    float borderX;
    float leftCapWidth;

    time = GetElapsedSeconds();
    zero = (0.0f);
    x = zero;
    y = zero;
    CalculateScreenPosition(&x, &y, left, top);
    mode = this->mode;
    {
        // Modes 0 and 1 scroll solid strips. Mode 9 draws a bar with optional end caps and mode 8 pulses icons.
        // Modes 3 and 6 draw static art, modes 2, 4 and 5 draw text, and mode 7 fills a rectangle.
        switch (mode) {
        case 0:
        case 1:
            solidFlags = 2;
            if (mode == 0) {
                solidFlags = 1;
            }
            solidHeight = bottom - top;
            DrawScrollingRect(x, color, solidFlags | 8, y - (float)solidHeight, zero, (float)Width(),
                              (float)solidHeight, (float)index, time, (60.0f));
            return;
        case 9:
            borderImage = this->image;
            if (borderImage != 0) {
                borderWidth = gCurrentUnits.sys.ui.conv + (float) Width();
                borderX = x - (borderWidth / 2.0f);
                x = borderX;
                borderHeight = (float) (bottom - top);
                DrawArtPictureRect(borderImage, borderX, y, zero, borderWidth, borderHeight, 0, -1U);
                frameCount = CountArtSetPictures(borderImage);
                if (frameCount >= 2) {
                    leftCapWidth = GetPictureWidth(borderImage, 1);
                    DrawArtPictureRect(borderImage, x - leftCapWidth, y, zero, leftCapWidth, borderHeight, 1, -1U);
                }
                if (frameCount >= 3) {
                    DrawArtPictureRect(borderImage, x + borderWidth, y, zero, GetPictureWidth(borderImage, 2),
                                       borderHeight, 2, -1U);
                    return;
                }
            }
            break;
        case 8:
            // Even frame indices pulse gently in size on a 1-second sine cycle.
            pulseImage = this->image;
            if (pulseImage != 0) {
                pulseWatch = watched;
                if (pulseWatch != 0) {
                    pulseFrame = *pulseWatch;
                } else {
                    pulseFrame = index;
                }
                if (pulseFrame % 2 == 0) {
                    pulseSpan = (10.0f);
                    double phase = fmod(GetElapsedSeconds(), 1.0);
                    extra = (pulseSpan * ((0.5f) + ((0.5f) * (float)sin((double)((6.2831855f) * (float)phase))))) -
                            (pulseSpan / 2.0f);

                    DrawArtPictureRect(pulseImage, x - (0.5f) * extra, y + (0.5f) * extra, (0.0f),
                                       extra + (float)Width(), extra + (float)(bottom - top), pulseFrame, -1U);
                    return;
                }
                DrawArtPictureRect(pulseImage, x, y, (0.0f), (float) Width(), (float) (bottom - top), pulseFrame, -1U);
                return;
            }
            break;
        case 3:
        case 6:
            image = this->image;
            if (image != 0) {
                imageWatch = watched;
                if (imageWatch != 0) {
                    imageFrame = *imageWatch;
                } else {
                    imageFrame = index;
                }
                if ((int) nativeSize != 0) {
                    nativeHeight = GetArtHeight(image, imageFrame);
                    DrawArtPictureRect(image, x, y, (0.0f), GetPictureWidth(image, imageFrame), nativeHeight,
                                       imageFrame, -1U);
                    return;
                }
                DrawArtPictureRect(image, x, y, (0.0f), (float) Width(), (float) (bottom - top), imageFrame, -1U);
                return;
            }
            break;
        case 2:
            // The remaining modes scroll text along either axis, draw a marquee or fill a rectangle.
            shaderImage = font;
            if (shaderImage != 0) {
                DrawTextScrollingX(text, shaderImage, x, y, zero, scale, color, 9, (float) index, time, (60.0f));
                return;
            }
            break;
        case 4:
            stretchImage = font;
            if (stretchImage != 0) {
                DrawMarqueeText(text, stretchImage, x, y, zero, scale, color, 0x41, (float) index, time, (40.0f));
                return;
            }
            break;
        case 5:
            gradientImage = font;
            if (gradientImage != 0) {
                DrawTextScrollingY(text, gradientImage, x, y, zero, scale, color, 9, (float) index, time, (5.0f));
                return;
            }
            break;
        case 7:
            DrawColoredQuad(color, x, y, x + (float) Width(), y - (float) (bottom - top), zero);
            break;
        }
    }
}
BackWidget::BackWidget(const char* textureName, unsigned char a, unsigned char b, int option, float amount)
    : UIWidget(0, 0, 0, 0, (int)amount) {
    this->textureName = textureName;
    this->amount = amount;
    flag250 = a;
    flag251 = b;
    this->option = option;
    active = 0;
}
BackWidget::~BackWidget(void) {}
// Updates and draws the active background layer, if there is one.
void BackWidget::Draw(void) {
    if (active) {
        UpdateBackgroundWidgets(active);
        DrawBackgroundLayer(active);
    }
}
// Opening creates the background from the named texture; Close frees it.
void BackWidget::Open(void) {
    flag250 = 1;
    flag251 = 1;
    amount = (30.0f);
    option = 1;
    active = CreateBackgroundWithTexture(textureName, 1, 1, 1, (30.0f));
}
void BackWidget::Close(void) {
    FreeBackground(active);
    active = 0;
}
// An image button for one choice of the watched int: value is this button's choice number.
RadioButton::RadioButton(int x, int y, int kind, void* watched, UIImage* child) : UIImageButton(x, y, 0, 0, 0, child) {
    this->watched = (int*)watched;
    value = kind;
    if (watched) AddWidgetNotify(this, 0, watched, 4);
}
int RadioButton::HandleKey(int key) {return UIWidget::HandleKey(key);}
// Like RadioButton; the tab whose value equals the watched int shows its window group and the other tabs hide theirs.
TabButton::TabButton(int x, int y, int kind, void* watched, UIImage* child) : UIImageButton(x, y, 0, 0, 0, child) {
    this->watched = (int*)watched;
    value = kind;
    if (watched) AddWidgetNotify(this, 0, watched, 4);
    AddWidgetNotify(this, 1, GetUiWindowOpenedFlag(), 1);
}
// PropertyChanged(2, 0) shows or hides the window groups at once; then resets the menu cursor and focuses the tab
// when it is the selected one.
void TabButton::Open(void) {
    PropertyChanged(2, 0);
    ResetMenuCursor(window);

    if (*watched == value) UpdateWindowFocus(window, this);
}
// Shows the window group of this tab when the watched value equals it, else hides it (over 0.3 seconds, at once for
// mode 2).
void TabButton::PropertyChanged(int mode, void*) {

    if (*watched == value)
        ShowWindowGroup(window, value, mode == 2 ? (0.0f) : (0.3f));
    else
        HideWindowGroup(window, value, mode == 2 ? (0.0f) : (0.3f));
    Refresh();
}
// Bit 0 is set for the selected tab and bit 1 once the window has opened.
int TabButton::Frame(void) {
    unsigned char observed = *GetUiWindowOpenedFlag();
    int mode = 0;
    if (observed) mode = 2;
    int selected = 0;
    if (watched && *watched == value) selected = 1;
    return (selected != 0) | mode;
}
// Draws the tab's image, at 0.3 times the opacity unless the window has opened or the tab is selected.
void TabButton::Draw(void) {
    FullDrawStatePrefix state;
    const FullDrawStatePrefix* live = GetTopUIContext();
    state.xf = live->xf;
    state.alpha = live->alpha;
    state.height_scale = live->height_scale;
    state.scale = live->scale;
    int selected = watched && *watched == value;
    if (!*GetUiWindowOpenedFlag() && !selected) state.alpha *= (0.3f);
    AppendNodeToUIList(&state);
    child->Draw(posX, posY, UIImageButton::kind, Width(), Height(), Frame());
    PopUIContext();
}
int UIImageButton::Frame(void) {return 0;}
// Once the window has opened, Up focuses the previous widget and Down the next; other keys go to the widget.
int TabButton::HandleKey(int key) {
    if (*GetUiWindowOpenedFlag()) {
        switch (key) {
            case kKeyUp:
                FocusPrevWidget(window);
                return 1;
            case kKeyDown:
                FocusNextWidget(window);
                return 1;
        }
    }
    return UIWidget::HandleKey(key);
}
UIArrowButton::UIArrowButton(int x, int y, gArtSet* handle)
    : UIWidget(x, y, x + GetImageWidth(handle), y + GetImageHeight(handle), 0) {
    this->handle = handle;
    active = 0;
    elapsed = (0.0f);
    period = (0.3f);
}
void UIArrowButton::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    GetImagePictureCount(handle);
    int result = GetImagePictureCount(handle);
    if (result > 0) GetImagePictureCount(handle);
}
// Draws picture 0 normally, 2 when hovered and 3 when hovered and pressed (1 instead of 3 when the image has 3
// pictures); the picture number is then taken modulo the picture count, when the image has pictures.
void UIArrowButton::Draw(void) {
    int mode;
    if (hovered)
        mode = 2 + (active != 0);
    else
        mode = 0;
    if (GetImagePictureCount(handle) == 3 && mode == 3) mode = 1;
    if (GetImagePictureCount(handle) > 0) mode %= GetImagePictureCount(handle);
    int x = left - gLayoutWidth / 2;
    int y = gLayoutHeight / 2 - top;
    DrawImageFrame(handle, mode, (float)x, (float)y, (0.0f));
}
// While pressed and hovered, repeats Step as the period runs out, the period getting shorter each time (at most 11
// steps a frame); otherwise the period is 0.3 seconds.
void UIArrowButton::Update(void) {
    if (active && hovered) {
        elapsed -= GetUIFrameTime();
        if (elapsed < 0.0f) {
            int limit = 10;
            while (elapsed < 0.0f) {
                elapsed += period;
                Step();
                period = 1.0f / (2.0f + 1.0f / period);
                if (--limit < 0) break;
            }
            elapsed = period;
        }
    } else {
        elapsed = (0.0f);
        period = (0.3f);
    }
}
ArrowBtn::ArrowBtn(int x, int y, float* watched, int option, int mode, gArtSet* handle, float low, float high)
    : UIArrowButton(x, y, handle) {
    this->watched = watched;
    this->low = low;
    this->high = high;
    this->option = option;
    this->mode = mode;
}

// Moves the value by mode steps of (high - low) / (option - 1), rounds it to a multiple of the step (counted from 0)
// and keeps it between low and high.
void ArrowBtn::Step(void) {
    float step = (high - low) / (float)(option - 1);
    *watched += (float)mode * step;
    *watched = step * (float)(int)((0.5f) + *watched / step);
    if (*watched < low) *watched = low;
    if (*watched > high) *watched = high;
}
IntArrowBtn::IntArrowBtn(int x, int y, int* watched, int low, int high, int step, gArtSet* handle)
    : UIArrowButton(x, y, handle) {
    this->watched = watched;
    this->low = low;
    this->high = high;
    this->step = step;
}
// Adds the step. The range is low to high - 1 (high is exclusive). Going past either end wraps around only when high
// - low is 2; otherwise it stops at the end.
void IntArrowBtn::Step(void) {
    bool wrap = high - low == 2;
    *watched += step;
    if (*watched >= high) {
        if (wrap)
            *watched = low;
        else
            *watched = high - 1;
    }
    if (*watched < low) {
        if (wrap)
            *watched = high - 1;
        else
            *watched = low;
    }
}
ScrollBtn::ScrollBtn(int x, int y, ListViewport* state, int direction, gArtSet* handle)
    : UIArrowButton(x, y, handle) {
    this->direction = direction;
    this->state = state;
}
// Scrolls the list one row down for direction 1, else one row up.
void ScrollBtn::Step(void) {
    if (direction == 1) {
        SetListViewport(state, state->start + 1);
    } else {
        SetListViewport(state, state->start - 1);
    }
}

StaticText::StaticText(int x, int y, const char* label, int style_id, int* value, int width)
    : UILabel(x, y, width, style_id, 0, 0) {
    this->label = label;
    strcpy(text, label);
    this->value = value;
    UpdateWidgetBounds(this);
}
// Copy the label when its text changes, and resize the widget to fit.
void StaticText::Update(void) {
    UIWidget::Update();
    const char* label = this->label;
    if (strcmp(label, text) != 0) {
        strcpy(text, label);
        UpdateWidgetBounds(this);
        WidgetMarkDirty(this);
    }
}
// The int that value points to, or 0.
int StaticText::Frame(void) {
    int* value = this->value;
    if (value) return *value;
    return 0;
}
// Fill a rectangle on the canvas with a flat color.
void ColorRect::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    FillCanvasRect(rectX, rectY, rectW, rectH, color);
}

// Nothing calls this one, so the linker stripped it; StaticText's inline destructor comes out here. Parameters are a guess.
CustomText::CustomText(int x, int y, const char* label, int* value, int width)
    : StaticText(x, y, label, 8, value, width) {}

CustomText::CustomText(RotatingChoiceDescriptorNew* desc, const char* label, int* value)
    : StaticText(desc->x, desc->y, label, 8, value, desc->width) {
    mode = (u32)desc->flags >> 31;
    UIStyleInputFields spec = {};
    spec.fontName = desc->name;
    spec.height = desc->scale;
    spec.alignment_flags = desc->flags;
    spec.words0C[0] = desc->option90;
    spec.words0C[1] = desc->option90;
    spec.words0C[4] = desc->option84;
    spec.words0C[7] = desc->option94;
    spec.words0C[8] = desc->option94;
    spec.on_text_effect = desc->option84;
    int resource = AllocUIStyle(&spec);
    this->resource = resource;
    textStyle = resource;
    UpdateWidgetBounds(this);
    ValMatrix pose;
    pose.Identity();
    Vec input = {(float)desc->x - (320.0f), (240.0f) - (float)desc->y, 0.0f};
    ChoiceApplyOffsetNew(&pose, &input);
    float x, y, z;
    memcpy(&x, &desc->rx, 4);
    memcpy(&y, &desc->ry, 4);
    memcpy(&z, &desc->rz, 4);
    if ((0.0f) == x && (0.0f) == y && (0.0f) == z)
        this->pose = 0;
    else {
        ValVec3 rotation;
        rotation.x = (0.017453292f) * x;
        rotation.y = (0.017453292f) * y;
        rotation.z = (0.017453292f) * z;
        TurnEuler(&pose.rot, rotation);
        input.x = -input.x;
        input.y = -input.y;
        ChoiceApplyOffsetNew(&pose, &input);
        this->pose = CreateUIContext(&pose, (1.0f));
    }
}
// Deletes its pose and releases the style record.
CustomText::~CustomText(void) {
    if (pose) {
        DeleteUIContext(pose);
        pose = 0;
    }
    ReleaseUIStyleRecord(resource);
}
// Draws the label, inside its own pose combined with the current one when it has a pose.
void CustomText::Draw(void) {
    FullDrawStatePrefix scope; /* The context stack retains this record through drawing and pop. */
    if (pose) {
        const UIContext* context = GetTopUIContext();
        CombineUIContexts(&scope, pose, context);
        AppendNodeToUIList(&scope);
    }
    UILabel::Draw();
    if (pose) PopUIContext();
}
// One column of a table widget: reads cells from the provider.
Column::Column(UIDesc* desc, UITable* provider, int column) : UIWidget(desc) {
    InitColumnWidget(this, desc->dx, desc->dy, provider, column, desc->style, desc->flags, desc->field90,
                     desc->fielda4, desc->field94, desc->field98, (int)desc->scale, desc->field84);
}

void InitColumnWidget(Column* self, int width, int height, UITable* list, int column, const char* font, int flags,
                      int value, int unused, int first, int second, int rowHeight, int third) {
    int horizontal = 0;
    self->column = column;
    self->list = list;
    self->rowHeight = rowHeight;
    self->image = 0;
    int vertical = 0;
    if (flags & 4)
        horizontal = width / 2;
    else if (flags & 2)
        horizontal = width;
    if (flags & 0x60)
        vertical = rowHeight;
    else if (flags & 0x10)
        vertical = rowHeight / 2;
    UIStyleInputFields spec = {};
    spec.fontName = font;
    spec.alignment_flags = flags;
    spec.words0C[0] = value;
    spec.words0C[1] = second;
    spec.words0C[2] = third;
    spec.words0C[3] = horizontal;
    spec.words0C[4] = vertical;
    spec.words0C[7] = first;
    spec.words0C[8] = second;
    spec.words0C[9] = third;
    spec.words0C[10] = horizontal;
    spec.on_text_effect = vertical;
    self->style_id = AllocUIStyle(&spec);
    self->iconOffset = (CalculateStyleTextHeight(self->style_id, "Foo") - 23) / 2;
    AddWidgetNotify(self, 0, &list->changes, 4);
    list->SetVisible(height / rowHeight);
}
Column::~Column(void) {
    ReleaseUIStyleRecord(style_id);
    if (image) ReleaseImage(image);
}
// Draws the rows of the list's current page for this column, rowHeight apart. An entry whose flags are above 2 loses
// 3 from them (for the text too) and, when the column has an image, also gets a 25 by 25 icon (picture flags modulo
// the picture count) at x - 28.
void Column::Draw(void) {
    int end;
    int x = left;
    int start = list->page * list->visible;
    int y = top;
    end = start + list->visible;
    if (list->used < end) end = list->used;
    for (int i = start; i < end; i++) {
        int flags = 0;
        const char* label = list->Get(i, column, &flags);
        if (flags > 2) {
            flags -= 3;
            float px, py;
            CalculateScreenPosition(&px, &py, x - 28, y + iconOffset);
            if (image) {
                int frame = flags % GetImagePictureCount(image);
                DrawImageWithParams(image, frame, px, py, (0.0f), (25.0f), (25.0f));
            }
        }
        DrawStyledText(style_id, x, y, 0, 0, 0, label, flags, 0, (1.0f));
        y += rowHeight;
    }
}
void RichCaption::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    DrawTextWithFormatting(renderer, 0, 9, left, top, label);
}
// Shows *value * scale + bias through a printf format, and refreshes when the value changes.
Numeric::Numeric(int x, int y, float* value, float scale, const char* format, float bias, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0), value(value) {
    this->scale = scale;
    this->bias = bias;
    this->format = format;
    text[0] = 0;
    AddWidgetNotify(this, 0, value, 4);
    UpdateFloatWidgetText(this);
}
// Formats value * scale + bias with the format, puts the locale's decimal separator in place of the periods, and
// resizes the widget to the text.
void UpdateFloatWidgetText(Numeric* self) {
    sprintf(self->text, self->format, *self->value * self->scale + self->bias);
    ReplacePeriodsWithSeparator(self->text);
    UpdateWidgetBounds(self);
    WidgetMarkDirty(self);
}
void Numeric::PropertyChanged(int, void*) {UpdateFloatWidgetText(this);}
SpinCtl::SpinCtl(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY)
    : UILabel(x, y, 0, style_id, 0, 0), target(target) {
    this->left = left;
    this->right = right;
    this->lineY = lineY;
    void* buffer;
    int size;
    target->GetPtr(&buffer, &size);
    if (size > 0) AddWidgetNotify(this, 0, buffer, size);
    RefreshSpinCtlText(this);
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// Spin and choice controls become menu entries when the controller uses menu focus: the window hands back a cursor
// pointer, and the widget is selected while the cursor equals its token.
void SpinCtl::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
// Draws the label and, if the widget has any width, an arrow at each end, each only when the target can still go that
// way; the arrows are in their highlighted picture while this control has focus.
void SpinCtl::Draw(void) {
    UILabel::Draw();
    if (this->left != this->right) {
        int selected = 0;
        if (focus && token == *focus) selected = 1;
        gArtSet* left = UIGetArrowImage(0, 2);
        gArtSet* right = UIGetArrowImage(1, 2);
        float zero = (0.0f);
        float x = zero, y = zero;
        CalculateScreenPosition(&x, &y, this->left, lineY);
        if (target->CanDec()) DrawImageFrame(left, selected, x, y, zero);
        CalculateScreenPosition(&x, &y, this->right, lineY);
        if (target->CanInc()) DrawImageFrame(right, selected, x, y, zero);
    }
}
void SpinCtl::PropertyChanged(int, void*) {RefreshSpinCtlText(this);}
// Formats the target's value into the text and resizes the widget.
void RefreshSpinCtlText(SpinCtl* self) {
    self->target->Format(self->text, 80);
    UpdateWidgetBounds(self);
    WidgetMarkDirty(self);
}
// Only while focused: Right increases and Left decreases the target (the key sound is muted when the value did not
// change); Up and Down move the menu selection when the window has more than one entry.
int SpinCtl::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    float old = target->GetFrac();
    switch (key) {
        case kKeyRight:
            target->Inc();
            if (FAbs(old - target->GetFrac()) <= __float_epsilon[0]) SuppressKeySound();
            return 1;
        case kKeyLeft:
            target->Dec();
            if (FAbs(old - target->GetFrac()) <= __float_epsilon[0]) SuppressKeySound();
            return 1;
        case kKeyUp:
            if (window->menuCount > 1) {
                UpdateWindowMenuSelection(window);
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                UpdateMenuSelection(window);
                return 1;
            }
            break;
    }
    return 0;
}
int SpinCtl::Frame(void) {
    return !focus ? 0 : *focus == token;
}
SpinText::SpinText(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY, const char* label,
                   int alignment)
    : UILabel(x, y, 0, style_id, 0, 0), target(target) {
    this->left = left;
    this->right = right;
    this->lineY = lineY;
    this->label = label;
    if (alignment == 1)
        side = 0;
    else
        side = 1;
    labelLeft = left;
    label_style_id = 8;
    int labelEnd = right + GetImageWidth(UIGetArrowImage(1, 2));
    labelRight = labelEnd - CalculateStyleTextWidth(label_style_id, label);
    showArrows = 0;
    void* buffer;
    int size;
    target->GetPtr(&buffer, &size);
    if (size > 0) AddWidgetNotify(this, 0, buffer, size);
    UpdateFormatWidgetText(this);
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void SpinText::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
// Draws the text, the label on its side (0 left, 1 right) and, with showArrows, the arrows at each end like SpinCtl.
void SpinText::Draw(void) {
    UILabel::Draw();
    int selected = 0;
    if (focus && *focus == token) selected = 1;
    unsigned int flags = selected != 0;
    if (side == 0 && label)
        DrawStyledText(label_style_id, labelLeft, lineY - 3, 0, 0, 0, label, flags, 1, (0.0f));
    else if (side == 1 && label)
        DrawStyledText(label_style_id, labelRight, lineY - 3, 0, 0, 0, label, flags, 1, (0.0f));
    if (this->left != this->right && showArrows) {
        selected = 0;
        if (focus && token == *focus) selected = 1;
        gArtSet* left = UIGetArrowImage(0, 2);
        gArtSet* right = UIGetArrowImage(1, 2);
        float x = (0.0f), y = (0.0f);
        CalculateScreenPosition(&x, &y, this->left, lineY);
        if (target->CanDec()) DrawImageFrame(left, selected, x, y, (0.0f));
        CalculateScreenPosition(&x, &y, this->right, lineY);
        if (target->CanInc()) DrawImageFrame(right, selected, x, y, (0.0f));
    }
}
void SpinText::PropertyChanged(int, void*) {UpdateFormatWidgetText(this);}
// Formats the target's value into the text and resizes the widget.
void UpdateFormatWidgetText(SpinText* self) {
    self->target->Format(self->text, 80);
    UpdateWidgetBounds(self);
    WidgetMarkDirty(self);
}
// Only while focused. With the arrows showing, Right increases and Left decreases the target (the key sound is muted
// when the value did not change); without them the arrow keys move the menu cursor when the window has more than one
// entry. Enter toggles the arrows, and Escape turns them off (taken only when they were on).
int SpinText::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    float old = target->GetFrac();
    switch (key) {
        case kKeyRight:
            if (showArrows) {
                target->Inc();
                if (FAbs(old - target->GetFrac()) <= __float_epsilon[0]) SuppressKeySound();
                return 1;
            } else if (window->menuCount > 1) {
                MoveMenuHorizontalBack(window);
                return 1;
            }
            break;
        case kKeyLeft:
            if (showArrows) {
                target->Dec();
                if (FAbs(old - target->GetFrac()) <= __float_epsilon[0]) SuppressKeySound();
                return 1;
            } else if (window->menuCount > 1) {
                MoveMenuHorizontal(window);
                return 1;
            }
            break;
        case kKeyUp:
            if (!showArrows && window->menuCount > 1) {
                MoveMenuVertical(window);
                return 1;
            }
            break;
        case kKeyDown:
            if (!showArrows && window->menuCount > 1) {
                MoveMenuVerticalBack(window);
                return 1;
            }
            break;
        case kKeyEnter:
            showArrows = !showArrows;
            return 1;
        case kKeyEscape:
            if (showArrows) {
                showArrows = 0;
                return 1;
            }
            return 0;
    }
    return 0;
}
int SpinText::Frame(void) {return 0;}
SpinArrow::SpinArrow(int x, int y, gArtSet* handle, int direction, OptionValue* target)
    : UIArrowButton(x, y, handle), direction(direction) {
    this->target = target;
}
// Increases the target for a positive direction, else decreases it.
void SpinArrow::Step(void) {
    if (direction > 0)
        target->Inc();
    else
        target->Dec();
}
// A slider over an option value (the provider), drawn with HGSlider.img and the HGTab.img marker.
SpinSldr::SpinSldr(int x, int y, int dx, int dy, OptionValue* provider) : UIWidget(x, y, x + dx, y + dy, 0) {
    this->provider = provider;
    active = 0;
    void* value;
    int bytes;
    provider->GetPtr(&value, &bytes);
    if (bytes > 0) AddWidgetNotify(this, 0, value, bytes);
    background = gxGetImage("HGSlider.img");
    marker = gxGetImage("HGTab.img");
    markerWidth = GetImageWidth(marker);
    elapsed = (-1.0f);
}
SpinSldr::~SpinSldr(void) {
    ReleaseImage(background);
    ReleaseImage(marker);
}
// An int-to-float conversion that is never used, as in the game. Its purpose is unknown.
void SpinSldr::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    provider->GetFrac();
    float span = (float)(Width() - markerWidth);
}
// Draws the background and the marker, placed along the width (minus the marker's width) by the provider's fraction.
void SpinSldr::Draw(void) {
    float x = (float)(left - gLayoutWidth / 2);
    float y = (float)(gLayoutHeight / 2 - top);
    DrawImageFrame(background, 0, x, y - (8.0f), (0.0f));
    float value = provider->GetFrac();
    int width = Width();
    int pixel = (int)(value * (float)(width - markerWidth));
    pixel += left;
    CalculateScreenPosition(&x, &y, pixel, top + 3);
    DrawImageFrame(marker, 0, x, y, (0.0f));
}
// The first press remembers the current fraction. A press more than 32 pixels outside the slider puts that fraction
// back; otherwise the fraction follows the press position (0 to 1).
void SpinSldr::PressPrimary(int x, int y) {
    if (!active) {
        active = 1;
        elapsed = provider->GetFrac();
    }
    int left = this->left;
    if (x < left - 32 || y < top - 32 || x > left + Width() + 32 || y > bottom + 32) {
        provider->SetFrac(elapsed);
    } else {
        int left = this->left, knob = markerWidth;
        int width = Width();
        float denominator = (float)(width - knob);
        float ratio = (float)(x - left - knob / 2) / denominator;
        provider->SetFrac(Clamp(ratio, 0.0f, 1.0f));
    }
}
void SpinSldr::PointerMove(int x, int y) {
    if (active) PressPrimary(x, y);
}
void SpinSldr::ReleasePrimary(int x, int y) {
    PointerMove(x, y);
    active = 0;
}
IntNumeric::IntNumeric(int x, int y, int* value, float scale, const char* format, float bias, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0) {
    this->value = value;
    this->scale = scale;
    this->bias = bias;
    this->format = format;
    text[0] = 0;
    AddWidgetNotify(this, 0, value, 4);
    UpdateNumericDisplay(this);
}
// Formats bias + value * scale, rounded to an integer, puts the locale's decimal separator in place of the periods,
// and resizes the widget.
void UpdateNumericDisplay(IntNumeric* self) {
    float number = self->bias + (float)*self->value * self->scale;
    sprintf(self->text, self->format, (int)((0.5f) + number));
    ReplacePeriodsWithSeparator(self->text);
    UpdateWidgetBounds(self);
    WidgetMarkDirty(self);
}
void IntNumeric::PropertyChanged(int, void*) {UpdateNumericDisplay(this);}
Multi::Multi(int x, int y, int* value, const char* list, int style_id, int first, int second, int arrow_y)
    : UILabel(x, y, 0, style_id, 0, 0) {
    this->first = first;
    this->second = second;
    this->arrow_y = arrow_y;
    this->value = value;
    count = 0;
    choices = (const char**)operator new[](CountNullTerminatedStrings(list) * sizeof(const char*), "multi_vlist");
    while (*list) {
        choices[count++] = list;
        list += strlen(list) + 1;
    }
    AddWidgetNotify(this, 0, value, 4);
    UpdateChoiceWidgetText(this);
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void Multi::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {

        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
// Picture frame: 0 without focus, 1 when selected, 4 when disabled (with menu focus).
int Multi::Frame(void) {

    if (!focus) return 0;
    if (enabled) return *focus == token;
    return 4;
}
// Only while focused: Right goes to the next choice and Left to the previous one, both wrapping around; Up and Down
// move the menu selection when the window has more than one entry.
int Multi::HandleKey(int key) {

    if (!focus) return 0;
    if (token != *focus) return 0;
    switch (key) {
        case kKeyRight:
            if (*value < count - 1)
                ++*value;
            else
                *value = 0;
            return 1;
        case kKeyLeft:
            if (*value > 0)
                --*value;
            else
                *value = count - 1;
            return 1;
        case kKeyUp:
            if (window->menuCount > 1) {
                UpdateWindowMenuSelection(window);
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                UpdateMenuSelection(window);
                return 1;
            }
            break;
    }
    return 0;
}
Multi::~Multi(void) {operator delete[](choices);}
// Draws the label and, when the two arrow positions differ (first != second), an arrow at each (highlighted while
// focused), their height scaled by the current context's height scale.
void Multi::Draw(void) {
    float x;
    float y;
    int *focus;
    int selected;
    gArtSet* firstImage;
    gArtSet* secondImage;
    float zero;
    float scale;
    float firstHeight;
    float secondHeight;

    UILabel::Draw();
    if (first != second) {
        focus = this->focus;
        selected = (focus != 0) && (token == *focus);
        firstImage = UIGetArrowImage(0, 2);
        secondImage = UIGetArrowImage(1, 2);
        scale = GetTopUIContext()->height_scale;
        zero = (0.0f);
        x = zero;
        y = zero;
        CalculateScreenPosition(&x, &y, first, arrow_y);
        firstHeight = scale * (float) GetImageHeight(firstImage);
        DrawImageWithParams(firstImage, selected, x, y - ((float)GetImageHeight(firstImage) - firstHeight), zero,
                            (float)GetImageWidth(firstImage), firstHeight);
        CalculateScreenPosition(&x, &y, second, arrow_y);
        secondHeight = scale * (float) GetImageHeight(secondImage);
        DrawImageWithParams(secondImage, selected, x, y - ((float)GetImageHeight(secondImage) - secondHeight), zero,
                            (float)GetImageWidth(secondImage), secondHeight);
    }
}
// Fills the widget black while it has focus, then draws the label.
void Multi::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    if (focus && token == *focus) {
        int x = left, y = top;
        int width = Width();
        FillCanvasRect(x, y, x + width, bottom, gColorBlack);
    }
    UILabel::DrawCanvas(context);
}
void Multi::PressPrimary(int, int) {}
void Multi::PropertyChanged(int, void*) {UpdateChoiceWidgetText(this);}
// Sets the text to the current choice ("???" when the value is out of range) and resizes the widget.
void UpdateChoiceWidgetText(Multi* self) {
    int value = *self->value;
    if (value >= 0 && value < self->count)
        strcpy(self->text, self->choices[value]);
    else
        strcpy(self->text, "???");
    UpdateWidgetBounds(self);
    WidgetMarkDirty(self);
}
CustomMulti::CustomMulti(int x, int y, int* value, const char* list, const char* first, int second, int third,
                         int fourth)
    : Multi(x, y, value, list, 8, 0, 0, 0) {
    UIStyleInputFields spec = {};
    spec.fontName = first;
    spec.alignment_flags = second;
    spec.words0C[0] = third;
    spec.words0C[1] = third;
    spec.words0C[2] = fourth;
    spec.words0C[7] = third;
    spec.words0C[8] = third;
    spec.words0C[9] = fourth;
    int resource = AllocUIStyle(&spec);
    this->resource = resource;
    textStyle = resource;
    UpdateWidgetBounds(this);
}
CustomMulti::~CustomMulti(void) {ReleaseUIStyleRecord(resource);}
MutableMulti::MutableMulti(int x, int y, int dx, int dy, int text_style_id, MenuWidget* provider)
    : UILabel(x, y, 0, text_style_id, dx, dy) {
    float time = GetElapsedSeconds() - (0.3f);
    this->provider = provider;
    style_id = text_style_id;
    nextTime = time;
    previousTime = time;
    focus = 0;
    token = MakeWidgetToken(x, y);
}
const char* MutableMulti::Text(void) {return provider->Current();}
// When the pads use menu focus, adds itself to the window's menu entries.
void MutableMulti::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
// 0 without focus info; 4 when disabled; else 1 when selected (by the provider's own selection if it has one, else by
// the window focus) and 0 when not.
int MutableMulti::Frame(void) {

    if (!focus) return 0;
    if (enabled) {
        int status;
        if (provider->UsesOwnSelection())
            status = provider->IsSelected();
        else
            status = (*focus == token);
        return status != 0;
    }
    return 4;
}
// When selected: Right and Left step the provider to the next or previous value (noting the time), muting the key
// sound when there is none; Up and Down move the menu selection (and call UpdateUIPulse(0)) unless the provider has
// its own selection, and only when the window has more than one entry.
int MutableMulti::HandleKey(int key) {

    if (provider->UsesOwnSelection()) {
        if (!provider->IsSelectedForKeyChannel()) return 0;
    } else {
        if (!focus) return 0;
        if (token != *focus) return 0;
    }
    switch (key) {
        case kKeyRight:
            if (provider->HasNext()) {
                provider->Next();
                nextTime = GetElapsedSeconds();
            } else
                SuppressKeySound();
            return 1;
        case kKeyLeft:
            if (provider->HasPrevious()) {
                provider->Prev();
                previousTime = GetElapsedSeconds();
            } else
                SuppressKeySound();
            return 1;
        case kKeyUp:
            if (!provider->UsesOwnSelection() && window->menuCount > 1) {
                UpdateWindowMenuSelection(window);
                UpdateUIPulse(0);
                return 1;
            }
            break;
        case kKeyDown:
            if (!provider->UsesOwnSelection() && window->menuCount > 1) {
                UpdateMenuSelection(window);
                UpdateUIPulse(0);
                return 1;
            }
            break;
    }
    return 0;
}
// Draws the label, then a previous arrow and a next arrow placed on either side of it according to the style alignment.
// Arrow frame is 0 when idle, 1 when selected and 2 for 0.3 s after a press; an arrow with nothing to go to fades
// from 255 to 0 over 0.15 s and is drawn only while the 0.3 s slide is non-zero.
void MutableMulti::Draw(void) {
    int selected;
    if (provider->UsesOwnSelection())
        selected = provider->IsSelected();
    else {
        selected = 0;
        if (focus && token == *focus) selected = 1;
    }
    float x = (0.0f), y = (0.0f);
    CalculateScreenPosition(&x, &y, left, top);
    float available = (float)Width() + gCurrentUnits.sys.ui.conv;
    // An int-to-float conversion that is never used, as in the game. Its purpose is unknown.
    float unusedHeight = (float)(this->bottom - this->top);
    UILabel::Draw();
    int previousFrame;
    if (selected) {
        float now = GetElapsedSeconds();
        if ((0.3f) + previousTime >= now)
            previousFrame = 2;
        else
            previousFrame = 1;
    } else
        previousFrame = 0;
    int nextFrame;
    if (selected) {
        float now = GetElapsedSeconds();
        if ((0.3f) + nextTime >= now)
            nextFrame = 2;
        else
            nextFrame = 1;
    } else
        nextFrame = 0;
    gArtSet* previousArrow = GetBlinkerArt(0);
    gArtSet* nextArrow = GetBlinkerArt(1);
    float previousOffset = ObservedArrowOffset(&previousTime), nextOffset = ObservedArrowOffset(&nextTime);
    float baseX = x + (float)GetStyleMargin(style_id, 0, 3);
    GetStyledTextWidth(style_id, provider->Current());
    y -= (float)GetStyleMargin(style_id, 1, 3);
    float previousX = baseX - GetPictureWidth(previousArrow, previousFrame) - previousOffset;
    float nextX = baseX;
    nextX += nextOffset;
    u32 align = GetUIStyleFlags(style_id);
    if (align & 4) {
        float half = available / 2.0f;
        previousX -= half;
        nextX += half;
    } else {
        if (align & 2) previousX -= available;
        if (!(align & 2)) nextX += available;
    }
    u32 previousColor = 0xffffffffu, nextColor = 0xffffffffu;
    if (!provider || !provider->HasPrevious()) previousColor = ObservedArrowColor(&previousTime);
    if (!provider || !provider->HasNext()) nextColor = ObservedArrowColor(&nextTime);
    if ((!provider || provider->HasPrevious()) || FAbs(previousOffset) > __float_epsilon[0]) {
        if (previousArrow) {
            float width = GetPictureWidth(previousArrow, previousFrame);
            float height = GetArtHeight(previousArrow, previousFrame);
            DrawArtPictureRect(previousArrow, previousX, y + height / 2.0f, (0.0f), width, height, previousFrame,
                               previousColor);
        }
    }
    if ((!provider || provider->HasNext()) || FAbs(nextOffset) > __float_epsilon[0]) {
        if (nextArrow) {
            float width = GetPictureWidth(nextArrow, nextFrame);
            float height = GetArtHeight(nextArrow, nextFrame);
            DrawArtPictureRect(nextArrow, nextX, y + height / 2.0f, (0.0f), width, height, nextFrame, nextColor);
        }
    }
}
ListBox::ListBox(int x, int y, int width, int height, StringList* list, int* selected, ListViewport* view)
    : UIWidget(x, y, x + width, y + height, 0) {
    active = 0;
    direction = 0;
    elapsed = (0.0f);
    int rowHeight = CalculateStyleTextHeight(7, "A") + 2;
    columns = width / 8;
    this->list = list;
    this->rowHeight = rowHeight;
    this->selected = selected;
    this->view = view;
    rows = height / rowHeight;
    if (view) {
        view->total = list->used;
        view->page = rows;
        AddWidgetNotify(this, 0, view, 12);
        UpdateListSelection(this);
    }
    AddWidgetNotify(this, 0, selected, 4);
    AddWidgetNotify(this, 0, &list->added, 4);
}
// The row under the pointer is the first visible row plus (y - top - 2) / rowHeight.
void ListBox::PointerMove(int unusedX, int y) {
    direction = 0;
    if (active) {
        if (shown) {
            dirty = 1;
        }
        int start = 0;
        if (view) {
            start = view->start;
        }
        int row = start + (y - top - 2) / rowHeight;
        if (row < 0) {
            row = 0;
        }
        if (row >= list->used) {
            row = list->used - 1;
        }
        if (view) {
            if (row < view->start) {
                row = view->start;
                direction = -1;
            }
            if (row >= view->End()) {
                row = view->End() - 1;
                direction = 1;
            }
        }
        if (row >= 0 && row < list->used) {
            *selected = row;
        }
    }
}
// While scrolling (direction set), every 0.15 seconds moves the view one row that way and puts the selection on the
// first or last row shown.
void ListBox::Update(void) {
    UIWidget::Update();
    if (view && direction) {
        this->elapsed += GetUIFrameTime();
        float elapsed = this->elapsed;
        if (elapsed < (0.0f) || elapsed >= (0.15f)) {
            this->elapsed = MaxF(-0.15f, this->elapsed - 0.15f);
            SetListViewport(view, view->start + direction);
            if (direction < 0)
                *selected = view->start;
            else
                *selected = view->start + view->page - 1;
        }
    } else
        this->elapsed = (0.0f);
}
// Draws the visible rows from the view's start in style 7, the selected row on a gray fill; entries flagged by the
// list are drawn as disabled.
void ListBox::DrawCanvas(void* context) {
    int drawY;
    int drawX;
    int color, index;
    int start = 0;
    if (view) start = view->start;
    UIWidget::DrawCanvas(context);
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    int flags = 0;
    color = gColorGray;
    for (int row = 0; row < rows && (index = row + start, list->Get(index, &flags) != 0); ++row) {
        int x, y;
        bool selected = *this->selected == index;
        if (selected) {
            x = left;
            y = this->top;
            int width = x + Width();
            FillCanvasRect(x + 2, y + row * rowHeight + 2, width - 2, y + (row + 1) * rowHeight + 2, color);
        }
        int disabled = flags != 0 ? 2 : 0;
        selected = selected != 0;
        drawY = this->top;
        drawX = left;
        const char* label = list->Get(index, 0);
        DrawStyledTextWithEffects(7, drawX + 2, drawY + row * rowHeight + 2, label, selected | disabled);
    }
}
// Draws the visible rows from the view's start in style 7; the selected row highlighted, flagged entries disabled.
void ListBox::Draw(void) {
    int y;
    int x;
    int start = 0;
    if (view) start = view->start;
    int flags = 0;
    int index;
    for (int row = 0; row < rows && (index = row + start, list->Get(index, &flags) != 0); ++row) {
        int disabled;
        bool selected;
        y = top;
        x = left;
        selected = *this->selected == index;
        disabled = flags != 0 ? 2 : 0;
        selected = selected != 0;
        const char* label = list->Get(index, 0);
        DrawStyledText(7, x + 2, y + row * rowHeight + 2, 0, 0, 0, label, selected | disabled, 0, (1.0f));
    }
}
// Up and Down move the selection by one, Page Up and Page Down by a page (scrolling the view too), Home and End to
// the first and last entry; the view then follows the selection.
int ListBox::HandleKey(int key) {

    switch (key) {
        case kKeyUp:
            if (*this->selected > 0) --*this->selected;
            UpdateListSelection(this);
            return 1;
        case kKeyDown:
            if (*this->selected + 1 < this->list->used) ++*this->selected;
            UpdateListSelection(this);
            return 1;
        case kKeyPageDown: {
            int last = this->list->used - 1;
            int next = *this->selected + view->page;
            *this->selected = MinI(last, next);
            SetListViewport(view, view->start + view->page);
            UpdateListSelection(this);
            return 1;
        }
        case kKeyPageUp: {
            int next = *this->selected - view->page;
            *this->selected = MaxI(0, next);
            SetListViewport(view, view->start - view->page);
            UpdateListSelection(this);
            return 1;
        }
        case kKeyHome:
            *this->selected = 0;
            UpdateListSelection(this);
            return 1;
        case kKeyEnd:
            *this->selected = this->list->used - 1;
            UpdateListSelection(this);
            return 1;
    }
    return 0;
}
// Scrolls the view so that the selected row is shown.
void UpdateListSelection(ListBox* self) {
    if (!self->view) return;
    if (*self->selected > self->view->start + self->view->page - 1) {
        SetListViewport(self->view, *self->selected - self->view->page + 1);
    }
    if (*self->selected < self->view->start) {
        SetListViewportValue(*self->selected, self->view);
    }
}

// Nothing calls this, so the linker stripped it; ListBox's inline destructor comes out here. Parameters are a guess.
DropdownList::DropdownList(int x, int y, int w, int h, StringList* list, int* selected)
    : ListBox(x, y, w, h, list, selected, 0) {
    width = w;
    height = h;
}

// While open, draws the list just below the widget (moved there for the draw), then the closed box.
void DropdownList::DrawCanvas(void* context) {
    if (active) {
        MoveTo(left, bottom + 3);
        int height = bottom - top;
        int width = Width();
        SetWidgetSize(this, this->width, this->height);
        ListBox::DrawCanvas(context);
        SetWidgetSize(this, width, height);
        MoveTo(left, top * 2 - 3 - bottom);
    }
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    UIWidget::DrawCanvas(context);
    int y, x;
    x = left;
    y = top;
    int width = Width();
    FillCanvasRect(x, y, x + width, bottom, gColorGray);
    const char* label = list->Get(*selected, 0);
    char buffer[80];
    sprintf(buffer, "%-*s `", columns, label ? label : "");
    DrawCanvasText(left + 1, top + 1, buffer, gColorBlack);
}
Input::Input(int x, int y, int width, int height, char* buffer, int capacity, int stride, int font, bool clear)
    : UIWidget(x, y, x + width, y + height + 3, 0) {
    if (clear) buffer[0] = 0;
    this->buffer = buffer;
    this->font = font;
    this->capacity = capacity < 0 ? -capacity : capacity;
    this->stride = stride;
    if (stride == 1 && capacity > 0)
        second = gxGetImage("slider.img");
    else
        second = 0;
    state = 0;
    first = gxGetImage("ibeam.img");
    cursor = strlen(buffer);
    AddWidgetNotify(this, 0, buffer, this->capacity * this->stride);
    if (second) {
        SetWidgetSize(this, Width(), GetImageHeight(second));
    }
}
// Never called (stripped from the game); kept because the game has its message. Helper name and body unproven.
void WidgetGetLineBadRow(int row) { GamePanic("GetLine: bad row %d", row); }

Input::~Input(void) {
    ReleaseImage(first);
    if (second) ReleaseImage(second);
}
// Draws the second image (if any) and the text clipped to the widget, and a yellow cursor line at the text cursor
// while focused.
void Input::DrawCanvas(void* context) {
    int cursorX;
    int cursorY;
    int x, y;

    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    x = left;
    y = top;
    SetCanvasClip(context, x, y, x + Width(), bottom);
    UIWidget::DrawCanvas(context);
    if (second != 0) {
        DrawClippedImageH((gxCanvas*)context, second, Left(), Top(), Width(), 0);
    }
    x = left;
    y = top;
    SetCanvasClip(context, x, y, x + Width(), bottom);
    DrawStyledTextWithEffects(font, left, top, buffer, focused != 0);
    if ((int) focused != 0) {
        CalculateTextCursorPosition(font, buffer, cursor, &cursorX, &cursorY);
        DrawCanvasLine(cursorX + left, cursorY + top + 2, cursorX + left, cursorY + top + 0xC, gColorYellow);
    }
    ResetCanvasClip(context);
}
// Draws the second image (if any) and the text, and a yellow cursor bar at the text cursor while focused.
void Input::Draw(void) {
    if (second) {
        float x = (float)(left - gLayoutWidth / 2);
        float y = (float)(gLayoutHeight / 2 - top);
        DrawImageWithParams(second, 0, x, y, (0.0f), (float)Width(), (float)GetImageHeight(second));
    }
    DrawStyledText(font, left, top, 0, 0, 0, this->buffer, focused != 0, 0, (1.0f));
    if (focused) {
        float x = (float)(left - gLayoutWidth / 2);
        float y = (float)(gLayoutHeight / 2 - top);
        char buffer[256];
        strcpy(buffer, this->buffer);
        if (cursor >= 0) buffer[cursor] = 0;
        x += (float)CalculateStyleTextWidth(font, buffer);
        float height = (float)CalculateStyleTextHeight(font, buffer);
        DrawColoredQuad(0xffffff00u, x, y - (3.0f), (1.0f) + x, (3.0f) + (y - height), (0.0f));
    }
}
void Input::PressPrimary(int x, int y) {
    cursor = FindNearestCharacterIndex(font, buffer, x - left, y - top);
    WidgetMarkDirty(this);
}
void Input::PropertyChanged(int, void*) {
    WidgetMarkDirty(this);
    HandleKey(0);
}
// Text entry for the input box: Home, End, Left, Right, Delete and Backspace edit the buffer at the cursor.
// Tab moves focus to the next widget (the previous one while key 0xfd is held); printable keys insert a character.
// Other keys go to the base widget handler; returns 1 when the key was used.
int Input::HandleKey(int key) {
    char* text = buffer;
    if (cursor > (int)strlen(text)) cursor = strlen(text);
    int capacity = this->capacity * stride;
    if (!focused) return 0;
    WidgetMarkDirty(this);
    if (key >= 0x160u && key <= 0x169u) key = (unsigned short)(key + 0xfed0);
    switch (key) {
        case kKeyHome:
            cursor = 0;
            WidgetMarkDirty(this);
            break;
        case kKeyEnd:
            cursor = strlen(buffer);
            WidgetMarkDirty(this);
            break;
        case kKeyLeft:
            if (cursor > 0) {
                cursor--;
                WidgetMarkDirty(this);
            }
            break;
        case kKeyRight:
            if ((unsigned int)cursor < strlen(buffer)) {
                cursor++;
                WidgetMarkDirty(this);
            }
            break;
        case kKeyDelete: {
            text = buffer;
            if (strlen(text) != 0) {
                int index = cursor;
                if ((unsigned int)index < strlen(text)) {
                    while (buffer[index]) {
                        buffer[index] = buffer[index + 1];
                        index++;
                    }
                }
            }
            WidgetMarkDirty(this);
            break;
        }
        case kKeyBackspace:
            if (strlen(buffer) != 0 && cursor > 0) {
                int i = --cursor;
                while (buffer[i]) {
                    buffer[i] = buffer[i + 1];
                    i++;
                }
            }
            WidgetMarkDirty(this);
            break;
        case kKeyTab:
            if (!IsKeyDown(0xfd))
                FocusNextFromWidget(this);
            else
                FocusPrevFromWidget(this);
            break;
        default:
            if (!(key & 0x100) && key > 31u) {
                text = buffer;
                if (strlen(text) < (unsigned int)(capacity - 1)) {
                    int i = strlen(text) + 1;
                    while (i > cursor) {
                        buffer[i] = buffer[i - 1];
                        i--;
                    }
                    buffer[cursor++] = (char)key;
                }
                WidgetMarkDirty(this);
            } else
                return UIWidget::HandleKey(key);
            break;
    }
    return 1;
}
CDetect::CDetect(int x, int y, const char* action, Binding* value, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0), action(action) {
    this->value = value;
    GetBindingText(buffer, 24, value);
    AddWidgetNotify(this, 0, value, 16);
    UpdateWidgetBounds(this);
}
// Control-detect field: shows the text of the binding being set.
void CDetect::PropertyChanged(int, void*) {
    GetBindingText(buffer, 24, value);
    WidgetMarkDirty(this);
}
// While the key detect dialog is up: once a valid input binding is found, stores its text, clears the key queue, sets
// the result to -2 and returns 1.
int UpdateKeyDetect(int* result) {
    InitializeJoyStatus(1);
    KeyDetect* file = &gKeyDetect;
    if (FindValidInputBinding(file->binding)) {
        GetBindingText(file->label, 24, file->binding);
        ClearKeyQueue();
        *result = -2;
        return 1;
    }
    return 0;
}
extern "C" {}
extern "C" {int UpdateKeyDetect(int* result);}
// Opens the "cancel.lyt" dialog (title "Set Control") and waits for a binding; when one is found (result -2) its text
// becomes the widget's text. Focus is cleared afterwards.
void CDetect::ReleasePrimary(int, int) {
    ResetInputBindState();

    strcpy(gKeyDetect.label, buffer);
    KeyDetect* file = &gKeyDetect;
    file->binding = value;
    MenuItem items[] = {CaptionItem("title", "Set Control", 128), MenuItem("message", 3, action, 128, 0),
                        MenuItem("no", 0, 0, -1, 0), MenuItem(kKeyEscape, -1), sMenuEnd};


    MenuDesc desc = {"cancel.lyt", 0, UpdateKeyDetect, 0, 0};
    desc.items = items;
    if ((-2) == UIDoMappedDialog(&desc, -999, -999, 1)) {
        strcpy(buffer, file->label);
        UpdateWidgetBounds(this);
    }
    ClearWidgetWindowFocus(this);
    WidgetMarkDirty(this);
}
Slider::Slider(int x, int y, int width, int height, float* value, float minimum, int rate, float maximum)
    : UIWidget(x, y, x + width, y + height, 0) {
    this->value = value;
    this->minimum = minimum;
    this->maximum = maximum;
    dragging = 0;
    this->rate = InlineWidgetAbsolute(rate);
    negative = rate < 0;
    background = gxGetImage("slider1.img");
    marker = gxGetImage("slider2.img");
    oldX = left;
    oldY = top;
    oldWidth = Width();
    oldHeight = bottom - top;
    int newHeight = GetImageHeight(background);
    if (bottom - top > newHeight) newHeight = bottom - top;
    SetWidgetSize(this, Width() - 1, newHeight);
    AddWidgetNotify(this, 0, value, 4);
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void Slider::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
// Handles keys only while selected; they step between rate evenly spaced values from minimum to maximum.
int Slider::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    float old = *this->value;
    switch (key) {
        case kKeyRight: {
            int index = (int)((0.005f) + (float)(rate - 1) * (old - minimum) / (maximum - minimum));
            float value = minimum + (float)(index + 1) * (maximum - minimum) / (float)(rate - 1);
            if (value < minimum) value = minimum;
            if (value > maximum) value = maximum;
            *this->value = value;
            if (FAbs(*this->value - old) <= __float_epsilon[0]) SuppressKeySound();
            return 1;
        }
        case kKeyLeft: {
            int index = (int)((0.005f) + (float)(rate - 1) * (old - minimum) / (maximum - minimum));
            float value = minimum + (float)(index - 1) * (maximum - minimum) / (float)(rate - 1);
            if (value < minimum) value = minimum;
            if (value > maximum) value = maximum;
            *this->value = value;
            if (FAbs(*this->value - old) <= __float_epsilon[0]) SuppressKeySound();
            return 1;
        }
        case kKeyUp:
            if (window->menuCount > 1) {
                UpdateWindowMenuSelection(window);
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                UpdateMenuSelection(window);
                return 1;
            }
            break;
    }
    return 0;
}
// While dragging and within 20 pixels of the slider, sets the value from the pointer's x relative to the slider's
// left edge (oldX), snapped to rate - 1 steps between minimum and maximum.
void Slider::PointerMove(int x, int y) {
    if (dragging && CheckHitAreaBounds(this, x, y)) {
        float raw = minimum + ((((float)(x - oldX)) * (maximum - minimum)) / ((float)(oldWidth - (oldWidth / rate))));
        int steps = rate - 1;
        float snapped = (float)(int)((0.005f) + (float)steps * (raw - minimum) / (maximum - minimum));
        float value = minimum + snapped * (maximum - minimum) / (float)steps;
        if (value < minimum) {
            value = minimum;
        }
        if (value > maximum) {
            value = maximum;
        }
        *this->value = value;
    }
}
int CheckHitAreaBounds(Slider* self, int x, int y) {
    return x >= self->oldX - 20 && x < self->oldX + self->oldWidth + 20 && y >= self->oldY - 20 &&
           y < self->oldY + self->oldHeight + 20;
}
// Draws the background and the marker, the marker filled across (Width() - 11) times the value's place between
// minimum and maximum.
void Slider::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    UIWidget::DrawCanvas(context);
    int span = Width() - 11;
    int fill;
    int selected = 0;
    fill = (int)((float)span * (*value - minimum) / (maximum - minimum));
    if (focus && *focus == token) selected = 1;
    DrawClippedImageH((gxCanvas*)context, background, Left(), Top(), Width(), selected);
    DrawClippedImageH((gxCanvas*)context, marker, this->left + 5, this->top + 5, fill, selected);
}
// Draws the background and the marker, the marker cropped to a fill of (Width() - 11) times the value's place between
// minimum and maximum.
void Slider::Draw(void) {
    int span = Width() - 11;
    int fill;
    int selected = 0;
    fill = (int)((float)span * (*value - minimum) / (maximum - minimum));
    if (focus && *focus == token) selected = 1;
    float width = (float)Width();
    float height = (float)(bottom - top);
    float x = (float)(left - gLayoutWidth / 2), y = (float)(gLayoutHeight / 2 - top);
    DrawImageWithParams(background, selected, x, y, (0.0f), width, height);
    DrawCroppedImage(marker, selected, x, y, (0.0f), (float)fill, height, (0.0f), (0.0f), (float)fill / width, (1.0f));
}
SimpleSlider::SimpleSlider(UIDesc* desc, float* value, int divisions, float minimum, float maximum)
    : UIWidget(desc->x, desc->y, desc->x + desc->dx, desc->y + desc->dy, 0) {
    this->value = value;
    this->minimum = minimum;
    this->maximum = maximum;
    step = (maximum - minimum) / (float)divisions;
    image = gxGetImage("slider2.img");
    focus = 0;
    token = MakeWidgetToken(desc->x, desc->y);
    nextTime = GetElapsedSeconds() - (0.3f);
    previousTime = nextTime;
}
SimpleSlider::~SimpleSlider(void) {ReleaseImage(image);}
// Draws the slider image cropped to the current fraction of its range, then the previous and next arrows at its ends.
// An arrow fades when the value is at that end of the range.
void SimpleSlider::Draw(void) {
    int previousFrame;
    int nextFrame;
    gArtSet* previousArrow;
    gArtSet* nextArrow;
    float nextX;
    float fraction;
    float height;
    float filledWidth;
    if (value)
        fraction = (*value - minimum) / (maximum - minimum);
    else
        fraction = (1.0f);
    float x = 0.0f, y = 0.0f;
    CalculateScreenPosition(&x, &y, left, top);
    float width = (float)Width();
    height = (float)(bottom - top);
    filledWidth = fraction * (float)GetImageWidth(image);
    float imageHeight = (float)GetImageHeight(image);
    previousFrame = 0;
    if (this->focus && *this->focus == token) previousFrame = 1;
    DrawCroppedImage(image, previousFrame, x + 0.5f * (width - (float)GetImageWidth(image)),
                     y + (imageHeight - height) / 2.0f, (0.0f), filledWidth, imageHeight, (0.0f), (0.0f), fraction,
                     (1.0f));

    previousArrow = GetBlinkerArt(0);
    nextArrow = GetBlinkerArt(1);
    int* current = this->focus;
    bool previousSelected = current && *current == token;
    if (previousSelected) {
        float now = GetElapsedSeconds();
        if ((0.3f) + previousTime > now)
            previousFrame = 2;
        else
            previousFrame = 1;
    } else
        previousFrame = 0;
    bool nextSelected = false;
    if (this->focus && *this->focus == token) nextSelected = true;
    if (nextSelected) {
        float now = GetElapsedSeconds();
        if ((0.3f) + nextTime > now)
            nextFrame = 2;
        else
            nextFrame = 1;
    } else
        nextFrame = 0;

    float previousOffset = ObservedArrowOffset(&previousTime), nextOffset = ObservedArrowOffset(&nextTime);
    previousOffset = (x - GetPictureWidth(previousArrow, previousFrame)) - previousOffset;
    nextX = x + width;
    nextX = nextOffset + nextX;
    u32 previousColor = 0xffffffffu, nextColor = 0xffffffffu;
    if (fraction <= __float_epsilon[0]) previousColor = ObservedArrowColor(&previousTime);
    if (fraction >= (1.0f) - __float_epsilon[0]) nextColor = ObservedArrowColor(&nextTime);

    if (previousArrow) {
        float arrowWidth = GetPictureWidth(previousArrow, previousFrame);
        float arrowHeight = GetArtHeight(previousArrow, previousFrame);
        DrawArtPictureRect(previousArrow, previousOffset, y + (arrowHeight - height) / 2.0f, (0.0f), arrowWidth,
                           arrowHeight, previousFrame, previousColor);
    }
    if (nextArrow) {
        float arrowWidth = GetPictureWidth(nextArrow, nextFrame);
        float arrowHeight = GetArtHeight(nextArrow, nextFrame);
        DrawArtPictureRect(nextArrow, nextX, y + (arrowHeight - height) / 2.0f, (0.0f), arrowWidth, arrowHeight,
                           nextFrame, nextColor);
    }
}
// Only while focused: Right and Left change the value by step within minimum and maximum (noting the time); Up and
// Down move the menu selection when the window has more than one entry; other keys are not taken.
int SimpleSlider::HandleKey(int key) {
    if (!focus || *focus != token) return 0;
    switch (key) {
        case kKeyRight:
            if (value && *value != maximum) {
                nextTime = GetElapsedSeconds();
                *value = MinF(*value + step, maximum);
            }
            break;
        case kKeyLeft:
            if (value && *value != minimum) {
                previousTime = GetElapsedSeconds();
                *value = MaxF(*value - step, minimum);
            }
            break;
        case kKeyUp:
            if (window->menuCount > 1) {
                UpdateWindowMenuSelection(window);
                UpdateUIPulse(0);
            } else
                return 0;
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                UpdateMenuSelection(window);
                UpdateUIPulse(0);
            } else
                return 0;
            break;
        default:
            return 0;
    }
    return 1;
}
// When the pads use menu focus, adds itself to the window's menu entries.
void SimpleSlider::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
IntSlider::IntSlider(int x, int y, int width, int height, int* value, int minimum, int maximum)
    : UIWidget(x, y, x + width, y + height, 0), value(value) {
    this->minimum = minimum;
    this->maximum = maximum;
    AddWidgetNotify(this, 0, value, 4);
    background = gxGetImage("slider1.img");
    marker = gxGetImage("slider2.img");
    if (background) {
        SetWidgetSize(this, Width(), GetImageHeight(background));
    }
    dragging = 0;
    focus = 0;
    token = MakeWidgetToken(x, y);
}
IntSlider::~IntSlider(void) {
    ReleaseImage(background);
    ReleaseImage(marker);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void IntSlider::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = UpdateMenuEntries(window, token, this);
        AddWidgetNotify(this, 1, focus, 4);
    }
}
// Only while focused: Right adds 1 up to maximum - 1 and Left subtracts 1 down to minimum (the key sound is muted at
// the end); Up and Down move the menu selection when the window has more than one entry.
int IntSlider::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    switch (key) {
        case kKeyRight:
            if (*value < maximum - 1)
                ++*value;
            else
                SuppressKeySound();
            return 1;
        case kKeyLeft:
            if (*value > minimum)
                --*value;
            else
                SuppressKeySound();
            return 1;
        case kKeyUp:
            if (window->menuCount > 1) {
                UpdateWindowMenuSelection(window);
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                UpdateMenuSelection(window);
                return 1;
            }
            break;
    }
    return 0;
}
// Starts dragging and sets the value from the press position along the track (width - 10), between minimum and
// Limit().
void IntSlider::PressPrimary(int x, int unused) {
    dragging = 1;
    int left = this->left;
    int minimum = this->minimum;
    int track = Width() - 10;
    int value = minimum + (maximum - minimum) * (x - left - 5) / track;
    if (value < minimum) value = minimum;
    int limit = Limit();
    if (value >= limit) value = limit;
    *this->value = value;
}
void IntSlider::ReleasePrimary(int x, int y) {
    PointerMove(x, y);
    dragging = 0;
}
void IntSlider::PointerMove(int x, int y) {
    if (dragging) PressPrimary(x, y);
}
// Draws the background and the marker, the marker filled across (Width() - 11) * (value - minimum) / (maximum -
// minimum - 1).
void IntSlider::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    int span = Width() - 11;
    int fill = (span * (*value - minimum)) / (maximum - minimum - 1);
    int selected = 0;
    if (focus && *focus == token) selected = 1;
    DrawClippedImageH((gxCanvas*)context, background, Left(), Top(), Width(), selected);
    DrawClippedImageH((gxCanvas*)context, marker, this->left + 5, this->top + 5, fill, selected);
}
// Draws the background and the marker, the marker stretched to the same fill as in DrawCanvas.
void IntSlider::Draw(void) {
    float height;
    int span = Width() - 11;
    int fill = (span * (*value - minimum)) / (maximum - minimum - 1);
    int selected = 0;
    if (focus && *focus == token) selected = 1;
    float x = (float)(left - gLayoutWidth / 2);
    float y = (float)(gLayoutHeight / 2 - top);
    height = (float)GetImageHeight(background);
    DrawImageWithParams(background, selected, x, y, (0.0f), (float)Width(), height);
    height = (float)GetImageHeight(marker);
    DrawImageWithParams(marker, selected, (5.0f) + x, y - (5.0f), (0.0f), (float)fill, height);
}
// Draws its canvas at the widget's position.
void CanvasWidget::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    BlitCanvasToScreen(canvas, left, top);
}
// Scroll bar for a list view (total rows, first row shown, page size), vertical or horizontal, with track and thumb
// images.
ScrollBar::ScrollBar(int x, int y, int width, int height, ListViewport* view, int horizontal)
    : UIWidget(x, y, x + width, y + height, 0) {
    UIWidget* self = this;
    if (!horizontal) {
        this->track = gxGetImage("vscroll.img");
        this->marker = gxGetImage("vthumb.img");
    } else {
        this->track = gxGetImage("hscroll.img");
        this->marker = gxGetImage("hthumb.img");
    }
    self->MoveTo(self->left, self->top);
    if (!horizontal) {
        int width = GetImageWidth(this->track);
        SetWidgetSize(self, width, self->bottom - self->top);
    } else {
        SetWidgetSize(self, self->Width(), GetImageHeight(this->track));
    }
    this->view = view;
    this->horizontal = horizontal;
    AddWidgetNotify(self, 0, view, 12);
    this->dragging = 0;
}
// Start dragging: pressing the thumb keeps the grab offset, pressing the track outside it pages toward the press.
void ScrollBar::PressPrimary(int x, int y) {
    dragging = 1;
    float ratio;
    if (horizontal == 0) {
        ListViewport* view = this->view;
        int top = this->top;
        ratio = (float)(bottom - top) / (float)view->total;
        int start = view->start;
        int low = top + (int)(ratio * (float)start) + 5;
        int high = top + (int)(ratio * (float)(start + view->page)) - 5;
        if (y >= low && y <= high) {
            grabY = (int)(ratio * (float)start) - y;
        } else {
            if (y < low) {
                int position = (int)((float)start - ((1.0f) / ratio) * (float)(high - low + 5));
                SetListViewportValue(position, view);
            } else {
                float page = ((1.0f) / ratio) * (float)(high - low + 5);
                int position = (int)(page + (float)start);
                SetListViewportValue(position, view);
            }
            dragging = 0;
        }
    } else {
        int total = this->view->total;
        int width = Width();
        ListViewport* view = this->view;
        ratio = (float)width / (float)total;
        int start = view->start;
        int left = this->left;
        int low = left + (int)(ratio * (float)start) + 5;
        int high = left + (int)(ratio * (float)(start + view->page)) - 5;
        if (x >= low && x <= high) {
            grabX = (int)(ratio * (float)start) - x;
        } else {
            if (x < low) {
                int position = (int)((float)start - ((1.0f) / ratio) * (float)(high - low + 5));
                SetListViewportValue(position, view);
            } else {
                float page = ((1.0f) / ratio) * (float)(high - low + 5);
                int position = (int)(page + (float)start);
                SetListViewportValue(position, view);
            }
            dragging = 0;
        }
    }
}
// While dragging, sets the list's first row from the pointer position plus the grab offset along the bar (vertical or
// horizontal), scaled by the total over the bar's length.
void ScrollBar::PointerMove(int x, int y) {
    if (dragging) {
        if (horizontal == 0) {
            ListViewport* state = view;
            int value = (int)(((float)state->total / (float)(bottom - top)) * (float)(y + grabY));
            SetListViewport(state, value);
        } else {
            int total = view->total;
            float ratio = (float)total / (float)Width();
            int value = (int)(ratio * (float)(x + grabX));
            SetListViewport(view, value);
        }
    }
}
void ScrollBar::ReleasePrimary(int, int) {
    dragging = 0;
}
// Draws the scroll bar track and thumb onto the given canvas. The thumb spans view->start to view->start + view->page
// out of the total; it uses the marker image when there is one, otherwise a gray beveled rectangle.
void ScrollBar::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    if (horizontal == 0) {
        DrawClippedImageV((gxCanvas*)context, track, left, top, bottom - top, 0);
    } else {
        DrawClippedImageH((gxCanvas*)context, track, Left(), Top(), Width(), 0);
    }
    int total = view->Total();
    if (view->page < total) {
        if (horizontal == 0) {
            int left = Left() + 1;
            float ratio = (float)(this->bottom - Top()) / (float)total;
            int right = Left() + Width() - 1;
            int top = Top() + (int)(ratio * (float)view->start) + 5;
            int bottom = Top() + (int)(ratio * (float)(view->start + view->page)) - 5;
            if (bottom - 1 > top + 1 && right - 1 > left + 1) {
                if (marker) {
                    gArtSet* image = marker;
                    int trackWidth = GetImageWidth(track);
                    int width = GetImageWidth(image);
                    DrawClippedImageV((gxCanvas*)context, marker, left + (trackWidth - width) / 2, top, bottom - top,
                                      0);
                } else {
                    FillCanvasRect(left, top, right, bottom, gColorGray);
                    const u32 dark = gColorDarkGray;
                    FillCanvasRect(left, bottom - 1, right, bottom, dark);
                    FillCanvasRect(right - 1, top, right, bottom, dark);
                    const u32 light = gColorWhite;
                    FillCanvasRect(left, top, right, top + 1, light);
                    FillCanvasRect(left, top, left + 1, bottom, light);
                }
            }
        } else {
            int width = Width();
            float ratio = (float)width / (float)total;
            int top = Top() + 1;
            int bottom = this->bottom - 1;
            int left = Left() + (int)(ratio * (float)view->start) + 5;
            int right = Left() + (int)(ratio * (float)(view->start + view->page)) - 5;
            if (right - 1 > left + 1 && bottom - 1 > top + 1) {
                if (marker) {
                    gArtSet* image = marker;
                    int trackHeight = GetImageHeight(track);
                    int height = GetImageHeight(image);
                    DrawClippedImageH((gxCanvas*)context, marker, left, top + (trackHeight - height) / 2, right - left,
                                      0);
                } else {
                    FillCanvasRect(left, top, right, bottom, gColorGray);
                    const u32 dark = gColorDarkGray;
                    FillCanvasRect(left, bottom - 1, right, bottom, dark);
                    FillCanvasRect(right - 1, top, right, bottom, dark);
                    const u32 light = gColorWhite;
                    FillCanvasRect(left, top, right, top + 1, light);
                    FillCanvasRect(left, top, left + 1, bottom, light);
                }
            }
        }
    }
}
// Same layout as DrawCanvas, drawn straight to the screen: the track image, then the thumb from the marker image
// or a beveled rectangle. The bevel fallback still draws through FillCanvasRect. Does nothing extra when the whole
// list fits in one page.
void ScrollBar::Draw(void) {
    float x = (float)(left - gLayoutWidth / 2);
    float y = (float)(gLayoutHeight / 2 - top);
    float width = (float)Width();
    DrawImageWithParams(track, 0, x, y, 0.0f, width, (float)(bottom - top));
    int total = view->Total();
    if (view->page < total) {
        if (horizontal == 0) {
            int left = Left() + 1;
            float ratio = (float)(this->bottom - Top()) / (float)total;
            int right = Left() + Width() - 1;
            int top = Top() + (int)(ratio * (float)view->start) + 5;
            int bottom = Top() + (int)(ratio * (float)(view->start + view->page)) - 5;
            if (bottom - 1 > top + 1 && right - 1 > left + 1) {
                if (marker) {
                    gArtSet* image = marker;
                    int trackWidth = GetImageWidth(track);
                    int width = GetImageWidth(image);
                    CalculateScreenPosition(&x, &y, left + (trackWidth - width) / 2, top);
                    DrawImageWithParams(marker, 0, x, y, 0.0f, (float)GetImageWidth(marker), (float)(bottom - top));
                    return;
                } else {
                    DebugPrint("_wid: ScrollBar, no slider(thumb), using 2D Draw");
                    FillCanvasRect(left, top, right, bottom, gColorGray);
                    const u32 dark = gColorDarkGray;
                    FillCanvasRect(left, bottom - 1, right, bottom, dark);
                    FillCanvasRect(right - 1, top, right, bottom, dark);
                    const u32 light = gColorWhite;
                    FillCanvasRect(left, top, right, top + 1, light);
                    FillCanvasRect(left, top, left + 1, bottom, light);
                }
            }
        } else {
            int width = Width();
            float ratio = (float)width / (float)total;
            int top = Top() + 1;
            int bottom = this->bottom - 1;
            int left = Left() + (int)(ratio * (float)view->start) + 5;
            int right = Left() + (int)(ratio * (float)(view->start + view->page)) - 5;
            if (right - 1 > left + 1 && bottom - 1 > top + 1) {
                if (marker) {
                    gArtSet* image = marker;
                    int trackHeight = GetImageHeight(track);
                    int height = GetImageHeight(image);
                    CalculateScreenPosition(&x, &y, left, top + (trackHeight - height) / 2);
                    DrawImageWithParams(marker, 0, x, y, 0.0f, (float)(right - left), (float)GetImageHeight(marker));
                    return;
                } else {
                    DebugPrint("_wid: ScrollBar, no slider(thumb), using 2D Draw");
                    FillCanvasRect(left, top, right, bottom, gColorGray);
                    const u32 dark = gColorDarkGray;
                    FillCanvasRect(left, bottom - 1, right, bottom, dark);
                    FillCanvasRect(right - 1, top, right, bottom, dark);
                    const u32 light = gColorWhite;
                    FillCanvasRect(left, top, right, top + 1, light);
                    FillCanvasRect(left, top, left + 1, bottom, light);
                }
            }
        }
    }
}
void MarkParentWidgetDirty(MenuState* self) {
    UIWidget* parent = self->widget;
    if (parent) WidgetMarkDirty(parent);
}
void MenuStateWatchValue(MenuState* self, int key, void* value, int size) {
    AddWidgetNotify(self->widget, key, value, size);
}
// The number of the widget's group (the index of its one set bit); anything else is a fatal error.
int GetControlGroup(MenuState* self) {
    unsigned int group = self->widget->group;
    for (int index = 0; index < 32; index++) {
        if (group == (1u << index)) return index;
    }
    GamePanic("UICustomControl::GetGroup can't find group for %x!", group);
    return 0;
}
}  // extern "C"

// MenuState::Finish (loadscrn and the menu states call it as a member): ends the running menu with result r.
// Its shared class declaration is in game/menustate.h.

void MenuState::Finish(int result) { SetWidgetWindowResult(result); }

extern "C" {
extern const u32 gColorBlue;
// Draws the menu grid cells, selection cursor, and item text onto the active canvas.
// Menu grid (pull-down menu bar): a header bar, each column's label and, for the selected column, its list of entries.
void MenuGrid::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    int l = left;
    int t = this->top;
    FillCanvasRect(l, t, l + Width(), t + 10, gColorBlue);
    int x = left;
    int y = this->top;
    for (int col = 0; col < table->count; col++) {
        MenuHitEntryNew* row = &table->entries[col];
        EntryList* list = row->list;
        DrawCanvasText(x + 2, y + 2, row->label, gColorBlack);
        if (col == this->row) {
            int h = (list->count + 1) * 10;
            FillCanvasRect(x, y + 10, x + 50, h + y, gColorWhite);
            for (int i = 0; i < list->count; i++) {
                if (i == column) {
                    FillCanvasRect(x + 1, y + 11 + i * 10, x + 49, y + 9 + (i + 1) * 10, gColorBlack);
                }
                int c = i == column ? gColorYellow : gColorBlack;
                DrawCanvasText(x + 2, y + 12 + i * 10, GetTableEntry(list, i)->label, c);
            }
        }
        x += 50;
    }
}

// Starts the press and picks the cell under the pointer.
void MenuGrid::PressPrimary(int x, int y) {
    active = 1;
    PointerMove(x, y);
    WidgetMarkDirty(this);
}
// Picks the cell under the pointer and, when a table entry and an item are picked, runs the item's callback and sets
// the window result to its context (when there is no callback or it returns true). The pick is cleared.
void MenuGrid::ReleasePrimary(int x, int y) {
    PointerMove(x, y);
    active = 0;
    if (row >= 0 && column >= 0) {
        TableEntry* record = GetTableEntry(table->entries[row].list, column);
        if (!record->callback || record->callback(record->context))
            SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(record->context));
    }
    row = -1;
    column = -1;
    WidgetMarkDirty(this);
}
// While pressed: in the first 10 pixels it picks the table entry under x (50 pixels wide each); below that, inside
// the picked entry's width, it picks the list item under y (10 pixels high each), else none.
void MenuGrid::PointerMove(int x, int y) {
    int left;
    int row;
    int top;
    int column;
    int headerRow;

    if ((int) active != 0) {
        if (this->row >= this->table->count) {
            this->row = -1;
        }
        top = this->top;
        if (y < (top + 0xA)) {
            headerRow = (x - this->left) / 50;
            if ((headerRow >= 0) && (headerRow < this->table->count)) {
                this->row = headerRow;
                this->column = -1;
            }
        } else {
            row = this->row;
            if (row >= 0) {
                left = this->left;
                int lo = row * 50;
                lo += left;
                if ((x >= lo) && (x <= row * 50 + 50 + left)) {
                    MenuHitTableNew* table = this->table;
                    EntryList* list = table->entries[row].list;
                    column = ((y - top) - 0xA) / 10;
                    if ((column >= 0) && (column < list->count)) {
                        this->column = column;
                        return;
                    }
                    this->column = -1;
                    return;
                }
                this->column = -1;
            }
        }
    }
}
UIImageButton::UIImageButton(int x, int y, int kind, int dx, int dy, UIImage* child)
    : UIWidget(x, y, x + dx, y + dy, kind) {
    posX = x;
    posY = y;
    this->kind = kind;
    this->child = child;
    Refresh();
}
UIImageButton::~UIImageButton(void) {delete child;}
void UIImageButton::Refresh(void) {WidgetMarkDirty(this);}
// Moves the widget and the image's position with it.
void UIImageButton::MoveTo(int x, int y) {
    UIWidget::MoveTo(x, y);
    posX = x;
    posY = y;
}
IButton::IButton(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*), unsigned char a,
                 unsigned char b)
    : UIImageButton(x, y, 0, dx, dy, child) {
    this->context = context;
    this->callback = callback;
    flag256 = a;
    activate_while_held = b;
    unknown255 = 0;
    active = 0;
}
ResourcePrefix::ResourcePrefix(const char* path, const char* label) {
    resource = gTextGetFont(path);
    text = label;
}
inline UIImage::~UIImage(void) {}
ResourcePrefix::~ResourcePrefix(void) {
    ReleaseGTextFont(resource);
}
// Draws the text in the prefix's font at (x, y).
void ResourcePrefix::Draw(int x, int y, int, unsigned int) {
    float screen_x, screen_y;
    CalculateScreenPosition(&screen_x, &screen_y, x, y);
    float zero = (0.0f);
    PrintfGText(resource, -1, 9, screen_x, screen_y, zero, "%s", text);
}
void ResourcePrefix::Rect(int first, int second, int* left, int* top, int* right, int* bottom) {
    *left = first;
    *top = second;
    *right = first + (int)CalculateTextWidth(resource, text, (1.0f));
    *bottom = first + GetGTextFontHeight(resource);
}
ImagePrefix::ImagePrefix(const char* path) {
    image = gArtGet(path);
}
ImagePrefix::~ImagePrefix(void) {
    if (image) gArtForget(image);
}
// Draws the given picture of the image at (x, y), if there is an image.
void ImagePrefix::Draw(int x, int y, int unused, unsigned int p_frame) {
    int frame = p_frame;
    if (image) {
        float zero = (0.0f);
        float screen_x, screen_y;
        CalculateScreenPosition(&screen_x, &screen_y, x, y);
        DrawArtPictureAtPosition(image, frame, screen_x, screen_y, zero);
    }
}
// The rectangle starts at (first, second); without an image it is 10 by 10, else as wide as the first picture.
void ImagePrefix::Rect(int first, int second, int* left, int* top, int* right, int* bottom) {
    *left = first;
    *top = second;
    if (!image) {
        *right = first + 10;
        *bottom = second + 10;
    } else {
        *right = first + (int)GetPictureWidth(image, 0);
        *bottom = first + (int)GetArtHeight(image, 0);
    }
}
// Loads the image; the size is w by h when both are above 0, else the image's own size.
AnimationPrefix::AnimationPrefix(const char* path, int w, int h) {
    handle = gxGetImage(path);
    if (w > 0 && h > 0) {
        width = (float)w;
        height = (float)h;
    } else {
        width = (float)GetImageWidth(handle);
        height = (float)GetImageHeight(handle);
    }
}
AnimationPrefix::~AnimationPrefix(void) {
    ReleaseImage(handle);
}
// The number of pictures in the image.
int AnimationPrefix::PictureCount(void) {
    int result = GetImagePictureCount(handle);
    if (result) result = GetImagePictureCount(handle);
    return result;
}
// Draws picture (frame modulo the picture count) at (x, y), stretched to width by height; nothing for frame
// 0xFFFFFFFF.
void AnimationPrefix::Draw(int x, int y, int unused, unsigned int p_frame) {
    u32 frame = p_frame;
    if (GetImagePictureCount(handle)) {
        float zero = (0.0f);
        float screen_x = zero, b = zero;
        CalculateScreenPosition(&screen_x, &b, x, y);
        if (frame != 0xFFFFFFFFu) {
            int selected = (int)frame % GetImagePictureCount(handle);
            DrawImageWithParams(handle, selected, screen_x, b, zero, width, height);
        }
    }
}
// The rectangle at (first, second) of width by height.
void AnimationPrefix::Rect(int first, int second, int* left, int* top, int* right, int* bottom) {
    *left = first;
    *top = second;
    *right = *left + (int)width;
    *bottom = *top + (int)height;
}
// Whether the test point is inside the rectangle at (x, y).
int AnimationPrefix::Hit(int x, int y, int testX, int testY) {
    int bottom, right, top, left;
    Rect(x, y, &left, &top, &right, &bottom);
    return testX >= left && testX < right && testY >= top && testY < bottom;
}
int AnimationPrefix::Frames(void) {
    return GetImagePictureCount(handle);
}
// A list of strings drawn on a circle (radius from the layout); the layout names the font, and a missing font panics.
CircleList::CircleList(UIDesc* desc, void* list) : UIWidget(desc), list((StringList*)list) {
    font = gTextGetFont(desc->name);
    if (!font) GamePanic("Widget CircleList: Invalid font %s", desc->name);
    color = desc->fielda0;
    radius = (float)desc->field9c;
    rate = (0.2094f);
}
CircleList::~CircleList(void) {ReleaseGTextFont(font);}
// Draws the list's entries around a circle of the given radius, one character at a time along it, with gaps that fill
// out the circumference; the whole ring turns with the time at its rate (fixed at 0.2094 in the constructor).
void CircleList::Draw(void) {
    int count;
    int i2;
    const CircularPoseTypedNew* src;
    CircularPoseTypedNew* dst;
    const char* text;
    int j;
    int i1;
    float base;
    float total;
    float spacing;
    float scale;
    float pos;
    float x;
    float y;
    char one[4];
    count = list->used;
    base = -rate * GetElapsedSeconds();
    if (count > 0) {
        total = (0.0f);
        for (i1 = 0; i1 < count; i1++) {
            total += CalculateTextWidth(font, list->Get(i1, 0), (1.0f));
        }
        spacing = (((6.2831855f) * radius) - total) / (float)count;
        scale = (-6.2831855f) / (total + (spacing * (float)count));
        CalculateScreenPosition(&x, &y, left, top);
        src = GetTopUIContext();
        dst = CreateUIContext(&src->xf, src->alpha);
        pos = (0.0f);
        for (i2 = 0; i2 < count; i2++) {
            text = list->Get(i2, 0);
            for (j = 0; j < (int)strlen(text); j++) {
                sprintf(one, "%c", (int)(signed char)text[j]);
                dst->xf = src->xf;
                Vec input = {x, y, 0.0f};
                ChoiceApplyOffsetNew(&dst->xf, &input);
                float angleProduct = scale * pos;
                Vec rotation = {0.0f, 0.0f, angleProduct + base};
                TurnEuler(&dst->xf.rot, *(const ValVec3*)&rotation);
                AppendNodeToUIList(dst);
                DrawColoredText(one, font, (0.0f), radius, color, 9, (1.0f), (0.0f), (1.0f));
                PopUIContext();
                pos += CalculateTextWidth(font, one, (1.0f));
            }
            pos += spacing;
        }
        DeleteUIContext(dst);
    }
}
void RefreshNavSelection(UIWidget*);
BottomBar::BottomBar(int x, int y, const StringList* list, int* selectedInput)
    : UIWidget(x, y, 0, 0, 0), selected(selectedInput) {
    count = list->used;
    font = gTextGetFont("uifnt.gtx");
    period = 18.0f;
    scale = 1.0f;
    for (int i = 0; i < 33; i++) {
        available[i] = false;
        if (i < count) {
            int flags = 0;
            const char* label = list->Get(i, &flags);
            if ((flags & 3) != 1) {
                available[i] = true;
            }
            icons[i] = (flags >> 2) & 63;
            widths[i] = scale * CalculateTextWidth(font, label, 1.0f);
            labels[i] = label;
        } else {
            labels[i] = 0;
            widths[i] = 0.0f;
            icons[i] = -1;
        }
    }
    pulse = 0.0f;
    second = 0.0f;
    first = 0.0f;
    speed = -240.0f;
    locked = false;
    RefreshNavSelection(this);
}
BottomBar::~BottomBar(void) {
    ReleaseGTextFont(font);
    font = 0;
}
// Draws a row of labels along the bottom of the screen with a drop shadow (offset 2); the selected label is skipped
// in the loop
// and redrawn last inside a translucent highlight box.
void BottomBar::Draw(void) {
    float y, x, selectedX, half, shadow;
    x = speed;
    y = (float)top;
    y = (240.0f) - y;
    selectedX = speed;
    shadow = (2.0f);
    half = (0.5f);
    int i;
    for (i = 0; i < count; i++) {
        if (i == *this->selected) {
            selectedX = x;
            {
                float w = widths[i];
                x += period + w * half;
            }
            if (i + 1 < count) {
                float w = widths[i + 1];
                x += w * half;
            }
        } else {
            DrawColoredText(labels[i], font, shadow + x, y - shadow, 0xff000000u, 12, scale, (0.0f), (1.0f));
            u32 color = GetSelectionColor(this, i);
            DrawColoredText(labels[i], font, x, y, color, 12, scale, (0.0f), (1.0f));
            {
                float w = widths[i];
                x += period + w * half;
            }
            if (i + 1 < count) {
                float w = widths[i + 1];
                x += w * half;
            }
        }
    }
    i = *this->selected;
    int selected = i;
    // An int-to-float conversion that is never used, as in the game. Its purpose is unknown.
    float screenWidth = (float)gLayoutWidth;
    float screenHeight = (float)gLayoutHeight;
    float left = selectedX - widths[selected] / 2.0f - period / 2.0f;
    left = 4.0f + left;
    int textHeight = GetGTextFontHeight(font);
    float height = (2.0f) + scale * (float)textHeight;
    float width = period + widths[selected];
    DrawColoredQuad(0x96646464u, left, y - (2.0f), left + width, (y - height) - 4.0f, (0.0f));
    DrawColoredQuad(0x96282828u, left, y - (2.0f), (2.0f) + left, (y - height) - 4.0f, (0.0f));
    DrawColoredQuad(0x96282828u, left, y - (2.0f), left + width, y - 4.0f, (0.0f));
    DrawColoredQuad(0x96aaaaaau, left, (y - height) - (2.0f), left + width, (y - height) - 4.0f, (0.0f));
    DrawColoredQuad(0x96aaaaaau, (left + width) - (2.0f), y - (2.0f), left + width, (y - height) - 4.0f, (0.0f));
    DrawColoredText(labels[selected], font, 4.0f + selectedX, y - 4.0f, 0xff000000u, 12, scale, (0.0f), (1.0f));
    u32 color = GetSelectionColor(this, selected);
    DrawColoredText(labels[selected], font, (2.0f) + selectedX, y - (2.0f), color, 12, scale, (0.0f), (1.0f));
}
// Moves the selection to the next available item to the right, or if there is none, to the first available one from
// the left.
void SelectNextNavItem(UIWidget* self) {
    BottomBar* f = (BottomBar*)self;
    int selected = *f->selected;
    int i = selected + 1;
    int count = f->count;
    for (int step = 1; i < count; i++, step++) {
        if (f->available[*f->selected + step]) {
            *f->selected += step;
            return RefreshNavSelection(self);
        }
    }
    for (int step = selected; step > 0; step--) {
        if (f->available[*f->selected - step]) {
            *f->selected -= step;
            return RefreshNavSelection(self);
        }
    }
}
// Moves the selection to the next available item to the left, or if there is none, to the last available one from the
// right.
void UpdateNavigationSelection(UIWidget* self) {
    BottomBar* f = (BottomBar*)self;
    int selected = *f->selected;
    for (int step = 1; selected - step >= 0; step++) {
        if (f->available[*f->selected - step]) {
            *f->selected -= step;
            RefreshNavSelection(self);
            return;
        }
    }
    for (int step = f->count - selected - 1; step > 0; step--) {
        if (f->available[*f->selected + step]) {
            *f->selected += step;
            RefreshNavSelection(self);
            return;
        }
    }
}
// The colour of item index: translucent gray 0xE6969696 when locked, else gray 0xFF9F9F9F, white if available, or
// 0xFFFFD03F when it is the selected one at pulse 1.
u32 GetSelectionColor(BottomBar* self, int index) {
    if (self->locked) return 0xe6969696u;
    u32 color = 0xff9f9f9fu;
    if (self->available[index]) color = 0xffffffffu;
    if (index == *self->selected && (1.0f) == self->pulse) color = 0xffffd03fu;
    return color;
}
void BottomBar::Update(void) {
    UIWidget::Update();
    pulse = (1.0f);
}
void RefreshNavSelection(UIWidget*) {}
// Unless locked: Left selects the previous available item and Right the next.
int BottomBar::HandleKey(int key) {
    if (locked) return 0;
    switch (key) {
        case kKeyLeft:
            UpdateNavigationSelection(this);
            return 1;
        case kKeyRight:
            SelectNextNavItem(this);
            return 1;
    }
    return 0;
}
void LockSelectionPrefix(BottomBar* self) {
    self->locked = 1;
}
void UnlockSelectionPrefix(BottomBar* self) {
    self->locked = 0;
}
int GetSelectionCount(BottomBar* self) {
    return self->count;
}
int GetSelectionGroup(BottomBar* self, int index) {
    return self->icons[index];
}
BarTab::BarTab(int x, int y, void* model, int* watched)
    : BottomBar(x, y, (const StringList*)model, watched), watched(watched) {
    if (watched) AddWidgetNotify(this, 0, watched, 4);
    AddWidgetNotify(this, 1, GetUiWindowOpenedFlag(), 1);
}
// Shows or hides the window groups at once (PropertyChanged(2, 0)), unlocks the selection and resets the menu cursor.
void BarTab::Open(void) {
    PropertyChanged(2, 0);
    UnlockSelectionPrefix(this);
    ResetMenuCursor(window);
}
// Show the window group of the selected tab and hide the others; mode 2 does it at once, otherwise over 0.3 s.
void BarTab::PropertyChanged(int mode, void*) {
    Window* window;
    for (int i = 0; i < GetSelectionCount(this); i++) {
        if (i == *watched) {
            float duration = mode == 2 ? (0.0f) : (0.3f);
            window = this->window;
            int item = GetSelectionGroup(this, i);
            ShowWindowGroup(window, item, duration);
        } else {
            float duration = mode == 2 ? (0.0f) : (0.3f);
            window = this->window;
            int item = GetSelectionGroup(this, i);
            HideWindowGroup(window, item, duration);
        }
    }
    WidgetMarkDirty(this);
}
// Once the window has opened, Right selects the next item and Left the previous; other keys go to the widget.
int BarTab::HandleKey(int key) {
    if (*GetUiWindowOpenedFlag()) {
        switch (key) {
            case kKeyRight:
                SelectNextNavItem(this);
                return 1;
            case kKeyLeft:
                UpdateNavigationSelection(this);
                return 1;
        }
    }
    return UIWidget::HandleKey(key);
}
// Unlocks the selection once the window has opened, else locks it, then draws the bar.
void BarTab::Draw(void) {
    if (*GetUiWindowOpenedFlag())
        UnlockSelectionPrefix(this);
    else
        LockSelectionPrefix(this);
    BottomBar::Draw();
}
int BarTab::CanFocus(void) {return 1;}
// Loads the image named in the description (if any) and takes its screen position; width and height are both the
// description's dx, and field9c is the index to match against the list (the context).
MenuImage::MenuImage(UIDesc* desc, void* context) : UIWidget(desc) {
    CalculateScreenPosition(&x, &y, desc->x, desc->y);
    selected = desc->field9c;
    const char* name = desc->name;
    if (name)
        image = gxGetImage(name);
    else
        image = 0;
    width = (float)desc->dx;
    height = (float)desc->dx;
    alpha = (1.0f);
    asset = CreateIdentityUIContext();
    list = (CycleList*)context;
}
// Releases the image and deletes its context.
MenuImage::~MenuImage(void) {
    if (image) ReleaseImage(image);
    image = 0;
    DeleteUIContext(asset);
}
// Draws the image, when there is one, at opacity 1 - alpha when that is above 0.
void MenuImage::Draw(void) {
    asset->alpha = (1.0f) - alpha;
    float zero = (0.0f);
    if (asset->alpha > zero && image) {
        FullDrawStatePrefix scope;
        const UIContext* context = GetTopUIContext();
        CombineUIContexts(&scope, asset, context);
        AppendNodeToUIList(&scope);
        DrawImageWithParams(image, 0, x, y, zero, width, height);
        PopUIContext();
    }
}
// Sets alpha to 0 when this image's index is the list's current one, else to 1.
void MenuImage::Update(void) {
    if (selected == list->cur)
        alpha = (0.0f);
    else
        alpha = (1.0f);
    UIWidget::Update();
}
// A menu movie (it can end the window when playback finishes). On a 4:3 screen a layout over 600 wide and 460 tall is
// stretched 4/3 sideways about the centre.
MovieWidget::MovieWidget(UIDesc* desc, const char* name) : UIWidget(desc) {
    this->name = 0;
    notify = 0;
    context = reinterpret_cast<void*>(-2);
    callback = 0;
    if (!IsWidescreen() && Width() > 600 && bottom - this->top > 460) {
        int left = gScreenWidth / 2 + Round(1.3333333f * (float)(this->left - gScreenWidth / 2));
        int top = gScreenHeight / 2 + Round((float)(this->top - gScreenHeight / 2));
        int width = Round(1.3333333f * (float)Width());
        int height = Round((float)(bottom - this->top));
        this->left = left;
        this->top = top;
        right = left + width;
        bottom = top + height;
    }
    CalculateScreenPosition(&this->x, &this->y, this->left, this->top);
    this->width = (float)Width();
    this->height = (float)(bottom - this->top);
    if (name)
        this->name = name;
    else
        this->name = desc->name;
    bool flag = desc->fielda4 != 0;
    movie = 0;
    notify = flag;
}
MovieWidget::~MovieWidget(void) {
    if (movie) FreeMovieInfo(movie);
}
// Opens the movie by name and opens it again when the name changed. With notify, when the movie has ended (or could
// not be opened) it calls the callback and sets the window result; the movie is updated every frame.
void MovieWidget::Update(void) {
    UIWidget::Update();
    if (!movie) {
        if (name) {
            movie = OpenMoviePlayInfo(name, !notify);
            if (!movie && notify) {
                if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
            }
        }
    } else {
        if (notify && IsMoviePlaybackFinished(movie)) {
            if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
        }
        if (name && !MovieInfoMatchesName(movie->name, name)) {
            FreeMovieInfo(movie);
            DebugPrint("MovieWidget: loading '%s'", name);
            movie = OpenMoviePlayInfo(name, !notify);
        }
    }
    if (movie) UpdateMovie(movie);
}
void MovieWidget::UpdateBackground(void) {
    UIWidget::UpdateBackground();
    if (movie) UpdateMovie(movie);
}
void MovieWidget::Draw(void) {
    if (movie) RenderMovieInfo(movie, x, y, width, height);
}
// Loads the layout's image from uibig.res when the widget is made.
DynamicLoadBackground::DynamicLoadBackground(UIDesc* desc) : UIWidget(desc) {
    CalculateScreenPosition(&x, &y, desc->x, desc->y);
    width = (float)desc->dx;
    height = (float)desc->dy;
    char path[256];
    sprintf(path, "*uibig.res/%s", desc->name);
    image = gxGetImage(path);
    if (!image) DebugPrint("Couldn't load the image %s", path);
}
DynamicLoadBackground::~DynamicLoadBackground(void) {
    if (image) ReleaseImage(image);
    image = 0;
}
void DynamicLoadBackground::Draw(void) {
    if (image) DrawImageWithParams(image, 0, x, y, (0.0f), width, height);
}
// A button that fades; the top bit of the layout's field9c picks the mode. It takes a callback and a frame pointer.
FadeButton::FadeButton(void* context, UIDesc* desc, int (*callback)(void*), int* frame) : UIWidget(desc) {
    CalculateScreenPosition(&this->x, &this->y, desc->x, desc->y);
    this->width = (float)desc->dx;
    this->height = (float)desc->dy;
    this->active = 0;
    this->pressed = 0;
    this->mode = desc->field9c >> 31;
    float alpha;
    if (this->mode == 0)
        alpha = (0.0f);
    else
        alpha = (0.1f);
    this->blend = alpha;
    this->alpha = alpha;
    this->token = MakeWidgetToken(left, top);
    this->focus = 0;
    this->callback = callback;
    this->context = context;
    this->speed = InlineWidgetAbsolute(desc->field9c);
    this->asset = CreateIdentityUIContext();
    this->scope = CreateIdentityUIContext();
    this->elapsed = (0.0f);
    this->frame = frame ? *frame : 0;
    char path[256];
    strcpy(path, desc->name);
    this->image = gxGetImage(path);
    if (!this->image) DebugPrint("Couldn't load the image %s", path);
}
// Releases the image and deletes its two contexts.
FadeButton::~FadeButton(void) {
    if (image) ReleaseImage(image);
    image = 0;
    DeleteUIContext(scope);
    DeleteUIContext(asset);
}
// Adds itself to the window's menu entries and watches the focus.
void FadeButton::OnAddedToWindow(void) {
    focus = UpdateMenuEntries(window, token, this);
    AddWidgetNotify(this, 0, focus, 4);
    PropertyChanged(0, 0);
}
// Drives alpha (the opacity used when drawing): it rises, pulsing, while the button is active, and falls back after
// it was; in mode 1 it never goes below 0.1.
void FadeButton::Update(void) {
    if (GetElapsedSeconds() < elapsed) elapsed = GetElapsedSeconds();
    switch (mode) {
        case 0:
            if (active) {
                float wave = (0.5f) + (0.5f) * (float)sin((float)(speed + 1) * (GetElapsedSeconds() - elapsed));
                alpha = MinF((float)(speed + 1) * (GetElapsedSeconds() - elapsed), wave);
            } else if (pressed) {
                if (alpha < (0.005f)) {
                    pressed = 0;
                    alpha = (0.0f);
                } else
                    alpha = MaxF(blend - (float)(speed + 1) * (GetElapsedSeconds() - elapsed), (0.0f));
            }
            break;
        case 1:
            if (active) {
                float wave = 0.45f + ((0.1f) + 0.45f * (float)sin((float)-speed * (GetElapsedSeconds() - elapsed)));
                alpha = MinF((0.1f) + (float)speed * (GetElapsedSeconds() - elapsed), wave);
            } else if (pressed) {
                if (alpha < 0.105000004f) {
                    pressed = 0;
                    alpha = (0.1f);
                } else
                    alpha = MaxF(blend - (float)speed * (GetElapsedSeconds() - elapsed), (0.1f));
            }
            break;
    }
    UIWidget::Update();
}
// Becomes active when it gets the focus; when it loses it, it goes inactive and fades out. Notes the time and the
// current alpha.
void FadeButton::PropertyChanged(int, void*) {
    if (!active && token == *focus) {
        pressed = 0;
        active = 1;
    } else if (active && token != *focus) {
        active = 0;
        pressed = 1;
    }
    elapsed = GetElapsedSeconds();
    blend = alpha;
}
// Draws the image at opacity 0.5 when disabled, alpha when active, else 1 in mode 1 or 0.
void FadeButton::Draw(void) {
    if (image) {
        if (!enabled)
            asset->alpha = (0.5f);
        else if (active)
            asset->alpha = alpha;
        else
            asset->alpha = mode == 1 ? (1.0f) : (0.0f);
        CombineUIContexts(scope, GetTopUIContext(), asset);
        AppendNodeToUIList(scope);
        int frame, height;
        height = bottom - top;
        frame = this->frame % GetImagePictureCount(image);
        DrawImageWithParams(image, frame, x, y, (0.0f), (float)Width(), (float)height);
        PopUIContext();
    }
}
// Only while focused: Enter runs the callback and, when it returns true (or there is none), sets the window result to
// the context; Up and Down move the menu selection.
int FadeButton::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    switch (key) {
        case kKeyEnter:
            if (callback && !callback(context)) return 1;
            SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
            return 1;
        case kKeyUp:
            UpdateWindowMenuSelection(window);
            return 1;
        case kKeyDown:
            UpdateMenuSelection(window);
            return 1;
    }
    return 0;
}
// Enter, Up and Down, unless another entry has the focus.
int FadeButton::WantsKey(int key) {
    if (focus && token != *focus) return 0;
    return key == kKeyEnter || key == kKeyUp || key == kKeyDown;
}
// A block of text from the layout; fielda0 picks its source (0 a localized string, 1 a random "Continued on" code).
TextBox::TextBox(PtrInt context, UIDesc* desc) : UIWidget(desc) {
    strcpy(text, "");
    localized = 0;
    switch (desc->fielda0) {
        case 0:
            localized = 1;
            strcpy(text, "");
            break;
        case 1: {
            int second = RandomIntInRange(1, 1, 8);
            int first = RandomIntInRange(1, 0x42, 0x45);
            sprintf(text, "Continued on %c%d", first, second);
            break;
        }
    }
    if (context)
        this->context = context;
    else
        this->context = (PtrInt)GetLocalizedString(desc->style);
    font = gTextGetFont(desc->name);
    style = desc->field90;
    flags = desc->flags;
    scale = desc->scale / (float)GetGTextFontHeight(font);
    owned = 0;
    asset = 0;
    float x, y, z;
    memcpy(&x, &desc->fielda4, 4);
    memcpy(&y, &desc->fielda8, 4);
    memcpy(&z, &desc->fieldac, 4);
    if (!(FAbs(x) <= __float_epsilon[0] && FAbs(y) <= __float_epsilon[0] && FAbs(z) <= __float_epsilon[0]))
        InitTextBoxRotation(this, x, y, z);
}
// Deletes its context when it owns it, releases the font and clears the text.
TextBox::~TextBox(void) {
    if (owned) DeleteUIContext(asset);
    ReleaseGTextFont(font);
    font = 0;
    context = 0;
    strcpy(text, "");
}
// Gives the text box its own context turned by the three angles (in degrees).
void InitTextBoxRotation(TextBox* self, float x, float y, float z) {
    self->owned = 1;
    self->asset = CreateIdentityUIContext();
    ValVec3 rotation;
    rotation.x = DegToRad(x);
    rotation.y = DegToRad(y);
    rotation.z = DegToRad(z);
    TurnEuler(&self->asset->xf.rot, rotation);
}
// The start of the next character: 3 bytes on after a lead byte 0xE0 to 0xEF, 2 after 0xC0 to 0xDF, else 1.
static inline const char* NextResourceTextGlyphNew(const char* text) {
    const unsigned char* utf8 = (const unsigned char*)text;
    if ((*utf8 & 0xf0) == 0xe0) return text + 3;
    if ((*utf8 & 0xe0) == 0xc0) return text + 2;
    return text + 1;
}
// The text box's top edge, kept in a one-float struct as the shipped game has it. Name unproven.
struct ResourceOrigin{float y;};
// Word-wraps the text to the box width and draws it one line per row. Flag 16 centers the block vertically, flag 4
// centers each line and flag 2 justifies it. A '^' in the text is drawn as a space.
// If the box is not localized and a line would fall below the bottom, this->text is drawn once at that line, slightly
// smaller, and drawing stops.
void TextBox::Draw(void) {


    char firstPass[512];
    char output[512];
    FullDrawStatePrefix scope;
    if (owned) {
        CombineUIContexts(&scope, asset, GetTopUIContext());
        AppendNodeToUIList(&scope);
    }
    float width = (float)Width();
    int top = this->top;
    float height = (float)(bottom - top);
    const char* text = (const char*)context;
    strlen(text);
    float left = (float)this->left;
    ResourceOrigin origin;
    origin.y = (float)top;
    // With flag 16, count wrapped lines first so the block can be centered vertically.
    if (this->flags & 16) {
        int lines = 0;
        while (*text) {
            ++lines;
            const char* begin = text;
            memset(firstPass, 0, sizeof(firstPass));
            char* destination = firstPass;
            do {
                const char* next = NextResourceTextGlyphNew(text);
                int n = next - text;
                for (int i = 0; i < n; i++)
                    *destination++ = *text++;
            } while (scale * CalculateTextWidth(font, firstPass, (1.0f)) < width && *text && *text != '\n');
            const char* end = text;
            if (*text) {
                while (*text != ' ' && *text != '\n' && text > begin)
                    --text;
            }
            if (text <= begin) text = end;
            if (*text == ' ' || *text == '\n') ++text;
        }
        origin.y = origin.y + (0.5f) * (float)(bottom - this->top);
        int lineHeight = GetGTextFontHeight(font);
        float fontHeight = (float)lineHeight;
        float scaledLineCount = ((0.5f) * (float)(lines - 1)) * scale;
        origin.y = origin.y - scaledLineCount * fontHeight;
    }
    int line = 0;
    text = (const char*)context;
    // Word-wrap each line into output, replace '^' with spaces, and draw aligned or justified text.
    while (*text) {
        const char* begin = text;
        memset(output, 0, sizeof(output));
        int size = 0;
        while (scale * CalculateTextWidth(font, output, (1.0f)) < width && *text && *text != '\n') {
            const char* next = NextResourceTextGlyphNew(text);
            int n = next - text;
            for (int i = 0; i < n; i++)
                output[size++] = *text++;
        }
        const char* end = text;
        int originalSize = size;
        if (*text) {
            while (*text != ' ' && text != begin && *text != '\n') {
                --text;
                --size;
            }
        }
        if (text == begin) {
            text = end;
            size = originalSize;
        }
        output[size] = 0;
        if (*text == ' ' || *text == '\n') ++text;
        for (int i = 0; i < size; i++) {
            if (output[i] == '^') output[i] = ' ';
        }
        int screenHeight = gLayoutHeight;
        float projectedX = (float)gLayoutWidth / (-2.0f);
        float x = projectedX + left;
        int h = GetGTextFontHeight(font);
        float metric = scale * (float)h;
        float y = (float)line++ * metric;
        y = origin.y + y;
        y = (((float)screenHeight / 2.0f)) - y;
        if (!localized && y < ((float)screenHeight / 2.0f) - (height + (float)this->top)) {
            DrawColoredText(this->text, font, x + width, y, style, 10, scale - (0.1f), (0.0f), (1.0f));
            break;
        }
        int flags = this->flags;
        if (flags & 4) x += (width / 2.0f);
        if (flags & 2)
            DrawTextJustified(output, font, style, 9, x, y, scale, width, (0.0f), (1.0f));
        else
            DrawColoredText(output, font, x, y, style, flags, scale, (0.0f), (1.0f));
    }
    if (owned) PopUIContext();
}
// A rolling list of buttons: the count (1 to 3) comes from the layout, and lines are the font height plus 5 apart.
ButtonList::ButtonList(CycleList* list, UIDesc* desc) : UIWidget(desc), list(list) {
    font = gTextGetFont("uifnt.gtx");
    count = MinI(MaxI(desc->field9c, 1), 3);
    x = (float)gLayoutWidth / (-2.0f);
    x += (float)left;
    y = (float)gLayoutHeight / 2.0f - (float)top;
    lineHeight = (5.0f) + (float)GetGTextFontHeight(font);
    period = lineHeight * (float)this->list->rows;
    upper = y + (0.5f) * period;
    lower = y - (0.5f) * period;
    int row = 0;
    rows = (RollingRow*)operator new[](this->list->rows * 12, "button_info");
    for (int i = this->list->cur; i < this->list->rows; i++) {
        rows[i].current = y - lineHeight * (float)row;
        if (rows[i].current < lower) rows[i].current += period;
        float current = rows[i].current;
        rows[i].target = current;
        rows[i].previous = current;
        row++;
    }
    for (int i = 0; i < this->list->cur; i++) {
        rows[i].current = y - lineHeight * (float)row;
        if (rows[i].current < lower) rows[i].current += period;
        float current = rows[i].current;
        rows[i].target = current;
        rows[i].previous = current;
        row++;
    }
    direction = 0;
    stamp = GetElapsedSeconds();
    elapsed = (0.0f);
    nextStamp = GetElapsedSeconds();
    focus = 0;
    token = MakeWidgetToken(left, top);
}
// Frees the rows and releases the font.
ButtonList::~ButtonList(void) {
    if (rows) operator delete[](rows);
    rows = 0;
    if (font) ReleaseGTextFont(font);
    font = 0;
    list = 0;
}
void ButtonList::OnAddedToWindow(void) {
    focus = UpdateMenuEntries(window, token, this);
    AddWidgetNotify(this, 1, focus, 4);
}
void ButtonList::Update(void) {UIWidget::Update();}
// Moves the rows of a rolling button list toward their target positions over 0.2 s. Direction 1 rolls rows toward
// lower positions and 2 toward higher ones; a row that leaves the lower or upper bound wraps around by one period.
void UpdateRollingRows(ButtonList* self) {
    if (self->direction) {
        float now = GetElapsedSeconds();
        if (self->stamp > now) self->stamp = now - 0.2f;
        float elapsed = now - self->stamp;
        if (elapsed > 0.2f) {
            for (int i = 0; i < self->list->rows; i++) {
                float target = self->rows[i].target;
                self->rows[i].current = target;
                self->rows[i].previous = target;
            }
            self->direction = 0;
        } else {
            for (int i = 0; i < self->list->rows; i++) {
                switch (self->direction) {
                    case 0:
                        break;
                    case 2:
                        if (self->rows[i].target > self->rows[i].previous)
                            self->rows[i].current =
                                InlineWidgetInterpolate(self->rows[i].previous, self->rows[i].target, elapsed, 0.2f);
                        else if (self->rows[i].target < self->rows[i].previous) {
                            if (self->rows[i].current > self->rows[i].target)
                                self->rows[i].current = InlineWidgetInterpolate(
                                    self->rows[i].previous, self->upper + (self->rows[i].target - self->lower), elapsed,
                                    0.2f);
                            else if (self->rows[i].current < self->rows[i].target)
                                self->rows[i].current =
                                    InlineWidgetInterpolate(self->lower - (self->upper - self->rows[i].previous),
                                                            self->rows[i].target, elapsed, 0.2f);
                        }
                        break;
                    case 1:
                        if (self->rows[i].target < self->rows[i].previous)
                            self->rows[i].current =
                                InlineWidgetInterpolate(self->rows[i].previous, self->rows[i].target, elapsed, 0.2f);
                        else if (self->rows[i].target > self->rows[i].previous) {
                            if (self->rows[i].current < self->rows[i].target)
                                self->rows[i].current = InlineWidgetInterpolate(
                                    self->rows[i].previous, self->lower - (self->upper - self->rows[i].target), elapsed,
                                    0.2f);
                            else if (self->rows[i].current > self->rows[i].target)
                                self->rows[i].current =
                                    InlineWidgetInterpolate(self->upper + (self->rows[i].previous - self->lower),
                                                            self->rows[i].target, elapsed, 0.2f);
                        }
                        break;
                }
                if (self->rows[i].current > self->upper)
                    self->rows[i].current -= self->period;
                else if (self->rows[i].current < self->lower)
                    self->rows[i].current += self->period;
            }
        }
    }
}
// Draws a rolling list around its center line. Rows within three lines of the center get an alpha and gray level from a
// nine-band table keyed by its position, so rows fade out toward the ends; the center row is fully opaque.
// When another widget holds focus only the center row shows, in a darker gray. Each row gets a drop shadow.
void ButtonList::Draw(void) {
    int unfocused;
    int *focus_token;
    int focused;
    int row;
    unsigned int left;
    float *alpha_tab;
    RollingRow *row_tab;
    const float *band_top;
    unsigned int gray_from;
    unsigned int gray_to;
    int band;
    unsigned char *gray_tab;
    int gray;
    int shadow_gray;

    float alpha_from;


    float alpha_to;
    float rising;

    float t_min;
    float falling;
    float row_y;
    float t_max;
    float margin;
    float reach_lines;
    float alpha;
    float shadow_offset;
    float alpha_scale;
    float band_low;
    float t;

    float rising_raw;
    float falling_raw;


    UpdateRollingRows(this);
    // Advance focus fade timer and build the 9 vertical alpha/gray interpolation bands.
    if ((int) this->enabled == 0) {
        if ((FAbs(this->elapsed) <= *__float_epsilon) || (GetElapsedSeconds() < this->nextStamp)) {
            this->nextStamp = GetElapsedSeconds();
        }
        rising_raw = this->elapsed + ((4.0f) * (GetElapsedSeconds() - this->nextStamp));
        rising = (1.0f);
        rising = MinF(rising, rising_raw);
        rising = MaxF(rising, (0.001f));
        this->elapsed = rising;
        this->nextStamp = GetElapsedSeconds();
    } else {
        if ((FAbs(this->elapsed - (1.0f)) <= *__float_epsilon) || (GetElapsedSeconds() < this->nextStamp)) {
            this->nextStamp = GetElapsedSeconds();
        }
        falling_raw = this->elapsed - ((4.0f) * (GetElapsedSeconds() - this->nextStamp));
        falling = (0.999f);
        falling = MinF(falling, falling_raw);
        falling = MaxF(falling, (0.0f));
        this->elapsed = falling;
        this->nextStamp = GetElapsedSeconds();
    }


    float positions[9];
    positions[0] = this->y + 4.0f * this->lineHeight;
    positions[1] = this->y + 3.0f * this->lineHeight;
    positions[2] = this->y + 2.0f * this->lineHeight;
    positions[3] = this->y + this->lineHeight;
    positions[4] = this->y;
    positions[5] = this->y - this->lineHeight;
    positions[6] = this->y - 2.0f * this->lineHeight;
    positions[7] = this->y - 3.0f * this->lineHeight;
    positions[8] = this->y - 4.0f * this->lineHeight;


    float normal[9] = {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    normal[0] = LerpRange(3.0f, 4.0f, 0.0f, 0.15f, (float)this->count);
    normal[1] = LerpRange(2.0f, 3.0f, 0.0f, 0.15f, (float)this->count);
    normal[2] = LerpRange(1.0f, 3.0f, 0.0f, 0.35f, (float)this->count);
    normal[3] = LerpRange(0.0f, 3.0f, 0.0f, 0.75f, (float)this->count);
    normal[5] = LerpRange(0.0f, 3.0f, 0.0f, 0.75f, (float)this->count);
    normal[6] = LerpRange(1.0f, 3.0f, 0.0f, 0.35f, (float)this->count);
    normal[7] = LerpRange(2.0f, 3.0f, 0.0f, 0.15f, (float)this->count);
    normal[8] = LerpRange(3.0f, 4.0f, 0.0f, 0.15f, (float)this->count);
    unfocused = 0;
    unsigned char colorsA[9] = {255, 255, 255, 255, 255, 255, 255, 255, 255};


    unsigned char colorsB[9] = {255, 255, 255, 255, 128, 255, 255, 255, 255};


    float alternate[9] = {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};


    focus_token = this->focus;
    if ((focus_token != 0) && (this->token != *focus_token)) {
        unfocused = 1;
    }
    focused = unfocused == 0;
    alpha_tab = (focused != 0 ? &normal[0] : &alternate[0]);
    gray_tab = (focused != 0 ? &colorsA[0] : &colorsB[0]);
    t_max = (1.0f);
    row = 0;
    t_min = (0.0f);

    // Draw each visible row with band-interpolated alpha, drop shadow, and foreground text.
    for(;row<this->list->rows;row++){
    alpha_scale = (255.0f);
    shadow_offset = (1.5f);
    reach_lines = (3.0f);
    margin = (0.5f);
        row_tab = this->rows;
        row_y = row_tab[row].current;
        float line_height = this->lineHeight;
        float reach = reach_lines * line_height;
        float bound = margin + reach;
        if (!((float)AbsD(row_y-this->y) > bound)) {
            alpha_from = (0.0f);
            band_top = &positions[0];
            alpha_to = alpha_from;
            gray_from = 0;
            gray_to = 0;
            band = 0;
            for (left = 9; left != 0; --left) {
                if ((row_y <= band_top[0]) && (row_y > band_top[1])) {
                    alpha_from = alpha_tab[band];
                    gray_from = gray_tab[band];
                    alpha_to = alpha_tab[band + 1];
                    gray_to = gray_tab[band + 1];
                    break;
                }
                band_top++;
                band++;
            }
            band_low = positions[band];
            float band_high = positions[band + 1];
            t = BandFraction(row_tab[row].current, band_low, band_high);
            alpha = alpha_from + (t * (alpha_to - alpha_from));
            if (t_max < t) t = t_max;
            t = MaxF(t, t_min);

            gray = (int) ((float) gray_from + (t * ((float) gray_to - (float) gray_from)));
            shadow_gray = 0xFF - (unsigned char) gray;
            {
                unsigned int shadowColorWord =
                    PackArgb(shadow_gray, shadow_gray, shadow_gray, (int)(alpha_scale * alpha));
                DrawTextScaled1(this->list->NameAt(row), this->font, shadowColorWord, 0xC, shadow_offset + this->x,
                                row_tab[row].current - shadow_offset, (0.0f));
            }
            {
                unsigned int foregroundColorWord =
                    PackArgb(gray, gray, gray, (int)(alpha_scale * alpha));
                DrawTextScaled1(this->list->NameAt(row), this->font, foregroundColorWord, 0xC, this->x,
                                this->rows[row].current, (0.0f));
            }
        }
    }
}
// Unless another entry has the focus: Down and Up go to the next and previous item and roll the rows; Enter runs the
// callback with the item's value and sets the window result (when there is no callback or it returns true); in a
// vertical list Right and Left move the menu selection.
int ButtonList::HandleKey(int key) {
    if (focus && token != *focus) return 0;
    switch (key) {
        case kKeyRight:
            if (list->vertical) {
                UpdateMenuSelection(window);
                return 1;
            }
            break;
        case kKeyLeft:
            if (list->vertical) {
                UpdateWindowMenuSelection(window);
                return 1;
            }
            break;
        case kKeyDown:
            list->Next();
            ScrollRollingRows(this, -1);
            direction = 2;
            stamp = GetElapsedSeconds();
            return 1;
        case kKeyUp:
            list->Prev();
            ScrollRollingRows(this, 1);
            direction = 1;
            stamp = GetElapsedSeconds();
            return 1;
        case kKeyEnter: {
            void* context;
            int (*callback)(void*) = list->callback;
            context = (void*)list->Value();
            if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
            return 1;
        }
    }
    return 0;
}
int ButtonList::WantsKey(int key) {
    if (focus && token != *focus) return 0;
    return key == kKeyEnter || key == kKeyUp || key == kKeyDown;
}
// Moves every row's target by delta lines, wrapping it by the period when it leaves the lower to upper range, and
// keeps the old position for the roll.
void ScrollRollingRows(ButtonList* self, int delta) {
    for (int i = 0; i < self->list->rows; i++) {
        self->rows[i].previous = self->rows[i].current;
        self->rows[i].target -= self->lineHeight * (float)delta;
        if (self->rows[i].target > self->upper) self->rows[i].target -= self->period;
        if (self->rows[i].target < self->lower) self->rows[i].target += self->period;
    }
}
MenuBtn::MenuBtn(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*))
    : IButton(context, x, y, dx, dy, child, callback, 1, 0) {
    token = MakeWidgetToken(x, y);
    focus = 0;
}

// A button that is a menu entry: pressing selects it; releasing over it runs the callback and sets the window result.
void MenuBtn::OnAddedToWindow(void) {
    focus = UpdateMenuEntries(window, token, this);
    AddWidgetNotify(this, 1, focus, 4);
}
void MenuBtn::PressPrimary(int, int) {
    *focus = token;
}
// When released over the button, runs the callback and sets the window result to the context (when there is no
// callback or it returns true).
void MenuBtn::ReleasePrimary(int, int) {
    if (hovered) {
        if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
    }
}
// Only while focused: Enter does what a click does; Up and Down move the menu selection.
int MenuBtn::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    switch (key) {
        case kKeyEnter:
            if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
            return 1;
        case kKeyUp:
            UpdateWindowMenuSelection(window);
            UpdateUIPulse(0);
            return 1;
        case kKeyDown:
            UpdateMenuSelection(window);
            UpdateUIPulse(0);
            return 1;
    }
    return 0;
}
int MenuBtn::WantsKey(int key) {
    if (focus && token != *focus) return 0;
    return key == kKeyEnter || key == kKeyUp || key == kKeyDown;
}
// 0 without focus info; 1 when selected, plus 2 when hovered (3 becomes 1 if the image has 3 frames); 4 when
// disabled.
int MenuBtn::Frame(void) {
    if (!focus) return 0;
    int selected = token == *focus;
    unsigned int state;
    if (hovered)
        state = (selected != 0) + 2;
    else
        state = selected != 0;
    if (child->Frames() == 3 && state == 3) state = 1;
    if (!enabled) state = 4;
    return state;
}
// Loads the named image and puts the pivot at the middle of the widget; the rotation speed comes from the
// description.
RotImage::RotImage(UIDesc* desc) : UIWidget(desc) {
    image = gxGetImage(desc->name);
    if (!image) DebugPrint("RotImage: couldn't find image %s!", desc->name);
    asset = CreateIdentityUIContext();
    CalculateScreenPosition(&x, &y, left, top);
    height = (float)(bottom - top);
    width = (float)Width();
    asset->xf.pos.x = x + width / 2.0f;
    asset->xf.pos.y = y - height / 2.0f;
    value = desc->field9c;
}
// Deletes the context and releases the image.
RotImage::~RotImage(void) {
    if (asset) DeleteUIContext(asset);
    asset = 0;
    if (image) ReleaseImage(image);
    image = 0;
}
// Draws the image turned about its middle by time / 30 * speed.
void RotImage::Draw(void) {
    FullDrawStatePrefix scope;
    float time = GetElapsedSeconds();
    asset->xf.Identity();
    ValVec3 rotation;
    rotation.Set(0.0f, 0.0f, time / 30.0f * value);
    TurnEuler(&asset->xf.rot, rotation);
    asset->xf.pos.x = x + width / 2.0f;
    asset->xf.pos.y = y - height / 2.0f;
    if (image) {
        CombineUIContexts(&scope, asset, GetTopUIContext());
        AppendNodeToUIList(&scope);
        DrawImageWithParams(image, 0, -width / 2.0f, height / 2.0f, 0.0f, width, height);
        PopUIContext();
    }
}
// A controller-button picture; the layout's type is checked as 0 to 15 (only 0 to 14 are drawn), and old types 0 and
// 1 are turned into 4 and 7.
ControlButton::ControlButton(UIDesc* desc) : UIWidget(desc) {
    height = (float)(bottom - top);
    width = (float)Width();
    mode = desc->field9c;
    if (!(mode >= 0 && mode <= 15)) DebugPrint("Invalid type for ControlButtonImg! %d", mode);
    if (!mode || mode == 1) {
        if (!gControlButtonHackWarned) {
            gControlButtonHackWarned = 1;
            DebugPrint("%s", "ControlButtonImg HACK: TURNING 0 AND 1 INTO 4 AND 7; REMOVE THIS WHEN UI IS ALL UPDATED");
        }
        if (mode == 0)
            mode = 4;
        else
            mode = 7;
    }
    const char* name = "controlwii.art";
    image = gArtGet(name);
    if (!image) DebugPrint("ControlButtonImg: Can't find image file %s!!!", name);
    if (image && CountArtSetPictures(image) != 15) {
        DebugPrint("ControlButtonImg: Should be 16 images in %s, but I found %d!", name, CountArtSetPictures(image));
        gArtForget(image);
        image = 0;
    }
    owned = 0;
    matrix = 0;
    float x, y, z;
    memcpy(&x, &desc->fielda4, 4);
    memcpy(&y, &desc->fielda8, 4);
    memcpy(&z, &desc->fieldac, 4);
    if (!(FAbs(x) <= __float_epsilon[0] && FAbs(y) <= __float_epsilon[0] && FAbs(z) <= __float_epsilon[0]))
        SetAssetRotation(this, x, y, z);
 }
 ControlButton::~ControlButton(void) {
     if (owned) DeleteUIContext(matrix);
     if (image) gArtForget(image);
     image = 0;
 }
// Draws picture mode (0 to 14) in the widget's rectangle, inside its own turned context when it has one.
void ControlButton::Draw(void) {
    FullDrawStatePrefix scope; /* The context stack retains this record through drawing and pop. */
    if (owned) {
        const UIContext* context = GetTopUIContext();
        CombineUIContexts(&scope, matrix, context);
        AppendNodeToUIList(&scope);
    }
    CalculateScreenPosition(&x, &y, left, top);
    if (image && mode >= 0 && mode < 15) DrawArtPictureRect(image, x, y, (0.0f), width, height, mode, 0xffffffffu);
    if (owned) PopUIContext();
}
// Gives the button its own context turned by the three angles (in degrees).
void SetAssetRotation(ControlButton* self, float x, float y, float z) {
    self->owned = 1;
    self->matrix = CreateIdentityUIContext();
    ValVec3 rotation;
    rotation.x = DegToRad(x);
    rotation.y = DegToRad(y);
    rotation.z = DegToRad(z);
    TurnEuler(&self->matrix->xf.rot, rotation);
}
// Loads the named texture (a missing one is reported); the layout's field9c / 10 is the seconds one fade between the
// layers takes.
ColorBackground::ColorBackground(UIDesc* desc) : UIWidget(desc) {
    CalculateScreenPosition(&x, &y, left, top);
    height = (float)(bottom - top);
    width = (float)Width();
    const char* name = desc->name;
    texture = -1;
    if (name) texture = LoadTextureByName(name, 0);
    if (!(texture != -2 && texture != -1)) DebugPrint("Widget: ColorBackground can't find texture");
    rate = (float)desc->field9c / (10.0f);
    stamp = GetElapsedSeconds();
    asset = CreateIdentityUIContext();
    increasing = 1;
    blend = (0.0f);
    angle = (0.0f);
    if (desc->fieldb0)
        reverse = 1;
    else
        reverse = 0;
}
// Deletes the context and forgets the texture.
ColorBackground::~ColorBackground(void) {
    DeleteUIContext(asset);
    if (texture != -2 && texture != -1) gxForgetTexture(texture);
    texture = -1;
}
// Moves blend up and down between 0 and 1 (rate is seconds per fade, so a bigger rate is slower), turns the picture
// about the middle of the screen (the direction set by reverse), and draws the texture four times, offset by the
// layout width and by the layout height plus 30, at an opacity of 0.3 + 0.7 * blend.
void ColorBackground::Draw(void) {
    float now = GetElapsedSeconds();
    if (texture != -2 && texture != -1) {
        float step = (now - stamp) / rate;
        if (increasing) {
            blend += step;
            if (blend > 1.0f) {
                blend = 1.0f;
                increasing = 0;
            }
        } else {
            blend -= step;
            if (blend < 0.0f) {
                blend = 0.0f;
                increasing = 1;
            }
        }
        // Turn the picture about the middle of the screen.
        asset->xf.Identity();
        ValVec3 v;
        v.x = -gLayoutWidth / 2.0f;
        v.y = -gLayoutHeight / 2.0f;
        v.z = 0.0f;
        ChoiceApplyOffsetNew(&asset->xf, &v);
        if (reverse) {
            angle -= (now - stamp) / 30.0f;
        } else {
            angle += (now - stamp) / 25.0f;
        }
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = angle;
        TurnEuler(&asset->xf.rot, v);
        v.x = gLayoutWidth / 2.0f;
        v.y = gLayoutHeight / 2.0f;
        v.z = 0.0f;
        ChoiceApplyOffsetNew(&asset->xf, &v);
        asset->alpha = 0.3f + 0.7f * blend;
        AppendNodeToUIList(asset);
        DrawTexturedQuad(x, y, width, height, texture, 0.0f, 0.0f, 1.0f, 1.0f, -1U);
        DrawTexturedQuad(x - gLayoutWidth, y, width, height, texture, 0.0f, 0.0f, 1.0f, 1.0f, -1U);
        DrawTexturedQuad(x, y - (30.0f + gLayoutHeight), width, height, texture, 0.0f, 0.0f, 1.0f, 1.0f, -1U);
        DrawTexturedQuad(x - gLayoutWidth, y - (30.0f + gLayoutHeight), width, height, texture, 0.0f, 0.0f, 1.0f, 1.0f,
                         -1U);
        PopUIContext();
    }
    stamp = now;
}
void DrawTabBoxBackground(float x, float y, float width, float height) {
    DrawColoredQuad(0x40ffffffu, x, y, x + width, y - height, (0.0f));
    DrawColoredQuad(0x99000000u, x, y, x + width, y - height, (0.0f));
}
// Draws a tab panel frame from the art set: top and bottom edges tile frames 8-9 and 10-11 across the width, the
// left edge tiles frames 4-5 and the right edge starts with 4 and 5 then tiles 6-7 down the height, and frames 0 to 3
// are the four corners.
void DrawTabFrame(gArtSet* image, float x, float y, float width, float height) {
    if (image) {
        float offset = (0.0f);
        int frame = 8;
        while (offset < width) {
            float tile = GetPictureWidth(image, frame);
            if (tile - (1.0f) < width - offset)
                DrawArtPictureAtPosition(image, frame, x + offset, y, (0.0f));
            else {
                float h = GetArtHeight(image, frame);
                DrawArtPictureRect(image, x + offset, y, (0.0f), width - offset, h, frame, 0xffffffffu);
            }
            offset += tile - (1.0f);
            frame++;
            if (frame >= 10) frame = 8;
        }
        offset = (0.0f);
        frame = 10;
        float h = GetArtHeight(image, 10);
        float bottom = h + (y - height);
        while (offset < width) {
            float tile = GetPictureWidth(image, frame);
            if (tile - (1.0f) < width - offset)
                DrawArtPictureAtPosition(image, frame, x + offset, bottom, (0.0f));
            else
                DrawArtPictureRect(image, x + offset, bottom, (0.0f), width - offset, h, frame, 0xffffffffu);
            offset += tile - (1.0f);
            frame++;
            if (frame >= 12) frame = 10;
        }
        float vertical = (0.0f);
        frame = 4;
        while (vertical < height) {
            float tile = GetArtHeight(image, frame);
            if (tile - (1.0f) < height - vertical)
                DrawArtPictureAtPosition(image, frame, x, y - vertical, (0.0f));
            else {
                float w = GetPictureWidth(image, frame);
                DrawArtPictureRect(image, x, y - vertical, (0.0f), w, height - vertical, frame, 0xffffffffu);
            }
            vertical += tile - (1.0f);
            frame++;
            if (frame >= 6) frame = 4;
        }
        float rightOffset = (0.0f);
        frame = 4;
        float right = (x + width) - GetPictureWidth(image, 4);
        while (rightOffset < height) {
            float tile = GetArtHeight(image, frame);
            if (tile - (1.0f) < height - rightOffset)
                DrawArtPictureAtPosition(image, frame, right, y - rightOffset, (0.0f));
            else {
                float w = GetPictureWidth(image, frame);
                DrawArtPictureRect(image, right, y - rightOffset, (0.0f), w, height - rightOffset, frame, 0xffffffffu);
            }
            rightOffset += tile - (1.0f);
            frame++;
            if (frame >= 8) frame = 6;
        }
        DrawArtPictureAtPosition(image, 0, x - (2.0f), (2.0f) + y, (0.0f));
        float w = GetPictureWidth(image, 1);
        DrawArtPictureAtPosition(image, 1, ((2.0f) + (x + width)) - w, (2.0f) + y, (0.0f));
        float cornerY = (y - height - (2.0f)) + GetArtHeight(image, 2);
        DrawArtPictureAtPosition(image, 2, x - (2.0f), cornerY, (0.0f));
        y = (y - height - (2.0f)) + GetArtHeight(image, 3);
        w = GetPictureWidth(image, 3);
        DrawArtPictureAtPosition(image, 3, ((2.0f) + (x + width)) - w, y, (0.0f));
    }
}
void DrawTabBox(gArtSet* self, float x, float y, float width, float height) {
    DrawTabBoxBackground(x, y, width, height);
    DrawTabFrame(self, x, y, width, height);
}
// Draws the tab frame from "tab_box.art" and the tab box background.
TabBox::TabBox(UIDesc* desc) : UIWidget(desc) {
    gArtSet* image = gArtGet("tab_box.art");
    this->image = image;
    if (!image) DebugPrint("TabItemBox: unable to load box artwork");
}
TabBox::~TabBox(void) {
    if (image) gArtForget(image);
    image = 0;
}
// Draws the tab box over the widget's rectangle: two background quads, then the image as the frame.
void TabBox::Draw(void) {
    float x, y;
    CalculateScreenPosition(&x, &y, left, top);
    float width = (float)Width();
    DrawTabBox(image, x, y, width, (float)(bottom - top));
}
// Loads the font uifnt.gtx and the art top_tab.art and tab_box.art, with a message for each that is missing.
TopTabDisplay::TopTabDisplay(void* list, UIDesc* desc, void* title) : UIWidget(desc), list((NameList*)list) {
    this->title = (const char*)title;
    fixedOrigin = desc->fieldb0 == 1;
    font = gTextGetFont("uifnt.gtx");
    if (!font) DebugPrint("TopTabDisplay: unable to load font");
    frame = gArtGet("top_tab.art");
    if (!frame) DebugPrint("TopTabDisplay: unable to load tab artwork");
    panel = gArtGet("tab_box.art");
    if (!panel) DebugPrint("TabItemBox: unable to load box artwork");
}
// Releases the font and the two art sets.
TopTabDisplay::~TopTabDisplay(void) {
    if (font) ReleaseGTextFont(font);
    font = 0;
    if (frame) gArtForget(frame);
    frame = 0;
    if (panel) gArtForget(panel);
    panel = 0;
}
static inline const char* NameTabsTitleShared(const TopTabDisplay* tabs, int selected) {
    if (tabs->title) return tabs->title;
    return tabs->list->Name(selected);
}
// Draws the tab strip along the top (only when there is more than one tab), then the content box background, the
// title bar,
// and the frame. The selected tab's label is white and the others are gray.
void TopTabDisplay::Draw(void) {
    float bottom;
    float firstWidth;
    float lastWidth;
    float frameHeight;
    float negativeHeight;
    float x;
    float y;
    float nextX;
    float measured;
    float width;
    float rowY;
    float textX;
    float textY;
    float left;
    float available;
    float panelY;
    float leftWidth;
    float rightWidth;
    float capWidth;
    float bodyWidth;
    float bodyHeight;
    float titleX;

    if (!font || !frame || !panel) return;
    firstWidth = GetPictureWidth(frame, 0);
    lastWidth = GetPictureWidth(frame, 2);
    frameHeight = GetArtHeight(frame, 1);
    int selected = list->SelectedIndex();
    negativeHeight = -frameHeight;
    x = (-259.0f);
    y = (207.0f);
    if (!fixedOrigin) {
        CalculateScreenPosition(&x, &y, this->left, this->top);
        x -= (-32.0f);
        y -= negativeHeight;
    }
    int count = list->Count();
    nextX = (2.0f) + x;
    bool multiple = count > 1;
    // When multiple tabs exist, draw the top tab strip with active/inactive labels.
    if (multiple) {
        for (int index = 0; index < count; index++) {
            bool active = index == selected;
            const char* text = list->Name(index);
            measured = CalculateTextWidth(font, text, (1.0f));
            width = (0.0f) > measured ? (0.0f) : measured;
            rowY = y;
            DrawArtPictureAtPosition(frame, 0, nextX, rowY, (0.0f));
            nextX += firstWidth;
            DrawArtPictureRect(frame, nextX, rowY, (0.0f), width, frameHeight, 1, -1U);
            textX = nextX + (width / 2.0f);
            textY = rowY - (frameHeight / 2.0f);
            unsigned int color = active ? -1U : 0xFF707070U;
            DrawColoredText(text, font, textX, textY, color, 0x14, (1.0f), (0.0f), (1.0f));
            nextX += width;
            DrawArtPictureAtPosition(frame, 2, nextX, rowY, (0.0f));
            nextX += ((9.0f) + lastWidth);
        }
    }
    bottom = y + negativeHeight;
    left = (-32.0f) + x;
    int availableInteger = Width();
    available = (float)availableInteger;
    panelY = (y - frameHeight) - (7.0f);
    leftWidth = GetPictureWidth(frame, 3);
    rightWidth = GetPictureWidth(frame, 4);
    capWidth = multiple ? (leftWidth + rightWidth) : (0.0f);
    bodyWidth = available - capWidth;
    bodyHeight = GetArtHeight(frame, 5);
    // Draw the tab content box, centered header title bar with optional end caps, and outer frame.
    DrawTabBoxBackground(left, y - frameHeight, available, (float)(this->bottom - this->top));
    nextX = left;
    if (multiple) {
        DrawArtPictureAtPosition(frame, 3, left, panelY, (0.0f));
        nextX = left + leftWidth;
    }
    DrawArtPictureRect(frame, nextX, panelY, (0.0f), bodyWidth, bodyHeight, 5, -1U);
    titleX = nextX + ((0.5f) * bodyWidth);
    const char* title = NameTabsTitleShared(this, selected);
    DrawColoredText(title, font, titleX, ((5.0f) + panelY) - ((0.5f) * bodyHeight), -1U, 0x14, (1.2f), (0.0f), (1.0f));
    if (multiple) {
        nextX += bodyWidth;
        DrawArtPictureAtPosition(frame, 4, nextX, panelY, (0.0f));
    }
    DrawTabFrame(panel, left, bottom, available, (float)(this->bottom - this->top));
}
// Plays an SW2 (SwfAnim) animation: the one given, or its own, loaded from the layout's name.
UISW2Movie::UISW2Movie(UIDesc* desc, SwfAnim* movie) : UIWidget(desc), animation(0) {
    owned = 0;
    if (movie)
        animation = movie;
    else {
        animation = new ("SW2Movie") SwfAnim;
        owned = 1;
    }
    animation->Load(desc->name);
}
// Unloads the animation and deletes it when it owns it.
UISW2Movie::~UISW2Movie(void) {
    animation->Unload();
    if (owned) delete animation;
    animation = 0;
}
void UISW2Movie::Draw(void) {
    animation->Draw();
}
void UISW2Movie::Update(void) {
    animation->Update();
}
// Draws a dynamic texture, using *frame as the frame number when given.
DynoTexWidget::DynoTexWidget(UIDesc* desc, DynoTex* texture, int* frame) : UIWidget(desc) {
    this->texture = texture;
    this->frame = frame;
}
// Draws the texture (frame is the int the frame pointer points to, else 0) over the widget's rectangle, or a
// translucent color block when there is no texture.
void DynoTexWidget::Draw(void) {
    float x, y;
    CalculateScreenPosition(&x, &y, left, top);
    int frame;
    if (this->frame)
        frame = *this->frame;
    else
        frame = 0;
    if (texture) {
        int width = Width();
        texture->Draw(frame, (int)x, (int)y, width, bottom - top);
    } else {
        int width = Width();
        DrawColoredQuad(0x8FAFBFCFu, x, y, x + (float)width, y - (float)(bottom - top), (0.0f));
    }
}
// A 3D model view: it makes its own ModelView, or draws into a given MenuCustomView.
ModelWidget::ModelWidget(UIDesc* desc, const char* name) : UIWidget(desc), name(name), target(0) {
    owned = 0;
    memset(lastName, 0, sizeof(lastName));
    ModelView* view = new ("def_ui_model") ModelView(desc);
    target = view;
    owned = 1;
}

// Keeps the target (owned is 0) and an empty last name.
ModelWidget::ModelWidget(UIDesc* desc, MenuCustomView* target, const char* name) : UIWidget(desc), name(name) {
    this->target = target;
    owned = 0;
    memset(lastName, 0, sizeof(lastName));
}
// Deletes the target when it owns it.
ModelWidget::~ModelWidget(void) {
    if (owned) {
        delete target;
        target = 0;
    }
}
void ModelWidget::Open(void) {
    target->Reset();
}
// Loads the model when its name differs from the last one (compared ignoring case, the stored copy being cut to 31
// characters, so a longer name loads every frame), and updates the viewport.
void ModelWidget::Update(void) {
    if (name && strcasecmp(lastName, name) != 0) {
        SafeStrCopy(lastName, name, 32);
        target->Load(lastName);
    }
    UpdateViewportDimensions(this, GetUIFrameTime());
}
void ModelWidget::UpdateBackground(void) {
    UpdateViewportDimensions(this, GetUIFrameTime());
}
void ModelWidget::PreDraw(void) {
    target->PreDraw();
}
// Sets the widget's viewport, calls ClearRenderScreen(2) and draws the target.
void ModelWidget::Draw(void) {
    Viewport saved(viewX, viewY, viewWidth, viewHeight);
    ClearRenderScreen(2);
    target->Draw();
}
// Maps the widget's rectangle from the 640 by 480 layout to the screen (kept inside it) and passes that viewport to
// the target's Update.
void UpdateViewportDimensions(ModelWidget* widget, float dt) {
    int x = (int)MapScopeNew((float)gScreenWidth, (float)widget->left, 640.0f);
    widget->viewX = MinI(x, gScreenWidth - 2);
    int y = (int)MapScopeNew((float)gScreenHeight, (float)widget->top, 480.0f);
    widget->viewY = MinI(y, gScreenHeight - 2);
    int width = Round((float)gScreenWidth * (float)widget->Width() / 640.0f);
    widget->viewWidth = MinI(width, gScreenWidth - widget->viewX);
    int height = Round((float)gScreenHeight * (float)(widget->bottom - widget->top) / 480.0f);
    widget->viewHeight = MinI(height, gScreenHeight - widget->viewY);
    widget->target->Update(widget->viewX, widget->viewY, widget->viewWidth, widget->viewHeight, dt);
}
int ModelWidget::HandleKey(int) {
    return target->HandleKey();
}
void ModelWidget::Close(void) {
    target->Close();
}
void DrawClippedImageH(gxCanvas* context, gArtSet* image, int x, int y, int width, int) {
    SetCurrentCanvas(context);
    gxClipRect saved;
    CopyClipBounds(context, &saved);
    GetImageWidth(image);
    int height = GetImageHeight(image);
    int bottom = y + height;
    int middle = x + width / 2;
    ClampBoundsToRegion(context, x, y, middle, bottom);
    SetBoundsFromRect(context, &saved);
    ClampBoundsToRegion(context, middle, y, x + width, bottom);
    SetBoundsFromRect(context, &saved);
}
void DrawClippedImageV(gxCanvas* context, gArtSet* image, int x, int y, int height, int) {
    SetCurrentCanvas(context);
    gxClipRect saved;
    CopyClipBounds(context, &saved);
    int width = GetImageWidth(image);
    int imageHeight = GetImageHeight(image);
    int middle = y + height / 2;
    ClampBoundsToRegion(context, x, y, x + imageHeight, middle);
    SetBoundsFromRect(context, &saved);
    ClampBoundsToRegion(context, x, middle, x + width, y + height);
    SetBoundsFromRect(context, &saved);
}
int MakeWidgetToken(int x, int y) {
    return x + 1000 * y;
}


inline void IButton::PressPrimary(int, int) {
    active = 1;
    Refresh();
}
// Refreshes and clears the pressed state; when released over the button (and the context is not -66666) runs the
// callback and sets the window result (when there is no callback or it returns true).
inline void IButton::ReleasePrimary(int, int) {
    Refresh();
    active = 0;
    if (hovered && context != (void*)-66666) {
        if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
    }
}
// 1 for the context -66666, else 0, 2 when hovered and 3 when hovered and pressed (3 becomes 1 if the image has 3
// frames).
inline int IButton::Frame(void) {
    u32 result;
    if (context != (void*)-66666) {
        if (hovered)
            result = 2 + (active != 0);
        else
            result = 0;
    } else
        result = 1;
    if (child->Frames() == 3 && result == 3) result = 1;
    return result;
}
inline void IButton::Hover(void) {
    Refresh();
    hovered = 1;
}
inline void IButton::Unhover(void) {
    Refresh();
    hovered = 0;
}
// With activate_while_held, every frame while the button is pressed and hovered it runs the callback and sets the
// window result (when there is no callback or it returns true).
inline void IButton::Update(void) {

    if (activate_while_held && active && hovered) {
        if (!callback || callback(context)) SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(context));
    }
    UIWidget::Update();
}


inline int gText::Frame(void) {
    if (watched) return *watched;
    return 0;
}


inline void RadioButton::Open(void) {
    PropertyChanged(0, 0);
}
inline void RadioButton::Hover(void) {
    Refresh();
    hovered = 1;
}
inline void RadioButton::Unhover(void) {
    Refresh();
    hovered = 0;
}
inline void RadioButton::PressPrimary(int, int) {
    if (watched) *watched = value;
}
// Bit 0 is set when the watched value equals this button's value, and 2 when hovered.
inline int RadioButton::Frame(void) {
    int result = 0;
    if (this->hovered) result = 2;
    int selected = 0;
    if (watched && *watched == this->value) selected = 1;
    return (selected != 0) | result;
}
inline void UIImageButton::Draw(void) {
    child->Draw(posX, posY, kind, Width(), Height(), Frame());
}
// Takes the focus and presses itself at its top left corner.
inline void TabButton::Focus(void) {
    focused = 1;
    WidgetMarkDirty(this);
    PressPrimary(left, top);
}
inline void TabButton::PressPrimary(int, int) {
    if (watched) *watched = value;
}
inline int TabButton::CanFocus(void) {return 1;}
inline int UIImageButton::HitTest(int x, int y) {
    return child->Hit(posX, posY, x, y);
}
// Moves the widget and the image's position by the same amount.
inline void UIImageButton::MoveBy(int dx, int dy) {
    UIWidget::MoveBy(dx, dy);
    posX += dx;
    posY += dy;
}


inline RichCaption::~RichCaption(void) {DeleteFont(renderer);}
// When the label text changed, copies it and resizes the widget to the new text (never narrower than before) and the
// font height.
inline void RichCaption::Update(void) {
    UIWidget::Update();
    const char* label = this->label;
    if (strcmp(label, text) != 0) {
        strcpy(text, label);
        int width = GetFontTextWidth(renderer, this->label);
        int oldWidth = Width();
        if (oldWidth > width) width = oldWidth;
        int height = GetFontTotalHeight(renderer);
        SetWidgetSize(this, width, height);
        WidgetMarkDirty(this);
    }
}


// Marks the button pressed and restarts the repeat timer.
inline void UIArrowButton::PressPrimary(int, int) {
    active = 1;
    elapsed = (0.0f);
    if (shown) dirty = 1;
}
inline void UIArrowButton::ReleasePrimary(int, int) {
    active = 0;
    if (shown) dirty = 1;
}
// Marks the button hovered and restarts the repeat timer.
inline void UIArrowButton::Hover(void) {
    hovered = 1;
    elapsed = (0.0f);
    if (shown) dirty = 1;
}
inline void UIArrowButton::Unhover(void) {
    hovered = 0;
    if (shown) dirty = 1;
}
inline int UIArrowButton::HitTest(int x, int y) {
    return IsPixelInBounds(handle, x - left, y - top, 0);
}


// Stops any scrolling, marks the box pressed and treats the press as a pointer move.
inline void ListBox::PressPrimary(int x, int y) {
    direction = 0;
    active = 1;
    PointerMove(x, y);
}
// Like ListBox, with the pointer taken below the closed box (its height plus 3).
inline void DropdownList::PressPrimary(int x, int y) {
    int height = bottom - top;
    direction = 0;
    active = 1;
    PointerMove(x, y - height - 3);
}
inline void DropdownList::PointerMove(int x, int y) {
    ListBox::PointerMove(x, y - (bottom - top) - 3);
}
inline void ListBox::ScrollDown(int, int) {
    SetListViewport(view, view->start + 1);
}
inline void ListBox::ScrollUp(int, int) {
    SetListViewport(view, view->start - 1);
}
inline void ListBox::ReleasePrimary(int, int) {
    active = 0;
    direction = 0;
}
inline int ListBox::CanFocus(void) {return 1;}
inline int Input::CanFocus(void) {return 1;}
inline void Input::Hover(void) {
    WidgetMarkDirty(this);
    hovered = 1;
}
inline void Input::Unhover(void) {
    WidgetMarkDirty(this);
    hovered = 0;
}
inline gArtSet* Input::CursorImage(void) {return first;}
inline void CDetect::Hover(void) {
    hovered = 1;
    WidgetMarkDirty(this);
}
inline void CDetect::Unhover(void) {
    hovered = 0;
    WidgetMarkDirty(this);
}
inline const char* CDetect::Text(void) {return buffer;}
// 2 when hovered, else 0.
inline int CDetect::Frame(void) {
    int result = 0;
    if (hovered) result = 2;
    return result;
}
}

// Allocation/offset guards for observed storage views, not recovered class declarations.

// Unit-owned globals (only declared extern above), in address order.
KeyDetect gKeyDetect;
unsigned char gControlButtonHackWarned;
