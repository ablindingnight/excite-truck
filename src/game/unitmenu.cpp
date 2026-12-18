// Speed units menu (0x8024C070-0x8024C370, "units.lyt"): one option cycler between MPH and KPH, kept
// in the "units" option. Names are guesses apart from the layout, option and labels.
// ShowUnitsMenu uses a ValueMulti cycler. Talks to: options, opsound; called from uioptions.
#include "game/common.h"
#include "game/options.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/menuwidget.h"
#include "game/keycode.h"

// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
template <class T, int N>
struct MenuTable {
    T entries[N];

    const T& operator[](u32 i) const { return entries[i]; }
};

// Steps *out through a table of values, showing the matching label.
class ValueMulti : public MenuWidget {
public:
    template <int N>
    ValueMulti(int* out, const MenuTable<const char*, N>& labels, const MenuTable<int, N>& values) {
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
    virtual ~ValueMulti(void) {}
    virtual void Prev(void) {
        index = (index + count - 1) % count;
        *out = values[index];
    }
    virtual void Next(void) {
        index = (index + 1) % count;
        *out = values[index];
    }
    virtual const char* Current(void) { return labels[index]; }
    virtual int Value(void) { return values[index]; }

    int index;                  // offset 0x10
    const int* values;          // offset 0x14
    const char* const* labels;  // offset 0x18
    int count;                  // offset 0x1C
    int* out;                   // offset 0x20
};

extern "C" {
}

extern "C" void ShowUnitsMenu(void) {
    bool kph = false;
    SyncOptionBool(5, "units", &kph);
    int units = kph != 0;
    MenuTable<int, 2> values = {{0, 1}};
    MenuTable<const char*, 2> labels = {{"MPH", "KPH"}};
    ValueMulti multi(&units, labels, values);
    MenuItem items[] = {
        MenuItem("units", 16, NULL, (MenuArg)&multi, 0),
        MenuItem(UiAnimeTick),
        MenuItem(kKeyEscape, -2),
        sMenuEnd,
    };
    MenuDesc desc = {"units.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
    kph = units == 1;
    SetOptionBooleanValue(5, "units", kph);
}
