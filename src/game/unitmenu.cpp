// Speed units menu (0x8024C070-0x8024C370, "units.lyt"): one option cycler between MPH and KPH, kept
// in the "units" option. Names are guesses apart from the layout, option and labels.
#include "game/common.h"
#include "game/menu.h"
#include "game/menuwidget.h"

// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
// Steps *out through a table of values, showing the matching label.
class ValueMulti : public MenuWidget {
public:
    ValueMulti(int* out, const char** labels, int* values, int count) {
        index = 0;
        this->values = values;
        this->labels = labels;
        this->count = count;
        this->out = out;
        for (int i = 0; i < count; i++) {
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

    int index;            // offset 0x10
    int* values;          // offset 0x14
    const char** labels;  // offset 0x18
    int count;            // offset 0x1C
    int* out;             // offset 0x20
};

extern "C" {
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);
void fn_80236914(int which, f32* out, f32 t);
void SyncOptionBool(int section, const char* name, bool* v);
void SetOptionBooleanValue(int section, const char* name, bool v);
extern char lbl_8055BAB8[4];
extern char lbl_8055B860[8];
}

ModuleTag lbl_8055F2A8;
static MenuItem lbl_804989D0;
u32 lbl_8055F2B0 = ARGB(0x7F, 0, 0, 0);

extern "C" void ShowUnitsMenu(void) {
    bool kph = false;
    SyncOptionBool(5, "units", &kph);
    int units = kph != 0;
    int values[2] = {0, 1};
    const char* labels[2] = {"MPH", "KPH"};
    ValueMulti multi(&units, labels, values, 2);
    MenuItem items[] = {
        MenuItem("units", 16, NULL, (MenuArg)&multi, 0),
        MenuItem(lbl_8055BAB8, 8, (void*)fn_80236914, 2, 0),
        MenuItem(lbl_8055B860, 6, NULL, -2, 27),
        lbl_804989D0,
    };
    MenuDesc desc = {"units.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
    kph = units == 1;
    SetOptionBooleanValue(5, "units", kph);
}
