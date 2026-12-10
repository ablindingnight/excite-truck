// Unlockables menu (0x8024497C-0x80245030): the reputation rating and a scrolling list of the
// unlockable cars and tracks, three at a time, each with its points and a lock icon. Names are
// guesses apart from the layout and element names and the messages.
// Talks to: unlocks, carclass, gtext, image, uidraw.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/menustate.h"
#include "game/gamedb.h"
#include "game/keycode.h"


// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
extern "C" {
int sprintf(char* buf, const char* fmt, ...);
char* strcpy(char* dst, const char* src);
int strcasecmp(const char* a, const char* b);
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);
void UiAnimeTick(int which, f32* out, f32 t);
void SetUiAnimeForward(void);
void DebugPrint(const char* fmt, ...);  // debug print
s32 GetMilliseconds(void);                   // milliseconds
int RepGetRating(void);                   // reputation rating
void LoadCarClassFile(void);
void FreeCarClassFile(void);
s32 FindCarClassByChassis(const char* chassis);
const char* GetCarClassNameById(s32 id);
void CalculateScreenPosition(f32* x, f32* y, int a, int b);  // element position
int gTextGetFont(const char* name);              // load font
void ReleaseGTextFont(int font);
int GetGTextFontHeight(int font);  // font height
void DrawColoredText(const char* text, int font, f32 x, f32 y, u32 color, int flags, f32 scale, f32 z, f32 alpha);
void PrintFormattedText(int font, u32 color, int flags, const char* fmt, f32 x, f32 y, f32 z, f32 scale,
                 f32 alpha, ...);
int gxGetImage(const char* name);  // load image
void ReleaseImage(int image);
int GetImageWidth(int image);  // image width
void DrawImageFrame(int image, int frame, f32 x, f32 y, f32 z);
}


namespace {

class UnlockList : public MenuState {
public:
    UnlockList(void) {
        font = gTextGetFont("uifnt.gtx");
        image = gxGetImage("chcklock.img");
        count = GetUnlockableCount();
        top = 0;
        sprintf(title, "Game Reputation Rating: %d", RepGetRating());
        downFlash = 0;
        upFlash = 0;
        DebugPrint("UnlockableList: list size is %d", count);
        for (int i = 0; i < count; i++) {
            Unlockable* u = GetUnlockable(i);
            DebugPrint("  item %d: %s / %s / %d", i, u->type, u->name, u->points);
        }
    }
    virtual ~UnlockList(void) {
        ReleaseGTextFont(font);
        font = 0;
        ReleaseImage(image);
        image = 0;
    }
    virtual void Enter(void);
    virtual void Exit(void);
    virtual int Key(int key);
    virtual void Update(void);
    virtual void Draw(void) {
        f32 textY;
        f32 px;
        f32 py;
        CalculateScreenPosition(&px, &py, x, y);
        f32 w = this->w;
        f32 lockX = px + w - GetImageWidth(image);
        f32 left = px;
        f32 ptsX = lockX - 15.0f;
        f32 textX = left + w / 2.8f;
        f32 nameScale = 22.0f / GetGTextFontHeight(font);
        f32 ptsScale = 20.0f / GetGTextFontHeight(font);
        int rating = RepGetRating();
        f32 rowY = py;
        for (int i = 0; i < 3; i++) {
            if (top + i >= count) {
                break;
            }
            Unlockable* u = GetUnlockable(top + i);
            f32 nameY = rowY - 3.0f;
            f32 ptsY = rowY - 4.0f;
            f32 lockY = 2.0f + rowY;
            textY = rowY - 4.0f;
            char buf[0x40] = {0};
            if (strcasecmp(u->type, "car") == 0) {
                sprintf(buf, "%s Car", GetCarClassNameById(FindCarClassByChassis(u->name)));
            } else if (strcasecmp(u->type, "track") == 0) {
                strcpy(buf, "Track");
            } else {
                DebugPrint("Unknown unlockable type %s for %s", u->type, u->name);
            }
            DrawColoredText(u->name, font, left, nameY, 0xFFDFDF20, 9, nameScale, 0.0f, 1.0f);
            int frame = 2;
            if (u->points <= rating || u->unlocked) {
                frame = 3;
            }
            DrawImageFrame(image, frame, lockX, lockY, 0.0f);
            PrintFormattedText(font, -1, 10, "%d Pts", ptsX, ptsY, 0.0f, ptsScale, 1.0f, u->points);
            DrawColoredText(buf, font, textX, textY, -1, 9, ptsScale, 0.0f, 1.0f);
            rowY -= 33.0f;
        }
    }

    int count;       // offset 0x18
    int top;         // offset 0x1C
    char title[0x80];  // offset 0x20
    int upFlash;     // offset 0xA0
    int downFlash;   // offset 0xA4
    s32 upTime;      // offset 0xA8
    s32 downTime;    // offset 0xAC
    int font;        // offset 0xB0
    int image;       // offset 0xB4
};

}  // namespace


extern "C" int UnlockMenuForward(int) {
    SetUiAnimeForward();
    return 1;
}

/* Helper name unproven */
static inline MenuItem MakeRatingLabel(const UnlockList& list) {
    const CaptionContext context(sizeof(list.title));
    return MenuItem(context, "#rating", list.title);
}

extern "C" void ShowUnlockMenu(void) {
    UnlockList list;
    int arrows = 1;
    MenuItem items[] = {
        MenuItem("downarrow", 2, &arrows, 0, 0),
        MakeRatingLabel(list),
        MenuItem("unlockable_list", 5, &list, 0, 0),
        MenuItem(kKeyEscape, -1, UnlockMenuForward),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"unlock.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
}

void UnlockList::Enter(void) { LoadCarClassFile(); }

void UnlockList::Exit(void) { FreeCarClassFile(); }

int UnlockList::Key(int key) {
    switch (key) {
    case kKeyUp:
        upTime = GetMilliseconds();
        top--;
        break;
    case kKeyDown:
        downTime = GetMilliseconds();
        top++;
        break;
    default:
        return 0;
    }
    int t = top > 0 ? top : 0;
    top = t < count - 3 ? t : count - 3;
    return 1;
}

void UnlockList::Update(void) {
    s32 now = GetMilliseconds();
    upFlash = now <= upTime + 250;
    downFlash = now <= downTime + 250;
}


