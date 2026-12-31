// Unlockables menu: the reputation rating and a scrolling list of the
// unlockable cars and tracks, three at a time, each with its points and a lock icon.
// Talks to: unlocks, carclass, gtext, image, uidraw.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/rep.h"
#include "game/mathutil.h"
#include "game/uidraw.h"
#include "game/carclass.h"
#include "game/kernel.h"
#include "game/uianime.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/menustate.h"
#include "game/gamedb.h"
#include "game/keycode.h"
#include "game/gtext.h"
#include "game/image.h"
#include "game/unlkmenu.h"


// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.

namespace {

class UnlockList : public UICustomControl {
public:
    // Unused: only the uncalled RunOptionsScreen reaches this list. Would load the font and lock icon, format
    // the reputation rating and send the count and each unlockable to silent DebugPrint.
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
    // Releases the unlock list's font and image and clears both pointers.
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
    // Draws up to 3 rows from the first one shown (top), 33 apart: the name in yellow, the car class ("<class> Car")
    // or "Track" at the left plus width / 2.8 (empty for other types), the points just left of the lock icon, and the
    // icon at the right edge, in image frame 3 when the points are within the rating or the item is unlocked, else
    // frame 2.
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
            textY = ptsY;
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
            PrintFormattedText(font, -1, 10, ptsX, ptsY, 0.0f, ptsScale, 1.0f, "%d Pts", u->points);
            DrawColoredText(buf, font, textX, textY, -1, 9, ptsScale, 0.0f, 1.0f);
            rowY -= 33.0f;
        }
    }

    // Unused: GetUnlockableCount when built.
    int count;       // offset 0x18
    // Unused: first row shown; Up and Down move it, kept within 0 to count - 3.
    int top;         // offset 0x1C
    // Unused: "Game Reputation Rating: <n>", the #rating caption.
    char title[0x80];  // offset 0x20
    // Unused: 1 for 250 ms after Up; never read.
    int upFlash;     // offset 0xA0
    // Unused: 1 for 250 ms after Down; never read.
    int downFlash;   // offset 0xA4
    // Unused: GetMilliseconds at the last Up; not set by the constructor.
    s32 upTime;      // offset 0xA8
    // Unused: GetMilliseconds at the last Down; not set by the constructor.
    s32 downTime;    // offset 0xAC
    // Unused: uifnt.gtx, for the rows.
    GTextFont* font; // offset 0xB0
    // Unused: chcklock.img, the lock icon (frame 3 unlocked or in reach, else 2).
    gArtSet* image;    // offset 0xB4
};

}  // namespace


// Unused: only the unlock menu's Escape key uses it, and only RunOptionsScreen opens that menu. Calls AdvanceMenu.
int UnlockMenuForward(int) { return AdvanceMenu(); }

// Build the rating caption from the title buffer and its capacity.
static inline MenuItem MakeRatingLabel(const UnlockList& list) {
    return CaptionItem("#rating", list.title, sizeof(list.title));
}

// Shows unlock.lyt: the rating caption and the unlockable list; Escape leaves.
void ShowUnlockMenu(void) {
    UnlockList list;
    int arrows = 1;
    MenuItem items[] = {
        MenuItem("downarrow", UIMAP_INT, &arrows, 0, 0),
        MakeRatingLabel(list),
        MenuItem("unlockable_list", UIMAP_CONTROL, &list, 0, 0),
        MenuItem(kKeyEscape, -1, UnlockMenuForward),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"unlock.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Loads the car classes (for the class names) while the menu is up.
void UnlockList::Enter(void) { LoadCarClassFile(); }

// Unused: only the unlock menu makes an UnlockList, and nothing opens it in the game. Frees the car class file.
void UnlockList::Exit(void) { FreeCarClassFile(); }

// Up and down move the first shown row by one (and note the time for the arrow flash), kept between 0 and count - 3
// (count - 3 wins when it is below 0); other keys are not taken (0).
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
    int t = MaxI(top, 0);
    top = t < count - 3 ? t : count - 3;
    return 1;
}

// Sets each arrow's flash for 250 ms after its key press.
void UnlockList::Update(void) {
    s32 now = GetMilliseconds();
    upFlash = now <= upTime + 250;
    downFlash = now <= downTime + 250;
}


