// Unused: this menu would let the player choose miles per hour (MPH) or kilometres per hour (KPH).
// The game's Options screen never opens this menu. The disc also lacks the screen layout, units.lyt.
// With that layout the menu would start on the current speed unit, or MPH if no unit had been set.
// Moving to either the next or the previous choice would switch units. Backing out would keep the
// last choice in memory.
// Talks to: uioptions, options, uiapi.
#include "game/common.h"
#include "game/options.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/menuwidget.h"
#include "game/keycode.h"
#include "game/fixedtable.h"
#include "game/unitmenu.h"

// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.

// Steps *out through a table of values, showing the matching label.
class ValueMulti : public MenuWidget {
public:
    // ShowUnitsMenu builds this cycler from fixed label and value tables,
    // selecting the index matching *out (or 0 if no entry matches).
    template <int N>
    ValueMulti(int* out, const FixedTable<const char*, N>& labels, const FixedTable<int, N>& values) {
        index = 0;
        this->values = &values[0];
        this->labels = &labels[0];
        this->count = N;
        this->out = out;
        for (int i = 0; i < N; i++) {
            if (values[i] == *out) {
                index = i;
            }
        }
    }
    // Unused: only the units menu makes one, and only RunOptionsScreen, which nothing calls, opens it. Does nothing.
    virtual ~ValueMulti(void) {}
    // Steps back with wraparound and writes the unit value. With MPH and KPH this toggles the choice.
    virtual void Prev(void) {
        index = (index + count - 1) % count;
        *out = values[index];
    }
    // Advances with wraparound and writes the unit value. With MPH and KPH this toggles the choice.
    virtual void Next(void) {
        index = (index + 1) % count;
        *out = values[index];
    }
    // Unused: only the units menu makes one, and nothing opens it in the game. The shown unit's label.
    virtual const char* Current(void) { return labels[index]; }
    // Unused: nothing calls it, and the units menu is never opened. The shown unit's value.
    virtual int Value(void) { return values[index]; }

    // Unused: the shown entry (MPH 0, KPH 1); only the uncalled RunOptionsScreen opens the units menu.
    int index;                  // offset 0x10
    // Unused: the values written to out, {0, 1}.
    const int* values;          // offset 0x14
    // Unused: the labels, "MPH" and "KPH".
    const char* const* labels;  // offset 0x18
    // Unused: entries in the tables (2).
    int count;                  // offset 0x1C
    // Unused: the units int it writes; ShowUnitsMenu saves it as the "units" option.
    int* out;                   // offset 0x20
};

// Unused: the game would read the current speed unit and look for units.lyt to open the menu.
// With that layout, closing the menu even with Back would update the speed unit in memory
// without writing a save file.
void ShowUnitsMenu(void) {
    bool kph = false;
    SyncOptionBool(5, "units", &kph);
    int units = kph != 0;
    FixedTable<int, 2> values = {{0, 1}};
    FixedTable<const char*, 2> labels = {{"MPH", "KPH"}};
    ValueMulti multi(&units, labels, values);
    MenuItem items[] = {
        MenuItem("units", 16, NULL, (MenuArg)&multi, 0),
        MenuItem(UiAnimeTick),
        MenuItem(kKeyEscape, kUIDialogOk),  // the result is not read: Escape just closes
        sMenuEnd,
    };
    MenuDesc desc = {"units.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    kph = units == 1;
    SetOptionBooleanValue(5, "units", kph);
}
