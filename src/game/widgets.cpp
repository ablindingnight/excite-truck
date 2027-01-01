// Menu controls draw text, pictures, movies and 3D previews and respond to player input.
// The layout positions each control. The menu can supply text, a value to adjust or an action.
// 1. With a button selected, Up and Down seek another visible, enabled entry. The cursor
//    wraps only with more than three such entries. Confirm sends the button's result to
//    the window unless the button's action rejects the choice.
// 2. Left and Right change a choice or adjust a volume slider within its limits. Trying to
//    move past the end of a choice silences the usual key sound. With several entries,
//    choices and sliders using the window cursor let Up and Down try to move that cursor.
//    In Versus truck selection each player's Wii Remote controls that player's own choice.
// 3. When a value the control tracks changes, the usual update saves a copy and tells
//    the control which value changed. Then fades advance. Background updates normally
//    advance just the fades.
// Unused: older controls would let players drag a slider, pick a list row or edit text.
// The separate SW2 control would load the named animation for playback, using the
// menu's animation player if supplied or creating one otherwise.
// Talks to: window, uiapi, uistyle, gtext, gart, image, gxcanvas, swfanim, movieinfo, mroll.
#include "game/argb.h"
#include "game/movieinfo.h"
#include "game/res.h"
#include "game/joy.h"
#include "game/vec3_inl.h"
#include "game/gback.h"
#include "game/mem.h"
#include "game/menustate.h"
#include "game/vidsetup.h"
#include "game/locale.h"
#include <stdio.h>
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
#include "game/viewport.h"
#include "game/floatops.h"
#include "game/binding.h"
#include "game/swfanim.h"
#include "game/dynotex.h"
#include "game/keycode.h"
#include "game/uistyle.h"
#include "game/uilists.h"
#include "game/math_types.h"
#include "game/strlist.h"

// ---- Types defined in this file; the ones with inline code come with the helpers below ----
struct KeyDetect {
    // Unused: no layout makes a CDetect. The found binding's text, 23 characters at most.
    char label[24];
    // Unused: no layout makes a CDetect. The binding the detect dialog fills.
    Binding* binding;
};

struct RollingRow {
    // Unused: no layout makes a ButtonList. current: drawn y; previous: y when a scroll starts; target: where it ends.
    float current, previous, target;
};

// A menu bar: the drop-down menus side by side, each with its label.
struct MenuHitEntryNew {
    // Unused: nothing makes a MenuGrid. The menu's entries.
    EntryList* list;
    // Unused: nothing makes a MenuGrid. The menu's header text (DrawDebugText).
    char label[32];
};
struct MenuHitTableNew {
    // Unused: nothing makes a MenuGrid. Up to 8 menus side by side.
    MenuHitEntryNew entries[8];
    // Unused: nothing makes a MenuGrid. Menus in use.
    int count;
};

typedef UIContext CircularPoseTypedNew;
typedef UIContext FullDrawStatePrefix;

// ---- Size checks ----
typedef char BindingSize16[sizeof(Binding) == 16 ? 1 : -1];
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CycleListSize28_391[sizeof(CycleList) == 28 ? 1 : -1];
#endif
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char KeyDetectSize28[sizeof(KeyDetect) == 28 ? 1 : -1];
#endif
typedef char DrawContextSize60_Normal392[sizeof(FullDrawStatePrefix) == 60 ? 1 : -1];

// ---- Defined further down in this file and used before that ----
int MakeWidgetToken(int x, int y);
void DrawClippedImageH(gxCanvas* context, gArtSet* image, int x, int y, int width, int);
void DrawClippedImageV(gxCanvas* context, gArtSet* image, int x, int y, int height, int);
extern KeyDetect gKeyDetect;
extern unsigned char gControlButtonHackWarned;

// ---- Inline helpers ----
// value as a fraction of span, kept between 0 and 1, times screen.
static inline float MapScopeNew(float screen, float value, float span) {
    float fraction = InvLerp(0.0f, span, value);
    fraction = MinF(1.0f, fraction);
    fraction = MaxF(fraction, 0.0f);
    return Lerp(0.0f, screen, fraction);
}

// Sets dirty only when shown. Window drawing checks visibility without testing this flag.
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

// Unused: the list box would move the first visible row to the requested position,
// stopping at the last full page. Start at the first row if the position is negative
// or the list is shorter than a page.
static inline void SetListViewport(ListViewport* view, int position) {
    view->start = position;
    int limit = view->total - view->page;
    if (position > limit) view->start = limit;
    if (view->start < 0) view->start = 0;
}
// Clamps the first visible list position to the available page range. Shipped layouts omit these controls.
static inline void SetListViewportValue(int position, ListViewport* view) {
    SetListViewport(view, position);
}

// Adds the input vector, turned by the pose's rotation, to the pose's position.
static inline void ChoiceApplyOffsetNew(ValMatrix* pose, const Vec* input) {
    ValVec3 translated;
    MulVecM(&translated, input, pose->rot);
    AddVec3(&pose->pos, pose->pos, translated);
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

// How far current is from low, as a fraction of the distance from low to high (absolute values).
static inline float BandFraction(float current, float low, float high) {
    float extent = high - low;
    float offset = current - low;
    return (float)AbsD(offset) / (float)AbsD(extent);
}

struct ModelAxisRangeNew {
    // Unused: no shipped layout makes a ModelView. minimum and maximum: the model box's low and high edge on this axis.
    float minimum, maximum;
    // Unused: only the fallback ModelView, which no shipped layout makes, uses it. maximum minus minimum.
    inline float Span() const { return maximum - minimum; }
    // Interpolates without clamping. ModelView passes 0.5 for each axis to find the box center.
    inline float Lerp(float fraction) const {
        float span = maximum - minimum;
        return minimum + span * fraction;
    }
};
struct ModelFitBoundsNew {
    // Unused: no shipped layout makes a ModelView. x, y, z: the model box's range per axis, as GetModelBox fills them.
    ModelAxisRangeNew x, y, z;
    inline float RadiusNew() const;
};
// Returns half the bounding box diagonal for the fallback model viewer, unused by the shipped layouts.
inline float ModelFitBoundsNew::RadiusNew() const {
    return 0.5f * (float)sqrt(Sq(z.Span()) + Len2(x.Span(), y.Span()));
}

// Takes the magnitude of a slider rate or fade speed. Neither control occurs in shipped layouts.
static inline int InlineWidgetAbsolute(int value) {
    return value < 0 ? -value : value;
}

// Linearly blends a scrolling button row over the supplied duration. Shipped layouts have no button lists.
static inline float InlineWidgetInterpolate(float first, float last, float position, float duration) {
    return first + (position / duration) * (last - first);
}

// The default "def_ui_model" view a ModelWidget builds when its style names no model: spins a
// model about Y and fits it to the widget's rectangle. Every member is inline, so the copies follow the TU's code.
class ModelView : public MenuCustomView { // allocation tag "def_ui_model"
public:
    // Starts the model preview at angle zero. Loads the model if present and sets speed to
    // two pi divided by param0 when nonzero, otherwise zero.
    ModelView(UIDesc* desc) {
        resource = -1;
        angle = (0.0f);
        speed = (0.0f);
        if (ResourceExists(desc->name)) resource = mrModelLoad(desc->name, 0, 0);
        if (desc->param0) speed = (2.0f * M_PI) / (float)desc->param0;
        matrix.Identity();
    }
    // Unloads the model if the resource handle differs from -1 and resets the handle to -1.
    virtual ~ModelView(void) {
        if (resource != -1) {
            mrModelUnload(resource);
            resource = -1;
        }
    }
    // Unloads any current model before checking the new resource. A missing resource leaves the handle at -1.
    virtual void Load(const char* name) {
        if (resource != -1) {
            mrModelUnload(resource);
            resource = -1;
        }
        if (ResourceExists(name)) resource = mrModelLoad(name, 0, 0);
    }
    // Spins the preview model and positions it in front of the camera for
    // ModelWidget::UpdateViewportDimensions so its bounds fit the viewport.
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
    // Draws a loaded model with its fitted matrix. Shipped model widgets use custom views instead.
    virtual void Draw(void) {
        if (resource != -1) DrawWholeModel(resource, &matrix);
    }

    // Unused: no shipped layout makes a ModelView. The desc name's model, or -1 when it is missing.
    int resource;        // 0x4
    // Unused: no shipped layout makes a ModelView. The camera frame, turned and pushed back to fit the box.
    ValMatrix matrix;    // 0x8
    // Unused: no shipped layout makes a ModelView. Spin about y, and its rate: one turn per param0 (0 if 0).
    float angle, speed;  // 0x38
};

// Saves the original canvas clip rectangle before either half of a split image narrows it. Canvas drawing is unused.
void CopyClipBounds(const gxCanvas* self, gxClipRect* out) {
    *out = self->bounds;
}

// Restores the saved canvas bounds after each half of the unused split-image operation.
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
    InitializeFragment(l, t, r, b, k);
    animIndex = GetUIWidgetAnimIndex();
    animIndexPtr = 0;
}
// Sets the widget's rectangle and kind from the description and takes the current animation index (the one
// CreateWidgetFromDesc set), with no override pointer.
UIWidget::UIWidget(UIDesc* desc) {
    InitializeFragment(desc->x, desc->y, desc->x + desc->dx, desc->y + desc->dy, desc->kind);
    animIndex = GetUIWidgetAnimIndex();
    animIndexPtr = 0;
}
// A new widget is shown and enabled, needs a first draw, and has no fade running (-1).
void UIWidget::InitializeFragment(int newLeft, int newTop, int newRight, int newBottom, int newKind) {
    shown = 1;
    enabled = 1;
    fade_out_remaining = (-1.0f);
    fade_in_remaining = (-1.0f);
    fade_out_rate = (1.0f);
    fade_in_rate = (1.0f);
    dirty = 1;
    group = 0;
    hovered = 0;
    propertyCount = 0;
    left = newLeft;
    right = newRight;
    top = newTop;
    bottom = newBottom;
    kind = newKind;
    focused = 0;
    window = 0;
}
// For a visible control fading out or a hidden control fading in, divide the menu
// frame time by the fade duration and subtract that fraction from the fade remaining.
// At 1% or less, finish hiding or showing the control and stop the fade timer.
void UIWidget::UpdateFadeAnimation(void) {
    if (shown) {
        if (fade_out_remaining >= (0.0f)) {
            fade_out_remaining -= fade_out_rate * GetUIFrameTime();
            if (fade_out_remaining <= (0.01f)) {
                WidgetHide(this);
                fade_out_remaining = (-1.0f);
            }
        }
    } else
        fade_out_remaining = (-1.0f);
    if (!shown) {
        if (fade_in_remaining >= (0.0f)) {
            fade_in_remaining -= fade_in_rate * GetUIFrameTime();
            if (fade_in_remaining <= (0.01f)) {
                WidgetShow(this);
                fade_in_remaining = (-1.0f);
            }
        }
    } else
        fade_in_remaining = (-1.0f);
}
// Releases each registered property's buffer with array delete.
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
// Adds the group displacement to the widget's current left and top and dispatches the resulting position to MoveTo.
void UIWidget::MoveBy(int x, int y) {
    MoveTo(left + x, top + y);
}
// Sets the right and bottom edges from the current left and top plus the requested width and height.
void UIWidget::SetSize(int width, int height) {
    right = left + width;
    bottom = top + height;
}
// Unused: nothing calls a widget's DrawCanvas slot, only four unused overrides call it directly. Does nothing.
void UIWidget::DrawCanvas(void*) {}
// Returns 0 (key not taken) for widgets without their own HandleKey; Window::ProcessInput offers keys to them.
int UIWidget::HandleKey(int) {return 0;}
// Compare each value the control tracks with its saved copy. Save each changed
// value before telling the control which value changed. Then advance the fades.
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
    UpdateFadeAnimation();
}
// Advances the background fade without running the foreground property comparisons.
void UIWidget::UpdateBackground(void) {
    UpdateFadeAnimation();
}
// Under 0.1 seconds, show immediately and leave the timers alone. Otherwise cancel any fade out
// and start a fade in if the widget is hidden and its fade in has not already started.
void UIWidget::FadeIn(float duration) {
    if (duration < (0.1f)) {
        WidgetShow(this);
        return;
    }
    if (!shown && fade_in_remaining < (-0.1f)) {
        fade_in_remaining = (1.0f);
        duration = duration > (0.1f) ? duration : (0.1f);
        fade_in_rate = (1.0f) / duration;
    }
    fade_out_remaining = (-1.0f);
}
// Under 0.1 seconds, hide immediately and leave the timers alone. Otherwise cancel any fade in
// and start a fade out if the widget is shown and its fade out has not already started.
void UIWidget::FadeOut(float duration) {
    if (duration < (0.1f)) {
        WidgetHide(this);
        return;
    }
    if (shown && fade_out_remaining < (-0.1f)) {
        fade_out_remaining = (1.0f);
        duration = duration > (0.1f) ? duration : (0.1f);
        fade_out_rate = (1.0f) / duration;
    }
    fade_in_remaining = (-1.0f);
}
// Watch bytes at value: keep a copy under a key. UIWidget::Update calls PropertyChanged(key, value) when they differ.
int UIWidget::AddNotify(int key, void* value, int bytes) {
    void* previous = operator new[](bytes, "WidgetNotify::old_data");
    properties[propertyCount].key = key;
    properties[propertyCount].value = value;
    properties[propertyCount].bytes = bytes;
    properties[propertyCount].buffer = previous;
    memcpy(previous, value, bytes);
    return propertyCount++;
}
// Unused reconstruction for the retained panic string about removing an unknown notification.
void WidgetNotifyRemoveUnknown(void) { GamePanic("Widget: Removing unknown notification"); }

// Would move focus forward on Tab in a text input. Shipped layouts have no such widget.
void UIWidget::FocusNext(void) {
    window->FocusNextWidget();
}
// Drops the window's current focus after the unused control-binding dialog returns.
void UIWidget::ClearWindowFocus(void) {
    window->UpdateFocus(0);
}
// Would move text input focus backward on Tab with key 0xfd held. This input path is unused.
void UIWidget::FocusPrev(void) {
    window->FocusPrevWidget();
}
// Remembers the press point and starts dragging.
void UIDragArea::PressPrimary(int x, int y) {
    offsetX = -x;
    dragging = 1;
    offsetY = -y;
}
// While dragging, moves the window by the pointer's move since the press.
void UIDragArea::PointerMove(int x, int y) {

    Window* window = this->window;
    if (dragging) {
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
    DrawStyledCanvasText(textStyle, textX, textY, text, frame);
}
// Default frame for numeric labels, absent from US layouts. Shipped styled labels use the StaticText override.
int UILabel::Frame(void) {
    return 0;
}
// Draws styled text at the label origin plus its text offsets, using the widget dimensions and frame.
void UILabel::Draw(void) {
    DrawStyledText(textStyle, textX + Left(), textY + Top(), background_depth, Width(), Height(), Text(), Frame(), 0,
                   1.0f);
}
// Grows the label's rectangle to fit its text and moves the text position to match.
void UILabel::FitToText(void) {
    int newLeft, newTop, newRight, newBottom;
    const char* text = Text();
    ConvertTextRect(textStyle, text, textX + left, textY + top, &newLeft, &newTop, &newRight,
                    &newBottom);
    newLeft = MinI(newLeft, left);
    int oldLeft = left;
    newRight = MaxI(newRight, oldLeft + Width());
    newTop = MinI(newTop, top);
    newBottom = MaxI(newBottom, bottom);
    textX += left - newLeft;
    textY += top - newTop;
    MoveTo(newLeft, newTop);
    SetSize(newRight - newLeft, newBottom - newTop);
}
// Copies the text, watches one byte at the flag pointer and fits the label to the text.
CheckBox::CheckBox(int x, int y, const char* text, bool* flag, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0) {
    strcpy(this->text, text);
    this->flag = flag;
    AddNotify(0, flag, 1);
    FitToText();
}

// Leaves every key unhandled. The shipped layouts contain no check boxes.
int CheckBox::HandleKey(int key) {
    return UIWidget::HandleKey(key);
}
// Stores the watched integer pointer and registers a four-byte notification when it is non-null.
gText::gText(int x, int y, int kind, UIImage* value, void* watched) : UIImageButton(x, y, kind, 0, 0, value) {
    this->watched = (int*)watched;
    if (watched) AddNotify(0, watched, 4);
}
// Does nothing; the UIImageButton destructor deletes the image.
gText::~gText(void) {}
// Builds an art widget from its layout mode, image index, color and native-size flag, retaining the watched value.
ArtWidget::ArtWidget(UIDesc* desc, const char* text, void* value) : UIWidget(desc) {
    Initialize(desc->flags, text, desc->param0, value, desc->param1, desc->param2 != 0);
}
// The ArtWidget constructor calls this to set up the selected mode, fitting
// text to the widget or looking up the image for a bar or picture.
void ArtWidget::Initialize(int initMode, const char* initText, int initIndex, void* value, int initColor,
                           bool initNativeSize) {
    watched = (int*)value;
    text = initText;
    color = initColor;
    index = initIndex;
    mode = initMode;
    SafeStrCopy(cached, initText, 32);
    nativeSize = initNativeSize;
    font = 0;
    scale = (1.0f);
    const char* fontName = 0;
    if (initMode != 6 && initMode != kArtImage) fontName = (const char*)value;
    float sharedWidth;
    switch (initMode) {
        case kArtStripsY:case kArtStripsX:case kArtFill:break;
        case kArtMarquee:
            // Fit font height across the marquee and text width down it
            if (fontName) {
                font = gTextGetFont(fontName);
                int height = GetGTextFontHeight(font);
                height = MaxI(1, height);
                sharedWidth = (float)Width() / (float)height;
                float width = CalculateTextWidth(font, initText, (1.0f));
                width = width > (1.0f) ? width : (1.0f);
                float other = (float)(bottom - top) / width;
                scale = MinF(sharedWidth, other);
            }
            break;
        case kArtTextX:
            if (fontName) {
                font = gTextGetFont(fontName);
                int h = GetGTextFontHeight(font);
                float height = (float)(bottom - top);
                h = MaxI(1, h);
                float fitScale = height / (float)h;
                float width = CalculateTextWidth(font, initText, (1.0f));
                sharedWidth = (1.0f);
                if (width > sharedWidth) sharedWidth = width;
                float other = (float)Width() / sharedWidth;
                scale = MinF(fitScale, other);
            }
            break;
        case kArtBar:
            image = gArtGet(initText);
            break;
        case kArtImage:
        case 6:
        case kArtPulse:
            image = gArtGet(initText);
            if (value) AddNotify(0, value, 4);
            break;
        case kArtTextY:
            if (fontName) {
                font = gTextGetFont(fontName);
                int h = GetGTextFontHeight(font);
                float height = (float)(bottom - top);
                h = MaxI(1, h);
                float fitScale = height / (float)h;
                float width = CalculateTextWidth(font, initText, (1.0f));
                sharedWidth = (1.0f);
                if (width > sharedWidth) sharedWidth = width;
                float other = (float)Width() / sharedWidth;
                scale = MinF(fitScale, other);
            }
            break;
        default:
            GamePanic("ArtWidget: unknown type %d", initMode);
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
        case kArtImage:
        case 6:
        case kArtPulse:
        case kArtBar:
            if (strncasecmp(cached, text, 31) != 0) {
                if (image) gArtForget(image);
                image = gArtGet(text);
                SafeStrCopy(cached, text, 32);
            }
            break;
    }
}
// Draw strips scrolling sideways, a solid fill, a bar with optional end caps or a
// picture, as the layout requests. For pictures, use the picture number supplied by
// the menu when available, otherwise the layout's number. For pulsing cup icons,
// even-numbered pictures grow and shrink once a second. Odd-numbered pictures stay
// the same size. Bars and pictures need loaded art. For strips and fills, multiply
// the supplied color's opacity by the current menu opacity.
// Unused: vertical strips would scroll up or down. Scrolling and marquee text would
// need a font. No layout asks this control for vertical strips or text.
void ArtWidget::Draw(void) {
    float x;
    float y;
    int mode;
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
    // Modes 0 and 1 scroll solid strips. Mode 9 draws a bar with optional end caps and mode 8 pulses icons.
    // Modes 3 and 6 draw static art, modes 2, 4 and 5 draw text, and mode 7 fills a rectangle.
    switch (mode) {
    case kArtStripsY:
    case kArtStripsX:
        solidFlags = 2;
        if (mode == kArtStripsY) {
            solidFlags = 1;
        }
        solidHeight = bottom - top;
        DrawScrollingRect(x, color, solidFlags | 8, y - (float)solidHeight, zero, (float)Width(),
                          (float)solidHeight, (float)index, time, (60.0f));
        return;
    case kArtBar:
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
    case kArtPulse:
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
                extra = (pulseSpan * ((0.5f) + ((0.5f) * (float)sin((double)((2.0f * M_PI) * (float)phase))))) -
                        (pulseSpan / 2.0f);

                DrawArtPictureRect(pulseImage, x - (0.5f) * extra, y + (0.5f) * extra, (0.0f),
                                   extra + (float)Width(), extra + (float)(bottom - top), pulseFrame, -1U);
                return;
            }
            DrawArtPictureRect(pulseImage, x, y, (0.0f), (float) Width(), (float) (bottom - top), pulseFrame, -1U);
            return;
        }
        break;
    case kArtImage:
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
    case kArtTextX:
        // The remaining modes scroll text along either axis, draw a marquee or fill a rectangle.
        if (font != 0) {
            DrawTextScrollingX(text, font, x, y, zero, scale, color, 9, (float) index, time, (60.0f));
            return;
        }
        break;
    case kArtMarquee:
        if (font != 0) {
            DrawMarqueeText(text, font, x, y, zero, scale, color, 0x41, (float) index, time, (40.0f));
            return;
        }
        break;
    case kArtTextY:
        if (font != 0) {
            DrawTextScrollingY(text, font, x, y, zero, scale, color, 9, (float) index, time, (5.0f));
            return;
        }
        break;
    case kArtFill:
        DrawColoredQuad(color, x, y, x + (float) Width(), y - (float) (bottom - top), zero);
        break;
    }
}
// Unused, like every BackWidget method: no shipped layout has widget kind 34. Open overwrites flag250, flag251,
// option and amount with 1, 1, 1 and 30. The constructor also passes amount as the base widget's integer kind.
BackWidget::BackWidget(const char* textureName, unsigned char a, unsigned char b, int option, float amount)
    : UIWidget(0, 0, 0, 0, (int)amount) {
    this->textureName = textureName;
    this->amount = amount;
    flag250 = a;
    flag251 = b;
    this->option = option;
    active = 0;
}
// Unused: no shipped layout has a Back widget. Does nothing.
BackWidget::~BackWidget(void) {}
// Unused: updates and draws the active background layer, if there is one.
void BackWidget::Draw(void) {
    if (active) {
        UpdateBackgroundWidgets(active);
        DrawBackgroundLayer(active);
    }
}
// Unused: opening creates the background from the named texture; Close frees it.
void BackWidget::Open(void) {
    flag250 = 1;
    flag251 = 1;
    amount = (30.0f);
    option = 1;
    active = CreateBackgroundWithTexture(textureName, 1, 1, 1, (30.0f));
}
// Unused: frees the active background and clears its handle.
void BackWidget::Close(void) {
    FreeBackground(active);
    active = 0;
}
// An image button for one choice of the watched int: value is this button's choice number.
RadioButton::RadioButton(int x, int y, int value, void* watched, UIImage* child)
    : UIImageButton(x, y, 0, 0, 0, child) {
    this->watched = (int*)watched;
    this->value = value;
    if (watched) AddNotify(0, watched, 4);
}
// Unused: no shipped layout has a radio button (kinds 14 and 15). Returns UIWidget::HandleKey's 0.
int RadioButton::HandleKey(int key) {return UIWidget::HandleKey(key);}
// Like RadioButton; the tab whose value equals the watched int shows its window group and the other tabs hide theirs.
TabButton::TabButton(int x, int y, int value, void* watched, UIImage* child) : UIImageButton(x, y, 0, 0, 0, child) {
    this->watched = (int*)watched;
    this->value = value;
    if (watched) AddNotify(0, watched, 4);
    AddNotify(1, GetUiWindowOpenedFlag(), 1);
}
// PropertyChanged(2, 0) shows or hides the window groups at once; then resets the menu cursor and focuses the tab
// when it is the selected one.
void TabButton::Open(void) {
    PropertyChanged(2, 0);
    window->ResetMenuCursor();

    if (*watched == value) window->UpdateFocus(this);
}
// Shows the window group of this tab when the watched value equals it, else hides it (over 0.3 seconds, at once for
// mode 2).
void TabButton::PropertyChanged(int mode, void*) {

    if (*watched == value)
        window->ShowGroup(value, mode == 2 ? (0.0f) : (0.3f));
    else
        window->HideGroup(value, mode == 2 ? (0.0f) : (0.3f));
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
// Unused: IButton, gText, RadioButton and TabButton all override it, and no plain UIImageButton is made. Returns 0.
int UIImageButton::Frame(void) {return 0;}
// Once the window has opened, Up focuses the previous widget and Down the next; other keys go to the widget.
int TabButton::HandleKey(int key) {
    if (*GetUiWindowOpenedFlag()) {
        switch (key) {
            case kKeyUp:
                window->FocusPrevWidget();
                return 1;
            case kKeyDown:
                window->FocusNextWidget();
                return 1;
        }
    }
    return UIWidget::HandleKey(key);
}
// Sizes the button to its image and starts it inactive with a repeat period of 0.3.
UIArrowButton::UIArrowButton(int x, int y, gArtSet* handle)
    : UIWidget(x, y, x + GetImageWidth(handle), y + GetImageHeight(handle), 0) {
    this->handle = handle;
    active = 0;
    elapsed = (0.0f);
    period = (0.3f);
}
// Selects the canvas and queries the picture count twice, then once more if the second result is positive.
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
// Keeps the float pointer, range, option count and direction for Step.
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
// Stores the watched integer's address, the limits and the step size.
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
// No US layout builds a scroll bar. Stores the viewport and direction for the arrow step.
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

// Keeps the label and value pointers, copies the label into text and calls FitToText.
StaticText::StaticText(int x, int y, const char* label, int style_id, int* value, int width)
    : UILabel(x, y, width, style_id, 0, 0) {
    this->label = label;
    strcpy(text, label);
    this->value = value;
    FitToText();
}
// Copy the label when its text changes, and resize the widget to fit.
void StaticText::Update(void) {
    UIWidget::Update();
    const char* label = this->label;
    if (strcmp(label, text) != 0) {
        strcpy(text, label);
        FitToText();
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

// No game call uses this overload. CreateWidgetFromDesc uses the UIDesc constructor below.
CustomText::CustomText(int x, int y, const char* label, int* value, int width)
    : StaticText(x, y, label, 8, value, width) {}

// Builds a styled label for CreateWidgetFromDesc. Nonzero rotation angles
// also give the label a drawing transform.
CustomText::CustomText(UIDesc* desc, const char* label, int* value)
    : StaticText(desc->x, desc->y, label, 8, value, desc->kind) {
    mode = (u32)desc->flags >> 31;
    UIStyleInputFields spec = {};
    spec.fontName = desc->style;
    spec.height = desc->scale;
    spec.alignment_flags = desc->flags;
    spec.off.foreground = desc->offColor;
    spec.off.foreground_highlighted = desc->offColor;
    spec.off.text_effect = desc->field84;
    spec.on.foreground = desc->onColor;
    spec.on.foreground_highlighted = desc->onColor;
    spec.on.text_effect = desc->field84;
    int resource = AllocUIStyle(&spec);
    this->resource = resource;
    textStyle = resource;
    FitToText();
    ValMatrix pose;
    pose.Identity();
    Vec input = {(float)desc->x - (320.0f), (240.0f) - (float)desc->y, 0.0f};
    ChoiceApplyOffsetNew(&pose, &input);
    float x, y, z;
    memcpy(&x, &desc->param2, 4);
    memcpy(&y, &desc->param3, 4);
    memcpy(&z, &desc->param4, 4);
    if ((0.0f) == x && (0.0f) == y && (0.0f) == z)
        this->pose = 0;
    else {
        ValVec3 rotation;
        rotation.x = (M_PI / 180.0f) * x;
        rotation.y = (M_PI / 180.0f) * y;
        rotation.z = (M_PI / 180.0f) * z;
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
    InitWidget(desc->dx, desc->dy, provider, column, desc->style, desc->flags, desc->offColor, desc->param2,
               desc->onColor, desc->highlightColor, (int)desc->scale, desc->field84);
}

// The Column constructor calls this to allocate the column's text style,
// record its alignment offsets and subscribe to table change updates.
void Column::InitWidget(int width, int height, UITable* table, int columnIndex, const char* font, int flags,
                        int value, int unused, int first, int second, int lineHeight, int third) {
    int horizontal = 0;
    column = columnIndex;
    list = table;
    rowHeight = lineHeight;
    image = 0;
    int vertical = 0;
    if (flags & 4)
        horizontal = width / 2;
    else if (flags & 2)
        horizontal = width;
    if (flags & 0x60)
        vertical = lineHeight;
    else if (flags & 0x10)
        vertical = lineHeight / 2;
    UIStyleInputFields spec = {};
    spec.fontName = font;
    spec.alignment_flags = flags;
    spec.off.foreground = value;
    spec.off.foreground_highlighted = second;
    spec.off.background = third;
    // The column puts its alignment in the background_highlighted and text_effect words of both blocks.
    spec.off.background_highlighted = horizontal;
    spec.off.text_effect = vertical;
    spec.on.foreground = first;
    spec.on.foreground_highlighted = second;
    spec.on.background = third;
    spec.on.background_highlighted = horizontal;
    spec.on.text_effect = vertical;
    style_id = AllocUIStyle(&spec);
    iconOffset = (CalculateStyleTextHeight(style_id, "Foo") - 23) / 2;
    AddNotify(0, &table->changes, 4);
    table->SetVisible(height / lineHeight);
}
// Releases the column's style record and any image it holds.
Column::~Column(void) {
    ReleaseUIStyleRecord(style_id);
    if (image) ReleaseImage(image);
}
// Unused: the hidden Single Race menu would draw statistic names and values in
// separate columns. Show the current page up to the last populated row, spacing
// rows by the layout's line height. All seven rows use each column's first text color.
// For a cell with a color number above two, subtract three to select the text color.
// With an icon image, the remainder after dividing that reduced number by the picture
// count would select a 25 by 25 pixel icon 28 pixels left of the text. The column
// starts without an icon image and never loads one.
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
// Unused because no RichCaption is created. Selects the canvas and draws the formatted label at left, top.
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
    AddNotify(0, value, 4);
    UpdateText();
}
// Formats value * scale + bias with the format, puts the locale's decimal separator in place of the periods, and
// resizes the widget to the text.
void Numeric::UpdateText(void) {
    sprintf(text, format, *value * scale + bias);
    ReplacePeriodsWithSeparator(text);
    FitToText();
    WidgetMarkDirty(this);
}
// Unused: no shipped layout has a float number (kind 6). Rebuilds the text.
void Numeric::PropertyChanged(int, void*) {UpdateText();}
// CreateWidgetFromDesc builds a spin control here, watching target's
// backing buffer when non-empty and formatting its initial text.
SpinCtl::SpinCtl(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY)
    : UILabel(x, y, 0, style_id, 0, 0), target(target) {
    this->arrowLeftX = left;
    this->arrowRightX = right;
    this->lineY = lineY;
    void* buffer;
    int size;
    target->GetPtr(&buffer, &size);
    if (size > 0) AddNotify(0, buffer, size);
    UpdateText();
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// Spin and choice controls become menu entries when the controller uses menu focus: the window hands back a cursor
// pointer, and the widget is selected while the cursor equals its token.
void SpinCtl::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);  // watch four bytes
    }
}
// Draws the label and, if the two arrow positions differ, an arrow at each end, each only when the target can still
// go that way; the arrows are in their highlighted picture while this control has focus.
void SpinCtl::Draw(void) {
    UILabel::Draw();
    if (this->arrowLeftX != this->arrowRightX) {
        int selected = 0;
        if (focus && token == *focus) selected = 1;
        gArtSet* left = UIGetArrowImage(0, 2);
        gArtSet* right = UIGetArrowImage(1, 2);
        float zero = (0.0f);
        float x = zero, y = zero;
        CalculateScreenPosition(&x, &y, this->arrowLeftX, lineY);
        if (target->CanDec()) DrawImageFrame(left, selected, x, y, zero);
        CalculateScreenPosition(&x, &y, this->arrowRightX, lineY);
        if (target->CanInc()) DrawImageFrame(right, selected, x, y, zero);
    }
}
// Unused: no shipped layout has a spin control (kind 9). Rebuilds the text.
void SpinCtl::PropertyChanged(int, void*) {UpdateText();}
// Formats the target's value into the text and resizes the widget.
void SpinCtl::UpdateText(void) {
    target->Format(text, 80);
    FitToText();
    WidgetMarkDirty(this);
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
            if (FAbs(old - target->GetFrac()) <= FLT_EPSILON) SuppressKeySound();
            return 1;
        case kKeyLeft:
            target->Dec();
            if (FAbs(old - target->GetFrac()) <= FLT_EPSILON) SuppressKeySound();
            return 1;
        case kKeyUp:
            if (window->menuCount > 1) {
                window->MenuCursorPrev();
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                window->MenuCursorNext();
                return 1;
            }
            break;
    }
    return 0;
}
// Selects label frame 1 only when this spin control owns the menu cursor. Shipped layouts omit it.
int SpinCtl::Frame(void) {
    return !focus ? 0 : *focus == token;
}
// CreateWidgetFromDesc uses this for a spin control. It positions the label
// and arrows and reads the current option text.
SpinText::SpinText(int x, int y, OptionValue* target, int style_id, int left, int right, int lineY, const char* label,
                   int alignment)
    : UILabel(x, y, 0, style_id, 0, 0), target(target) {
    this->arrowLeftX = left;
    this->arrowRightX = right;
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
    if (size > 0) AddNotify(0, buffer, size);
    UpdateText();
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void SpinText::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);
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
    if (this->arrowLeftX != this->arrowRightX && showArrows) {
        selected = 0;
        if (focus && token == *focus) selected = 1;
        gArtSet* left = UIGetArrowImage(0, 2);
        gArtSet* right = UIGetArrowImage(1, 2);
        float x = (0.0f), y = (0.0f);
        CalculateScreenPosition(&x, &y, this->arrowLeftX, lineY);
        if (target->CanDec()) DrawImageFrame(left, selected, x, y, (0.0f));
        CalculateScreenPosition(&x, &y, this->arrowRightX, lineY);
        if (target->CanInc()) DrawImageFrame(right, selected, x, y, (0.0f));
    }
}
// Unused: no shipped layout has a spin control (kind 9). Rebuilds the text.
void SpinText::PropertyChanged(int, void*) {UpdateText();}
// Formats the target's value into the text and resizes the widget.
void SpinText::UpdateText(void) {
    target->Format(text, 80);
    FitToText();
    WidgetMarkDirty(this);
}
// Unused: on the selected control, Confirm would switch between moving the cursor
// and adjusting the value. Back would leave adjustment and otherwise go to the menu.
// Outside adjustment, direction keys would request a cursor move in a menu with
// several entries. During adjustment, Right would increase the value and Left would
// decrease it. Silence the key sound if the fraction of the range covered barely
// changes or stays the same. Show an arrow only while adjusting, with separate
// positions for the two arrows and a step available in that arrow's direction.
int SpinText::HandleKey(int key) {
    if (!focus) return 0;
    if (token != *focus) return 0;
    float old = target->GetFrac();
    switch (key) {
        case kKeyRight:
            if (showArrows) {
                target->Inc();
                if (FAbs(old - target->GetFrac()) <= FLT_EPSILON) SuppressKeySound();
                return 1;
            } else if (window->menuCount > 1) {
                MoveMenuRight(window);
                return 1;
            }
            break;
        case kKeyLeft:
            if (showArrows) {
                target->Dec();
                if (FAbs(old - target->GetFrac()) <= FLT_EPSILON) SuppressKeySound();
                return 1;
            } else if (window->menuCount > 1) {
                MoveMenuLeft(window);
                return 1;
            }
            break;
        case kKeyUp:
            if (!showArrows && window->menuCount > 1) {
                MoveMenuUp(window);
                return 1;
            }
            break;
        case kKeyDown:
            if (!showArrows && window->menuCount > 1) {
                MoveMenuDown(window);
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
// Unused: no shipped layout has a spin control (kind 9). Returns 0.
int SpinText::Frame(void) {return 0;}
// Initializes the arrow button and stores its direction and target option.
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
    if (bytes > 0) AddNotify(0, value, bytes);
    background = gxGetImage("HGSlider.img");
    marker = gxGetImage("HGTab.img");
    markerWidth = GetImageWidth(marker);
    savedFrac = (-1.0f);
}
// Releases the spin slider's background and marker images.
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
        savedFrac = provider->GetFrac();
    }
    int left = this->left;
    if (x < left - 32 || y < top - 32 || x > left + Width() + 32 || y > bottom + 32) {
        provider->SetFrac(savedFrac);
    } else {
        int left = this->left, knob = markerWidth;
        int width = Width();
        float denominator = (float)(width - knob);
        float ratio = (float)(x - left - knob / 2) / denominator;
        provider->SetFrac(Clamp(ratio, 0.0f, 1.0f));
    }
}
// Recomputes an active spin slider's fraction while dragging. No shipped layout starts this drag.
void SpinSldr::PointerMove(int x, int y) {
    if (active) PressPrimary(x, y);
}
// Unused pointer release. Applies the final position if active, then clears active. No cursor events arrive.
void SpinSldr::ReleasePrimary(int x, int y) {
    PointerMove(x, y);
    active = 0;
}
// Watches the integer supplied by the widget factory and formats
// the initial label with its scale and bias before the first change.
IntNumeric::IntNumeric(int x, int y, int* value, float scale, const char* format, float bias, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0) {
    this->value = value;
    this->scale = scale;
    this->bias = bias;
    this->format = format;
    text[0] = 0;
    AddNotify(0, value, 4);
    UpdateText();
}
// Formats bias + value * scale, rounded to an integer, puts the locale's decimal separator in place of the periods,
// and resizes the widget.
void IntNumeric::UpdateText(void) {
    float number = bias + (float)*value * scale;
    sprintf(text, format, (int)((0.5f) + number));
    ReplacePeriodsWithSeparator(text);
    FitToText();
    WidgetMarkDirty(this);
}
// Unused: no shipped layout has an int number (kind 7). Rebuilds the text.
void IntNumeric::PropertyChanged(int, void*) {UpdateText();}
// CreateWidgetFromDesc and CustomMulti use this to index the packed choice
// strings and watch the selected value.
Multi::Multi(int x, int y, int* value, const char* list, int style_id, int first, int second, int arrow_y)
    : UILabel(x, y, 0, style_id, 0, 0) {
    this->first = first;
    this->second = second;
    this->arrow_y = arrow_y;
    this->value = value;
    count = 0;
    choices = new ("multi_vlist") const char*[CountNullTerminatedStrings(list)];
    while (*list) {
        choices[count++] = list;
        list += strlen(list) + 1;
    }
    AddNotify(0, value, 4);
    UpdateText();
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void Multi::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {

        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);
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
                window->MenuCursorPrev();
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                window->MenuCursorNext();
                return 1;
            }
            break;
    }
    return 0;
}
// Unused: no Multi is built (no string choice widget ships and no layout names a choices style). Frees choices.
Multi::~Multi(void) {delete[] choices;}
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
// Unused: no Multi is built. Does nothing.
void Multi::PressPrimary(int, int) {}
// Unused: no Multi is built. Rebuilds the text.
void Multi::PropertyChanged(int, void*) {UpdateText();}
// Sets the text to the current choice ("???" when the value is out of range) and resizes the widget.
void Multi::UpdateText(void) {
    int choice = *value;
    if (choice >= 0 && choice < count)
        strcpy(text, choices[choice]);
    else
        strcpy(text, "???");
    FitToText();
    WidgetMarkDirty(this);
}
// CreateWidgetFromDesc supplies a custom font and colors for this selector.
// Both states use the same colors and the selector resizes to fit the text.
CustomMulti::CustomMulti(int x, int y, int* value, const char* list, const char* first, int second, int third,
                         int fourth)
    : Multi(x, y, value, list, 8, 0, 0, 0) {
    UIStyleInputFields spec = {};
    spec.fontName = first;
    spec.alignment_flags = second;
    spec.off.foreground = third;
    spec.off.foreground_highlighted = third;
    spec.off.background = fourth;
    spec.on.foreground = third;
    spec.on.foreground_highlighted = third;
    spec.on.background = fourth;
    int resource = AllocUIStyle(&spec);
    this->resource = resource;
    textStyle = resource;
    FitToText();
}
// Unused: no CustomMulti is built (no layout names a choices style). Releases its text style record.
CustomMulti::~CustomMulti(void) {ReleaseUIStyleRecord(resource);}
// Binds the choice provider and makes a focus token from the widget
// position. The next and previous step times start 0.3 seconds in the past.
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
// The provider's current choice; MutableMulti::Draw shows it through UILabel::Draw.
const char* MutableMulti::Text(void) {return provider->Current();}
// When the pads use menu focus, adds itself to the window's menu entries.
void MutableMulti::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);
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
// A choice with its own highlight responds only when highlighted and only to the
// Wii Remote assigned to it. Other choices respond when the window cursor is on them.
// Left and Right change the choice and record the time of the step. At a limit,
// handle the key without changing the choice or playing the key sound. With the window cursor
// and several entries, Up and Down request a cursor move and restart the highlight
// pulse even if the cursor cannot move.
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
                window->MenuCursorPrev();
                UpdateUIPulse(0);
                return 1;
            }
            break;
        case kKeyDown:
            if (!provider->UsesOwnSelection() && window->menuCount > 1) {
                window->MenuCursorNext();
                UpdateUIPulse(0);
                return 1;
            }
            break;
    }
    return 0;
}
// Draw the choice text and position the arrows using the label alignment. An unselected choice uses
// the idle pictures. While selected, each arrow uses its pressed picture for 0.3 seconds from its last
// step, then its selected picture. At a limit, the unavailable arrow fades to transparent in 0.15 seconds
// from that step. Stop drawing it when its 0.3-second slide is effectively over.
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
    float baseX = x + (float)GetStyleTextOffset(style_id, 0, 3);
    GetStyledTextWidth(style_id, provider->Current());
    y -= (float)GetStyleTextOffset(style_id, 1, 3);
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
    if ((!provider || provider->HasPrevious()) || FAbs(previousOffset) > FLT_EPSILON) {
        if (previousArrow) {
            float width = GetPictureWidth(previousArrow, previousFrame);
            float height = GetArtHeight(previousArrow, previousFrame);
            DrawArtPictureRect(previousArrow, previousX, y + height / 2.0f, (0.0f), width, height, previousFrame,
                               previousColor);
        }
    }
    if ((!provider || provider->HasNext()) || FAbs(nextOffset) > FLT_EPSILON) {
        if (nextArrow) {
            float width = GetPictureWidth(nextArrow, nextFrame);
            float height = GetArtHeight(nextArrow, nextFrame);
            DrawArtPictureRect(nextArrow, nextX, y + height / 2.0f, (0.0f), width, height, nextFrame, nextColor);
        }
    }
}
// Sizes the rows and columns and watches the selection and list additions.
// With a viewport, sets its total and page size, watches it and scrolls to the selection.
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
        AddNotify(0, view, 12);
        ScrollToSelection();
    }
    AddNotify(0, selected, 4);
    AddNotify(0, &list->added, 4);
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
        DrawStyledCanvasText(7, drawX + 2, drawY + row * rowHeight + 2, label, selected | disabled);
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
            ScrollToSelection();
            return 1;
        case kKeyDown:
            if (*this->selected + 1 < this->list->used) ++*this->selected;
            ScrollToSelection();
            return 1;
        case kKeyPageDown: {
            int last = this->list->used - 1;
            int next = *this->selected + view->page;
            *this->selected = MinI(last, next);
            SetListViewport(view, view->start + view->page);
            ScrollToSelection();
            return 1;
        }
        case kKeyPageUp: {
            int next = *this->selected - view->page;
            *this->selected = MaxI(0, next);
            SetListViewport(view, view->start - view->page);
            ScrollToSelection();
            return 1;
        }
        case kKeyHome:
            *this->selected = 0;
            ScrollToSelection();
            return 1;
        case kKeyEnd:
            *this->selected = this->list->used - 1;
            ScrollToSelection();
            return 1;
    }
    return 0;
}
// Scrolls the view so that the selected row is shown.
void ListBox::ScrollToSelection(void) {
    if (!view) return;
    if (*selected > view->start + view->page - 1) {
        SetListViewport(view, *selected - view->page + 1);
    }
    if (*selected < view->start) {
        SetListViewportValue(*selected, view);
    }
}

// Unused constructor. This reconstruction passes the list and selection to ListBox and stores the dimensions.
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
        SetSize(this->width, this->height);
        ListBox::DrawCanvas(context);
        SetSize(width, height);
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
    DrawDebugText(left + 1, top + 1, buffer, gColorBlack);
}
// CreateWidgetFromDesc binds the input buffer here. The cursor starts at
// the end of the text after any requested clear.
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
    AddNotify(0, buffer, this->capacity * this->stride);
    if (second) {
        SetSize(Width(), GetImageHeight(second));
    }
}
// Unused reconstruction for the retained GetLine panic string about an invalid row.
void WidgetGetLineBadRow(int row) { GamePanic("GetLine: bad row %d", row); }

// Releases the first input image and releases the second only if present.
Input::~Input(void) {
    ReleaseImage(first);
    if (second) ReleaseImage(second);
}
// For the second image (if any) only sets clip strips through DrawClippedImageH, which draws nothing itself; then
// draws the text clipped to the widget, and a yellow cursor line at the text cursor while focused.
void Input::DrawCanvas(void* context) {
    int cursorX;
    int cursorY;
    int x, y;

    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    x = left;
    y = top;
    SetCanvasClip((gxCanvas*)context, x, y, x + Width(), bottom);
    UIWidget::DrawCanvas(context);
    if (second != 0) {
        DrawClippedImageH((gxCanvas*)context, second, Left(), Top(), Width(), 0);
    }
    x = left;
    y = top;
    SetCanvasClip((gxCanvas*)context, x, y, x + Width(), bottom);
    DrawStyledCanvasText(font, left, top, buffer, focused != 0);
    if ((int) focused != 0) {
        CalculateTextCursorPosition(font, buffer, cursor, &cursorX, &cursorY);
        DrawCanvasLine(cursorX + left, cursorY + top + 2, cursorX + left, cursorY + top + 0xC, gColorYellow);
    }
    ResetCanvasClip((gxCanvas*)context);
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
// Unused pointer press. Finds the nearest text cursor using local coordinates and marks the input dirty if shown.
void Input::PressPrimary(int x, int y) {
    cursor = FindNearestCharacterIndex(font, buffer, x - left, y - top);
    WidgetMarkDirty(this);
}
// Marks the input dirty if shown, then calls HandleKey with zero to recheck the cursor against the buffer.
void Input::PropertyChanged(int, void*) {
    WidgetMarkDirty(this);
    HandleKey(0);
}
// Unused: if the cursor were past the end of the text, move it back to the end
// even when the box is not selected. Only a selected box would handle keys.
// Home and End jump to the start and end. Left and Right move one byte at a time.
// Delete removes the byte at the cursor and Backspace the preceding byte, if present.
// Tab requests the next control. The game never registers the held key needed to
// go backward. Translate the alternate digit keys to ordinary digits. Accept typing
// even when full, but insert a byte only if space remains to mark the end of the text.
// Report whether the box handled the key. Leave other keys for the menu.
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
                FocusNext();
            else
                FocusPrev();
            break;
        // A full buffer still consumes an insertion key without moving the cursor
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
// Gets the binding text, watches 16 bytes at the binding pointer and fits the label to the text.
CDetect::CDetect(int x, int y, const char* action, Binding* value, int style_id)
    : UILabel(x, y, 0, style_id, 0, 0), action(action) {
    this->value = value;
    GetBindingText(buffer, 24, value);
    AddNotify(0, value, 16);
    FitToText();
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
// Opens the "cancel.lyt" dialog (title "Set Control") and waits for a binding; when one is found (result -2) its text
// becomes the widget's text. Focus is cleared afterwards.
void CDetect::ReleasePrimary(int, int) {
    ResetInputBindState();

    strcpy(gKeyDetect.label, buffer);
    KeyDetect* file = &gKeyDetect;
    file->binding = value;
    MenuItem items[] = {CaptionItem("title", "Set Control", 128), MenuItem("message", UIMAP_TEXT, action, 128, 0),
                        MenuItem("no", UIMAP_BUTTON, 0, -1, 0), MenuItem(kKeyEscape, kUIDialogBack), sMenuEnd};


    MenuDesc desc = {"cancel.lyt", 0, UpdateKeyDetect, 0, 0};
    desc.items = items;
    if (kUIDialogOk == UIDoMappedDialog(&desc, kUICentred, kUICentred, 1)) {
        strcpy(buffer, file->label);
        FitToText();
    }
    ClearWindowFocus();
    WidgetMarkDirty(this);
}
// CreateWidgetFromDesc binds the slider to a value and range here. It stores
// the sign of the rate separately and makes room for the background.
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
    SetSize(Width() - 1, newHeight);
    AddNotify(0, value, 4);
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void Slider::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);
    }
}
// Stores value clamped to [minimum, maximum] and mutes the key sound if it did not change from old.
static inline void SliderCommit(Slider* self, float value, float old) {
    if (value < self->minimum) value = self->minimum;
    if (value > self->maximum) value = self->maximum;
    *self->value = value;
    if (FAbs(*self->value - old) <= FLT_EPSILON) SuppressKeySound();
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
            SliderCommit(this, value, old);
            return 1;
        }
        case kKeyLeft: {
            int index = (int)((0.005f) + (float)(rate - 1) * (old - minimum) / (maximum - minimum));
            float value = minimum + (float)(index - 1) * (maximum - minimum) / (float)(rate - 1);
            SliderCommit(this, value, old);
            return 1;
        }
        case kKeyUp:
            if (window->menuCount > 1) {
                window->MenuCursorPrev();
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                window->MenuCursorNext();
                return 1;
            }
            break;
    }
    return 0;
}
// While dragging and within 20 pixels of the slider, sets the value from the pointer's x relative to the slider's
// left edge (oldX), snapped to rate - 1 steps between minimum and maximum.
void Slider::PointerMove(int x, int y) {
    if (dragging && InDragArea(x, y)) {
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
// Unused drag test. Pads the original bounds by 20 on all sides and excludes the new right and bottom edges.
int Slider::InDragArea(int x, int y) {
    return x >= oldX - 20 && x < oldX + oldWidth + 20 && y >= oldY - 20 &&
           y < oldY + oldHeight + 20;
}
// Only sets clip strips, through DrawClippedImageH (which draws nothing itself), for the background and the marker,
// the marker's strip (Width() - 11) times the value's place between minimum and maximum wide.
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
// Binds the slider to the caller's value and divides its range into equal
// steps. Both time stamps start 0.3 seconds before the current time.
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
// Releases the slider image; the shipped sliders are the options menu's music and effects volume.
SimpleSlider::~SimpleSlider(void) {ReleaseImage(image);}
// Fill the volume bar in proportion to the current setting. Without a setting,
// show the whole bar. Each step pushes the arrow on that side outward. The arrow
// slides back over 0.3 seconds. On reaching either limit, the arrow at that end
// fades to transparent over 0.15 seconds from the step that reached the limit.
void SimpleSlider::Draw(void) {
    int previousFrame;
    int nextFrame;
    gArtSet* previousArrow;
    gArtSet* nextArrow;
    float nextX;
    float fraction;
    float height;
    float filledWidth;
    // Center the full image and draw its left fraction, or all of it without a value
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

    // Use separate 0.3-second flash timers for the two arrows while focused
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
    if (fraction <= FLT_EPSILON) previousColor = ObservedArrowColor(&previousTime);
    if (fraction >= (1.0f) - FLT_EPSILON) nextColor = ObservedArrowColor(&nextTime);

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
// With the slider selected, handle Left and Right even at the limits. When there
// is a value and room to move, change the value by one step within the allowed
// range and record the time. In a menu with several entries, Up and Down request
// a cursor move and restart the highlight pulse even if the cursor stays put.
// Leave other keys for the menu.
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
                window->MenuCursorPrev();
                UpdateUIPulse(0);
            } else
                return 0;
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                window->MenuCursorNext();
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
        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);
    }
}
// CreateWidgetFromDesc binds the slider to a four-byte integer from minimum to maximum - 1.
// The slider takes its height from slider1.img when that image is available.
IntSlider::IntSlider(int x, int y, int width, int height, int* value, int minimum, int maximum)
    : UIWidget(x, y, x + width, y + height, 0), value(value) {
    this->minimum = minimum;
    this->maximum = maximum;
    AddNotify(0, value, 4);
    background = gxGetImage("slider1.img");
    marker = gxGetImage("slider2.img");
    if (background) {
        SetSize(Width(), GetImageHeight(background));
    }
    dragging = 0;
    focus = 0;
    token = MakeWidgetToken(x, y);
}
// Releases the integer slider's background and marker images.
IntSlider::~IntSlider(void) {
    ReleaseImage(background);
    ReleaseImage(marker);
}
// When the pads use menu focus, adds itself to the window's menu entries.
void IntSlider::OnAddedToWindow(void) {
    if (JoyUsesMenuFocus()) {
        focus = window->AddMenuEntry(token, this);
        AddNotify(1, focus, 4);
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
                window->MenuCursorPrev();
                return 1;
            }
            break;
        case kKeyDown:
            if (window->menuCount > 1) {
                window->MenuCursorNext();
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
// Unused pointer release. Applies the final position if dragging, then clears dragging.
void IntSlider::ReleasePrimary(int x, int y) {
    PointerMove(x, y);
    dragging = 0;
}
// Reuses the press calculation to update an integer drag, including its final sample. This slider is unused.
void IntSlider::PointerMove(int x, int y) {
    if (dragging) PressPrimary(x, y);
}
// Only sets clip strips, through DrawClippedImageH (which draws nothing itself), for the background and the marker,
// the marker's strip (Width() - 11) * (value - minimum) / (maximum - minimum - 1) wide.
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
    CopyCanvasToCurrent(canvas, left, top);
}
// Scroll bar for a list view (total rows, first row shown, page size), vertical or horizontal, with track and thumb
// images.
ScrollBar::ScrollBar(int x, int y, int width, int height, ListViewport* view, int horizontal)
    : UIWidget(x, y, x + width, y + height, 0) {
    if (!horizontal) {
        this->track = gxGetImage("vscroll.img");
        this->marker = gxGetImage("vthumb.img");
    } else {
        this->track = gxGetImage("hscroll.img");
        this->marker = gxGetImage("hthumb.img");
    }
    this->MoveTo(this->left, this->top);
    if (!horizontal) {
        int width = GetImageWidth(this->track);
        SetSize(width, this->bottom - this->top);
    } else {
        SetSize(this->Width(), GetImageHeight(this->track));
    }
    this->view = view;
    this->horizontal = horizontal;
    AddNotify(0, view, 12);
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
// Ends a scrollbar drag without changing the last viewport position. Shipped layouts have no scrollbars.
void ScrollBar::ReleasePrimary(int, int) {
    dragging = 0;
}
// Fills a gray rectangle with a dark bottom and right edge and a white top and left edge.
static inline void DrawBeveledRect(int left, int top, int right, int bottom) {
    FillCanvasRect(left, top, right, bottom, gColorGray);
    const u32 dark = gColorDarkGray;
    FillCanvasRect(left, bottom - 1, right, bottom, dark);
    FillCanvasRect(right - 1, top, right, bottom, dark);
    const u32 light = gColorWhite;
    FillCanvasRect(left, top, right, top + 1, light);
    FillCanvasRect(left, top, left + 1, bottom, light);
}
// Unused: the canvas scroll bar would narrow and restore the drawing area for
// the bar and its marker without drawing either picture. For a list longer than
// one page, map the visible rows onto the bar, trim five pixels from each end
// and inset the sides by one pixel. With no marker picture, draw a gray beveled
// box if both remaining dimensions exceed two pixels.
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
                    DrawBeveledRect(left, top, right, bottom);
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
                    DrawBeveledRect(left, top, right, bottom);
                }
            }
        }
    }
}
// Unused: the on-screen scroll bar would draw the bar even if the whole list fits.
// For longer lists, map the visible rows onto the bar and trim five pixels at each
// end and one at each side. If both dimensions still exceed two pixels, stretch
// the marker lengthwise to cover that range. Without a marker picture, draw a
// gray beveled box on the current canvas instead.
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
                    DrawBeveledRect(left, top, right, bottom);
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
                    DrawBeveledRect(left, top, right, bottom);
                }
            }
        }
    }
}
// Marks the custom control's widget dirty if it is attached and shown.
void UICustomControl::MarkDirty(void) {
    UIWidget* parent = widget;
    if (parent) WidgetMarkDirty(parent);
}
// Registers a value for change checks. The unused sound options screen watches seven four-byte values.
void UICustomControl::WatchValue(int key, void* value, int size) {
    widget->AddNotify(key, value, size);
}
// The number of the widget's group (the index of its one set bit); anything else is a fatal error. The name is the
// game's own (its panic text).
int UICustomControl::GetGroup(void) {
    unsigned int group = widget->group;
    for (int index = 0; index < 32; index++) {
        if (group == (1u << index)) return index;
    }
    GamePanic("UICustomControl::GetGroup can't find group for %x!", group);
    return 0;
}

// UICustomControl::Finish (loadscrn and the menu states call it as a member): ends the running menu with result
// `result`. Its shared class declaration is in game/menustate.h.
void UICustomControl::Finish(int result) { SetWidgetWindowResult(result); }

// Menu grid (pull-down menu bar): a header bar, each menu's label and, for the picked menu, its list of entries.
void MenuGrid::DrawCanvas(void* context) {
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    int l = left;
    int t = this->top;
    FillCanvasRect(l, t, l + Width(), t + 10, gColorBlue);
    int x = left;
    int y = this->top;
    for (int m = 0; m < table->count; m++) {
        MenuHitEntryNew* entry = &table->entries[m];
        EntryList* list = entry->list;
        DrawDebugText(x + 2, y + 2, entry->label, gColorBlack);
        if (m == this->menu) {
            int h = (list->count + 1) * 10;
            FillCanvasRect(x, y + 10, x + 50, h + y, gColorWhite);
            for (int i = 0; i < list->count; i++) {
                if (i == item) {
                    FillCanvasRect(x + 1, y + 11 + i * 10, x + 49, y + 9 + (i + 1) * 10, gColorBlack);
                }
                int c = i == item ? gColorYellow : gColorBlack;
                DrawDebugText(x + 2, y + 12 + i * 10, GetTableEntry(list, i)->label, c);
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
    if (menu >= 0 && item >= 0) {
        TableEntry* record = GetTableEntry(table->entries[menu].list, item);
        if (!record->callback || record->callback(record->context))
            SetWidgetWindowResult((int)reinterpret_cast<PtrInt>(record->context));
    }
    menu = -1;
    item = -1;
    WidgetMarkDirty(this);
}
// While pressed: in the first 10 pixels it picks the table entry under x (50 pixels wide each); below that, inside
// the picked entry's width, it picks the list item under y (10 pixels high each), else none.
void MenuGrid::PointerMove(int x, int y) {
    int left;
    int menu;
    int top;
    int item;
    int headerMenu;

    if ((int) active != 0) {
        if (this->menu >= this->table->count) {
            this->menu = -1;
        }
        top = this->top;
        if (y < (top + 0xA)) {
            headerMenu = (x - this->left) / 50;
            if ((headerMenu >= 0) && (headerMenu < this->table->count)) {
                this->menu = headerMenu;
                this->item = -1;
            }
        } else {
            menu = this->menu;
            if (menu >= 0) {
                left = this->left;
                int lo = menu * 50;
                lo += left;
                if ((x >= lo) && (x <= menu * 50 + 50 + left)) {
                    MenuHitTableNew* table = this->table;
                    EntryList* list = table->entries[menu].list;
                    item = ((y - top) - 0xA) / 10;
                    if ((item >= 0) && (item < list->count)) {
                        this->item = item;
                        return;
                    }
                    this->item = -1;
                    return;
                }
                this->item = -1;
            }
        }
    }
}
// Stores the image position and kind, takes ownership of the child and marks the button dirty.
UIImageButton::UIImageButton(int x, int y, int kind, int dx, int dy, UIImage* child)
    : UIWidget(x, y, x + dx, y + dy, kind) {
    posX = x;
    posY = y;
    this->kind = kind;
    this->child = child;
    Refresh();
}
// Deletes the child image; gText and IButton (the shipped image buttons) are freed through it.
UIImageButton::~UIImageButton(void) {delete child;}
// Marks the button dirty; 8 calls, from its constructor and the IButton, RadioButton and TabButton handlers.
void UIImageButton::Refresh(void) {WidgetMarkDirty(this);}
// Moves the widget and the image's position with it.
void UIImageButton::MoveTo(int x, int y) {
    UIWidget::MoveTo(x, y);
    posX = x;
    posY = y;
}
// Stores the callback and its context for the image button. The
// button starts unpressed even when holding it can trigger the action.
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
// Gets the font by path and keeps the supplied label pointer.
gTextImage::gTextImage(const char* path, const char* label) {
    resource = gTextGetFont(path);
    text = label;
}
// Does nothing; the image base destructor's inline body again (the shipped game keeps uiapi.cpp's copy).
inline UIImage::~UIImage(void) {}
// Releases the style font of a text image. Unused: only text naming a .gtx file builds one, and no menu has such text.
gTextImage::~gTextImage(void) {
    ReleaseGTextFont(resource);
}
// Draws the text in the prefix's font at (x, y).
void gTextImage::Draw(int x, int y, int, unsigned int) {
    float screen_x, screen_y;
    CalculateScreenPosition(&screen_x, &screen_y, x, y);
    float zero = (0.0f);
    PrintfGText(resource, -1, 9, screen_x, screen_y, zero, "%s", text);
}
// Sets left and top to x and y. Right is x plus text width and bottom is x plus font height.
void gTextImage::Rect(int x, int y, int* left, int* top, int* right, int* bottom) {
    *left = x;
    *top = y;
    *right = x + (int)CalculateTextWidth(resource, text, (1.0f));
    // bottom is x + height, not y + height, as in the game (RETAIL_BUGS).
    *bottom = x + GetGTextFontHeight(resource);
}
// Acquires the art set for a bitmap radio button or tab. Neither control occurs in the shipped layouts.
ArtImage::ArtImage(const char* path) {
    image = gArtGet(path);
}
// Drops the art reference only if acquisition succeeded. The owning bitmap controls are unused.
ArtImage::~ArtImage(void) {
    if (image) gArtForget(image);
}
// Draws the given picture of the image at (x, y), if there is an image.
void ArtImage::Draw(int x, int y, int unused, unsigned int p_frame) {
    int frame = p_frame;
    if (image) {
        float zero = (0.0f);
        float screen_x, screen_y;
        CalculateScreenPosition(&screen_x, &screen_y, x, y);
        DrawArtPictureAtPosition(image, frame, screen_x, screen_y, zero);
    }
}
// The rectangle starts at (x, y); without an image it is 10 by 10, else as wide as the first picture.
void ArtImage::Rect(int x, int y, int* left, int* top, int* right, int* bottom) {
    *left = x;
    *top = y;
    if (!image) {
        *right = x + 10;
        *bottom = y + 10;
    } else {
        *right = x + (int)GetPictureWidth(image, 0);
        // bottom is x + height, not y + height, as in the game (RETAIL_BUGS).
        *bottom = x + (int)GetArtHeight(image, 0);
    }
}
// Loads the image; the size is w by h when both are above 0, else the image's own size.
ImgImage::ImgImage(const char* path, int w, int h) {
    handle = gxGetImage(path);
    if (w > 0 && h > 0) {
        width = (float)w;
        height = (float)h;
    } else {
        width = (float)GetImageWidth(handle);
        height = (float)GetImageHeight(handle);
    }
}
// Releases the image handle acquired for an image-backed widget when its owner deletes the child.
ImgImage::~ImgImage(void) {
    ReleaseImage(handle);
}
// The number of pictures in the image.
int ImgImage::PictureCount(void) {
    int result = GetImagePictureCount(handle);
    if (result) result = GetImagePictureCount(handle);
    return result;
}
// Draw the requested picture at the given position, stretched to the stored size.
// Draw nothing for a missing image, an empty set or the blank picture number (-1).
// For other numbers use the signed remainder after division by the picture count.
// A negative remainder draws nothing.
void ImgImage::Draw(int x, int y, int unused, unsigned int p_frame) {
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
// The rectangle at (x, y) of width by height.
void ImgImage::Rect(int x, int y, int* left, int* top, int* right, int* bottom) {
    *left = x;
    *top = y;
    *right = *left + (int)width;
    *bottom = *top + (int)height;
}
// Whether the test point is inside the rectangle at (x, y).
int ImgImage::Hit(int x, int y, int testX, int testY) {
    int bottom, right, top, left;
    Rect(x, y, &left, &top, &right, &bottom);
    return testX >= left && testX < right && testY >= top && testY < bottom;
}
// Returns the underlying image's picture count. None of the controls that own an ImgImage calls this slot.
int ImgImage::Frames(void) {
    return GetImagePictureCount(handle);
}
// A list of strings drawn on a circle (radius from the layout); the layout names the font, and a missing font panics.
CircleList::CircleList(UIDesc* desc, void* list) : UIWidget(desc), list((StringList*)list) {
    font = gTextGetFont(desc->name);
    if (!font) GamePanic("Widget CircleList: Invalid font %s", desc->name);
    color = desc->param1;
    radius = (float)desc->param0;
    rate = (0.2094f);
}
// Unused: no shipped layout has a circle list (kind 35). Releases its font.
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
        spacing = (((2.0f * M_PI) * radius) - total) / (float)count;
        scale = (-(2.0f * M_PI)) / (total + (spacing * (float)count));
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
                TurnEuler(&dst->xf.rot, rotation);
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
// CreateWidgetFromDesc builds this bottom navigation bar, loading uifnt.gtx
// and caching up to 33 labels, group masks, availability flags and widths.
BottomBar::BottomBar(int x, int y, const StringList* list, int* selectedInput)
    : UIWidget(x, y, 0, 0, 0), selected(selectedInput) {
    count = list->used;
    font = gTextGetFont("uifnt.gtx");
    spacing = 18.0f;
    scale = 1.0f;
    for (int i = 0; i < 33; i++) {
        available[i] = false;
        if (i < count) {
            int flags = 0;
            const char* label = list->Get(i, &flags);
            if ((flags & 3) != 1) {
                available[i] = true;
            }
            groups[i] = (flags >> 2) & 63;
            widths[i] = scale * CalculateTextWidth(font, label, 1.0f);
            labels[i] = label;
        } else {
            labels[i] = 0;
            widths[i] = 0.0f;
            groups[i] = -1;
        }
    }
    pulse = 0.0f;
    unused410 = 0.0f;
    unused40C = 0.0f;
    startX = -240.0f;
    locked = false;
    RefreshNavSelection();
}
// Releases the bottom bar's font and clears the font pointer.
BottomBar::~BottomBar(void) {
    ReleaseGTextFont(font);
    font = 0;
}
// Unused: a bottom menu bar would draw the other labels first, saving the selected label's position.
// It would draw a translucent box there and shift the selected label two pixels right and down inside it.
// Each label would have a black shadow another two pixels to the right and below the lettering.
void BottomBar::Draw(void) {
    float y, x, selectedX, half, shadow;
    x = startX;
    y = (float)top;
    y = (240.0f) - y;
    selectedX = startX;
    shadow = (2.0f);
    half = (0.5f);
    int i;
    for (i = 0; i < count; i++) {
        if (i == *this->selected) {
            selectedX = x;
            float w = widths[i];
            x += spacing + w * half;
            if (i + 1 < count) {
                float w = widths[i + 1];
                x += w * half;
            }
        } else {
            DrawColoredText(labels[i], font, shadow + x, y - shadow, 0xff000000u, 12, scale, (0.0f), (1.0f));
            u32 color = GetSelectionColor(i);
            DrawColoredText(labels[i], font, x, y, color, 12, scale, (0.0f), (1.0f));
            float w = widths[i];
            x += spacing + w * half;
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
    float left = selectedX - widths[selected] / 2.0f - spacing / 2.0f;
    left = 4.0f + left;
    int textHeight = GetGTextFontHeight(font);
    float height = (2.0f) + scale * (float)textHeight;
    float width = spacing + widths[selected];
    DrawColoredQuad(0x96646464u, left, y - (2.0f), left + width, (y - height) - 4.0f, (0.0f));
    DrawColoredQuad(0x96282828u, left, y - (2.0f), (2.0f) + left, (y - height) - 4.0f, (0.0f));
    DrawColoredQuad(0x96282828u, left, y - (2.0f), left + width, y - 4.0f, (0.0f));
    DrawColoredQuad(0x96aaaaaau, left, (y - height) - (2.0f), left + width, (y - height) - 4.0f, (0.0f));
    DrawColoredQuad(0x96aaaaaau, (left + width) - (2.0f), y - (2.0f), left + width, (y - height) - 4.0f, (0.0f));
    DrawColoredText(labels[selected], font, 4.0f + selectedX, y - 4.0f, 0xff000000u, 12, scale, (0.0f), (1.0f));
    u32 color = GetSelectionColor(selected);
    DrawColoredText(labels[selected], font, (2.0f) + selectedX, y - (2.0f), color, 12, scale, (0.0f), (1.0f));
}
// Moves the selection to the next available item to the right, or if there is none, to the first available one from
// the left.
void BottomBar::SelectNext(void) {
    int current = *selected;
    int i = current + 1;
    int itemCount = count;
    for (int step = 1; i < itemCount; i++, step++) {
        if (available[*selected + step]) {
            *selected += step;
            return RefreshNavSelection();
        }
    }
    for (int step = current; step > 0; step--) {
        if (available[*selected - step]) {
            *selected -= step;
            return RefreshNavSelection();
        }
    }
}
// Moves the selection to the next available item to the left, or if there is none, to the last available one from the
// right.
void BottomBar::SelectPrev(void) {
    int current = *selected;
    for (int step = 1; current - step >= 0; step++) {
        if (available[*selected - step]) {
            *selected -= step;
            RefreshNavSelection();
            return;
        }
    }
    for (int step = count - current - 1; step > 0; step--) {
        if (available[*selected + step]) {
            *selected += step;
            RefreshNavSelection();
            return;
        }
    }
}
// The colour of item index: translucent gray 0xE6969696 when locked, else gray 0xFF9F9F9F, white if available, or
// 0xFFFFD03F when it is the selected one at pulse 1.
u32 BottomBar::GetSelectionColor(int index) {
    if (locked) return 0xe6969696u;
    u32 color = 0xff9f9f9fu;
    if (available[index]) color = 0xffffffffu;
    if (index == *selected && (1.0f) == pulse) color = 0xffffd03fu;
    return color;
}
// Runs the widget update and sets pulse to 1, enabling the selected entry's gold color.
void BottomBar::Update(void) {
    UIWidget::Update();
    pulse = (1.0f);
}
// Unused: no shipped layout has a bottom bar or bar tab (kinds 36, 37). Does nothing; 5 BottomBar calls.
void BottomBar::RefreshNavSelection(void) {}
// Unless locked: Left selects the previous available item and Right the next.
int BottomBar::HandleKey(int key) {
    if (locked) return 0;
    switch (key) {
        case kKeyLeft:
            SelectPrev();
            return 1;
        case kKeyRight:
            SelectNext();
            return 1;
    }
    return 0;
}
// Would mute all tab labels. No US layout has a BarTab and the window open flag stays set after opening.
void BottomBar::Lock(void) {
    locked = 1;
}
// Restores availability and selection colors on opening or drawing an open tab bar. Shipped layouts omit it.
void BottomBar::Unlock(void) {
    locked = 0;
}
// Returns the original list size for the unused tab bar's group visibility loop.
int BottomBar::Count(void) {
    return count;
}
// Looks up the group to show for the selected tab or hide for another tab. This tab control is unused.
int BottomBar::GetGroup(int index) {
    return groups[index];
}
// No US layout builds a bar tab. Would watch the optional selection and the window-open flag.
BarTab::BarTab(int x, int y, void* model, int* watched)
    : BottomBar(x, y, (const StringList*)model, watched), watched(watched) {
    if (watched) AddNotify(0, watched, 4);
    AddNotify(1, GetUiWindowOpenedFlag(), 1);
}
// Shows or hides the window groups at once (PropertyChanged(2, 0)), unlocks the selection and resets the menu cursor.
void BarTab::Open(void) {
    PropertyChanged(2, 0);
    Unlock();
    window->ResetMenuCursor();
}
// Show the window group of the selected tab and hide the others; mode 2 does it at once, otherwise over 0.3 s.
void BarTab::PropertyChanged(int mode, void*) {
    Window* window;
    for (int i = 0; i < Count(); i++) {
        if (i == *watched) {
            float duration = mode == 2 ? (0.0f) : (0.3f);
            window = this->window;
            int item = GetGroup(i);
            window->ShowGroup(item, duration);
        } else {
            float duration = mode == 2 ? (0.0f) : (0.3f);
            window = this->window;
            int item = GetGroup(i);
            window->HideGroup(item, duration);
        }
    }
    WidgetMarkDirty(this);
}
// Once the window has opened, Right selects the next item and Left the previous; other keys go to the widget.
int BarTab::HandleKey(int key) {
    if (*GetUiWindowOpenedFlag()) {
        switch (key) {
            case kKeyRight:
                SelectNext();
                return 1;
            case kKeyLeft:
                SelectPrev();
                return 1;
        }
    }
    return UIWidget::HandleKey(key);
}
// Unlocks the selection once the window has opened, else locks it, then draws the bar.
void BarTab::Draw(void) {
    if (*GetUiWindowOpenedFlag())
        Unlock();
    else
        Lock();
    BottomBar::Draw();
}
// Unused: no shipped layout has a bar tab (kind 37). Returns 1.
int BarTab::CanFocus(void) {return 1;}
// Loads the image named in the description (if any) and takes its screen position; width and height are both the
// description's dx, and param0 is the index to match against the list (the context).
MenuImage::MenuImage(UIDesc* desc, void* context) : UIWidget(desc) {
    CalculateScreenPosition(&x, &y, desc->x, desc->y);
    choice = desc->param0;
    const char* name = desc->name;
    if (name)
        image = gxGetImage(name);
    else
        image = 0;
    width = (float)desc->dx;
    height = (float)desc->dx;
    fade = (1.0f);
    asset = CreateIdentityUIContext();
    list = (CycleList*)context;
}
// Releases the image and deletes its context.
MenuImage::~MenuImage(void) {
    if (image) ReleaseImage(image);
    image = 0;
    DeleteUIContext(asset);
}
// Draws the image, when there is one, at opacity 1 - fade when that is above 0.
void MenuImage::Draw(void) {
    asset->alpha = (1.0f) - fade;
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
// Sets fade to 0 when this image's index is the list's current one, else to 1.
void MenuImage::Update(void) {
    if (choice == list->cur)
        fade = (0.0f);
    else
        fade = (1.0f);
    UIWidget::Update();
}
// A menu movie. A layout can ask it to close the window when playback finishes, but that never happens.
// On a 4:3 screen a movie box over 600 wide and 460 tall is stretched 4/3 sideways about the screen centre.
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
    bool flag = desc->param2 != 0;
    movie = 0;
    notify = flag;
}
// Passes a held movie to FreeMovieInfo even after a failed Bink open. A nonempty movie stack prevents deletion.
MovieWidget::~MovieWidget(void) {
    if (movie) FreeMovieInfo(movie);
}
// Update the control and its fades, then the movie. With a name but no movie,
// use the menu's most recently stacked movie if available or open the named one.
// While the menu has movies stacked, keep the current movie even if its name differs.
// Otherwise replace the movie when the name changes. Ignore case and compare up to
// 63 bytes after removing the last extension. Even a failed load creates a movie
// record, and playback never signals completion, so neither event closes the window.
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
// Updates the background fade and calls UpdateMovie if a movie exists. Frame advance depends on timing and Home.
void MovieWidget::UpdateBackground(void) {
    UIWidget::UpdateBackground();
    if (movie) UpdateMovie(movie);
}
// Passes the widget rectangle to the renderer without advancing playback. A wrapper with no stream draws nothing.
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
// Releases the dynamically loaded image if present and clears its pointer.
DynamicLoadBackground::~DynamicLoadBackground(void) {
    if (image) ReleaseImage(image);
    image = 0;
}
// Draws frame zero of the loaded background at its layout size. Shipped layouts omit this background widget.
void DynamicLoadBackground::Draw(void) {
    if (image) DrawImageWithParams(image, 0, x, y, (0.0f), width, height);
}
// A button that fades; the top bit of the layout's param0 picks the mode. It takes a callback and a frame pointer.
FadeButton::FadeButton(void* context, UIDesc* desc, int (*callback)(void*), int* frame) : UIWidget(desc) {
    CalculateScreenPosition(&this->x, &this->y, desc->x, desc->y);
    this->width = (float)desc->dx;
    this->height = (float)desc->dy;
    this->active = 0;
    this->fadingOut = 0;
    this->mode = desc->param0 >> 31;
    float alpha;
    if (this->mode == 0)
        alpha = (0.0f);
    else
        alpha = (0.1f);
    this->fadeFromAlpha = alpha;
    this->alpha = alpha;
    this->token = MakeWidgetToken(left, top);
    this->focus = 0;
    this->callback = callback;
    this->context = context;
    this->speed = InlineWidgetAbsolute(desc->param0);
    this->asset = CreateIdentityUIContext();
    this->scope = CreateIdentityUIContext();
    this->fadeStart = (0.0f);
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
    focus = window->AddMenuEntry(token, this);
    AddNotify(0, focus, 4);
    PropertyChanged(0, 0);
}
// Unused: no shipped layout has a fade button (kind 42). While the button is active its opacity would rise
// and pulse. After that the value falls, but drawing uses it only while active, so the fall would not show.
// In mode 1 the value never goes below 0.1.
void FadeButton::Update(void) {
    if (GetElapsedSeconds() < fadeStart) fadeStart = GetElapsedSeconds();
    switch (mode) {
        case 0:
            if (active) {
                float wave = (0.5f) + (0.5f) * (float)sin((float)(speed + 1) * (GetElapsedSeconds() - fadeStart));
                alpha = MinF((float)(speed + 1) * (GetElapsedSeconds() - fadeStart), wave);
            } else if (fadingOut) {
                if (alpha < (0.005f)) {
                    fadingOut = 0;
                    alpha = (0.0f);
                } else
                    alpha = MaxF(fadeFromAlpha - (float)(speed + 1) * (GetElapsedSeconds() - fadeStart), (0.0f));
            }
            break;
        case 1:
            if (active) {
                float wave = 0.45f + ((0.1f) + 0.45f * (float)sin((float)-speed * (GetElapsedSeconds() - fadeStart)));
                alpha = MinF((0.1f) + (float)speed * (GetElapsedSeconds() - fadeStart), wave);
            } else if (fadingOut) {
                if (alpha < 0.1f + 0.005f) {
                    fadingOut = 0;
                    alpha = (0.1f);
                } else
                    alpha = MaxF(fadeFromAlpha - (float)speed * (GetElapsedSeconds() - fadeStart), (0.1f));
            }
            break;
    }
    UIWidget::Update();
}
// Becomes active when it gets the focus; when it loses it, it goes inactive and fades out. Notes the time and the
// current alpha.
void FadeButton::PropertyChanged(int, void*) {
    if (!active && token == *focus) {
        fadingOut = 0;
        active = 1;
    } else if (active && token != *focus) {
        active = 0;
        fadingOut = 1;
    }
    fadeStart = GetElapsedSeconds();
    fadeFromAlpha = alpha;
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
            window->MenuCursorPrev();
            return 1;
        case kKeyDown:
            window->MenuCursorNext();
            return 1;
    }
    return 0;
}
// Enter, Up and Down, unless another entry has the focus.
int FadeButton::WantsKey(int key) {
    if (focus && token != *focus) return 0;
    return key == kKeyEnter || key == kKeyUp || key == kKeyDown;
}
// A block of text from the layout. Its param1 setting 0 draws every line. Any other setting stops at the bottom
// of the box. Setting 1 would also draw a random "Continued on B3"-style note there, but no layout uses 1.
TextBox::TextBox(const char* body, UIDesc* desc) : UIWidget(desc) {
    strcpy(overflowText, "");
    drawAllLines = 0;
    switch (desc->param1) {
        case 0:
            drawAllLines = 1;
            strcpy(overflowText, "");
            break;
        case 1: {
            int second = RandomIntInRange(1, 1, 8);
            int first = RandomIntInRange(1, 0x42, 0x45);
            sprintf(overflowText, "Continued on %c%d", first, second);
            break;
        }
    }
    if (body)
        this->body = body;
    else
        this->body = GetLocalizedString(desc->style);
    font = gTextGetFont(desc->name);
    color = desc->offColor;
    flags = desc->flags;
    scale = desc->scale / (float)GetGTextFontHeight(font);
    owned = 0;
    asset = 0;
    float x, y, z;
    memcpy(&x, &desc->param2, 4);
    memcpy(&y, &desc->param3, 4);
    memcpy(&z, &desc->param4, 4);
    if (!(FAbs(x) <= FLT_EPSILON && FAbs(y) <= FLT_EPSILON && FAbs(z) <= FLT_EPSILON))
        InitRotation(x, y, z);
}
// Deletes its UI context (asset) when it owns it, releases the font, drops the text pointer and clears the text.
TextBox::~TextBox(void) {
    if (owned) DeleteUIContext(asset);
    ReleaseGTextFont(font);
    font = 0;
    body = 0;
    strcpy(overflowText, "");
}
// Gives the text box its own UI context (asset) turned by the three angles (in degrees).
void TextBox::InitRotation(float x, float y, float z) {
    owned = 1;
    asset = CreateIdentityUIContext();
    ValVec3 rotation;
    rotation.x = DegToRad(x);
    rotation.y = DegToRad(y);
    rotation.z = DegToRad(z);
    TurnEuler(&asset->xf.rot, rotation);
}

// The text box's top edge, kept in a one-float struct.
struct ResourceOrigin{float y;};
// Draw one line at a time. Stop copying at a newline, the end of the text or the
// first character that reaches or crosses the box width. Break at a space when
// possible. Otherwise split the word after that character, even if the character
// extends past the edge. Replace carets with spaces after choosing the break.
// For vertical centering, count lines first. For horizontal centering, use the box
// midpoint. Ten of the fifteen boxes allow all lines. The other five stop when
// a line starts below the box.
// Unused: a box could justify text or show a smaller notice at the first omitted line.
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
    const char* text = body;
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
                const char* next = NextTextGlyph(text);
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
    text = body;
    // Word-wrap each line into output, replace '^' with spaces, and draw aligned or justified text.
    while (*text) {
        const char* begin = text;
        memset(output, 0, sizeof(output));
        int size = 0;
        while (scale * CalculateTextWidth(font, output, (1.0f)) < width && *text && *text != '\n') {
            const char* next = NextTextGlyph(text);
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
        if (!drawAllLines && y < ((float)screenHeight / 2.0f) - (height + (float)this->top)) {
            DrawColoredText(this->overflowText, font, x + width, y, color, 10, scale - (0.1f), (0.0f), (1.0f));
            break;
        }
        int flags = this->flags;
        if (flags & 4) x += (width / 2.0f);
        if (flags & 2)
            DrawTextJustified(output, font, color, 9, x, y, scale, width, (0.0f), (1.0f));
        else
            DrawColoredText(output, font, x, y, color, flags, scale, (0.0f), (1.0f));
    }
    if (owned) PopUIContext();
}
// A rolling list of buttons: the count (1 to 3) comes from the layout, and lines are the font height plus 5 apart.
ButtonList::ButtonList(CycleList* list, UIDesc* desc) : UIWidget(desc), list(list) {
    font = gTextGetFont("uifnt.gtx");
    count = MinI(MaxI(desc->param0, 1), 3);
    x = (float)gLayoutWidth / (-2.0f);
    x += (float)left;
    y = (float)gLayoutHeight / 2.0f - (float)top;
    lineHeight = (5.0f) + (float)GetGTextFontHeight(font);
    period = lineHeight * (float)this->list->rows;
    upper = y + (0.5f) * period;
    lower = y - (0.5f) * period;
    int row = 0;
    rows = new ("button_info") RollingRow[this->list->rows];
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
    if (rows) delete[] rows;
    rows = 0;
    if (font) ReleaseGTextFont(font);
    font = 0;
    list = 0;
}
// Adds the button list to the window menu and watches the focus value under notification key 1.
void ButtonList::OnAddedToWindow(void) {
    focus = window->AddMenuEntry(token, this);
    AddNotify(1, focus, 4);
}
// Unused: no shipped layout has a button list (kind 44). Runs UIWidget::Update.
void ButtonList::Update(void) {UIWidget::Update();}
// Moves the rows of a rolling button list toward their target positions over 0.2 s. Direction 1 rolls rows toward
// lower positions and 2 toward higher ones; a row that leaves the lower or upper bound wraps around by one period.
void ButtonList::UpdateRows(void) {
    if (direction) {
        float now = GetElapsedSeconds();
        if (stamp > now) stamp = now - 0.2f;
        float age = now - stamp;
        if (age > 0.2f) {
            for (int i = 0; i < list->rows; i++) {
                float target = rows[i].target;
                rows[i].current = target;
                rows[i].previous = target;
            }
            direction = 0;
        } else {
            for (int i = 0; i < list->rows; i++) {
                switch (direction) {
                    case 0:
                        break;
                    case 2:
                        if (rows[i].target > rows[i].previous)
                            rows[i].current =
                                InlineWidgetInterpolate(rows[i].previous, rows[i].target, age, 0.2f);
                        else if (rows[i].target < rows[i].previous) {
                            if (rows[i].current > rows[i].target)
                                rows[i].current = InlineWidgetInterpolate(
                                    rows[i].previous, upper + (rows[i].target - lower), age,
                                    0.2f);
                            else if (rows[i].current < rows[i].target)
                                rows[i].current =
                                    InlineWidgetInterpolate(lower - (upper - rows[i].previous),
                                                            rows[i].target, age, 0.2f);
                        }
                        break;
                    case 1:
                        if (rows[i].target < rows[i].previous)
                            rows[i].current =
                                InlineWidgetInterpolate(rows[i].previous, rows[i].target, age, 0.2f);
                        else if (rows[i].target > rows[i].previous) {
                            if (rows[i].current < rows[i].target)
                                rows[i].current = InlineWidgetInterpolate(
                                    rows[i].previous, lower - (upper - rows[i].target), age,
                                    0.2f);
                            else if (rows[i].current > rows[i].target)
                                rows[i].current =
                                    InlineWidgetInterpolate(upper + (rows[i].previous - lower),
                                                            rows[i].target, age, 0.2f);
                        }
                        break;
                }
                if (rows[i].current > upper)
                    rows[i].current -= period;
                else if (rows[i].current < lower)
                    rows[i].current += period;
            }
        }
    }
}
// Unused: a rolling button list would draw each row and its shadow within three line heights plus half
// a pixel of center. Nine sample positions set the brightness and opacity between rows. With the cursor
// elsewhere, a row at center would be opaque gray, fading to transparent one line away. During a scroll,
// two rows could still be visible on opposite sides of center.
void ButtonList::Draw(void) {
    int unfocused;
    int *focus_token;
    int focused;
    int row;
    float *alpha_tab;
    RollingRow *row_tab;
    unsigned int gray_from;
    unsigned int gray_to;
    int band;
    unsigned char *gray_tab;
    int gray;
    int shadow_gray;

    float alpha_from;


    float alpha_to;

    float t_min;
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


    UpdateRows();
    // Move elapsed toward 1 while disabled and toward 0 while enabled (only this Draw reads it), then build the 9
    // vertical alpha/gray interpolation bands.
    if ((int) this->enabled == 0) {
        if ((FAbs(this->elapsed) <= FLT_EPSILON) || (GetElapsedSeconds() < this->nextStamp)) {
            this->nextStamp = GetElapsedSeconds();
        }
        rising_raw = this->elapsed + ((4.0f) * (GetElapsedSeconds() - this->nextStamp));
        this->elapsed = MaxF(MinF(1.0f, rising_raw), 0.001f);
        this->nextStamp = GetElapsedSeconds();
    } else {
        if ((FAbs(this->elapsed - (1.0f)) <= FLT_EPSILON) || (GetElapsedSeconds() < this->nextStamp)) {
            this->nextStamp = GetElapsedSeconds();
        }
        falling_raw = this->elapsed - ((4.0f) * (GetElapsedSeconds() - this->nextStamp));
        this->elapsed = MaxF(MinF(0.999f, falling_raw), 0.0f);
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


    // Scale the outer band weights with the item count and keep the center weight at one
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
    t_min = (0.0f);

    // Draw each visible row with band-interpolated alpha, drop shadow, and foreground text.
    for (row = 0; row < this->list->rows; row++) {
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
            alpha_to = alpha_from;
            gray_from = 0;
            gray_to = 0;
            // The last test can read positions[9] past the nine entries. If no band matches, the reads
            // after the loop use positions[9] and positions[10].
            for (band = 0; band < 9; band++) {
                if ((row_y <= positions[band]) && (row_y > positions[band + 1])) {
                    alpha_from = alpha_tab[band];
                    gray_from = gray_tab[band];
                    alpha_to = alpha_tab[band + 1];
                    gray_to = gray_tab[band + 1];
                    break;
                }
            }
            band_low = positions[band];
            float band_high = positions[band + 1];
            t = BandFraction(row_tab[row].current, band_low, band_high);
            alpha = alpha_from + (t * (alpha_to - alpha_from));
            if (t_max < t) t = t_max;
            t = MaxF(t, t_min);

            gray = (int) ((float) gray_from + (t * ((float) gray_to - (float) gray_from)));
            shadow_gray = 0xFF - (unsigned char) gray;
            unsigned int shadowColorWord =
                ARGB((int)(alpha_scale * alpha), shadow_gray, shadow_gray, shadow_gray);
            DrawTextScaled1(this->list->NameAt(row), this->font, shadowColorWord, 0xC, shadow_offset + this->x,
                            row_tab[row].current - shadow_offset, (0.0f));
            unsigned int foregroundColorWord =
                ARGB((int)(alpha_scale * alpha), gray, gray, gray);
            DrawTextScaled1(this->list->NameAt(row), this->font, foregroundColorWord, 0xC, this->x,
                            this->rows[row].current, (0.0f));
        }
    }
}
// Unused: a rolling list would ignore keys when the window cursor points elsewhere.
// Down and Up would roll to the next and previous items, wrapping at the ends.
// In a vertical list, Right and Left would ask the window to move its cursor.
// The list starts with this sideways navigation off. Confirm would be handled even
// if the item's action rejected the choice. Give the window the item's value only
// when there is no action or the action accepts the choice.
int ButtonList::HandleKey(int key) {
    if (focus && token != *focus) return 0;
    switch (key) {
        case kKeyRight:
            if (list->vertical) {
                window->MenuCursorNext();
                return 1;
            }
            break;
        case kKeyLeft:
            if (list->vertical) {
                window->MenuCursorPrev();
                return 1;
            }
            break;
        case kKeyDown:
            list->Next();
            ScrollRows(-1);
            direction = 2;
            stamp = GetElapsedSeconds();
            return 1;
        case kKeyUp:
            list->Prev();
            ScrollRows(1);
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
// Unused query. Accepts Enter, Up and Down if focus is absent or matches the token. Dispatch calls HandleKey.
int ButtonList::WantsKey(int key) {
    if (focus && token != *focus) return 0;
    return key == kKeyEnter || key == kKeyUp || key == kKeyDown;
}
// Moves every row's target by delta lines, wrapping it by the period when it leaves the lower to upper range, and
// keeps the old position for the roll.
void ButtonList::ScrollRows(int delta) {
    for (int i = 0; i < list->rows; i++) {
        rows[i].previous = rows[i].current;
        rows[i].target -= lineHeight * (float)delta;
        if (rows[i].target > upper) rows[i].target -= period;
        if (rows[i].target < lower) rows[i].target += period;
    }
}
// Builds the button, derives its menu token from x and y and leaves focus null until window registration.
MenuBtn::MenuBtn(void* context, int x, int y, int dx, int dy, UIImage* child, int (*callback)(void*))
    : IButton(context, x, y, dx, dy, child, callback, 1, 0) {
    token = MakeWidgetToken(x, y);
    focus = 0;
}

// A button that is a menu entry: pressing selects it; releasing over it runs the callback and sets the window result.
void MenuBtn::OnAddedToWindow(void) {
    focus = window->AddMenuEntry(token, this);
    AddNotify(1, focus, 4);
}
// Would select the pressed button by its menu token. This build never queues the pointer press.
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
            window->MenuCursorPrev();
            UpdateUIPulse(0);
            return 1;
        case kKeyDown:
            window->MenuCursorNext();
            UpdateUIPulse(0);
            return 1;
    }
    return 0;
}
// Unused query. Accepts Enter, Up and Down with absent or matching focus. HandleKey requires matching focus.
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
    speed = desc->param0;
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
    rotation.Set(0.0f, 0.0f, time / 30.0f * speed);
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
    mode = desc->param0;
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
    memcpy(&x, &desc->param2, 4);
    memcpy(&y, &desc->param3, 4);
    memcpy(&z, &desc->param4, 4);
    if (!(FAbs(x) <= FLT_EPSILON && FAbs(y) <= FLT_EPSILON && FAbs(z) <= FLT_EPSILON))
        SetRotation(x, y, z);
 }
 // No US control button owns a rotation matrix. Forgets any remaining image and clears its pointer.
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
void ControlButton::SetRotation(float xDeg, float yDeg, float zDeg) {
    owned = 1;
    matrix = CreateIdentityUIContext();
    ValVec3 rotation;
    rotation.x = DegToRad(xDeg);
    rotation.y = DegToRad(yDeg);
    rotation.z = DegToRad(zDeg);
    TurnEuler(&matrix->xf.rot, rotation);
}
// Loads the named texture (a missing one is reported); the layout's param0 / 10 is the seconds one fade between the
// layers takes.
ColorBackground::ColorBackground(UIDesc* desc) : UIWidget(desc) {
    CalculateScreenPosition(&x, &y, left, top);
    height = (float)(bottom - top);
    width = (float)Width();
    const char* name = desc->name;
    texture = -1;
    if (name) texture = LoadTextureByName(name, 0);
    if (!(texture != -2 && texture != -1)) DebugPrint("Widget: ColorBackground can't find texture");
    rate = (float)desc->param0 / (10.0f);
    stamp = GetElapsedSeconds();
    asset = CreateIdentityUIContext();
    increasing = 1;
    blend = (0.0f);
    angle = (0.0f);
    if (desc->param5)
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
// Unused: with a valid texture this backdrop would turn four copies together. Before rotation,
// the copies are one layout width apart across and one layout height plus 30 pixels apart vertically.
// A positive fade setting gives the time in tenths of a second for each trip between 30% and 100% opacity.
// Reversing the turn would also slow it from one radian per 25 seconds to one per 30 seconds.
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
// Draws a translucent white quad followed by a translucent black quad over the same tab rectangle.
void DrawTabBoxBackground(float x, float y, float width, float height) {
    DrawColoredQuad(0x40ffffffu, x, y, x + width, y - height, (0.0f));
    DrawColoredQuad(0x99000000u, x, y, x + width, y - height, (0.0f));
}
// Unused: with panel art, the frame would alternate pictures 8 and 9 across the
// top, 10 and 11 across the bottom and 4 and 5 down the left. The right edge
// starts with 4 and 5, then repeats 6 and 7. Overlap adjacent tiles by one pixel,
// fit the last tile to the gap and finish with corner pictures 0 through 3.
void DrawTabFrame(gArtSet* image, float x, float y, float width, float height) {
    if (image) {
        // Overlap neighboring edge tiles by one unit and fit the last piece to the remaining width.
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
// Draws the tab box background, then its art frame over the same rectangle.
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
// Forgets the tab box art set if present and clears the image pointer.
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
    fixedOrigin = desc->param5 == 1;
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
// Returns the explicit tab title when non-null, otherwise the selected list entry's name.
static inline const char* NameTabsTitleShared(const TopTabDisplay* tabs, int selected) {
    if (tabs->title) return tabs->title;
    return tabs->list->Name(selected);
}
// Unused: drawing tabs would require a font, tab artwork and panel artwork.
// With several tabs, draw the labels first, white for the selected tab and gray
// for the rest. Even with one tab, draw the panel background, title bar and frame.
// A single tab would have no separate tab label or end caps on the title bar.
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
            DrawColoredText(text, font, textX, textY, color, 0x14, (1.0f), (0.0f), (1.0f));  // center on both axes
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
// Draws the loaded SWF animation through its own renderer. Shipped layouts contain no SWF movie widget.
void UISW2Movie::Draw(void) {
    animation->Draw();
}
// Advances the unused SWF widget's animation on foreground updates, skipping the base widget update.
void UISW2Movie::Update(void) {
    animation->Update();
}
// Keep the menu's map collection and follow the menu's course selection. At each
// draw, look up the map for the current course number, using zero if no number
// was supplied. Without a map collection, draw a shaded rectangle.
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
// Resets the model view on window open. Trophy views restore their model and rotation while car views do nothing.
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
    UpdateViewportDimensions(GetUIFrameTime());
}
// Updates the background model's viewport and animation without checking for a new model name.
void ModelWidget::UpdateBackground(void) {
    UpdateViewportDimensions(GetUIFrameTime());
}
// Calls the visible view before drawing. Car screens update environment maps and the trophy hook does nothing.
void ModelWidget::PreDraw(void) {
    target->PreDraw();
}
// Sets the widget's viewport, calls ClearRenderScreen(2) and draws the target.
void ModelWidget::Draw(void) {
    Viewport saved(viewX, viewY, viewWidth, viewHeight);
    ClearRenderScreen(2);
    target->Draw();
}
// Fit the 3D preview to the screen. Scale its top left corner from the 640 by 480
// layout, discard fractional pixels and keep the corner on screen with at least
// two pixels to the right and below. Round the scaled width and height and limit
// each to the remaining space. Update the preview with this rectangle and the menu
// frame time, capped at a quarter second and set to zero while the HOME Menu is open.
void ModelWidget::UpdateViewportDimensions(float dt) {
    int x = (int)MapScopeNew((float)gScreenWidth, (float)left, 640.0f);
    viewX = MinI(x, gScreenWidth - 2);
    int y = (int)MapScopeNew((float)gScreenHeight, (float)top, 480.0f);
    viewY = MinI(y, gScreenHeight - 2);
    int width = Round((float)gScreenWidth * (float)Width() / 640.0f);
    viewWidth = MinI(width, gScreenWidth - viewX);
    int height = Round((float)gScreenHeight * (float)(bottom - top) / 480.0f);
    viewHeight = MinI(height, gScreenHeight - viewY);
    target->Update(viewX, viewY, viewWidth, viewHeight, dt);
}
// Asks the view to handle input without passing the key. All current views report it unhandled.
int ModelWidget::HandleKey(int) {
    return target->HandleKey();
}
// Closes the model view without deleting it. Trophy views clear their names and reset rotation.
void ModelWidget::Close(void) {
    target->Close();
}
// Makes the canvas current, narrows its clip bounds to the left half (x to x + width / 2), then the right half, of the
// image-tall strip from (x, y), restoring the saved bounds after each; draws nothing itself.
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
// Unused: the vertical scroll bar would select this canvas for drawing and limit
// drawing to each half of the bar in turn. Use the image height as the width of
// the upper region and the image width for the lower region. Restore the original
// drawing area after each half without drawing the image.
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
// Forms a menu token from the widget position by adding X to 1000 times Y.
int MakeWidgetToken(int x, int y) {
    return x + 1000 * y;
}


// Unused pointer press. Sets active and marks the button dirty if shown. No cursor events arrive.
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
// Requests a button refresh, then sets the hover flag.
inline void IButton::Hover(void) {
    Refresh();
    hovered = 1;
}
// Requests a button refresh, then clears the hover flag.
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


// Uses the watched integer as the image frame, defaulting to frame zero without a pointer.
inline int gText::Frame(void) {
    if (watched) return *watched;
    return 0;
}


// Marks the button dirty only if shown. No US layout has a radio button and drawing ignores the flag.
inline void RadioButton::Open(void) {
    PropertyChanged(0, 0);
}
// Requests a refresh before setting the radio button's hover flag.
inline void RadioButton::Hover(void) {
    Refresh();
    hovered = 1;
}
// Requests a refresh before clearing the radio button's hover flag.
inline void RadioButton::Unhover(void) {
    Refresh();
    hovered = 0;
}
// Stores this radio button's value when a selection is bound. The shipped UI never presses a radio button.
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
// Asks the child image to draw at the image origin using the button's kind, dimensions and current frame.
inline void UIImageButton::Draw(void) {
    child->Draw(posX, posY, kind, Width(), Height(), Frame());
}
// Takes the focus and presses itself at its top left corner.
inline void TabButton::Focus(void) {
    focused = 1;
    WidgetMarkDirty(this);
    PressPrimary(left, top);
}
// Writes the bound tab selection on focus or press. Neither tab button type occurs in the shipped layouts.
inline void TabButton::PressPrimary(int, int) {
    if (watched) *watched = value;
}
// Unused: no shipped layout has a tab button (kinds 16, 27). Returns 1.
inline int TabButton::CanFocus(void) {return 1;}
// Tests the pointer against the child image at its own origin, letting the image define the hit area.
inline int UIImageButton::HitTest(int x, int y) {
    return child->Hit(posX, posY, x, y);
}
// Moves the widget and the image's position by the same amount.
inline void UIImageButton::MoveBy(int dx, int dy) {
    UIWidget::MoveBy(dx, dy);
    posX += dx;
    posY += dy;
}


// Unused: no RichCaption is created. Deletes its font renderer.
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
        SetSize(width, height);
        WidgetMarkDirty(this);
    }
}


// Marks the button pressed and restarts the repeat timer.
inline void UIArrowButton::PressPrimary(int, int) {
    active = 1;
    elapsed = (0.0f);
    if (shown) dirty = 1;
}
// Unused pointer release. Clears active and marks the arrow dirty if shown.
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
// Clears the arrow's hover flag and marks the button dirty only if shown.
inline void UIArrowButton::Unhover(void) {
    hovered = 0;
    if (shown) dirty = 1;
}
// Checks image bounds in arrow-local coordinates without testing opacity. The shipped layouts omit these arrows.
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
// Unused dropdown. Subtracts height plus three from Y a second time on press and once on ordinary movement.
inline void DropdownList::PointerMove(int x, int y) {
    ListBox::PointerMove(x, y - (bottom - top) - 3);
}
// Would advance one row up to the last page. US layouts have no list box and no scroll events are queued.
inline void ListBox::ScrollDown(int, int) {
    SetListViewport(view, view->start + 1);
}
// Would move back one row down to zero. US layouts have no list box and no scroll events are queued.
inline void ListBox::ScrollUp(int, int) {
    SetListViewport(view, view->start - 1);
}
// Unused pointer release. Clears the list box's active flag and scroll direction.
inline void ListBox::ReleasePrimary(int, int) {
    active = 0;
    direction = 0;
}
// Unused: no shipped layout has a list box (kind 23). Returns 1.
inline int ListBox::CanFocus(void) {return 1;}
// Unused: no shipped layout has a text input (kind 11). Returns 1.
inline int Input::CanFocus(void) {return 1;}
// Marks the input dirty if shown, then sets its hover flag.
inline void Input::Hover(void) {
    WidgetMarkDirty(this);
    hovered = 1;
}
// Marks the input dirty if shown, then clears its hover flag.
inline void Input::Unhover(void) {
    WidgetMarkDirty(this);
    hovered = 0;
}
// Unused: no shipped layout has a text input (kind 11). Returns the cursor image, first.
inline gArtSet* Input::CursorImage(void) {return first;}
// Sets the hover flag before marking the control dirty if shown.
inline void CDetect::Hover(void) {
    hovered = 1;
    WidgetMarkDirty(this);
}
// Clears the hover flag before marking the control dirty if shown.
inline void CDetect::Unhover(void) {
    hovered = 0;
    WidgetMarkDirty(this);
}
// Unused: no shipped layout has a control binding (kind 12). Returns the buffer.
inline const char* CDetect::Text(void) {return buffer;}
// 2 when hovered, else 0.
inline int CDetect::Frame(void) {
    int result = 0;
    if (hovered) result = 2;
    return result;
}

// Unit-owned globals (only declared extern above).
KeyDetect gKeyDetect;
unsigned char gControlButtonHackWarned;
