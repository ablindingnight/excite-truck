// Tutorial menu: picks a tutorial set, highlighting the sets already
// passed, the current one and the locked ones.
// Layout "tutorial.lyt"; the sets are set1 to set4. Talks to: tutorial, ident, opsound.
#include "game/common.h"
#include "game/tutorial.h"

struct EventInfo;
#include "game/uiapi.h"
#include "game/ident.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/keycode.h"
#include "game/tutmenu.h"


// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.
// The highlighted set, remembered per identity slot.
struct TutorialChoice {
    // Starts the tutorial choice with both the menu index and the slot set to -1.
    TutorialChoice(void) {
        index = -1;
        slot = -1;
    }
    // Menu index to highlight: the last one saved, else the current lesson set on a new slot or after a run moves it.
    int index;
    // The identity slot the index belongs to; on another slot the index restarts at the current lesson set.
    int slot;
};


int gNextLessonSet;  // set holding the next lesson
TutorialChoice gTutorialChoice;

// Returns the set that holds the first lesson not yet passed.
int GetCurrentLessonSet(void) {
    int level = GetTutorialLevel();
    int count = CountTutorialEvents();
    int total = 0;
    for (int i = 0; i < count; i++) {
        total += CountEventChallenges(FindTutorialEvent(i));
        if (level <= total) {
            return i;
        }
    }
    return 0;
}

// Highlights the remembered set, then for each set shows one of three layout groups: i + 10 when all its lessons are
// passed, i + 14 for the set being worked on, and i + 18 (also disabling group i + 1) for the sets not yet reached.
void RefreshTutorialMenu(void) {
    UISetMenuIndex(gTutorialChoice.index);
    int level = GetTutorialLevel();
    int count = CountTutorialEvents();
    int total = 0;
    for (int i = 0; i < count; i++) {
        int n = CountEventChallenges(FindTutorialEvent(i));
        UIHideGroup(i + 10);
        UIHideGroup(i + 14);
        UIHideGroup(i + 18);
        if (level <= total) {
            UIDisableGroup(i + 1);
            UIShowGroup(i + 18);
        } else if (level > total + n) {
            UIShowGroup(i + 10);
        } else {
            UIShowGroup(i + 14);
        }
        total += n;
    }
}

// Remembers the highlighted set; returns 0.
int SaveTutorialMenuIndex(int* result) {
    gTutorialChoice.index = UIGetMenuIndex();
    return 0;
}

// Runs the menu: when the identity slot changed, the highlight starts on the current lesson set. A chosen set runs its
// tutorial event; whenever that changes the current lesson set, the highlight follows. Repeats until the menu is left
// (-1).
void HandleTutorialMenu(void) {
    gNextLessonSet = GetCurrentLessonSet();
    int slot = IdentGetCurrentSlot();
    if (gTutorialChoice.slot != slot) {
        gTutorialChoice.slot = slot;
        gTutorialChoice.index = gNextLessonSet;
    }
    MenuItem items[] = {
        MenuItem(RefreshTutorialMenu),
        MenuItem("set1", UIMAP_BUTTON, NULL, 0, 0),
        MenuItem("set2", UIMAP_BUTTON, NULL, 1, 0),
        MenuItem("set3", UIMAP_BUTTON, NULL, 2, 0),
        MenuItem("set4", UIMAP_BUTTON, NULL, 3, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"tutorial.lyt", items, SaveTutorialMenuIndex, 0, 0};
    int result;
    do {
        result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
        int before = GetCurrentLessonSet();
        if (result != -1) {
            RunTutorialEvent(result);
        }
        int after = GetCurrentLessonSet();
        if (after != before) {
            gTutorialChoice.index = after;
        }
    } while (result != -1);
}
