// Tutorial menu (0x80257FB8-0x80258354): picks a tutorial set, highlighting the sets already
// passed, the current one and the locked ones. Names are guesses apart from the element names.
// Layout "tutorial.lyt"; the sets are set1 to set4. Talks to: tutorial, ident, opsound.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/keycode.h"

int IdentGetCurrentSlot(void);

// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
// The highlighted set, remembered per identity slot.
struct TutorialChoice {
    TutorialChoice(void) {
        index = -1;
        slot = -1;
    }
    int index;
    int slot;
};

extern "C" {
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);
void UiAnimeTick(int which, f32* out, f32 t);
int GetTutorialLevel(void);       // lessons passed
int CountTutorialEvents(void);       // set count
void* FindTutorialEvent(int set);
int CountEventChallenges(void* set);  // lessons in a set
void RunTutorialEvent(int set);
void UIHideGroup(int id);
void UIShowGroup(int id);
void UIDisableGroup(int id);
void UISetMenuIndex(int index);
int UIGetMenuIndex(void);
}

int gNextLessonSet;  // set holding the next lesson
TutorialChoice gTutorialChoice;

extern "C" {

// Returns the set that holds the first lesson not yet passed.
int GetCurrentLessonSet(void) {
    int passed = GetTutorialLevel();
    int count = CountTutorialEvents();
    int total = 0;
    for (int i = 0; i < count; i++) {
        total += CountEventChallenges(FindTutorialEvent(i));
        if (passed <= total) {
            return i;
        }
    }
    return 0;
}

void RefreshTutorialMenu(void) {
    UISetMenuIndex(gTutorialChoice.index);
    int passed = GetTutorialLevel();
    int count = CountTutorialEvents();
    int total = 0;
    for (int i = 0; i < count; i++) {
        int n = CountEventChallenges(FindTutorialEvent(i));
        UIHideGroup(i + 10);
        UIHideGroup(i + 14);
        UIHideGroup(i + 18);
        if (passed <= total) {
            UIDisableGroup(i + 1);
            UIShowGroup(i + 18);
        } else if (passed > total + n) {
            UIShowGroup(i + 10);
        } else {
            UIShowGroup(i + 14);
        }
        total += n;
    }
}

int SaveTutorialMenuIndex(int* result) {
    gTutorialChoice.index = UIGetMenuIndex();
    return 0;
}

void HandleTutorialMenu(void) {
    gNextLessonSet = GetCurrentLessonSet();
    int slot = IdentGetCurrentSlot();
    if (gTutorialChoice.slot != slot) {
        gTutorialChoice.slot = slot;
        gTutorialChoice.index = gNextLessonSet;
    }
    MenuItem items[] = {
        MenuItem(RefreshTutorialMenu),
        MenuItem("set1", 0, NULL, 0, 0),
        MenuItem("set2", 0, NULL, 1, 0),
        MenuItem("set3", 0, NULL, 2, 0),
        MenuItem("set4", 0, NULL, 3, 0),
        MenuItem(kKeyEscape, -1),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"tutorial.lyt", items, SaveTutorialMenuIndex, 0, 0};
    int result;
    do {
        result = UIDoMappedDialog(&desc, -999, -999, 1);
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

}  // extern "C"
