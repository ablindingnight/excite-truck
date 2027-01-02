// Draw the race countdown, dashboard text, boxes and lines and play menu sounds.
// 1. Both Versus players share one countdown across the screen. From three seconds
//    before the scheduled start, round the seconds left up to 3, 2 or 1. Show GO
//    with 0.01 seconds left. GO fades over the final 0.7 seconds and disappears
//    1.5 seconds after the scheduled start. Each new digit sounds a low tone and
//    GO a high tone, even if a missing layout position prevents the text from drawing.
// 2. On the results menu, Up and Down make a sound even if the selection stays put.
//    Accepting an option makes a different sound. Lay out the dashboard for one
//    full screen in solo play or two stacked views in Versus.
// 3. Draw waiting rectangles before waiting text. Hold up to 256 rectangles. Skip
//    a beveled line unless both rectangles fit. Asking for a 97th text entry draws
//    the first 96 immediately, even if rectangles are still waiting.
// Runs but does nothing: all three dashboard row lists stay empty. Race modes leave
// the left damage bars off. Nothing adds right rows. The driver warning stays off,
// and each mode has its own finish screen, so the center damage message never appears.
// Talks to: overlay, racing, deity, ovlayout, gtext, gart, uidraw, mrender, model, escape, popup, replay.
#include "game/mem.h"
#include "game/vidsetup.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include "game/uicontext.h"
#include "game/common.h"
#include "game/ovlayout.h"
#include "game/gtext.h"
#include "game/league.h"
#include "game/driver.h"
#include "game/options.h"
#include "game/world.h"
#include "game/tristrip.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/sound.h"
#include "game/textelem.h"
#include "game/ilayout.h"
#include "game/raceprog.h"
#include "game/dashhelper.h"
#include "game/uidraw.h"
#include "game/uivertex.h"
#include "game/uistyle.h"

const f32 kBarWidth = 89;
const f32 kBarHeight = 17;


// Saves the viewport and sets a new one; the destructor restores it (mrender.cpp).
#include "game/viewport.h"

// One row of a text-row list (0x40 bytes).
struct DashRow {
    // Up to 40 bytes and a 0. No row is added in shipped play: the damage, warning and impaired-car adders never run.
    char text[0x2C];  // offset 0x0
    // Bar rows: percent of the colored bar. Text rows: a color (GetDashTextColor), a number or a ratio numerator.
    s32 a;            // offset 0x2C
    // Bar rows: the white bar's percent. Type 3: color and format (5 suffix, 6 $); 4/5: denominator; 10: picture.
    s32 b;            // offset 0x30
    // Type 9: glow strength behind the bar, 0 to 100. Type 7: percent of the bar where the grey span or mark starts.
    s32 c;            // offset 0x34
    // Row style: 1 to 10 in the side-row switches; 11 to 14 for center rows (size and color).
    s32 type;         // offset 0x38
    // Side rows: 1 puts the row in place, lower values slide it off screen; every writer passes 1.
    f32 slide;        // offset 0x3C
};

struct DashRowList {
    // Side rows are sized from this art (LoadDashRowArts); the draws only measure it. Unset for center rows.
    gArtSet* art;            // offset 0x0
    // Would widen side rows by 56; only ever set to 0, by the three row clears.
    u8 wide;            // offset 0x4
    DashRow rows[10];   // offset 0x8
    s32 count;          // offset 0x288
};

struct DashRowType {
    // The entry's own index in gDashRowTypes; never read.
    s32 id;
    // Art part whose size gives the row's width and height.
    s32 part;
    // Second art part: the draws ask for its width and drop the result.
    s32 part2;
};

struct QueuedRect {
    f32 x;
    f32 y;
    f32 w;
    f32 h;
    // color0 colors the left corners, color1 the right ones; every writer sets both the same.
    u32 color0;
    u32 color1;
};

// gDashScreenBox and gDashViewScreenBox hold screen coordinates; gPlayerViewMargins holds each view's margins (the
// safe-area margins at the screen's edges, 0 or 5 at a split). width is written, never read.
struct ScreenBox {
    f32 top;     // offset 0x0
    f32 left;    // offset 0x4
    f32 right;   // offset 0x8
    f32 bottom;  // offset 0xC
    f32 width;   // offset 0x10
};

struct ViewLayout {
    // top to bottom: the view's safe-area edges measured from the view's center, y up (top and right positive).
    f32 top;      // offset 0x0
    f32 left;     // offset 0x4
    f32 right;    // offset 0x8
    f32 bottom;   // offset 0xC
    f32 centerX;  // offset 0x10
    f32 centerY;  // offset 0x14
};

#include "game/uivertex.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/clamp01.h"

f32 GetPlayerViewTopMargin(int player);
f32 GetPlayerViewLeft(int player);
f32 GetPlayerViewCenterY(int player);
f32 GetMaxDigitWidth(void);
void DrawGradientRectangle(f32 x, f32 y, f32 w, f32 h, u32 color0, u32 color1);
void BeginDashTexDraw(void);
void EndDashTexDraw(void);
void QueueHorizontalBevelLine(f32 x, f32 y, f32 w);
void QueueVerticalBevelLine(f32 x, f32 y, f32 h);
int CalculateTextWidthForSize(int size, const char* text);
int ScaleDashTextSize(int size);
f32 GetTextScaleForSize(int size);
void DrawGoText(void);
void DrawQueuedRectangles(void);

// Art box with eight measured parts (init_box_info).
// Only gDashCenterBox uses it; its art is loaded and freed, never drawn.
class BoxInfo {
public:
    // Starts the global center dashboard box without art. Dashboard setup picks art by player count; it is never drawn.
    BoxInfo(void) { art = 0; }
    // Forgets art via gArtForget when non-null and clears art to zero.
    ~BoxInfo(void) {
        if (art) {
            gArtForget(art);
        }
        art = 0;
    }

    // LoadDashboardAssets sets up the center box here. With at least four
    // pictures, the box keeps up to eight sizes and one margin for all sides.
    void Init(const char* name, f32 m) {
        art = gArtGet(name);
        if (!art) {
            DebugPrint("init_box_info: art resource %s was not found!", name);
        } else if (CountArtSetPictures(art) < 4) {
            DebugPrint("init_box_info: art resource %s doesn't have enough parts!", name);
            gArtForget(art);
        } else {
            int n;
            int i;
            color = 0x66000000;
            n = CountArtSetPictures(art);
            i = MinI(n, 8);
            while (i-- > 0) {
                parts[i].w = GetPictureWidth(art, i);
                parts[i].h = GetArtHeight(art, i);
            }
            margin[0] = m;
            margin[1] = m;
            margin[3] = m;
            margin[2] = m;
        }
    }

    // All four get the m passed to Init (13, or 23 with one player); margin, parts and color are never read.
    f32 margin[4];  // offset 0x0
    struct {
        f32 w;
        f32 h;
    } parts[8];  // offset 0x10
    // center_rows.art or centerrows2.art (two or more players); loaded and freed, never drawn.
    gArtSet* art;     // offset 0x50
    u32 color;   // offset 0x54
};


class DashSoundPlayer {
public:
    // CreateDashSoundPlayer builds the UI sound pool here, creating three
    // instances each of rd_press.sfx and rd_accept.sfx and syncing volume.
    DashSoundPlayer(void) {
        int i;
        int j;
        index = 0;
        for (i = 0; i < 3; i++) {
            sounds[0][i] = CreateSound2D("rd_press.sfx", kSndClassUi);
        }
        for (j = 0; j < 3; j++) {
            sounds[1][j] = CreateSound2D("rd_accept.sfx", kSndClassUi);
        }
        UpdateVolume();
    }
    // Releases the press and accept sounds, skipping empty slots in
    // each bank of three.
    ~DashSoundPlayer(void) {
        int i;
        int j;
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 3; j++) {
                if (sounds[i][j]) {
                    delete sounds[i][j];
                }
            }
        }
    }
    // The constructor and UpdateDashSoundVolume apply effects_volume to each loaded sound.
    // The volume starts at 1.0 before the SOUND option is read.
    void UpdateVolume(void) {
        f32 vol = 1.0f;
        int i;
        int j;
        GetOrSetOptionFloat(4, "effects_volume", &vol);
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 3; j++) {
                if (sounds[i][j]) {
                    sounds[i][j]->SetVolume(vol);
                }
            }
        }
    }

    // Which of the three copies plays next, shared by both rows; it steps only when the sound exists.
    s32 index;            // offset 0x0
    // sounds[0] is rd_press.sfx and sounds[1] rd_accept.sfx, three copies of each.
    GameSound* sounds[2][3];  // offset 0x4
};

// DUMP_DATA gDashRowTypes {s32,s32,s32} count=11
DashRowType gDashRowTypes[11] = {
#include "dumpdata/gDashRowTypes.inc"
};

u32 gDashBevelLight = ARGB(100, 0xFF, 0xFF, 0xFF);
u32 gDashBevelDark = ARGB(100, 0, 0, 0);
u32 gDashBarColor = ARGB(0xFF, 0xA6, 0xB3, 0xB3);

s32 gDashTextHeight = -1;  // text line height
s32 gHelpArrowModel = -1;  // help arrow model
s32 gLastCountdownNumber = -1;  // last countdown number
const char* gCenterRowsArtName = "center_rows.art";
const char* gMultiCenterRowsArtName = "centerrows2.art";

QueuedRect gQueuedRectangles[256];
ScreenBox gDashViewScreenBox;
ScreenBox gDashScreenBox;
ScreenBox gPlayerViewMargins[4];
ViewLayout gPlayerViewLayouts[4];
DashRowList gDashLeftRows;  // left rows
DashRowList gDashRightRows;  // right rows
DashRowList gDashCenterRows;  // centre rows
BoxInfo gDashCenterBox;

GTextFont* gDashTextFont;  // font
GTextFont* gDashDigitFont;  // digit font
GTextFont* gDashBigTextFont;  // big text font
f32 gDashDigitWidth;  // digit width
s32 gDashViewCount;  // number of views
u8 gScreenViewportsSet;
s32 gQueuedRectangleCount;  // queued rects
DashSoundPlayer* gDashSoundPlayerPtr;
ILayout* gDashLapTitleLayout;
GameSound* gDashCountdownLowSound;
GameSound* gDashCountdownHighSound;
gArtSet* gDashCountdownArt;
gArtSet* gInterludeTextArt;
GTextFont* gDashFont;
GTextFont* gDashFont2;
gArtSet* gReplayButtonArt;
gArtSet* gDashUIElemsArt;
gArtSet* gNiceBoxArt;
f32 gDashCenterWrapWidth;  // centre text wrap width


// Unused row allocator. Would advance the left or center count without checking the ten-row limit.
static inline DashRow* AddRow(DashRowList* list) { return &list->rows[list->count++]; }

// Unused with both side lists empty. For row type 0, setup picks picture 0 for one player and 3 otherwise.
int GetDashRowPart(int type) { return gDashRowTypes[type].part; }

// Unused secondary picture lookup. Neither side gets rows and the width queries would discard the result.
int GetDashRowPart2(int type) { return gDashRowTypes[type].part2; }

// Draws a bar: for a type 9 row with c above 0, a glow (alpha 2.55 * c) behind it; then a white bar b percent of the
// full width and a bar of the color a percent wide; the row's text goes over the middle of it.
void DrawDashRow(const DashRow* row, u32 color, f32 x, f32 y) {
    if (row->c > 0 && row->type == 9) {
        DrawDashSolidRect(((int)(2.55f * row->c) << 24) | 0xFDB300, x, y + kBarHeight / 2.0f, kBarWidth, kBarHeight);
    }
    DrawDashSolidRect(-1, x, y + kBarHeight / 2.0f, row->b * kBarWidth / 100.0f, kBarHeight);
    DrawDashSolidRect(color, x, y + kBarHeight / 2.0f, row->a * kBarWidth / 100.0f, kBarHeight);
    DrawColoredTextWithShadow(1.0f, -1, kJustCenter | kJustMiddle, x + kBarWidth / 2.0f, y, "%s", row);
}

// Draws the same bar as DrawDashRow, with the row's text at its left end (4 in).
void DrawDashRowTextLeft(const DashRow* row, u32 color, f32 x, f32 y) {
    if (row->c > 0 && row->type == 9) {
        DrawDashSolidRect(((int)(2.55f * row->c) << 24) | 0xFDB300, x, y + kBarHeight / 2.0f, kBarWidth, kBarHeight);
    }
    DrawDashSolidRect(-1, x, y + kBarHeight / 2.0f, row->b * kBarWidth / 100.0f, kBarHeight);
    DrawDashSolidRect(color, x, y + kBarHeight / 2.0f, row->a * kBarWidth / 100.0f, kBarHeight);
    DrawColoredTextWithShadow(1.0f, -1, kJustLeft | kJustMiddle, 4.0f + x, y, "%s", row);
}

// The text color for a kind: 1 red, 2 green, 3 blue, 4 yellow; white for 0 and anything else.
u32 GetDashTextColor(int kind) {
    switch (kind) {
    case 0:
    default:
        return 0xFFFFFFFF;
    case 1:
        return 0xFFD6003C;
    case 2:
        return 0xFF2DC82D;
    case 3:
        return 0xFF2D2DC8;
    case 4:
        return 0xFFFFFF00;
    }
}

// The bar color for a value (a percent): at 15 or less white in the second half of each second and red in the first,
// then red up to 40, orange up to 70, green above.
u32 GetDashBarColor(int value) {
    if (value <= 15 && (f32)fmod(GetWorldTime(), 1.0) > 0.5f) {
        return 0xFFFFFFFF;
    }
    if (value <= 40) {
        return 0xFFF70000;
    }
    return value <= 70 ? 0xFFE5A703 : 0xFF278F27;
}

// Runs but does nothing: no race mode asks for player or opponent damage bars.
// The bars would line up on the left edge of the player's view and overlap the
// row below by one pixel. At the other end of the slide, each row's right edge
// would sit five layout pixels left of the view center. Rows could also show
// text, a number before a label, a value after a label or a ratio. In the yellow
// version, the ratio would blink every half second while the label stayed visible.
void DrawDashLeftRows(int player) {
    f32 top;
    f32 left;
    DashRow* row;
    u32 barColor;
    int i;

    if (gDashLeftRows.count < 1) {
        return;
    }
    // Position the stack from the screen or player view, leaving room for the first row.
    if (player < 0) {
        top = GetDashScreenTop();
    } else {
        top = GetPlayerViewTop(player);
    }
    f32 y = MinF(0.0f, GetPlayerViewTopMargin(player) - GetArtHeight(gDashLeftRows.art, GetDashRowPart(0)));
    y = y + top - 50.0f;
    if (player < 0) {
        left = GetScreenLeft();
    } else {
        left = GetPlayerViewLeft(player);
    }
    f32 pad = gDashLeftRows.wide ? 56.0f : 0.0f;
    f32 maxSlide = 0.0f;
    barColor = gDashBarColor;
    for (i = 0; i < gDashLeftRows.count; i++) {
        row = &gDashLeftRows.rows[i];
        char buf[16];
        int part = GetDashRowPart(row->type);
        int part2 = GetDashRowPart2(row->type);
        f32 w = pad + GetPictureWidth(gDashLeftRows.art, part);
        f32 h = GetArtHeight(gDashLeftRows.art, part);
        f32 x = Lerp(-5.0f, left + w, row->slide) - w;
        GetPictureWidth(gDashLeftRows.art, part2);
        f32 x5 = 5.0f + x;
        f32 xr = x + w - 5.0f;
        f32 x10 = 5.0f + x5;
        f32 ty = 1.0f + (y - h / 2.0f);
        // Each row selects its own text, counter or bar. The flashing ratio hides its value briefly.
        switch (row->type) {
        case 1:
            DrawColoredTextWithShadow(1.0f, GetDashTextColor(row->a), kJustLeft | kJustMiddle, x10, ty, "%s", row);
            break;
        case 2:
        {
            f32 x = x10 + CalculateDashTextWidth("000", 1.0f);
            DrawColoredTextWithShadow(1.0f, -1, kJustRight | kJustMiddle, x, ty, "%d", row->a);
            DrawColoredTextWithShadow(1.0f, -1, kJustLeft | kJustMiddle, x10 + CalculateDashTextWidth("000 ", 1.0f),
                                      ty, "%s", row);
            break;
        }
        case 3:
            sprintf(buf, "%d", row->a);
            switch (row->b) {
            case 5:
                FormatIntegerWithSuffix(row->a, buf);
                break;
            case 6:
                sprintf(buf, "$%d", row->a);
                break;
            }
            DrawColoredTextWithShadow(1.0f, GetDashTextColor(row->b), kJustLeft | kJustMiddle, x10, ty, "%s", row);
            DrawColoredTextWithShadow(1.0f, GetDashTextColor(row->b), kJustRight | kJustMiddle, xr - 4.0f, ty, "%s",
                                      buf);
            break;
        case 4:
            DrawColoredTextWithShadow(1.0f, -1, kJustLeft | kJustMiddle, x10, ty, "%s", row);
            DrawColoredTextWithShadow(1.0f, -1, kJustRight | kJustMiddle, xr - 4.0f, ty, "%d/%d", row->a, row->b);
            break;
        case 5:
            DrawColoredTextWithShadow(1.0f, 0xFFFFD03F, kJustLeft | kJustMiddle, x10, ty, "%s", row);
            if ((f32)fmod(GetWorldTime(), 0.5) > 0.1f) {
                DrawColoredTextWithShadow(1.0f, 0xFFFFD03F, kJustRight | kJustMiddle, xr - 4.0f, ty, "%d/%d", row->a,
                                          row->b);
            }
            break;
        case 6:
            DrawDashRow(row, GetDashBarColor(row->a), x5 + pad, ty);
            break;
        // Type 7: c is 100 * (1 - min_damage), and the grey bar from c percent to the end is the damage repairs cannot
        // take off. Nothing sets min_damage above 0, so the grey bar is empty.
        case 7:
            DrawDashRow(row, GetDashBarColor(row->a), x5 + pad, ty);
            {
                f32 bx = x5 + pad;
                f32 fill = bx + row->c * kBarWidth / 100.0f;
                DrawDashSolidRect(barColor, fill, ty + kBarHeight / 2.0f, kBarWidth + bx - fill, kBarHeight);
            }
            break;
        case 8:
            DrawDashRow(row, GetDashBarColor(row->a), x5 + pad, ty);
            break;
        case 9:
            DrawDashRow(row, 0xFF2D2DC8, x5 + pad, ty);
            break;
        }
        maxSlide = MaxF(maxSlide, row->slide);
        y -= h - 1.0f;
    }
}

// Runs but does nothing: nothing adds rows to the right side of the dashboard.
// Each row's left edge would slide from beyond the screen to the right edge of
// the player's view. Without a player, the slide would end at the screen's left
// edge instead. Rows would stack downward and show text, numbers, ratios or bars.
// A button label would add a replay icon only when its row names one of the icon pictures.
void DrawDashRightRows(int player) {
    f32 right;
    f32 top;
    DashRow* row;
    u32 barColor;
    int i;

    if (gDashRightRows.count < 1) {
        return;
    }
    // A player's rows start at the view's right bound; with player < 0 they start at the screen's left bound
    // (GetScreenLeft).
    if (player < 0) {
        right = GetScreenLeft();
    } else {
        right = GetPlayerViewRight(player);
    }
    if (player < 0) {
        top = GetDashScreenTop();
    } else {
        top = GetPlayerViewTop(player);
    }
    f32 y = MinF(0.0f, GetPlayerViewTopMargin(player) - GetArtHeight(gDashRightRows.art, GetDashRowPart(0)));
    y += top;
    f32 pad = gDashRightRows.wide ? 56.0f : 0.0f;
    f32 maxSlide = 0.0f;
    barColor = gDashBarColor;
    for (i = 0; i < gDashRightRows.count; i++) {
        row = &gDashRightRows.rows[i];
        char buf[16];
        int part;
        int part2;
        part = GetDashRowPart(row->type);
        part2 = GetDashRowPart2(row->type);
        f32 w = GetPictureWidth(gDashRightRows.art, part);
        w += pad;
        f32 h = GetArtHeight(gDashRightRows.art, part);
        f32 x = Lerp(5.0f + gScreenWidth, right, row->slide);
        f32 ty;
        f32 x5;
        f32 bw;
        f32 size;
        f32 x9;
        f32 half;
        GetPictureWidth(gDashRightRows.art, part2);
        x9 = 9.0f + x;
        x5 = 5.0f + x;
        f32 xr = x + w;
        ty = 1.0f + (y - h / 2.0f);
        // Render each queued row by type (labels, counters, blinking ratios, bars, or button prompts).
        switch (row->type) {
        case 1:
            DrawFormattedString(1.1f, GetDashTextColor(row->a), kJustRight | kJustMiddle, x9, ty, "%s", row);
            break;
        case 2:
            DrawFormattedString(1.4f, -1, kJustRight | kJustMiddle, x9, ty, "%d %s", row->a, row);
            break;
        case 3:
            sprintf(buf, "%d", row->a);
            switch (row->b) {
            case 5:
                FormatIntegerWithSuffix(row->a, buf);
                break;
            case 6:
                sprintf(buf, "$%d", row->a);
                break;
            }
            DrawFormattedString(1.0f, GetDashTextColor(row->b), kJustLeft | kJustMiddle, x9, ty, "%s", row);
            DrawFormattedString(1.0f, GetDashTextColor(row->b), kJustRight | kJustMiddle, xr - 4.0f, ty, "%s", buf);
            break;
        case 4:
            DrawFormattedString(1.0f, -1, kJustLeft | kJustMiddle, x9, ty, "%s", row);
            DrawFormattedString(1.0f, -1, kJustRight | kJustMiddle, xr - 4.0f, ty, "%d/%d", row->a, row->b);
            break;
        case 5:
            DrawFormattedString(1.0f, 0xFFFFD03F, kJustLeft | kJustMiddle, x9, ty, "%s", row);
            if ((f32)fmod(GetWorldTime(), 0.5) > 0.1f) {
                DrawFormattedString(1.0f, 0xFFFFD03F, kJustRight | kJustMiddle, xr - 4.0f, ty, "%d/%d", row->a, row->b);
            }
            break;
        case 6:
            DrawDashRow(row, GetDashBarColor(row->a), x5, ty);
            break;
        case 7:
            DrawDashRow(row, GetDashBarColor(row->a), x5, ty);
            {
                bw = 2.0f;
                f32 bh = kBarHeight;
                half = 0.5f;
                DrawDashSolidRect(barColor, x5 + row->c * kBarWidth / 100.0f - 1.0f, ty + bh * half, bw, bh);
            }
            break;
        case 8:
            DrawDashRow(row, GetDashBarColor(row->a), x5 + pad, ty);
            break;
        case 9:
            DrawDashRowTextLeft(row, 0xFF2D2DC8, x5, ty);
            break;
        case 10:
            size = 20.0f;
            half = 0.5f;
            f32 cy = ty + half * size;
            DrawFormattedString(1.0f, GetDashTextColor(row->a), kJustRight | kJustMiddle, x9, ty, "%s", row);
            if (row->b >= 0) {
                DrawSpriteWithSize(gReplayButtonArt, row->b, x9, cy, size, size);
            }
            break;
        }
        maxSlide = MaxF(maxSlide, row->slide);
        y -= h - 1.0f;
    }
    // The final width and height queries use row type zero and discard their results.
    int part = GetDashRowPart(0);
    int part2 = GetDashRowPart2(0);
    GetPictureWidth(gDashRightRows.art, part);
    GetPictureWidth(gDashRightRows.art, part2);
    GetArtHeight(gDashRightRows.art, part);
    f32 sw = gScreenWidth;
}

// The text scale of a center item: 1 with more than 2 views (before the type is looked at, so other types are not
// fatal then), else 1 for type 11 and 14, 1.5 for 12, 1.8 for 13; other types are fatal.
f32 GetCenterItemScale(int type) {
    if (GetViewCount() > 2) {
        return 1.0f;
    }
    switch (type) {
    case 11:
        break;
    case 12:
        return 1.5f;
    case 13:
        return 1.8f;
    case 14:
        return 1.0f;
    default:
        GamePanic("get_center_item_scale(%d) - not a center (DCIT_) item!", type);
        break;
    }
    return 1.0f;
}

// The color of a center item: orange for 12 and 14, white for 11 and 13; other types are fatal.
u32 GetCenterItemColor(int type) {
    switch (type) {
    case 11:
        break;
    case 12:
        return 0xFFFFAC00;
    case 13:
        return 0xFFFFFFFF;
    case 14:
        return 0xFFFFAC00;
    default:
        GamePanic("get_center_item_color(%d) - not a center (DCIT_) item!", type);
        break;
    }
    return 0xFFFFFFFF;
}

// The y of the center text: with one view 100 below the top (of the dashboard, or of the player's view); with more,
// the screen center (or a point between the player's view center and top) plus half the height.
f32 GetCenterTextTop(int player, f32 height) {
    f32 y;
    if (GetViewCount() == 1) {
        if (player < 0) {
            y = GetDashScreenTop();
        } else {
            y = GetPlayerViewTop(player);
        }
        return y - 100.0f;
    }
    if (player < 0) {
        y = GetScreenCenterY();
    } else {
        y = 0.8f * GetPlayerViewCenterY(player) + 0.2f * GetPlayerViewTop(player);
    }
    return y + 0.5f * height;
}

// Draws the center text rows, shadowed, at their types' scales and colours, stacked from GetCenterTextTop at the
// center of the dash screen (player < 0) or of the player's view.
void DrawCenterTextRows(int player) {
    f32 x;
    DashRow* row;
    f32 total;
    int j;

    if (gDashCenterRows.count == 0) {
        return;
    }
    if (player < 0) {
        x = GetCenterX();
    } else {
        x = GetPlayerViewCenterX(player);
    }
    total = 0.0f;
    for (int i = 0; i < gDashCenterRows.count; i++) {
        total += GetCenterItemScale(gDashCenterRows.rows[i].type);
    }
    total *= gDashTextHeight;
    f32 y = GetCenterTextTop(player, total);
    for (j = 0, row = gDashCenterRows.rows; j < gDashCenterRows.count; row++, j++) {
        f32 scale = GetCenterItemScale(row->type);
        f32 lineH = scale * gDashTextHeight;
        f32 ty = y - 0.5f * lineH;
        DrawColoredTextWithShadow(scale, GetCenterItemColor(row->type), kJustCenter | kJustMiddle, x, ty, row->text);
        y -= lineH;
    }
}

// Sets up the in-game text buffer (0x60 items) with this font, which becomes the dashboard text font (InitIngameText),
// then takes the text height (0.7333 of the font's) and the widest digit, and loads the big text font (bigtext.gtx).
void LoadDashFonts(const char* font) {
    gDashTextFont = InitIngameText(font);
    gDashTextHeight = 11.0f / 15.0f * GetGTextFontHeight(gDashTextFont);
    gDashDigitWidth = GetMaxDigitWidth();
    gDashBigTextFont = gTextGetFont("bigtext.gtx");
}

// Releases the big text font, frees the in-game text buffer with its font, which is the dashboard text font
// (FreeIngameText), and clears gDashTextFont.
void FreeDashText(void) {
    ReleaseGTextFont(gDashBigTextFont);
    FreeIngameText();
    gDashTextFont = 0;
}

// Loads hlparrow.mod at dashboard setup. Its handle is unloaded later but never used to draw an arrow.
void LoadDashArrowModel(const char* name) { gHelpArrowModel = mrModelLoad(name, 0, 0); }

// Releases the help arrow model reference and sets the handle to -1. No drawing code uses this handle.
void UnloadHelpArrow(void) {
    mrModelUnload(gHelpArrowModel);
    gHelpArrowModel = -1;
}

// Loads the countdown art (nothing draws it) and the low and high countdown sounds (321low.sfx and 321high.sfx).
void LoadCountdownAssets(const char* name) {
    gDashCountdownArt = gArtGet(name);
    gDashCountdownLowSound = CreateSound2D("321low.sfx", kSndClassCountdown);
    gDashCountdownHighSound = CreateSound2D("321high.sfx", kSndClassCountdown);
}

// Frees the countdown art and sounds.
void FreeCountdownAssets(void) {
    if (gDashCountdownArt) {
        gArtForget(gDashCountdownArt);
    }
    gDashCountdownArt = 0;
    if (gDashCountdownLowSound) {
        delete gDashCountdownLowSound;
    }
    if (gDashCountdownHighSound) {
        delete gDashCountdownHighSound;
    }
}

// Stores both dashboard art sets. The right list stays empty, so its draw routine returns before using the art.
void LoadDashRowArts(const char* left, const char* right) {
    gDashLeftRows.art = gArtGet(left);
    gDashRightRows.art = gArtGet(right);
}

// Frees the art of the left and right rows.
void FreeDashRowArt(void) {
    if (gDashLeftRows.art) {
        gArtForget(gDashLeftRows.art);
    }
    if (gDashRightRows.art) {
        gArtForget(gDashRightRows.art);
    }
}

// Loads the interlude message art (the pictures behind DrawCenteredTextWithBackground and DrawBottomCenteredText) and
// their two fonts.
void LoadInterludeTextArt(const char* art, const char* font, const char* font2) {
    gInterludeTextArt = gArtGet(art);
    gDashFont = gTextGetFont(font);
    gDashFont2 = gTextGetFont(font2);
}

// Frees the interlude art and the two fonts.
void FreeDashArtFonts(void) {
    if (gInterludeTextArt) {
        gArtForget(gInterludeTextArt);
        gInterludeTextArt = 0;
    }
    if (gDashFont) {
        ReleaseGTextFont(gDashFont);
        gDashFont = 0;
    }
    if (gDashFont2) {
        ReleaseGTextFont(gDashFont2);
        gDashFont2 = 0;
    }
}

// Loads uielems.art for the unused Continue background. Its two sprite calls would use pictures 4 and 5.
void LoadDashUIElemsArt(const char* name) { gDashUIElemsArt = gArtGet(name); }

// Frees the UI elements art.
void FreeDashUIElemsArt(void) {
    if (gDashUIElemsArt) {
        gArtForget(gDashUIElemsArt);
        gDashUIElemsArt = 0;
    }
}

// Loads replayxb.art. Right rows stay empty and the separate Continue background that reads its height is unused.
void LoadReplayButtonArt(const char* name) { gReplayButtonArt = gArtGet(name); }

// Frees the replay button art.
void FreeReplayButtonArt(void) {
    if (gReplayButtonArt) {
        gArtForget(gReplayButtonArt);
        gReplayButtonArt = 0;
    }
}

// Loads nicebox.art at dashboard setup and releases it on teardown. Neither nine-slice caller runs in play.
void LoadNiceBoxArt(const char* name) { gNiceBoxArt = gArtGet(name); }

// Frees the nice box art.
void FreeNiceBoxArt(void) {
    if (gNiceBoxArt) {
        gArtForget(gNiceBoxArt);
        gNiceBoxArt = 0;
    }
}


// Draw one countdown across the screen. Loading can delay the scheduled start.
// From three seconds before that start until just over 0.01 seconds remain, round
// the seconds left up to a whole number. Shrink each digit in place as its second
// runs down. Switch to GO with 0.01 seconds left. Keep GO at its initial size until
// half a second after the scheduled start, then shrink it for one second. Fade GO
// over the last 0.7 seconds and remove it 1.5 seconds after the scheduled start.
// Play a low tone on each change to a digit and a high tone on the change to GO.
// The tones work even if either text position is missing and nothing can be drawn.
// Before and after the countdown, remember a blank display so the next digit sounds again.
void DrawGoText(void) {
    Viewport vp(0, 0, gScreenWidth, gScreenHeight);
    f32 countdown_time;
    int num;

    countdown_time = GetRaceProgress()->time;
    num = -1;
    char text[32] = {0};
    u8 alpha = 255;
    f32 phase = 0.0f;
    if (countdown_time > 3.0f) {
    } else if (countdown_time > 0.01f && countdown_time <= 3.0f) {
        char key[20];
        num = (f32)ceil(countdown_time);
        if (num != gLastCountdownNumber) {
            gDashCountdownLowSound->Play();
        }
        phase = num - countdown_time;
        SafeSprintf(key, sizeof(key), "BigText:321_GO_%d", num);
        SafeStrCopy(text, LocaleGetString(key), sizeof(text));
    } else if (-countdown_time < 1.5f) {
        num = 0;
        if (gLastCountdownNumber != 0) {
            gDashCountdownHighSound->Play();
        }
        phase = LerpRange(0.5f, 1.5f, 0.0f, 1.0f, -countdown_time);
        f32 left = 1.5f - -countdown_time;
        if (left < 0.7f) {
            f32 fade = left / 0.7f;
            alpha *= fade;
        }
        SafeStrCopy(text, LocaleGetString("BigText:321_GO_GO"), sizeof(text));
    }
    gLastCountdownNumber = num;
    if (gDashLapTitleLayout) {
        TextElem* text_elem = gDashLapTitleLayout->Find("321GO_in");
        TextElem* out = gDashLapTitleLayout->Find("321GO_out");
        if (text_elem && out) {
            TextElem in_elem = *text_elem;
            TextElem out_elem = *out;
            in_elem.color = (alpha << 24) | (in_elem.color & 0xFFFFFF);
            out_elem.color = in_elem.color;
            SetOutlineColor(-1);
            in_elem.DrawBlendedColoredElement(&out_elem, phase, "%s", text);
            SetDefaultOutlineColor();
        }
    }
}


// Maps arc X from -1 through 1 to a clamped horizontal texture fraction for the inner and outer vertices.
static inline f32 ArcU(f32 c) { return Clamp01((c - -1.0f) / 2.0f); }

// Flips arc Y into a clamped vertical texture fraction, mapping +1 to zero and -1 to one.
static inline f32 ArcV(f32 s) { return Clamp01((s - 1.0f) / -2.0f); }

// Stripped from ET; only its constants remain.
void GetArcUV(f32 c, f32 s, f32* u, f32* v) {
    *u = ArcU(c);
    *v = ArcV(s);
}

// Loads the dashboard's arrow model, art, fonts, countdown sounds and laptitle.val, and picks the center box art, wrap
// width and row type 0's parts by GetNumPlayers().
void LoadDashboardAssets(void) {
    LoadDashArrowModel("hlparrow.mod");
    LoadDashRowArts("left_rows.art", "right_rows.art");
    LoadCountdownAssets("321go.art");
    LoadInterludeTextArt("interlude.art", "uifnt.gtx", "uifnt.gtx");
    LoadReplayButtonArt("replayxb.art");
    LoadDashUIElemsArt("uielems.art");
    LoadNiceBoxArt("nicebox.art");
    gDashDigitFont = gTextGetFont("digiface.gtx");
    gDashLapTitleLayout = LoadOverlayLayout("laptitle.val");
    int n = GetNumPlayers();
    if (n > 1) {
        gDashCenterBox.Init(gMultiCenterRowsArtName, 13.0f);
    } else {
        gDashCenterBox.Init(gCenterRowsArtName, 23.0f);
    }
    gDashCenterWrapWidth = n > 2 ? 128.0f : 240.0f;
    if (n == 1) {
        gDashRowTypes[0].part = 0;
        gDashRowTypes[0].part2 = 4;
    } else {
        gDashRowTypes[0].part = 3;
        gDashRowTypes[0].part2 = 7;
    }
    gLastCountdownNumber = -1;
}

// Frees the center box art, the digit font, the lap title layout and the other dashboard art, fonts and resources.
void FreeDashHelper(void) {
    if (gDashCenterBox.art) {
        gArtForget(gDashCenterBox.art);
    }
    gDashCenterBox.art = 0;
    ReleaseGTextFont(gDashDigitFont);
    gDashDigitFont = 0;
    if (gDashLapTitleLayout) {
        delete gDashLapTitleLayout;
    }
    gDashLapTitleLayout = 0;
    FreeDashUIElemsArt();
    FreeReplayButtonArt();
    FreeDashArtFonts();
    UnloadHelpArrow();
    FreeDashRowArt();
    FreeCountdownAssets();
    FreeNiceBoxArt();
}

// Shows numbers for (0.01, 3] seconds to green and GO for (-1.5, 0.01]. Cues play on changes to a number or GO.
void UpdateDashHelper(void) { DrawGoText(); }

// Draws the continue button's background: a square piece (part 4) the height of the replay button art times scale,
// plus 10, and a stretched piece (part 5) 640 wide after it.
void DrawContinueBackground(f32 x, f32 y, f32 scale) {
    f32 size;
    f32 bx;
    y += 1.0f;
    f32 h0 = GetArtHeight(gReplayButtonArt, 4);
    f32 h = h0 * scale;
    f32 half = h / 2.0f;
    size = 10.0f + h;
    f32 by = 5.0f + (y + half);
    bx = x - 5.0f;
    DrawSpriteWithSize(gDashUIElemsArt, 4, bx, by, size, size);
    DrawSpriteWithSize(gDashUIElemsArt, 5, bx + size, by, 640.0f, size);
}

// Draws the text centered at the top of the dashboard in the first font (35 high), over the two background pictures of
// the interlude art, with a black shadow 2 to the right and 2 down.
void DrawCenteredTextWithBackground(const char* text) {
    f32 scale = 35.0f / GetGTextFontHeight(gDashFont);
    f32 x = GetCenterX();
    f32 y = GetDashScreenTop();
    if (gInterludeTextArt) {
        f32 w0 = GetPictureWidth(gInterludeTextArt, 0);
        f32 bx = x - 0.5f * (w0 + GetPictureWidth(gInterludeTextArt, 1));
        f32 by = y - 17.5f + 0.5f * GetArtHeight(gInterludeTextArt, 0);
        DrawSpriteWithSize(gInterludeTextArt, 0, bx, by, 0.0f, 0.0f);
        DrawSpriteWithSize(gInterludeTextArt, 1, bx + w0, by, 0.0f, 0.0f);
    }
    PrintFormattedText(gDashFont, 0xFF000000, kJustCenter | kJustTop, 2.0f + x, y - 2.0f, 0.0f, scale, 1.0f, "%s",
                       text);
    PrintFormattedText(gDashFont, -1, kJustCenter | kJustTop, x, y, 0.0f, scale, 1.0f, "%s", text);
}

// Draws the text centered 13 above the screen bottom, 27 high, in the second font, on a dark box 14 wider than it with
// a picture at each end, with a black shadow 1 right and 1 down.
void DrawBottomCenteredText(const char* text) {
    f32 scale = 27.0f / GetGTextFontHeight(gDashFont2);
    f32 x = GetCenterX();
    f32 y = 13.0f + GetScreenBottom();
    f32 w = scale * CalculateTextWidth(gDashFont2, text, 1.0f);
    f32 bx = x - 0.5f * w;
    DrawDashSolidRect(0x66000000, bx - 7.0f, 13.0f + y, 14.0f + w, 26.0f);
    if (gInterludeTextArt) {
        f32 by = y + 0.5f * GetArtHeight(gInterludeTextArt, 2);
        DrawSpriteWithSize(gInterludeTextArt, 2, bx - GetPictureWidth(gInterludeTextArt, 2) - 7.0f, by, 0.0f, 0.0f);
        DrawSpriteWithSize(gInterludeTextArt, 2, 7.0f + (bx + w), by, 0.0f, 0.0f);
    }
    f32 ty = 2.0f + y;
    PrintFormattedText(gDashFont2, 0xFF000000, kJustCenter | kJustMiddle, 1.0f + x, ty - 1.0f, 0.0f, scale, 1.0f, "%s",
                       text);
    PrintFormattedText(gDashFont2, -1, kJustCenter | kJustMiddle, x, ty, 0.0f, scale, 1.0f, "%s", text);
}

// Formats the text and queues it to draw (scale times 0.7333).
void DrawFormattedString(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    QueueText(buf, color, just, 0, x, y, 11.0f / 15.0f * scale);
}

// Formats the text and queues it twice: in black (the color's alpha only) 2 right and 2 down, then in the color.
void DrawColoredTextWithShadow(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    QueueText(buf, color & 0xFF000000, just, 0, 2.0f + x, y - 2.0f, 11.0f / 15.0f * scale);
    QueueText(buf, color, just, 0, x, y, 11.0f / 15.0f * scale);
}

// Formats the text and draws it now in the dashboard text font.
void FormatAndPrintText(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    DrawColoredText(buf, gDashTextFont, x, y, color, just, 11.0f / 15.0f * scale, 0.0f, 1.0f);
}

// Formats the text and prints it in the digit font (nothing without that font); the length check of 512 comes after
// the formatting, so it cannot stop an overflow.
void DrawFormattedTextElement(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    if (gDashDigitFont) {
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("dashhelper: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        PrintFormattedText(gDashDigitFont, color, just, x, y, 0.0f, scale, 1.0f, "%s", buf);
    }
}

// Formats the text and queues it wrapped to the width w, in the dashboard text font (the lines are drawn later).
void DrawFormattedText(f32 scale, u32 color, int just, f32 x, f32 y, f32 w, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    DrawWrappedText(buf, gDashTextFont, color, just, 1, x, y, w, 11.0f / 15.0f * scale, 0.0f, 1.0f);
}

// Formats the text and draws it in the big text font.
void DrawFormattedColoredText(f32 scale, u32 color, int just, f32 x, f32 y, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    DrawColoredText(buf, gDashBigTextFont, x, y, color, just, scale, 0.0f, 1.0f);
}

// Draws a message in a bevelled dark box around the text at the player's view center (with 2 or fewer players the box
// is bigger and 40 lower).
void DrawPlayerMessageBox(const char* text, int player) {
    int many = LeagueGetPlayerCount() > 2;
    f32 scale = many ? 1.0f : 1.2f;
    f32 w = 10.0f + CalculateDashTextWidth(text, scale);
    f32 h = many ? 23.0f : 26.0f;
    f32 x = -w / 2 + GetPlayerViewCenterX(player);
    f32 cx = GetPlayerViewCenterX(player);
    f32 y = (many ? 0 : -40) + GetPlayerViewCenterY(player);
    QueueColoredRectangle(x, y, w, h, 0x90000000);
    QueueHorizontalBevelLine(x, 1.0f + y, 1.0f + w);
    QueueVerticalBevelLine(x + w, y, h);
    QueueHorizontalBevelLine(x, y - h, 1.0f + w);
    QueueVerticalBevelLine(x, y, h);
    DrawFormattedString(scale, -1, kJustCenter | kJustTop, cx, y, text);
}

// Unused impaired-car message. Would wrap center rows as type 13 and ignore the player argument.
void ShowMessageText(const char* text, int) { WrapAndAddTextRows(text, 13); }

// Unused: no physics message requests this label. For a point projected inside
// the current view, drop fractional pixels and use the coordinates on a 640 by 480
// layout. Center a dark box on the point. Measure the label at dashboard size 16,
// adding 14 layout pixels to the width and six to the height. Center the text at
// the usual dashboard size on the box's upper left corner, leaving part of the text
// above the box and part to its left.
void DrawTextWithBackground(int x, int y, const char* text) {
    f32 w = 14.0f + CalculateTextWidthForSize(16, text);
    f32 h = 6.0f + ScaleDashTextSize(16);
    f32 bx = (x - 320.0f) - w / 2;
    f32 by = (240.0f - y) + h / 2;
    QueueColoredRectangle(bx, by, w, h, 0x80000000);
    DrawFormattedString(GetTextScaleForSize(gDashTextHeight), -1, kJustCenter | kJustMiddle, bx, by, "%s", text);
}

// Scales the dash font's text width by the requested size over the dash text height and returns an integer.
int CalculateTextWidthForSize(int size, const char* text) {
    return size * CalculateTextWidth(gDashTextFont, text, 1.0f) / gDashTextHeight;
}

// Returns the dash font's measured width multiplied by the supplied scale and 11 over 15.
f32 CalculateDashTextWidth(const char* text, f32 scale) {
    return 11.0f / 15.0f * (scale * CalculateTextWidth(gDashTextFont, text, 1.0f));
}

// Unused mode 21 hover test. Returns eleven fifteenths of the scaled dashboard font height.
f32 GetDashTextHeight(f32 scale) { return 11.0f / 15.0f * (scale * GetGTextFontHeight(gDashTextFont)); }

// Unused physics debug text. Would scale size 16 by the font height over the dashboard line height for its box.
int ScaleDashTextSize(int size) { return size * GetGTextFontHeight(gDashTextFont) / gDashTextHeight; }

// Unused debug text scale. Its caller passes the dashboard line height itself, giving a scale of one.
f32 GetTextScaleForSize(int size) { return (f32)size / (f32)gDashTextHeight; }

// Draws a rectangle of one color.
void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h) {
    BeginDashTexDraw();
    DrawGradientRectangle(x, y, w, h, color, color);
    EndDashTexDraw();
}

// Draws a rectangle that goes from color0 on its left to color1 on its right; y is its top, and it extends h down.
void DrawGradientRectangle(f32 x, f32 y, f32 w, f32 h, u32 color0, u32 color1) {
    TVtx vertices[4] ALIGN(16);
    SetUIVertex(&vertices[0], color0, x, y, 1.0f, 0.0f, 0.0f);
    SetUIVertex(&vertices[1], color1, x + w, y, 1.0f, 0.0f, 0.0f);
    SetUIVertex(&vertices[2], color0, x, y - h, 1.0f, 0.0f, 0.0f);
    SetUIVertex(&vertices[3], color1, x + w, y - h, 1.0f, 0.0f, 0.0f);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
}

// Begins a world draw with texture -1 for one solid rectangle. The queued rectangle path stays empty.
void BeginDashTexDraw(void) { BeginTexturedDrawWorld(-1); }

// Ends the solid rectangle draw after one quad. The unused batch path would end once before clearing the count.
void EndDashTexDraw(void) { EndTexturedDraw(); }

// Queues a rectangle to draw later (up to 256 are kept; more are ignored).
void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color) {
    QueuedRect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    rect.color0 = color;
    rect.color1 = color;
    if (gQueuedRectangleCount < 256) {
        gQueuedRectangles[gQueuedRectangleCount++] = rect;
    }
}

// Draws the queued rectangles and empties the queue.
void DrawQueuedRectangles(void) {
    if (gQueuedRectangleCount > 0) {
        BeginDashTexDraw();
        for (int i = 0; i < gQueuedRectangleCount; i++) {
            QueuedRect* rect = &gQueuedRectangles[i];
            DrawGradientRectangle(rect->x, rect->y, rect->w, rect->h, rect->color0, rect->color1);
        }
        EndDashTexDraw();
        gQueuedRectangleCount = 0;
    }
}

// Unused: only unused message boxes ask for this. It would queue a horizontal bevel: a light strip one pixel high
// at the given position and a dark one a pixel lower and a pixel to the right, if the queue has room for both.
void QueueHorizontalBevelLine(f32 x, f32 y, f32 w) {
    if (gQueuedRectangleCount < 255) {
        QueuedRect light_rect = {x, y, w, 1.0f, gDashBevelLight, gDashBevelLight};
        gQueuedRectangles[gQueuedRectangleCount++] = light_rect;
        QueuedRect dark_rect = {1.0f + x, y - 1.0f, w, 1.0f, gDashBevelDark, gDashBevelDark};
        gQueuedRectangles[gQueuedRectangleCount++] = dark_rect;
    }
}

// Queues a 1 wide bevel line: a light one at the position and a dark one 1 lower and 1 right.
void QueueVerticalBevelLine(f32 x, f32 y, f32 h) {
    if (gQueuedRectangleCount < 255) {
        QueuedRect light_rect = {x, y, 1.0f, h, gDashBevelLight, gDashBevelLight};
        gQueuedRectangles[gQueuedRectangleCount++] = light_rect;
        QueuedRect dark_rect = {1.0f + x, y - 1.0f, 1.0f, h, gDashBevelDark, gDashBevelDark};
        gQueuedRectangles[gQueuedRectangleCount++] = dark_rect;
    }
}

// Draws the art's part at its own size, or stretched to w by h when either is not 0.
void DrawSpriteWithSize(gArtSet* art, int part, f32 x, f32 y, f32 w, f32 h) {
    if (0.0f == w && 0.0f == h) {
        DrawArtPictureAtPosition(art, part, x, y, 1.0f);
    } else {
        DrawArtPictureRect(art, x, y, 1.0f, w, h, part, -1);
    }
}

void ClearDashLeftRows(void);
void ClearDashRightRows(void);
void ClearDashCenterRows(void);

// Clears the left, right and center rows.
void ClearDashRows(void) {
    ClearDashLeftRows();
    ClearDashRightRows();
    ClearDashCenterRows();
}

// Clears the left row count and keeps the art. The wide flag is only ever set to zero.
void ClearDashLeftRows(void) {
    gDashLeftRows.count = 0;
    gDashLeftRows.wide = 0;
}

// Resets the right count and wide flag without releasing the art. No code adds right rows.
void ClearDashRightRows(void) {
    gDashRightRows.count = 0;
    gDashRightRows.wide = 0;
}

// Clears the center row count and zeros its unused wide flag.
void ClearDashCenterRows(void) {
    gDashCenterRows.count = 0;
    gDashCenterRows.wide = 0;
}

// Unused: would add a row on the left of the dashboard. Only the damage and hit bars ask for one, and no event
// requests those bars. The row would store up to 40 bytes of text, its type, slide position and two values,
// with a third value starting at zero.
// For bars, the two values would set the colored and white widths as percentages. For text, the row
// could use the first value for a color or count, the second to style a count, or both to show a ratio.
void AddDashboardRow(const char* text, s32 a, s32 b, s32 type, f32 slide) {
    DashRow* row = AddRow(&gDashLeftRows);
    strncpy(row->text, text, 40);
    row->text[40] = 0;
    row->a = a;
    row->b = b;
    row->c = 0;
    row->type = type;
    row->slide = slide;
}

// Adds the text as center rows of the type, at most 40 bytes each. Text wider than gDashCenterWrapWidth splits at
// newlines and at the width, backing up to the last space unless the next byte is a newline or the end.
void WrapAndAddTextRows(const char* text, int type) {
    char buf[0x200];
    int n;
    DashRow* row;
    f32 wrap = gDashCenterWrapWidth;
    f32 scale = GetCenterItemScale(type);
    if (CalculateDashTextWidth(text, scale) > wrap) {
        while (*text) {
            memset(buf, 0, sizeof(buf));
            n = 0;
            int space = -1;
            while (*text && *text != '\n' && CalculateDashTextWidth(buf, scale) < wrap) {
                if (*text == ' ') {
                    space = n;
                }
                buf[n++] = *text++;
            }
            if (*text == '\n') {
                text++;
            } else if (*text && space >= 0) {
                buf[space] = 0;
                text -= n - space - 1;
            }
            row = AddRow(&gDashCenterRows);
            strncpy(row->text, buf, 40);
            row->text[40] = 0;
            row->a = 0;
            row->b = 0;
            row->c = 0;
            row->type = type;
            row->slide = 1.0f;
        }
    } else {
        row = AddRow(&gDashCenterRows);
        strncpy(row->text, text, 40);
        row->text[40] = 0;
        row->a = 0;
        row->b = 0;
        row->c = 0;
        row->type = type;
        row->slide = 1.0f;
    }
}

// The same as AddDashboardRow, with c given.
void AddDashboardRowC(const char* text, s32 a, s32 b, s32 c, s32 type, f32 slide) {
    DashRow* row = AddRow(&gDashLeftRows);
    strncpy(row->text, text, 40);
    row->text[40] = 0;
    row->a = a;
    row->b = b;
    row->type = type;
    row->slide = slide;
    row->c = c;
}

// Runs but does nothing: the player has no left, right or center rows to draw.
void DrawPlayerDashRows(int player) {
    DrawDashLeftRows(player);
    DrawDashRightRows(player);
    DrawCenterTextRows(player);
}

// Unused nine-slice draw. The tutorial popup supplies its own draw callback and mode 21 never runs.
void DrawNiceBox(u32 color, f32 x, f32 y, f32 w, f32 h) { DrawNineSliceBox(color, x, y, w, h, gNiceBoxArt); }

// Draws a nine-slice box in color from the art's pictures 0 to 8, (x, y) its top left and w by h: corners 0 to 3 at
// their size, edges 4 to 7 stretched between them, 8 filling the middle.
void DrawNineSliceBox(u32 color, f32 x, f32 y, f32 w, f32 h, gArtSet* art) {
    V2 pos;

    f32 pw = GetPictureWidth(art, 0);
    f32 b = GetArtHeight(art, 0);
    pos.x = x;
    pos.y = y;
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, b, 0, color);

    pw = GetPictureWidth(art, 1);
    pos.x = x + w - pw;
    pos.y = y;
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, GetArtHeight(art, 1), 1, color);

    pw = GetPictureWidth(art, 2);
    b = GetArtHeight(art, 2);
    pos.x = x;
    pos.y = b + (y - h);
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, GetArtHeight(art, 2), 2, color);

    pw = GetPictureWidth(art, 3);
    pos.x = x + w - pw;
    b = GetArtHeight(art, 3);
    pos.y = b + (y - h);
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, GetArtHeight(art, 3), 3, color);

    f32 a = GetPictureWidth(art, 0);
    pos.x = x + a;
    pos.y = y;
    pw = w - (a + GetPictureWidth(art, 1));
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, GetArtHeight(art, 0), 4, color);

    a = GetPictureWidth(art, 2);
    pos.x = x + a;
    pw = w - (a + GetPictureWidth(art, 3));
    b = GetArtHeight(art, 2);
    pos.y = b + (y - h);
    f32 height = b;
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, height, 5, color);

    pw = GetPictureWidth(art, 0);
    a = GetArtHeight(art, 0);
    pos.x = x;
    pos.y = y - a;
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, h - (a + GetArtHeight(art, 2)), 6, color);

    pw = GetPictureWidth(art, 1);
    pos.x = x + w - pw;
    a = GetArtHeight(art, 1);
    pos.y = y - a;
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, h - (a + GetArtHeight(art, 3)), 7, color);

    a = GetPictureWidth(art, 0);
    pos.x = x + a;
    pw = w - a - GetPictureWidth(art, 1);
    b = GetArtHeight(art, 0);
    pos.y = y - b;
    DrawArtPictureRect(art, pos.x, pos.y, 0.0f, pw, h - b - GetArtHeight(art, 2), 8, color);
}

// DrawOverlayArc uses pairs of points on the outer and inner edges
// to build a textured strip.
void DrawArcSegment(u32 color, int segs, s32 tex, f32 x, f32 y, f32 outerRadius, f32 innerRadius, f32 start, f32 step,
                    f32 u0, f32 v0, f32 u1, f32 v1) {
    V2 d;
    V2 p;
    f32 sn;
    f32 c;
    f32 s;
    f32 px;
    f32 ratio;
    int i;

    if (segs <= 0) {
        return;
    }
    BeginTexturedDrawWithMatrix(tex, &GetTopUIContext()->xf);
    BeginTriStrip(segs * 4);
    sn = sin(start);
    d.x = cos(start);
    ratio = innerRadius / outerRadius;
    d.y = sn;
    p.x = d.x * outerRadius;
    p.y = d.y * outerRadius;
    f32 u = Lerp(u0, u1, ArcU(d.x));
    f32 t = Lerp(v0, v1, ArcV(d.y));
    AddStripVertex(x + p.x, y + p.y, 0.0f, u, t, color, 0);
    u = Lerp(u0, u1, ArcU(ratio * d.x));
    t = Lerp(v0, v1, ArcV(ratio * d.y));
    AddStripVertex(x + ratio * p.x, y + ratio * p.y, 0.0f, u, t, color, 0);
    for (i = 0; i < segs; i++) {
        px = p.x;
        c = cos(step);
        s = sin(step);
        p.x = p.x * c - p.y * s;
        p.y = px * s + p.y * c;
        px = d.x;
        c = cos(step);
        s = sin(step);
        d.x = d.x * c - d.y * s;
        d.y = px * s + d.y * c;
        u = Lerp(u0, u1, ArcU(d.x));
        t = Lerp(v0, v1, ArcV(d.y));
        AddStripVertex(x + p.x, y + p.y, 0.0f, u, t, color, 1);
        u = Lerp(u0, u1, ArcU(ratio * d.x));
        t = Lerp(v0, v1, ArcV(ratio * d.y));
        AddStripVertex(x + ratio * p.x, y + ratio * p.y, 0.0f, u, t, color, 1);
    }
    EndTriStrip();
    EndTexturedDraw();
}

// Draws queued dashboard rectangles first, then flushes the in-game text queue.
void FlushDashDrawing(void) {
    DrawQueuedRectangles();
    FlushIngameText();
}

// Discards the queued dashboard rectangles and in-game text without drawing them.
void ClearDashDrawing(void) {
    gQueuedRectangleCount = 0;
    ClearIngameText();
}

// Calculate each player's dashboard edges, center and margins within that player's
// view. Keep separate bounds for the whole screen. Solo uses one full view. Versus
// stacks two full-width views with no margin between them. Widescreen and letterbox
// extend the side bounds beyond the normal layout.
// Unused by the player menus: starting a race directly with three or four players
// would divide the screen into quarters with a five-pixel margin on each side of
// the vertical split. The game also saves a second set of screen bounds for all
// player counts but never reads those bounds.
void SetScreenViewports(int n) {
    int left;
    int right;
    int top;
    int bottom;
    ScreenBox views[4];
    int rows;

    gDashViewCount = n;
    CalculateScreenMargins(&top, &bottom, &left, &right);
    f32 l = left;
    f32 r = right;
    f32 t = top;
    f32 b = bottom;
    // Split the safe-area margins into 1 full-screen, 2 stacked, or 4 quadrant view boxes.
    if (n == 1) {
        views[0].top = t;
        views[0].bottom = b;
        views[0].left = l;
        views[0].right = r;
        views[0].width = 320.0f;
    } else if (n == 2) {
        views[0].top = t;
        views[0].bottom = 0.0f;
        views[0].left = l;
        views[0].right = r;
        views[1].top = 0.0f;
        views[1].bottom = b;
        views[1].left = l;
        views[1].right = r;
        views[0].width = 320.0f;
        views[1].width = 320.0f;
    } else {
        views[0].top = t;
        views[0].bottom = 0.0f;
        views[0].left = l;
        views[0].right = 5.0f;
        views[1].top = t;
        views[1].bottom = 0.0f;
        views[1].left = 5.0f;
        views[1].right = r;
        views[2].top = 0.0f;
        views[2].bottom = b;
        views[2].left = l;
        views[2].right = 5.0f;
        views[3].top = 0.0f;
        views[3].bottom = b;
        views[3].left = 5.0f;
        views[3].right = r;
        views[0].width = (5.0f - l) / 2;
        views[1].width = (r - 5.0f) / 2;
        views[2].width = (5.0f - l) / 2;
        views[3].width = (r - 5.0f) / 2;
    }
    gDashScreenBox.top = 240.0f - t;
    gDashScreenBox.bottom = -240.0f + b;
    gDashScreenBox.left = -320.0f + l;
    gDashScreenBox.right = 320.0f - r;
    if (n < 3) {
        gDashViewScreenBox = gDashScreenBox;
    } else {
        gDashViewScreenBox.top = 120.0f - t;
        gDashViewScreenBox.bottom = -120.0f + b;
        gDashViewScreenBox.left = -160.0f + l;
        gDashViewScreenBox.right = 160.0f - r;
    }
    int cnt = gDashViewCount;
    rows = ((cnt > 1) + 1) * 2;
    int cols = ((cnt > 2) + 1) * 2;
    // Convert each view box into centered HUD bounds and store its layout and center point.
    for (int i = 0; i < cnt; i++) {
        gPlayerViewLayouts[i].top = 480.0f / rows - views[i].top;
        gPlayerViewLayouts[i].bottom = -480.0f / rows + views[i].bottom;
        gPlayerViewLayouts[i].left = -640.0f / cols + views[i].left;
        gPlayerViewLayouts[i].right = 640.0f / cols - views[i].right;
        gPlayerViewLayouts[i].centerX = (gPlayerViewLayouts[i].left + gPlayerViewLayouts[i].right) / 2;
        gPlayerViewLayouts[i].centerY = (gPlayerViewLayouts[i].top + gPlayerViewLayouts[i].bottom) / 2;
        gPlayerViewMargins[i] = views[i];
    }
    gScreenViewportsSet = 1;
}

// Returns the inset top of a player view. Side rows stay empty, the score is hidden and center rows go unfilled.
f32 GetPlayerViewTop(int player) { return gPlayerViewLayouts[player].top; }

// Unused left-row anchor. No shipped overlay flags supply the rows that would read this inset player edge.
f32 GetPlayerViewLeft(int player) { return gPlayerViewLayouts[player].left; }

// Unused player right edge. Right rows stay empty and the score switch stays off.
f32 GetPlayerViewRight(int player) { return gPlayerViewLayouts[player].right; }

// Returns the view's horizontal midpoint. The prompt, warning and center-row paths that reference it are unused.
f32 GetPlayerViewCenterX(int player) { return gPlayerViewLayouts[player].centerX; }

// Unused view midpoint for player message boxes and split-screen center text. Neither path receives a message.
f32 GetPlayerViewCenterY(int player) { return gPlayerViewLayouts[player].centerY; }

// Unused full-screen left edge. Neither side gets rows and no shipped event selects the fallback times page.
f32 GetScreenLeft(void) { return gDashScreenBox.left; }

// Unused closure prompt. Would place Continue 132 units inside the full dashboard's right edge.
f32 GetDashScreenRight(void) { return gDashScreenBox.right; }

// Unused inset top edge. The interlude would put its title here, but the physics flag that starts it stays clear.
f32 GetDashScreenTop(void) { return gDashScreenBox.top; }

// Unused inset bottom edge. The interlude would center the strip 13 units above it and the caption 15 units above it.
f32 GetScreenBottom(void) { return gDashScreenBox.bottom; }

// Runs but does nothing: the results menu asks for the midpoint between the inset left and right edges
// of the screen and discards the answer. The dashboard checks for centered text but has no rows to draw,
// so it never asks for this midpoint. The interlude that would use it never starts.
f32 GetCenterX(void) { return (gDashScreenBox.left + gDashScreenBox.right) / 2; }

// Averages the dashboard top and bottom. Results ignores the value and no center rows use the whole-screen branch.
f32 GetScreenCenterY(void) { return (gDashScreenBox.top + gDashScreenBox.bottom) / 2; }

// Unused timer slide margin. No shipped arena sets mask 0x40 to update the lap panel.
f32 GetPlayerViewRightMargin(int player) { return gPlayerViewMargins[player].right; }

// Unused side-row alignment. Both lists stay empty, so neither compares the top margin with its first picture height.
f32 GetPlayerViewTopMargin(int player) { return gPlayerViewMargins[player].top; }

// The width of the widest of the digits 0 to 9 in the dashboard text font (times 0.7333), kept in gDashDigitWidth,
// which nothing reads.
f32 GetMaxDigitWidth(void) {
    f32 max = 0.0f;
    for (int i = 0; i < 10; i++) {
        char buf[8];
        sprintf(buf, "%c", (char)('0' + i));
        f32 w = 11.0f / 15.0f * CalculateTextWidth(gDashTextFont, buf, 1.0f);
        if (w > max) {
            max = w;
        }
    }
    return max;
}

// Creates the shared dashboard sound player with three press and three accept sound slots at race overlay setup.
void CreateDashSoundPlayer(void) { gDashSoundPlayerPtr = new ("DashSoundPlayer") DashSoundPlayer; }

// Deletes the dashboard sound player and clears its global pointer.
void DeleteDashSoundPlayer(void) {
    delete gDashSoundPlayerPtr;
    gDashSoundPlayerPtr = 0;
}

// Plays the next of the three copies of the row's sound and advances the turn index both rows share.
static inline void PlayDashSound(int row) {
    DashSoundPlayer* p = gDashSoundPlayerPtr;
    GameSound* sound = p->sounds[row][p->index];
    if (sound) {
        sound->Play();
        if (++p->index >= 3) {
            p->index = 0;
        }
    }
}

// Plays the current rd_press.sfx copy if present. Only then does the index shared with PlayDashAcceptSound
// advance to the next of three slots.
void PlayDashPressSound(void) { PlayDashSound(0); }

// Plays the dashboard's "rd_accept.sfx" on the next of its three copies (the turn index is shared with
// PlayDashPressSound).
void PlayDashAcceptSound(void) { PlayDashSound(1); }

// Applies effects_volume to each available press and accept sound on every volume panel update and save.
void UpdateDashSoundVolume(void) { gDashSoundPlayerPtr->UpdateVolume(); }

// Writes value with its ordinal suffix (FormatOrdinal) to out and returns out.
char* FormatIntegerWithSuffix(s32 value, char* out) {
    struct {
        char text[20];
        // Set from GetOrdinalSuffix and never read: only text is copied to out.
        const char* suffix;
    } num;
    FormatOrdinal(num.text, sizeof(num.text), value);
    num.suffix = GetOrdinalSuffix(value);
    strcpy(out, num.text);
    return out;
}
