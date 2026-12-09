// Dash helper (0x8000DFA8-0x800123EC, "dashhelper" in its warning): the race HUD toolkit - the left,
// right and centre text-row lists, the 3-2-1-GO countdown, text/rect/line/nine-slice drawing helpers,
// the per-view screen layout and the menu sound player. Names are guesses.
#include <stdarg.h>
#include <math.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/sound.h"
#include "game/textelem.h"
#include "game/ilayout.h"
#include "game/raceprog.h"
#include "game/dashhelper.h"

const f32 kBarWidth = 89;
const f32 kBarHeight = 17;

void* operator new(size_t size, const char* tag);

// Saves the viewport and sets a new one; the destructor restores it (mrender.cpp).
#include "game/viewport.h"

// One row of a text-row list (0x40 bytes).
struct DashRow {
    char text[0x2C];  // offset 0x0
    s32 a;            // offset 0x2C
    s32 b;            // offset 0x30
    s32 c;            // offset 0x34
    s32 type;         // offset 0x38
    f32 slide;        // offset 0x3C
};

struct DashRowList {
    gArtSet* art;            // offset 0x0
    u8 wide;            // offset 0x4
    DashRow rows[10];   // offset 0x8
    s32 count;          // offset 0x288
};

struct DashRowType {
    s32 id;
    s32 part;
    s32 part2;
};

struct QueuedRect {
    f32 x;
    f32 y;
    f32 w;
    f32 h;
    u32 color0;
    u32 color1;
};

struct ScreenBox {
    f32 top;     // offset 0x0
    f32 left;    // offset 0x4
    f32 right;   // offset 0x8
    f32 bottom;  // offset 0xC
    f32 width;   // offset 0x10
};

struct ViewLayout {
    f32 top;      // offset 0x0
    f32 left;     // offset 0x4
    f32 right;    // offset 0x8
    f32 bottom;   // offset 0xC
    f32 centerX;  // offset 0x10
    f32 centerY;  // offset 0x14
};

#include "game/vertex.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/clamp01.h"

extern "C" {
int sprintf(char* buf, const char* fmt, ...);
int vsprintf(char* buf, const char* fmt, va_list args);
char* strncpy(char* dst, const char* src, size_t n);
char* strcpy(char* dst, const char* src);
size_t strlen(const char* s);
void* memset(void* p, int c, size_t n);
double fmod(double x, double y);
double ceil(double x);
double sin(double x);
double cos(double x);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void DebugPrint(const char* fmt, ...);  // debug print
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);
f32 GetWorldTime(void);
int GetViewCount(void);
int LoadTextFont(const char* font);  // gtext.cpp: returns the loaded font (GTextFont*)
void FreeTextBuffer(void);
int GetGTextFontHeight(int font);
int gTextGetFont(const char* name);
void ReleaseGTextFont(int font);
f32 CalculateTextWidth(int font, const char* text, f32 scale);
void QueueText(const char* text, u32 color, int flags, int unk, f32 x, f32 y, f32 scale);
void DrawColoredText(const char* text, int font, f32 x, f32 y, u32 color, int flags, f32 scale, f32 z, f32 alpha);
void DrawWrappedText(const char* text, int font, u32 color, int flags, int wrap, f32 x, f32 y, f32 w, f32 scale, f32 z, f32 alpha);
void PrintFormattedText(int font, u32 color, int flags, const char* fmt, f32 x, f32 y, f32 z, f32 scale,
                 f32 alpha, ...);
int mrModelLoad(const char* name, int a, int b);
void mrModelUnload(int model);
GameSound* CreateSound2D(const char* name, int flags);
ILayout* LoadOverlayLayout(const char* name);
const char* fn_80131268(const char* key);
void SetOutlineColor(u32 color);
void SetDefaultOutlineColor(void);
void DrawBlendedColoredTextElement(TextElem* a, TextElem* b, const char* fmt, f32 t, ...);
int fn_80137C74(void);
void SetUIVertex(Vertex* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
void fn_802C8DB8(Vertex* v, int nv, const u16* idx, int ni);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
int GetTopUIContext(void);
void BeginTexturedDrawWithMatrix(s32 tex, int unk);
void BeginTriStrip(int n);
void AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int back);
void EndTriStrip(void);
void RenderTextWithOutline(void);
void ClearIngameText(void);
void CalculateScreenMargins(int* top, int* bottom, int* left, int* right);
void GetOrSetOptionFloat(int type, const char* name, f32* out);
void FormatOrdinal(char* buf, int size, s32 value);
const char* GetOrdinalSuffix(s32 value);

f32 GetDashScreenTop(void);
f32 GetPlayerViewTop(int player);
f32 GetPlayerViewTopEdge(int player);
f32 GetScreenLeft(void);
f32 GetDashViewLeft(int player);
f32 GetPlayerViewRight(int player);
f32 GetPlayerViewCenterX(int player);
f32 GetPlayerViewCenterY(int player);
f32 GetCenterX(void);
f32 GetScreenCenterY(void);
f32 GetScreenBottom(void);
f32 GetMaxDigitWidth(void);
void DrawColoredTextWithShadow(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
void DrawFormattedString(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
f32 CalculateDashTextWidth(const char* text, f32 scale);
void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h);
void DrawGradientRectangle(f32 x, f32 y, f32 w, f32 h, u32 color0, u32 color1);
void fn_80010B74(void);
void fn_80010B7C(void);
void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color);
void QueueDashHorizontalLine(f32 x, f32 y, f32 w);
void QueueVerticalBevelLine(f32 x, f32 y, f32 h);
void WrapAndAddTextRows(const char* text, int type);
int CalculateTextWidthForSize(int size, const char* text);
int ScaleDashTextSize(int size);
f32 GetTextScaleForSize(int size);
char* FormatIntegerWithSuffix(s32 value, char* out);
void DrawGoText(void);
void DrawQueuedRectangles(void);

extern s32 gScreenWidth;
extern s32 gScreenHeight;
}

// Art box with eight measured parts (init_box_info).
class BoxInfo {
public:
    BoxInfo(void) { art = 0; }
    ~BoxInfo(void) {
        if (art) {
            gArtForget(art);
        }
        art = 0;
    }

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
            i = n < 8 ? n : 8;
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

    f32 margin[4];  // offset 0x0
    struct {
        f32 w;
        f32 h;
    } parts[8];  // offset 0x10
    gArtSet* art;     // offset 0x50
    u32 color;   // offset 0x54
};

int GetNumPlayers(void);

class DashSoundPlayer {
public:
    DashSoundPlayer(void) {
        int i;
        int j;
        index = 0;
        for (i = 0; i < 3; i++) {
            sounds[0][i] = CreateSound2D("rd_press.sfx", 0);
        }
        for (j = 0; j < 3; j++) {
            sounds[1][j] = CreateSound2D("rd_accept.sfx", 0);
        }
        UpdateVolume();
    }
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

    s32 index;            // offset 0x0
    GameSound* sounds[2][3];  // offset 0x4
};

extern "C" {

// DUMP_DATA gDashRowTypes {s32,s32,s32} count=11
DashRowType gDashRowTypes[11] = {
#include "dumpdata/gDashRowTypes.inc"
};

}  // extern "C"

extern "C" {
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
ScreenBox gPlayerViewBoxes[4];
ViewLayout gPlayerViewLayouts[4];
DashRowList gDashLeftRows;  // left rows
DashRowList gDashRightRows;  // right rows
DashRowList gDashCenterRows;  // centre rows
BoxInfo gDashCenterBox;

int gDashTextFont;  // font
int gDashDigitFont;  // digit font
int gDashBigTextFont;  // big text font
f32 gDashDigitWidth;  // digit width
s32 gDashViewCount;  // number of views
u8 gScreenViewportsSet;
s32 gQueuedRectangleCount;  // queued rects
DashSoundPlayer* gDashSoundPlayerPtr;
ILayout* gDashLapTitleLayout;
GameSound* gDashCountdownLowSound;
GameSound* gDashCountdownHighSound;
gArtSet* gDashCountdownArt;
gArtSet* gDashFontArt;
int gDashFont;
int gDashFont2;
gArtSet* gReplayButtonArt;
gArtSet* gDashUIElemsArt;
gArtSet* gNiceBoxArt;
f32 gDashCenterWrapWidth;  // centre text wrap width


static inline DashRow* AddRow(DashRowList* list) { return &list->rows[list->count++]; }

int GetDashRowPart(int type) { return gDashRowTypes[type].part; }

int GetDashRowPart2(int type) { return gDashRowTypes[type].part2; }

void DrawDashRow(const DashRow* row, u32 color, f32 x, f32 y) {
    if (row->c > 0 && row->type == 9) {
        DrawDashSolidRect(((int)(2.55f * row->c) << 24) | 0xFDB300, x, y + kBarHeight / 2.0f, kBarWidth, kBarHeight);
    }
    DrawDashSolidRect(-1, x, y + kBarHeight / 2.0f, row->b * kBarWidth / 100.0f, kBarHeight);
    DrawDashSolidRect(color, x, y + kBarHeight / 2.0f, row->a * kBarWidth / 100.0f, kBarHeight);
    DrawColoredTextWithShadow(-1, 0x14, "%s", 1.0f, x + kBarWidth / 2.0f, y, row);
}

void DrawSpeedGaugeBar(const DashRow* row, u32 color, f32 x, f32 y) {
    if (row->c > 0 && row->type == 9) {
        DrawDashSolidRect(((int)(2.55f * row->c) << 24) | 0xFDB300, x, y + kBarHeight / 2.0f, kBarWidth, kBarHeight);
    }
    DrawDashSolidRect(-1, x, y + kBarHeight / 2.0f, row->b * kBarWidth / 100.0f, kBarHeight);
    DrawDashSolidRect(color, x, y + kBarHeight / 2.0f, row->a * kBarWidth / 100.0f, kBarHeight);
    DrawColoredTextWithShadow(-1, 0x11, "%s", 1.0f, 4.0f + x, y, row);
}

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

u32 GetDashBarColor(int value) {
    if (value <= 15 && (f32)fmod(GetWorldTime(), 1.0) > 0.5f) {
        return 0xFFFFFFFF;
    }
    if (value <= 40) {
        return 0xFFF70000;
    }
    return value <= 70 ? 0xFFE5A703 : 0xFF278F27;
}

void DrawDashRows(int player) {
    f32 top;
    f32 right;
    DashRow* row;
    u32 barColor;
    int i;

    if (gDashLeftRows.count < 1) {
        return;
    }
    if (player < 0) {
        top = GetDashScreenTop();
    } else {
        top = GetPlayerViewTop(player);
    }
    f32 y = MinF(0.0f, GetPlayerViewTopEdge(player) - GetArtHeight(gDashLeftRows.art, GetDashRowPart(0)));
    y = y + top - 50.0f;
    if (player < 0) {
        right = GetScreenLeft();
    } else {
        right = GetDashViewLeft(player);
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
        f32 x = Lerp(-5.0f, right + w, row->slide) - w;
        GetPictureWidth(gDashLeftRows.art, part2);
        f32 x5 = 5.0f + x;
        f32 xr = x + w - 5.0f;
        f32 x10 = 5.0f + x5;
        f32 ty = 1.0f + (y - h / 2.0f);
        switch (row->type) {
        case 1:
            DrawColoredTextWithShadow(GetDashTextColor(row->a), 0x11, "%s", 1.0f, x10, ty, row);
            break;
        case 2:
        {
            f32 x = x10 + CalculateDashTextWidth("000", 1.0f);
            DrawColoredTextWithShadow(-1, 0x12, "%d", 1.0f, x, ty, row->a);
            DrawColoredTextWithShadow(-1, 0x11, "%s", 1.0f, x10 + CalculateDashTextWidth("000 ", 1.0f), ty, row);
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
            DrawColoredTextWithShadow(GetDashTextColor(row->b), 0x11, "%s", 1.0f, x10, ty, row);
            DrawColoredTextWithShadow(GetDashTextColor(row->b), 0x12, "%s", 1.0f, xr - 4.0f, ty, buf);
            break;
        case 4:
            DrawColoredTextWithShadow(-1, 0x11, "%s", 1.0f, x10, ty, row);
            DrawColoredTextWithShadow(-1, 0x12, "%d/%d", 1.0f, xr - 4.0f, ty, row->a, row->b);
            break;
        case 5:
            DrawColoredTextWithShadow(0xFFFFD03F, 0x11, "%s", 1.0f, x10, ty, row);
            if ((f32)fmod(GetWorldTime(), 0.5) > 0.1f) {
                DrawColoredTextWithShadow(0xFFFFD03F, 0x12, "%d/%d", 1.0f, xr - 4.0f, ty, row->a, row->b);
            }
            break;
        case 6:
            DrawDashRow(row, GetDashBarColor(row->a), x5 + pad, ty);
            break;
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

void DrawDashBarRows(int player) {
    f32 right;
    f32 top;
    DashRow* row;
    u32 barColor;
    int i;

    if (gDashRightRows.count < 1) {
        return;
    }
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
    f32 y = MinF(0.0f, GetPlayerViewTopEdge(player) - GetArtHeight(gDashRightRows.art, GetDashRowPart(0)));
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
        switch (row->type) {
        case 1:
            DrawFormattedString(GetDashTextColor(row->a), 0x12, "%s", 1.1f, x9, ty, row);
            break;
        case 2:
            DrawFormattedString(-1, 0x12, "%d %s", 1.4f, x9, ty, row->a, row);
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
            DrawFormattedString(GetDashTextColor(row->b), 0x11, "%s", 1.0f, x9, ty, row);
            DrawFormattedString(GetDashTextColor(row->b), 0x12, "%s", 1.0f, xr - 4.0f, ty, buf);
            break;
        case 4:
            DrawFormattedString(-1, 0x11, "%s", 1.0f, x9, ty, row);
            DrawFormattedString(-1, 0x12, "%d/%d", 1.0f, xr - 4.0f, ty, row->a, row->b);
            break;
        case 5:
            DrawFormattedString(0xFFFFD03F, 0x11, "%s", 1.0f, x9, ty, row);
            if ((f32)fmod(GetWorldTime(), 0.5) > 0.1f) {
                DrawFormattedString(0xFFFFD03F, 0x12, "%d/%d", 1.0f, xr - 4.0f, ty, row->a, row->b);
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
            DrawSpeedGaugeBar(row, 0xFF2D2DC8, x5, ty);
            break;
        case 10:
            size = 20.0f;
            f32 cy = ty + 0.5f * size;
            DrawFormattedString(GetDashTextColor(row->a), 0x12, "%s", 1.0f, x9, ty, row);
            if (row->b >= 0) {
                DrawSpriteWithSize(gReplayButtonArt, row->b, x9, cy, size, size);
            }
            break;
        }
        maxSlide = MaxF(maxSlide, row->slide);
        y -= h - 1.0f;
    }
    int part = GetDashRowPart(0);
    int part2 = GetDashRowPart2(0);
    GetPictureWidth(gDashRightRows.art, part);
    GetPictureWidth(gDashRightRows.art, part2);
    GetArtHeight(gDashRightRows.art, part);
    f32 sw = gScreenWidth;
}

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
        DrawColoredTextWithShadow(GetCenterItemColor(row->type), 0x14, row->text, scale, x, ty);
        y -= lineH;
    }
}

void LoadDashFonts(const char* font) {
    gDashTextFont = LoadTextFont(font);
    gDashTextHeight = 0.73333335f * GetGTextFontHeight(gDashTextFont);
    gDashDigitWidth = GetMaxDigitWidth();
    gDashBigTextFont = gTextGetFont("bigtext.gtx");
}

void FreeDashText(void) {
    ReleaseGTextFont(gDashBigTextFont);
    FreeTextBuffer();
    gDashTextFont = 0;
}

void LoadDashArrowModel(const char* name) { gHelpArrowModel = mrModelLoad(name, 0, 0); }

void UnloadHelpArrow(void) {
    mrModelUnload(gHelpArrowModel);
    gHelpArrowModel = -1;
}

void LoadStartSounds(const char* name) {
    gDashCountdownArt = gArtGet(name);
    gDashCountdownLowSound = CreateSound2D("321low.sfx", 1);
    gDashCountdownHighSound = CreateSound2D("321high.sfx", 1);
}

void ClearDashboardResources(void) {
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

void LoadDashRowArts(const char* left, const char* right) {
    gDashLeftRows.art = gArtGet(left);
    gDashRightRows.art = gArtGet(right);
}

void FreeDashRowArt(void) {
    if (gDashLeftRows.art) {
        gArtForget(gDashLeftRows.art);
    }
    if (gDashRightRows.art) {
        gArtForget(gDashRightRows.art);
    }
}

void LoadArtFontTextures(const char* art, const char* font, const char* font2) {
    gDashFontArt = gArtGet(art);
    gDashFont = gTextGetFont(font);
    gDashFont2 = gTextGetFont(font2);
}

void FreeDashArtFonts(void) {
    if (gDashFontArt) {
        gArtForget(gDashFontArt);
        gDashFontArt = 0;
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

void LoadDashUIElemsArt(const char* name) { gDashUIElemsArt = gArtGet(name); }

void FreeDashUIElemsArt(void) {
    if (gDashUIElemsArt) {
        gArtForget(gDashUIElemsArt);
        gDashUIElemsArt = 0;
    }
}

void LoadReplayButtonArt(const char* name) { gReplayButtonArt = gArtGet(name); }

void FreeReplayButtonArt(void) {
    if (gReplayButtonArt) {
        gArtForget(gReplayButtonArt);
        gReplayButtonArt = 0;
    }
}

void LoadNiceBoxArt(const char* name) { gNiceBoxArt = gArtGet(name); }

void FreeNiceBoxArt(void) {
    if (gNiceBoxArt) {
        gArtForget(gNiceBoxArt);
        gNiceBoxArt = 0;
    }
}


static inline u32 WithAlpha(u32 color, s32 alpha) { return (color & 0xFFFFFF) | (alpha << 24); }

void DrawGoText(void) {
    Viewport vp(0, 0, gScreenWidth, gScreenHeight);
    f32 t;
    int num;

    t = GetRaceProgress()->time;
    num = -1;
    char text[32] = {0};
    u8 alpha = 255;
    f32 phase = 0.0f;
    if (t > 3.0f) {
    } else if (t > 0.01f && t <= 3.0f) {
        char key[20];
        num = (f32)ceil(t);
        if (num != gLastCountdownNumber) {
            gDashCountdownLowSound->Play();
        }
        phase = num - t;
        SafeSprintf(key, sizeof(key), "BigText:321_GO_%d", num);
        SafeStrCopy(text, fn_80131268(key), sizeof(text));
    } else if (-t < 1.5f) {
        num = 0;
        if (gLastCountdownNumber != 0) {
            gDashCountdownHighSound->Play();
        }
        phase = LerpRange(0.5f, 1.5f, 0.0f, 1.0f, -t);
        f32 left = 1.5f - -t;
        if (left < 0.7f) {
            f32 fade = left / 0.7f;
            alpha *= fade;
        }
        SafeStrCopy(text, fn_80131268("BigText:321_GO_GO"), sizeof(text));
    }
    gLastCountdownNumber = num;
    if (gDashLapTitleLayout) {
        TextElem* in = gDashLapTitleLayout->Find("321GO_in");
        TextElem* out = gDashLapTitleLayout->Find("321GO_out");
        if (in && out) {
            TextElem a;
            a = *in;
            TextElem b = *out;
            a.color = (alpha << 24) | (a.color & 0xFFFFFF);
            b.color = a.color;
            SetOutlineColor(-1);
            DrawBlendedColoredTextElement(&a, &b, "%s", phase, text);
            SetDefaultOutlineColor();
        }
    }
}


static inline f32 ArcU(f32 c) { return Clamp01((c - -1.0f) / 2.0f); }

static inline f32 ArcV(f32 s) { return Clamp01((s - 1.0f) / -2.0f); }

// Stripped from ET; only its constants remain.
void GetArcUV(f32 c, f32 s, f32* u, f32* v) {
    *u = ArcU(c);
    *v = ArcV(s);
}

void LoadDashboardAssets(void) {
    LoadDashArrowModel("hlparrow.mod");
    LoadDashRowArts("left_rows.art", "right_rows.art");
    LoadStartSounds("321go.art");
    LoadArtFontTextures("interlude.art", "uifnt.gtx", "uifnt.gtx");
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
    ClearDashboardResources();
    FreeNiceBoxArt();
}

void UpdateDashHelper(void) { DrawGoText(); }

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

void DrawCenteredTextWithBackground(const char* text) {
    f32 scale = 35.0f / GetGTextFontHeight(gDashFont);
    f32 x = GetCenterX();
    f32 y = GetDashScreenTop();
    if (gDashFontArt) {
        f32 w0 = GetPictureWidth(gDashFontArt, 0);
        f32 bx = x - 0.5f * (w0 + GetPictureWidth(gDashFontArt, 1));
        f32 by = y - 17.5f + 0.5f * GetArtHeight(gDashFontArt, 0);
        DrawSpriteWithSize(gDashFontArt, 0, bx, by, 0.0f, 0.0f);
        DrawSpriteWithSize(gDashFontArt, 1, bx + w0, by, 0.0f, 0.0f);
    }
    PrintFormattedText(gDashFont, 0xFF000000, 12, "%s", 2.0f + x, y - 2.0f, 0.0f, scale, 1.0f, text);
    PrintFormattedText(gDashFont, -1, 12, "%s", x, y, 0.0f, scale, 1.0f, text);
}

void DrawCenteredText(const char* text) {
    f32 scale = 27.0f / GetGTextFontHeight(gDashFont2);
    f32 x = GetCenterX();
    f32 y = 13.0f + GetScreenBottom();
    f32 w = scale * CalculateTextWidth(gDashFont2, text, 1.0f);
    f32 bx = x - 0.5f * w;
    DrawDashSolidRect(0x66000000, bx - 7.0f, 13.0f + y, 14.0f + w, 26.0f);
    if (gDashFontArt) {
        f32 by = y + 0.5f * GetArtHeight(gDashFontArt, 2);
        DrawSpriteWithSize(gDashFontArt, 2, bx - GetPictureWidth(gDashFontArt, 2) - 7.0f, by, 0.0f, 0.0f);
        DrawSpriteWithSize(gDashFontArt, 2, 7.0f + (bx + w), by, 0.0f, 0.0f);
    }
    f32 ty = 2.0f + y;
    PrintFormattedText(gDashFont2, 0xFF000000, 0x14, "%s", 1.0f + x, ty - 1.0f, 0.0f, scale, 1.0f, text);
    PrintFormattedText(gDashFont2, -1, 0x14, "%s", x, ty, 0.0f, scale, 1.0f, text);
}

void DrawFormattedString(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, y);
    vsprintf(buf, fmt, args);
    va_end(args);
    QueueText(buf, color, flags, 0, x, y, 0.73333335f * scale);
}

void DrawColoredTextWithShadow(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, y);
    vsprintf(buf, fmt, args);
    va_end(args);
    QueueText(buf, color & 0xFF000000, flags, 0, 2.0f + x, y - 2.0f, 0.73333335f * scale);
    QueueText(buf, color, flags, 0, x, y, 0.73333335f * scale);
}

void FormatAndPrintText(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    DrawColoredText(buf, gDashTextFont, x, y, color, flags, 0.73333335f * scale, 0.0f, 1.0f);
}

void DrawFormattedTextElement(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...) {
    va_list args;
    char buf[0x200];
    if (gDashDigitFont) {
        va_start(args, y);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("dashhelper: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        PrintFormattedText(gDashDigitFont, color, flags, "%s", x, y, 0.0f, scale, 1.0f, buf);
    }
}

void DrawFormattedText(f32 scale, u32 color, int flags, f32 x, f32 y, f32 w, const char* fmt, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    DrawWrappedText(buf, gDashTextFont, color, flags, 1, x, y, w, 0.73333335f * scale, 0.0f, 1.0f);
}

void DrawFormattedColoredText(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...) {
    va_list args;
    char buf[0x200];
    va_start(args, y);
    vsprintf(buf, fmt, args);
    va_end(args);
    DrawColoredText(buf, gDashBigTextFont, x, y, color, flags, scale, 0.0f, 1.0f);
}

void DrawPlayerNameBox(const char* text, int player) {
    int many = fn_80137C74() > 2;
    f32 scale = many ? 1.0f : 1.2f;
    f32 w = 10.0f + CalculateDashTextWidth(text, scale);
    f32 h = many ? 23.0f : 26.0f;
    f32 x = -w / 2 + GetPlayerViewCenterX(player);
    f32 cx = GetPlayerViewCenterX(player);
    f32 y = (many ? 0 : -40) + GetPlayerViewCenterY(player);
    QueueColoredRectangle(x, y, w, h, 0x90000000);
    QueueDashHorizontalLine(x, 1.0f + y, 1.0f + w);
    QueueVerticalBevelLine(x + w, y, h);
    QueueDashHorizontalLine(x, y - h, 1.0f + w);
    QueueVerticalBevelLine(x, y, h);
    DrawFormattedString(-1, 0xC, text, scale, cx, y);
}

void ShowMessageText(const char* text, int) { WrapAndAddTextRows(text, 13); }

void DrawTextWithBackground(int x, int y, const char* text) {
    f32 w = 14.0f + CalculateTextWidthForSize(16, text);
    f32 h = 6.0f + ScaleDashTextSize(16);
    f32 bx = (x - 320.0f) - w / 2;
    f32 by = (240.0f - y) + h / 2;
    QueueColoredRectangle(bx, by, w, h, 0x80000000);
    DrawFormattedString(-1, 0x14, "%s", GetTextScaleForSize(gDashTextHeight), bx, by, text);
}

int CalculateTextWidthForSize(int size, const char* text) {
    return size * CalculateTextWidth(gDashTextFont, text, 1.0f) / gDashTextHeight;
}

f32 CalculateDashTextWidth(const char* text, f32 scale) {
    return 0.73333335f * (scale * CalculateTextWidth(gDashTextFont, text, 1.0f));
}

f32 GetDashTextHeight(f32 scale) { return 0.73333335f * (scale * GetGTextFontHeight(gDashTextFont)); }

int ScaleDashTextSize(int size) { return size * GetGTextFontHeight(gDashTextFont) / gDashTextHeight; }

f32 GetTextScaleForSize(int size) { return (f32)size / (f32)gDashTextHeight; }

void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h) {
    fn_80010B74();
    DrawGradientRectangle(x, y, w, h, color, color);
    fn_80010B7C();
}

void DrawGradientRectangle(f32 x, f32 y, f32 w, f32 h, u32 color0, u32 color1) {
    Vertex v[4] __attribute__((aligned(16)));
    SetUIVertex(&v[0], color0, x, y, 1.0f, 0.0f, 0.0f);
    SetUIVertex(&v[1], color1, x + w, y, 1.0f, 0.0f, 0.0f);
    SetUIVertex(&v[2], color0, x, y - h, 1.0f, 0.0f, 0.0f);
    SetUIVertex(&v[3], color1, x + w, y - h, 1.0f, 0.0f, 0.0f);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    fn_802C8DB8(v, 4, idx, 6);
}

void fn_80010B74(void) { BeginTexturedDrawWorld(-1); }

void fn_80010B7C(void) { EndTexturedDraw(); }

void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color) {
    QueuedRect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    r.color0 = color;
    r.color1 = color;
    if (gQueuedRectangleCount < 256) {
        gQueuedRectangles[gQueuedRectangleCount++] = r;
    }
}

void DrawQueuedRectangles(void) {
    if (gQueuedRectangleCount > 0) {
        fn_80010B74();
        for (int i = 0; i < gQueuedRectangleCount; i++) {
            QueuedRect* r = &gQueuedRectangles[i];
            DrawGradientRectangle(r->x, r->y, r->w, r->h, r->color0, r->color1);
        }
        fn_80010B7C();
        gQueuedRectangleCount = 0;
    }
}

void QueueDashHorizontalLine(f32 x, f32 y, f32 w) {
    if (gQueuedRectangleCount < 255) {
        QueuedRect a = {x, y, w, 1.0f, gDashBevelLight, gDashBevelLight};
        gQueuedRectangles[gQueuedRectangleCount++] = a;
        QueuedRect b = {1.0f + x, y - 1.0f, w, 1.0f, gDashBevelDark, gDashBevelDark};
        gQueuedRectangles[gQueuedRectangleCount++] = b;
    }
}

void QueueVerticalBevelLine(f32 x, f32 y, f32 h) {
    if (gQueuedRectangleCount < 255) {
        QueuedRect a = {x, y, 1.0f, h, gDashBevelLight, gDashBevelLight};
        gQueuedRectangles[gQueuedRectangleCount++] = a;
        QueuedRect b = {1.0f + x, y - 1.0f, 1.0f, h, gDashBevelDark, gDashBevelDark};
        gQueuedRectangles[gQueuedRectangleCount++] = b;
    }
}

void DrawSpriteWithSize(gArtSet* art, int part, f32 x, f32 y, f32 w, f32 h) {
    if (0.0f == w && 0.0f == h) {
        DrawArtPictureAtPosition(art, part, x, y, 1.0f);
    } else {
        DrawArtPictureRect(art, x, y, 1.0f, w, h, part, -1);
    }
}

void ClearDashLeftRows(void);
void ClearDashRightRows(void);
void ResetCounters(void);

void ClearDashRows(void) {
    ClearDashLeftRows();
    ClearDashRightRows();
    ResetCounters();
}

void ClearDashLeftRows(void) {
    gDashLeftRows.count = 0;
    gDashLeftRows.wide = 0;
}

void ClearDashRightRows(void) {
    gDashRightRows.count = 0;
    gDashRightRows.wide = 0;
}

void ResetCounters(void) {
    gDashCenterRows.count = 0;
    gDashCenterRows.wide = 0;
}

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

void AddDashboardTextRow(const char* text, s32 a, s32 b, s32 c, s32 type, f32 slide) {
    DashRow* row = AddRow(&gDashLeftRows);
    strncpy(row->text, text, 40);
    row->text[40] = 0;
    row->a = a;
    row->b = b;
    row->type = type;
    row->slide = slide;
    row->c = c;
}

void DrawPlayerDashRows(int player) {
    DrawDashRows(player);
    DrawDashBarRows(player);
    DrawCenterTextRows(player);
}

void DrawNiceBox(u32 color, f32 x, f32 y, f32 w, f32 h) { DrawNineSliceBox(color, x, y, w, h, gNiceBoxArt); }

struct Vec2 {
    f32 x;
    f32 y;
};

void DrawNineSliceBox(u32 color, f32 x, f32 y, f32 w, f32 h, gArtSet* art) {
    Vec2 p;

    f32 pw = GetPictureWidth(art, 0);
    f32 b = GetArtHeight(art, 0);
    p.x = x;
    p.y = y;
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, b, 0, color);

    pw = GetPictureWidth(art, 1);
    p.y = y;
    p.x = x + w - pw;
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, GetArtHeight(art, 1), 1, color);

    pw = GetPictureWidth(art, 2);
    b = GetArtHeight(art, 2);
    p.x = x;
    p.y = b + (y - h);
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, GetArtHeight(art, 2), 2, color);

    pw = GetPictureWidth(art, 3);
    p.x = x + w - pw;
    b = GetArtHeight(art, 3);
    p.y = b + (y - h);
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, GetArtHeight(art, 3), 3, color);

    f32 a = GetPictureWidth(art, 0);
    p.y = y;
    p.x = x + a;
    pw = w - (a + GetPictureWidth(art, 1));
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, GetArtHeight(art, 0), 4, color);

    a = GetPictureWidth(art, 2);
    p.x = x + a;
    pw = w - (a + GetPictureWidth(art, 3));
    b = GetArtHeight(art, 2);
    p.y = b + (y - h);
    f32 height = b;
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, height, 5, color);

    pw = GetPictureWidth(art, 0);
    a = GetArtHeight(art, 0);
    p.x = x;
    p.y = y - a;
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, h - (a + GetArtHeight(art, 2)), 6, color);

    pw = GetPictureWidth(art, 1);
    p.x = x + w - pw;
    a = GetArtHeight(art, 1);
    p.y = y - a;
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, h - (a + GetArtHeight(art, 3)), 7, color);

    a = GetPictureWidth(art, 0);
    p.x = x + a;
    pw = w - a - GetPictureWidth(art, 1);
    b = GetArtHeight(art, 0);
    p.y = y - b;
    DrawArtPictureRect(art, p.x, p.y, 0.0f, pw, h - b - GetArtHeight(art, 2), 8, color);
}

static inline void ApplyRotation(Vec2* v, f32 x, f32 c, f32 s) {
    v->x = v->x * c - v->y * s;
    v->y = x * s + v->y * c;
}

static inline void Rotate(Vec2* v, f32 angle) {
    f32 c;
    f32 x = v->x;
    c = cos(angle);
    f32 s = sin(angle);
    ApplyRotation(v, x, c, s);
}


void DrawArcSegment(u32 color, int segs, s32 tex, f32 x, f32 y, f32 w, f32 h, f32 start, f32 step,
                 f32 u0, f32 v0, f32 u1, f32 v1) {
    Vec2 d;
    Vec2 p;
    f32 ratio;
    int i;

    if (segs <= 0) {
        return;
    }
    BeginTexturedDrawWithMatrix(tex, GetTopUIContext());
    BeginTriStrip(segs * 4);
    f32 sn = sin(start);
    d.x = cos(start);
    ratio = h / w;
    d.y = sn;
    p.x = d.x * w;
    p.y = d.y * w;
    f32 u = Lerp(u0, u1, ArcU(d.x));
    f32 t = Lerp(v0, v1, ArcV(d.y));
    AddStripVertex(x + p.x, y + p.y, 0.0f, u, t, color, 0);
    u = Lerp(u0, u1, ArcU(ratio * d.x));
    t = Lerp(v0, v1, ArcV(ratio * d.y));
    AddStripVertex(x + ratio * p.x, y + ratio * p.y, 0.0f, u, t, color, 0);
    for (i = 0; i < segs; i++) {
        const f32 px = p.x;
        const f32 c = cos(step);
        const f32 s = sin(step);
        ApplyRotation(&p, px, c, s);
        Rotate(&d, step);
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

void FlushDashDrawing(void) {
    DrawQueuedRectangles();
    RenderTextWithOutline();
}

void ClearDashDrawing(void) {
    gQueuedRectangleCount = 0;
    ClearIngameText();
}

void SetScreenViewports(int n) {
    int left;
    int right;
    int top;
    int bottom;
    ScreenBox views[4];
    f32 l;
    f32 r;
    f32 t;
    int rows;

    gDashViewCount = n;
    CalculateScreenMargins(&top, &bottom, &left, &right);
    l = left;
    r = right;
    t = top;
    f32 b = bottom;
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
    for (int i = 0; i < cnt; i++) {
        gPlayerViewLayouts[i].top = 480.0f / rows - views[i].top;
        gPlayerViewLayouts[i].bottom = -480.0f / rows + views[i].bottom;
        gPlayerViewLayouts[i].left = -640.0f / cols + views[i].left;
        gPlayerViewLayouts[i].right = 640.0f / cols - views[i].right;
        gPlayerViewLayouts[i].centerX = (gPlayerViewLayouts[i].left + gPlayerViewLayouts[i].right) / 2;
        gPlayerViewLayouts[i].centerY = (gPlayerViewLayouts[i].top + gPlayerViewLayouts[i].bottom) / 2;
        gPlayerViewBoxes[i] = views[i];
    }
    gScreenViewportsSet = 1;
}

f32 GetPlayerViewTop(int player) { return gPlayerViewLayouts[player].top; }

f32 GetDashViewLeft(int player) { return gPlayerViewLayouts[player].left; }

f32 GetPlayerViewRight(int player) { return gPlayerViewLayouts[player].right; }

f32 GetPlayerViewCenterX(int player) { return gPlayerViewLayouts[player].centerX; }

f32 GetPlayerViewCenterY(int player) { return gPlayerViewLayouts[player].centerY; }

f32 GetScreenLeft(void) { return gDashScreenBox.left; }

f32 GetDashScreenRight(void) { return gDashScreenBox.right; }

f32 GetDashScreenTop(void) { return gDashScreenBox.top; }

f32 GetScreenBottom(void) { return gDashScreenBox.bottom; }

f32 GetCenterX(void) { return (gDashScreenBox.left + gDashScreenBox.right) / 2; }

f32 GetScreenCenterY(void) { return (gDashScreenBox.top + gDashScreenBox.bottom) / 2; }

f32 GetPlayerViewBoxRight(int player) { return gPlayerViewBoxes[player].right; }

f32 GetPlayerViewTopEdge(int player) { return gPlayerViewBoxes[player].top; }

f32 GetMaxDigitWidth(void) {
    f32 max = 0.0f;
    for (int i = 0; i < 10; i++) {
        char buf[8];
        sprintf(buf, "%c", (char)('0' + i));
        f32 w = 0.73333335f * CalculateTextWidth(gDashTextFont, buf, 1.0f);
        if (w > max) {
            max = w;
        }
    }
    return max;
}

void CreateDashSoundPlayer(void) { gDashSoundPlayerPtr = new ("DashSoundPlayer") DashSoundPlayer; }

void DeleteDashSoundPlayer(void) {
    delete gDashSoundPlayerPtr;
    gDashSoundPlayerPtr = 0;
}

void PlayNextSound(void) {
    DashSoundPlayer* p = gDashSoundPlayerPtr;
    GameSound* s = p->sounds[0][p->index];
    if (s) {
        s->Play();
        if (++p->index >= 3) {
            p->index = 0;
        }
    }
}

void PlayDashSounds(void) {
    DashSoundPlayer* p = gDashSoundPlayerPtr;
    GameSound* s = p->sounds[1][p->index];
    if (s) {
        s->Play();
        if (++p->index >= 3) {
            p->index = 0;
        }
    }
}

void UpdateDashSoundVolume(void) { gDashSoundPlayerPtr->UpdateVolume(); }

char* FormatIntegerWithSuffix(s32 value, char* out) {
    struct {
        char text[20];
        const char* suffix;
    } num;
    FormatOrdinal(num.text, sizeof(num.text), value);
    num.suffix = GetOrdinalSuffix(value);
    strcpy(out, num.text);
    return out;
}

}  // extern "C"
