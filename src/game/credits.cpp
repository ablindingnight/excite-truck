// The end credits play over credits.bik. Fire and smoke follow the text as it appears.
// 1. Excite Race starts the credits when you first pass every Super Excite cup, and again when
//    you first earn S in every Mirror event. Passing all Super Excite cups also opens a way
//    to watch again from Options with the A button.
// 2. Remember the current song and request the credits music. If credits.val loads, show its
//    21 pages in order until the player quits or the show ends.
//    Each page runs as a menu. After a half-second delay, the labels start on their own timers.
//    Each reveals 30 bytes a second. While a label is appearing it keeps resetting the page's
//    hold timer. Normally the page closes 1.5 seconds after its text stops appearing.
// 3. The last page keeps resetting the timer even after the text finishes. It waits for a key.
//    In the Super Excite showing, keys can end the credits only after five seconds on that page.
//    In the Mirror and Options showings, a button press can end the whole show from the first page.
// 4. Fade out of the credits and remove the movie. Excite Race also fades back in. Finally request
//    the previous song again, even if the credits table failed to load.
// Talks to: evpath, uioptions, widgetwin, uianime, uistyle, gart, uidraw, musicplr and random.
#include "game/strcopy.h"
#include "game/uistyle.h"
#include "game/musicplr.h"
#include "game/mem.h"
#include <string.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/uidraw.h"
#include "game/credits.h"
#include "game/uiapi.h"
#include "game/random.h"
#include "game/window.h"
#include "game/widgetwin.h"
#include "game/uianime.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/gart.h"
#include "game/menustate.h"
#include "game/mathutil.h"
#include <math.h>
#include "game/movieinfo.h"
#include "game/nearzero.h"



class CreditsFade;
class CreditBackgroundFields;
class CreditsKeyEnabler;





// A menu item built one field at a time (the default one ends a list).
struct CreditItemFields : MenuItem {
    CreditItemFields(void);
    void SetType(int kind);
    void Parse(ValueNode* node);
    void SetupAnime(void);
    void SetupBackground(void);
    void SetupFade(void);
    void AddQuitHotkey(void);
};

// Unsized address view reproduces original absolute access to the known 4-byte object.


int CanSkipCredits(void);

CreditsFade* GetCreditsFade(void);
CreditBackgroundFields* GetCreditBackground(void);
int IsCreditsTextDelayOver(void);
f32 GetCreditsTextElapsedTime(void);
void ResetCreditsPageHoldTime(void);
void StartCreditsFadeIn(void);
void CreditsFadeInTick(int which, f32* out, f32 t);
void StartCreditsFadeOut(void);
void CreditsFadeOutTick(int which, f32* out, f32 t);
int CanSkipCredits(void);

void FadeInCredits(void);
void FadeOutCredits(void);

// The actual startup stores identify a 20-byte sentinel, rather than 24.
FixedSimpleArray<UICustomControl*, 50> gCreditStates;
CreditsFade* gCreditsFade;
CreditBackgroundFields* gCreditBackground;
CreditsKeyEnabler* gCreditsKeyEnabler;
u8 gCreditsSkippable;


int ShowCreditsPage(ValueNode* node);


struct CreditTextDescFields {
    // Art set file of this spray; each new glyph takes one of its pictures at random.
    const char* resource;
    // Spawn picks each glyph's direction (radians) and speed from these two ranges.
    f32 angleMin, angleMax, speedMin, speedMax;
    // X and Y pull added to glyph velocity per second, then the range Spawn picks spin rates (rad/s) from.
    f32 accelerationX, accelerationY, spinMin, spinMax;
    // Most glyphs this spray keeps alive; Spawn adds none while full.
    int capacity;
    // Added to elapsed on each Spawn call; a glyph appears when elapsed passes 1 (one per call at most).
    f32 emissionRate;
    // Glyph life and fade-in time in seconds, then art scale at birth and how much it grows over the life.
    f32 lifetime, fadeTime, size, sizeDelta;
};
struct CreditGlyphFields {
    ValPoint position;
    ValPoint velocity;
    // Draw rotation and its turn rate (radians), then the seconds of life left.
    f32 angle, angularVelocity, remaining;
    // Index of the art set picture this glyph draws, picked at random by Spawn.
    u32 glyph;
};
struct CreditFontGroupFields {
    CreditFontGroupFields(const CreditTextDescFields& d);
    ~CreditFontGroupFields();
    void Spawn(const ValPoint& position);
    // The spray's settings, copied from gCreditsFire or gCreditsSmoke.
    CreditTextDescFields desc;
    gArtSet* resource;
    DynamicSimpleArray<CreditGlyphFields> glyphs;
    // Cached 1/lifetime, 255/lifetime and 1/fadeTime; elapsed counts up by emissionRate to the next glyph.
    f32 inverse_lifetime, lifetime_alpha_scale, inverse_fade_time, elapsed;
};
// The credits' menu states: menu items of type 5 point at one. Their declaration order matters.
// The fade that times the whole credits run; one lives on ShowCredits's stack (gCreditsFade points at it).
class CreditsFade : public UICustomControl {
public:
    CreditsFade(void);
    virtual ~CreditsFade(void);
    virtual void Enter(void);
    virtual void Update(void);

    // Start-up delay, 0.5 s counted down; text time runs once it reaches 0.
    f32 value;   // offset 0x18
    // Page hold time left; at 0 Update finishes the page. Typing fire text and the key enabler restart it.
    f32 saved;   // offset 0x1C
    f32 result;  // offset 0x20: seconds since the fade finished
};

// The credits' background: fire and smoke glyph sprays (gCreditBackground points at it).
class CreditBackgroundFields : public UICustomControl {
public:
    CreditBackgroundFields(void);
    virtual ~CreditBackgroundFields(void);
    virtual void Update(void);
    virtual void UpdateBackground(void);
    virtual void Draw(void);

    CreditFontGroupFields fire;   // offset 0x18
    CreditFontGroupFields smoke;  // offset 0x78
};

// "firetext" item ("TextWoot"): types its text out, with sparks at the caret.
class CreditsFireText : public UICustomControl {
public:
    CreditsFireText(void);
    virtual void Draw(void);
    void Set(int style, const char* src_text, f32 delay);

    // UI style Draw measures, aligns and draws the text with.
    int style_id;    // offset 0x18
    char text[150];  // offset 0x1C
    int length;      // offset 0xB4
    f32 offset;      // offset 0xB8: seconds before typing starts
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CreditsFireTextSize[sizeof(CreditsFireText) == 0xBC ? 1 : -1];
#endif

// "ExtraDelay" item: swaps the text-hold time gCreditsHoldTime while its page is shown.
class CreditsExtraDelay : public UICustomControl {
public:
    CreditsExtraDelay(void);
    virtual void Enter(void);
    virtual void Exit(void);
    void Set(f32 v);

    // Unused: the hold time Enter would install (no credits page adds this control).
    f32 value;  // offset 0x18
    // Unused: the hold time Enter replaces and Exit puts back.
    f32 saved;  // offset 0x1C
};

// "KeyEnabler" item: keys are allowed once its timer runs out (gCreditsKeyEnabler points at it).
class CreditsKeyEnabler : public UICustomControl {
public:
    CreditsKeyEnabler(void);
    virtual ~CreditsKeyEnabler(void);
    virtual void Enter(void);
    virtual void Update(void);
    void SetDuration(f32 duration_seconds);

    // Seconds left until keys unlock, counted down by Update.
    f32 remaining;  // offset 0x18
    // Delay from the page's allow_keys item; Enter copies it into remaining.
    f32 duration;   // offset 0x1C
    // Set once remaining has run out; CanSkipCredits then allows skipping.
    u8 done;        // offset 0x20
};

// "QuitHotkey" item: any key ends the credits once keys are enabled.
class CreditsQuitHotkey : public UICustomControl {
public:
    // Adds no setup. Any key can close the credits if skipping was allowed up front or the page timer has finished.
    CreditsQuitHotkey(void) {}
    virtual int Key(int key);
};
#ifdef __MWERKS__  // the Wii sizes: the pointers make them larger on a 64-bit PC
typedef char CreditDescriptorSize[sizeof(CreditTextDescFields) == 0x3C ? 1 : -1];
typedef char CreditGroupSize[sizeof(CreditFontGroupFields) == 0x60 ? 1 : -1];
typedef char CreditBackgroundSize[sizeof(CreditBackgroundFields) == 0xD8 ? 1 : -1];
#endif
// Sets up the credits background's fire and smoke groups with empty glyph lists
// and precomputed lifetime and fade factors.
inline CreditFontGroupFields::CreditFontGroupFields(const CreditTextDescFields& d)
    : desc(d), resource(gArtGet(desc.resource)), glyphs(d.capacity) {
    inverse_lifetime = (1.0f) / MaxF((0.001f), desc.lifetime);
    lifetime_alpha_scale = (255.0f) / MaxF((0.001f), desc.lifetime);
    inverse_fade_time = (1.0f) / MaxF((0.001f), desc.fadeTime);
    glyphs.Clear();
    elapsed = (0.0f);
}
// Ages each glyph of the group by delta, removing those whose time has run out; the others get the group's
// acceleration added to their velocity, then move by it and turn by their angular velocity.
static inline void CreditUpdateGroup(CreditFontGroupFields* self, f32 delta) {
    for (int index = 0; index < self->glyphs.count;) {
        CreditGlyphFields* glyph = self->glyphs.At(index);
        glyph->remaining -= delta;
        if (glyph->remaining < FLT_EPSILON)
            self->glyphs.RemoveAt(index);
        else {
            f32& vx = glyph->velocity.x;
            f32& vy = glyph->velocity.y;
            vx += self->desc.accelerationX * delta;
            vy += self->desc.accelerationY * delta;
            glyph->position.x += vx * delta;
            glyph->position.y += vy * delta;
            glyph->angle += glyph->angularVelocity * delta;
            index++;
        }
    }
}
// Draws every glyph of one spray. A glyph fades in after it appears and out over its lifetime.
static inline void CreditDrawGroup(CreditFontGroupFields* self) {
    for (int index = 0; index < self->glyphs.count; index++) {
        CreditGlyphFields* glyph = self->glyphs.At(index);
        f32 fade = Clamp(self->inverse_fade_time * (self->desc.lifetime - glyph->remaining), 0.0f, 1.0f);
        int opacity = ClampByte((int)(fade * (glyph->remaining * self->lifetime_alpha_scale)));
        f32 scale = self->desc.size + self->desc.sizeDelta * (1.0f - glyph->remaining * self->inverse_lifetime);
        u32 code = glyph->glyph;
        DrawRotatedPicture(self->resource, code, (opacity << 24) | 0xFFFFFF, glyph->position.x, glyph->position.y, 0.0f,
                           scale * GetPictureWidth(self->resource, glyph->glyph),
                           scale * GetArtHeight(self->resource, glyph->glyph), glyph->angle);
    }
}
void SpawnCreditsFire(f32 x, f32 y);
// Emits glyphs at position at desc.emissionRate per call (one at most, while glyphs has room), each moving and
// spinning at random within desc's ranges (SpawnCreditsFire calls it).
inline void CreditFontGroupFields::Spawn(const ValPoint& position) {
    elapsed += desc.emissionRate;
    if (elapsed > (1.0f) && glyphs.HasRoom()) {
        elapsed -= (1.0f);
        CreditGlyphFields* glyph = glyphs.Add();
        glyph->position = position;
        f32 angle = GetRandomFloatInRange(6, desc.angleMin, desc.angleMax);
        f32 speed = GetRandomFloatInRange(6, desc.speedMin, desc.speedMax);
        glyph->velocity.x = speed * (f32)cos((f64)angle);
        glyph->velocity.y = speed * (f32)sin((f64)angle);
        glyph->angle = GetRandomFloatInRange(6, (0.0f), (2.0f * M_PI));
        glyph->angularVelocity = GetRandomFloatInRange(6, desc.spinMin, desc.spinMax);
        glyph->remaining = desc.lifetime;
        glyph->glyph = RandomInt(6, CountArtSetPictures(resource));
    }
}
void SpawnCreditsFire(f32 x, f32 y);


const char* gCreditsMovie = "credits.bik";
extern const CreditTextDescFields gCreditsFire={"cred_fire.art",M_PI/3.0f,2.0f*M_PI/3.0f,100.0f,200.0f,0.0f,200.0f,0.0f,0.0f,128,0.3f,0.5f,0.01f,1.5f,0.8f};
CreditTextDescFields gCreditsSmoke={"cred_smoke.art",3.0f*M_PI/7.0f,4.0f*M_PI/7.0f,30.0f,40.0f,-50.0f,0.0f,-M_PI/6.0f,M_PI/6.0f,1024,0.4f,1.5f,0.3f,0.5f,1.0f};
f32 gCreditsHoldTime = 1.5f;

// Definitions ordered by validated original identity, not pair position.
void ShowCredits(int before, int allowSkip, int after) {
    gCreditsSkippable = allowSkip;
    int previous = GetCurrentSong();
    UpdateMusicTrackIndex(1);
    if (before) FadeOutCredits();
    ValueTable* table = TryLoadValueTable("credits.val");
    if (table) {
        if (!PushMovie(gCreditsMovie))
            GamePanic("credits: failed to push my movie (%s) onto the stack!", gCreditsMovie);
        FadeInCredits();
        CreditBackgroundFields background;
        CreditsFade fade;
        ValueNode* node;
        int keepGoing;
        int index;
        keepGoing = 1;
        index = 0;
        while (keepGoing && (node = table->GetChild(index)) != 0) {
            if (!strcasecmp(node->GetName(), "credits_page")) keepGoing = ShowCreditsPage(node);
            index++;
        }
        UpdateMusicTrackIndex(-1);
        FadeOutCredits();
        if (!PopMovie()) GamePanic("credits: failed to pop my movie from the stack!");
        FreeValueTable(table);
    }
    if (after) FadeInCredits();
    UpdateMusicTrackIndex(previous);
}

// Stores the menu item type for parsed and appended credit entries without changing their name or data.
void CreditItemFields::SetType(int kind) { type = kind; }

// Starts each credits page entry as an end marker. The extra slot after the four appended controls stays that way.
CreditItemFields::CreditItemFields(void) : MenuItem("", UIMAP_END, 0, 0, 0) {}

// Fills a credits menu item from an "item" node by its "type": "string" (name, text), "firetext", "extra_delay" or
// "allow_keys" (each a state kept in gCreditStates); other types panic. (ShowCreditsPage calls it.)
void CreditItemFields::Parse(ValueNode* node) {
    const char* typeName = node->GetValue("type");
    if (!strcasecmp(typeName, "string")) {
        name = node->GetValue("name");
        SetType(3);
        data = (void*)node->GetValue("text");
        arg0 = 0;
    } else if (!strcasecmp(typeName, "firetext")) {
        CreditsFireText* state = new ("TextWoot") CreditsFireText;
        state->Set(node->GetIntValue("style"), node->GetValue("text"), node->GetFloat("timer", (0.0f)));
        gCreditStates.Push(state);
        name = node->GetValue("name");
        SetType(5);
        data = state;
    } else if (!strcasecmp(typeName, "extra_delay")) {
        CreditsExtraDelay* state = new ("ExtraDelay") CreditsExtraDelay;
        state->Set(node->GetFloat("timer", (0.0f)));
        gCreditStates.Push(state);
        name = 0;
        SetType(5);
        data = state;
    } else if (!strcasecmp(typeName, "allow_keys")) {
        CreditsKeyEnabler* state = new ("KeyEnabler") CreditsKeyEnabler;
        state->SetDuration(node->GetFloat("timer", (0.0f)));
        gCreditStates.Push(state);
        name = 0;
        SetType(5);
        data = state;
    } else
        GamePanic("ValTable_UIDialogMapping: can't handle item type '%s'", typeName);
}

// Sets empty name, type 8, UiAnimeTick as data and kMenuCallbackFade as arg0.
void CreditItemFields::SetupAnime(void) {
    name = "";
    SetType(8);
    data = (void*)UiAnimeTick;
    arg0 = kMenuCallbackFade;
}

// Sets up an unnamed type 5 credits item pointing to the shared background.
void CreditItemFields::SetupBackground(void) {
    name = 0;
    SetType(5);
    data = GetCreditBackground();
}

// Sets up an unnamed type 5 credits item pointing to the shared fade control.
void CreditItemFields::SetupFade(void) {
    name = 0;
    SetType(5);
    data = GetCreditsFade();
}

// ShowCreditsPage adds an unnamed quit control and saves its state for
// deletion after the dialog.
void CreditItemFields::AddQuitHotkey(void) {
    CreditsQuitHotkey* state = new ("QuitHotkey") CreditsQuitHotkey;
    gCreditStates.Push(state);
    name = 0;
    SetType(5);
    data = state;
}

// Registers the stack fade control shared by the pages of this credits run.
CreditsFade::CreditsFade(void) { gCreditsFade = this; }

// Clears the shared fade pointer when the local control goes out of scope after the credits pages.
CreditsFade::~CreditsFade(void) { gCreditsFade = 0; }

// Returns the current credits fade control for the custom item appended to each page.
CreditsFade* GetCreditsFade(void) { return gCreditsFade; }

// Returns -1 while the credits text delay is active, then returns the accumulated text time.
f32 GetCreditsTextElapsedTime(void) {
    if (IsCreditsTextDelayOver()) return gCreditsFade->result;
    return (-1.0f);
}

// Checks whether the fade delay is near zero so text time can advance and be read instead of returning -1.
int IsCreditsTextDelayOver(void) { return NearZero(gCreditsFade->value); }

// Restarts the hold during fire text reveal and on every key enabler update, even after keys are enabled.
void ResetCreditsPageHoldTime(void) { gCreditsFade->saved = gCreditsHoldTime; }

// Starts the half-second text delay, copies the page hold time and clears the result timer.
void CreditsFade::Enter(void) {
    value = (0.5f);
    saved = gCreditsHoldTime;
    result = (0.0f);
}

// When saved is 0 it finishes (Finish(0)) and skips the window close sound (and carries on). Counts value and saved
// down by the UI frame time (not below 0); result grows once the credits text delay is over.
void CreditsFade::Update(void) {
    if (FAbs(saved) <= FLT_EPSILON) {
        Finish(0);
        SkipWindowCloseSound();
    }
    f32 next = value - GetUIFrameTime();
    value = (0.0f) > next ? (0.0f) : next;
    if (IsCreditsTextDelayOver()) result += GetUIFrameTime();
    next = saved - GetUIFrameTime();
    saved = (0.0f) > next ? (0.0f) : next;
}

// Initializes the fire and smoke fields and registers this object as the credits background.
CreditBackgroundFields::CreditBackgroundFields() : fire(gCreditsFire), smoke(gCreditsSmoke) {
    gCreditBackground = this;
}

// When resource is non-null, forgets it via gArtForget and clears the pointer to zero.
inline CreditFontGroupFields::~CreditFontGroupFields() {
    if (resource) {
        gArtForget(resource);
        resource = 0;
    }
}
// Clears the global credits background pointer on destruction.
CreditBackgroundFields::~CreditBackgroundFields() {
    gCreditBackground = 0;
}

// Supplies each credits page with the same fire and smoke controller owned by ShowCredits.
CreditBackgroundFields* GetCreditBackground(void) { return gCreditBackground; }

// Places fire at the credits text cursor and smoke five screen units
// above it. No particles spawn here while UI frame time is near zero.
void SpawnCreditsFire(f32 x, f32 y) {
    if (FAbs(GetUIFrameTime()) <= FLT_EPSILON) return;
    f32 screenX, screenY;
    CalculateScreenPosition(&screenX, &screenY, (int)x, (int)y);
    screenX += x - (f32)(int)x;
    screenY -= y - (f32)(int)y;
    ValPoint firePosition={screenX,screenY};gCreditBackground->fire.Spawn(firePosition);
    ValPoint smokePosition={screenX,(5.0f)+screenY};gCreditBackground->smoke.Spawn(smokePosition);
}

// Updates the fire group first and smoke second, reading the UI frame time separately for each.
void CreditBackgroundFields::Update(void) {
    CreditUpdateGroup(&fire, GetUIFrameTime());
    CreditUpdateGroup(&smoke, GetUIFrameTime());
}

// Closing frames also tick the active page's fire and smoke with UI frame time through the background hook.
void CreditBackgroundFields::UpdateBackground(void) { Update(); }

// Draws the credits background's smoke glyphs before its fire glyphs.
void CreditBackgroundFields::Draw(void) {
    CreditDrawGroup(&smoke);
    CreditDrawGroup(&fire);
}

// Clears style_id, text[0], length and offset to zero.
CreditsFireText::CreditsFireText(void) {
    style_id = 0;
    text[0] = 0;
    length = 0;
    offset = (0.0f);
}

// Stores the style and up to 149 text bytes plus a terminator, measures the stored string and sets offset to delay.
void CreditsFireText::Set(int style, const char* src_text, f32 delay) {
    style_id = style;
    SafeStrCopy(text, src_text, 150);
    length = strlen(text);
    offset = delay;
}

struct CreditTextBoundsNew {
    f32 left, top, right, bottom;
};
// After this label's delay, temporarily end the string at the number of bytes revealed (30 per second).
// Shift a right-aligned label left by the missing width, or a centered one by half that width.
// Even at exactly the full byte count, reset the page timer and try to emit fire and smoke.
// Their x is the full left edge plus the partial width and 0 to 9 units for progress within the next byte.
void CreditsFireText::Draw(void) {
    f32 elapsed = GetCreditsTextElapsedTime();
    if (elapsed < offset) return;
    f32 progress = 30.0f * (elapsed - offset);
    CreditTextBoundsNew full;
    CalculateTextBounds(style_id, text, (f32)x, (f32)y, &full.left, &full.top, &full.right, &full.bottom);
    int cutoff = (int)progress;
    bool complete = cutoff > length;
    if (complete)
        cutoff = length;
    else
        ResetCreditsPageHoldTime();
    char savedByte = text[cutoff];
    text[cutoff] = 0;
    int saved = savedByte;
    CreditTextBoundsNew partial;
    CalculateTextBounds(style_id, text, (f32)x, (f32)y, &partial.left, &partial.top, &partial.right,
                        &partial.bottom);
    f32 delta = (full.right - full.left) - (partial.right - partial.left);
    f32 drawX = (f32)x;
    u32 flags = GetUIStyleFlags(style_id);
    if (flags & 2)
        drawX -= delta;
    else if (flags & 4)
        drawX -= (0.5f) * delta;
    DrawStyledLabel(style_id, drawX, (f32)y, (0.0f), full.right - full.left, full.bottom - full.top, (1.0f), text,
                    0, 0);
    text[cutoff] = saved;
    if (!complete) {
        f32 fraction = progress - (f32)cutoff;
        f32 caret = (f32)(int)(10.0f * fraction) + (full.left + partial.right - partial.left);
        SpawnCreditsFire(caret, (full.bottom + full.top) / 2.0f);
    }
}

// Initializes both the requested credits hold time and the saved hold time to zero.
CreditsExtraDelay::CreditsExtraDelay(void) {
    value = (0.0f);
    saved = (0.0f);
}

// Unused delay setter. No credits page uses END_DELAY, so its five seconds never replace the normal hold.
void CreditsExtraDelay::Set(f32 v) { value = v; }

// Saves the current credits hold time and replaces it with this control's value until Exit.
void CreditsExtraDelay::Enter(void) {
    saved = gCreditsHoldTime;
    gCreditsHoldTime = value;
}

// Unused because no credits page adds the extra delay control. Closing it would restore the saved hold time.
void CreditsExtraDelay::Exit(void) { gCreditsHoldTime = saved; }

// Registers this credits key enabler globally and sets its duration to zero.
CreditsKeyEnabler::CreditsKeyEnabler(void) {
    gCreditsKeyEnabler = this;
    duration = (0.0f);
}

// Clears the last page's key enabler on teardown, including an early exit. The run's skip flag is separate.
CreditsKeyEnabler::~CreditsKeyEnabler(void) { gCreditsKeyEnabler = 0; }

// Sets a five-second delay on the last page. Keys unlock on the next update after time falls to FLT_EPSILON or less.
void CreditsKeyEnabler::SetDuration(f32 duration_seconds) { duration = duration_seconds; }

// Clears the done flag and restarts the credits key countdown from the configured duration.
void CreditsKeyEnabler::Enter(void) {
    done = 0;
    remaining = duration;
}

// Resets the page hold time; counts remaining down by the UI frame time, and sets done once it has run out.
void CreditsKeyEnabler::Update(void) {
    ResetCreditsPageHoldTime();
    if (remaining > FLT_EPSILON) remaining -= GetUIFrameTime();
    else done = 1;
}

// The credits hotkey sets the window result to -1 when skipping is allowed.
// Otherwise it suppresses the key sound and leaves the key unhandled.
int CreditsQuitHotkey::Key(int key) {
    if (CanSkipCredits()) {
        SetWidgetWindowResult(-1);
        return 1;
    }
    SuppressKeySound();
    return 0;
}

// Runs one "credits_page" as a dialog on its "layout" with its "item" children plus the anime, background, fade
// and quit-hotkey items; returns 0 when the dialog returns -1, else 1. (ShowCredits stops on 0.)
int ShowCreditsPage(ValueNode* node) {
    int count = 0, index = 0;
    ValueNode* child;
    while ((child = node->GetChildAt(index)) != 0) {
        if (!strcasecmp(child->GetName(), "item")) count++;
        index++;
    }
    int allocated = count + 5;
    CreditItemFields* items = new ("credits_page_items") CreditItemFields[allocated];
    index = 0;
    int secondIndex = 0;
    while ((child = node->GetChildAt(secondIndex)) != 0) {
        if (!strcasecmp(child->GetName(), "item")) items[index++].Parse(child);
        secondIndex++;
    }
    items[index++].SetupAnime();
    items[index++].SetupBackground();
    items[index++].SetupFade();
    items[index].AddQuitHotkey();
    MenuDesc desc={0,0,0,0,0};
    desc.layout = node->GetValue("layout");
    desc.items = items;
    SetUiAnimFile("a_credits.val");
    int result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    delete[] items;
    for(int i=0;i<gCreditStates.count;i++)delete gCreditStates[i];
    gCreditStates.Clear();
    return result != -1;
}

// Starts fade_in before the credits pages and again after the movie is popped if the caller requests it.
void StartCreditsFadeIn(void) { StartSpecialUiAnime("fade_in"); }

// Window::CallFade ticks the animation. Fade-in state 2 suppresses the
// close sound and sets the window result to zero.
void CreditsFadeInTick(int which, f32* out, f32 t) {
    UiAnimeTick(which, out, t);
    if (GetSpecialUiAnimeState("fade_in") == 2) {
        SkipWindowCloseSound();
        SetWidgetWindowResult(0);
    }
}

// Runs the centered credits fade dialog with the fade_in animation.
// At state 2 the tick callback skips the close sound and ends the dialog.
void FadeInCredits(void) {
    MenuItem items[]={
      MenuItem(StartCreditsFadeIn),
      MenuItem(CreditsFadeInTick),
      sMenuEnd
    };
    MenuDesc desc={"credits_fade.lyt",0,0,0,0};desc.items=items;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Starts fade_out before the movie is popped and, if requested, before the credits table is even loaded.
void StartCreditsFadeOut(void) { StartSpecialUiAnime("fade_out"); }

// Window::CallFade ticks the animation. Fade-out state 2 suppresses the
// close sound and sets the window result to zero.
void CreditsFadeOutTick(int which, f32* out, f32 t) {
    UiAnimeTick(which, out, t);
    if (GetSpecialUiAnimeState("fade_out") == 2) {
        SkipWindowCloseSound();
        SetWidgetWindowResult(0);
    }
}

// Runs the centered credits fade dialog with the fade_out animation
// before the movie is popped and optionally before the credits begin.
void FadeOutCredits(void) {
    MenuItem items[]={
      MenuItem(StartCreditsFadeOut),
      MenuItem(CreditsFadeOutTick),
      sMenuEnd
    };
    MenuDesc desc={"credits_fade.lyt",0,0,0,0};desc.items=items;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Allows skipping when the key enabler exists and is done, or when the credits are marked skippable.
int CanSkipCredits(void) {
    return (gCreditsKeyEnabler && gCreditsKeyEnabler->done) || gCreditsSkippable;
}
