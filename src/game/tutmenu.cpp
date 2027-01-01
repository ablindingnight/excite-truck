// Lets one player choose a Tutorial set. The first two sets have five lessons each. The last two have four each.
// The player can revisit completed sets and play the set with the first unfinished lesson. Later sets stay locked.
// Continuing after a lesson returns to that set's lesson list. Choosing Exit there returns to the four sets.
// The menu remembers one highlight. On first entry or entry with a different profile number,
// the highlight starts on the set with the next lesson, or the first set if all are complete.
// Finishing a set for the first time moves the highlight to the next set on return. Finishing the
// last set for the first time marks all four complete and takes the highlight back to the first.
// Back leaves the set menu.
// Talks to: popwarn, tutorial, ident, uiapi, uianime.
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


// Keeps one choice for the last profile number to visit this menu.
struct TutorialChoice {
    // Starts with no profile or selection.
    TutorialChoice(void) {
        index = -1;
        slot = -1;
    }
    // The set to highlight on the next visit.
    int index;
    // The profile that last visited the list.
    int slot;
};


int gNextLessonSet;  // set holding the next lesson
TutorialChoice gTutorialChoice;

// Finds the set containing the next lesson, falling back to the first set once all lessons are complete.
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

// Restores the highlight and shows the matching bar for each set. Completed sets stay playable.
// Sets beyond the next lesson get the locked bar and cannot be selected.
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

// Tracks the highlight while the menu is open without ending the menu.
int SaveTutorialMenuIndex(int* result) {
    gTutorialChoice.index = UIGetMenuIndex();
    return 0;
}

// Runs the chosen set for one player. On return the highlight follows any change in the current set,
// including the return to the first set after all lessons are complete. Back exits without starting a run.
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
