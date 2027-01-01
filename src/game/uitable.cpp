// Data behind menu controls. Full menu startup builds sample lists and a 20-row table.
// Leaving the full UI frees them. Returning from a race builds them again.
// 1. StringList gives each item a text buffer with a flag at the end. Add stops when the list fills.
//    Profile name entry builds a list even though namenter.lyt has no CircleList to display it.
// 2. UITable puts the flag first, followed by text. Set raises the used row count when it writes past it.
//    Clear empties the rows and resets the page but keeps the selection. Selecting a row sets its page.
//    Unused: the two Column widgets in track1.lyt belong to the hidden DEBUG TRACK picker.
// 3. Startup also builds a CycleList of name/value pairs, which wraps at its ends, and a NameList of tabs.
//    The Options volume sliders use SimpleSlider. FloatValue supplies a default for a spin control.
//    Unused: showing either list or a spin control (no shipped layout does), IntValue and the drop-down grid.
// Talks to: uiapi builds the defaults and controls, nameent supplies strings and widgets.cpp reads lists.
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"

#include "game/stringlist.h"

#include "game/uitable.h"

#include "game/optionvalue.h"

#include "game/floatvalue.h"

// An integer option value. Nothing in the game makes one.
class IntValue : public OptionValue {
public:
    virtual void GetPtr(void** target, int* size);
    virtual void Format(char* buf, int size);
    virtual void Inc(void);
    virtual void Dec(void);
    virtual int CanInc(void);
    virtual int CanDec(void);
    virtual f32 GetFrac(void);
    virtual void SetFrac(f32 fraction);

    // Unused: the int it edits; nothing makes an IntValue.
    s32* value;       // offset 0x4
    // Unused: lower limit.
    s32 min;          // offset 0x8
    // Unused: upper limit.
    s32 max;          // offset 0xC
    // Unused: the sprintf format for the value.
    const char* fmt;  // offset 0x10
};

#include "game/uilists.h"
#include "game/mathutil.h"

// Unused: only FloatValue's Inc and Dec use it, and no spin control is built. Rounds v to the nearest step s.
static inline f32 Snap(f32 v, f32 s) { return s * (int)(0.5f + v / s); }
// Whether a and b differ by no more than FLT_EPSILON.
static inline int NearEq(f32 a, f32 b) {
    f32 d = AbsD(a - b);
    if (d <= FLT_EPSILON) {
        return 1;
    }
    return 0;
}

// A fixed-capacity list of strings; each item has one extra byte after the text that holds a flag.
StringList::StringList(int capacity, int item_length) {
    count = capacity;
    len = item_length;
    used = 0;
    items = new ("StringList") char*[capacity];
    for (int i = 0; i < capacity; i++) {
        items[i] = new ("StringListItem") char[item_length + 1];
    }
}

// Deletes every string buffer up to capacity, then deletes the pointer array.
StringList::~StringList(void) {
    for (int i = 0; i < count; i++) {
        delete[] items[i];
    }
    delete[] items;
}

// Appends a string (cut to item length - 1 characters) with its flag; does nothing when the list is full.
void StringList::Add(const char* text, int flag) {
    if (used < count) {
        strncpy(items[used], text, len);
        int last = len - 1;
        items[used][last] = 0;
        items[used][len] = flag;
        used++;
        added++;
    }
}

// Returns item i, or 0 when i is outside 0 to used - 1. Stores the item's flag byte (the one after its text) through
// flag when flag is non-null (0 when i is out of range).
char* StringList::Get(int i, int* flag) const {
    if (i >= 0 && i < used) {
        if (flag) {
            *flag = items[i][len];
        }
        return items[i];
    }
    if (flag) {
        *flag = 0;
    }
    return 0;
}

// Not in the shipped game (stripped by the linker).
void StringListCheck(StringList* list, int i) {
    if (i >= list->used) {
        DebugPrint("Entry %d does not exist", i);
    }
}

// Each cell has a flag byte followed by the column's text space, including its terminator.
// offsets locate the flags within a row. rowSize is the distance to the next row.
UITable::UITable(int row_count, int column_count, const int* column_widths) {
    rows = row_count;
    used = 0;
    cols = column_count;
    widths = new ("column_wids") s32[column_count];
    offsets = new ("column_offs") s32[column_count];
    visible = row_count;
    sel = -1;
    changes = 0;
    magic = 'UITB';
    rowSize = 0;
    for (int i = 0; i < column_count; i++) {
        widths[i] = column_widths[i];
        offsets[i] = rowSize;
        rowSize += widths[i] + 1;
    }
    buf = new ("UITable:buf") char[row_count * rowSize];
    Clear();
}

// Zeros the entire row buffer, resets the used count and page to zero and increments the change counter.
void UITable::Clear(void) {
    memset(buf, 0, rows * rowSize);
    used = 0;
    page = 0;
    changes++;
}

// Deletes the column widths, column offsets and row storage allocated by the table constructor.
UITable::~UITable(void) {
    delete[] widths;
    delete[] offsets;
    delete[] buf;
}

// Address of a cell (flag byte first) in the table buffer; UITable::Get and Set use it.
char* UITable::At(int row, int col) { return buf + row * rowSize + offsets[col]; }

// Returns the cell text after the flag byte and optionally copies the flag to the caller.
char* UITable::Get(int row, int col, int* flag) {
    char* p = At(row, col);
    if (flag) {
        *flag = *p;
    }
    return p + 1;
}

// Stores a cell's text and flag, growing the used row count if needed.
void UITable::Set(int row, int col, const char* text, int flag) {
    char* cell = At(row, col);
    if (row + 1 > used) {
        used = row + 1;
    }
    int w = widths[col];
    *cell = flag;
    strncpy(cell + 1, text, w);
    cell[w] = 0;
    changes++;
}

// Sets how many rows fit on a page and keeps the selection's page in step.
void UITable::SetVisible(int n) {
    visible = n;
    changes++;
    if (sel >= 0) {
        SetSel(sel);
    }
}

// Stores the page index and increments the change counter even when the page stays the same.
void UITable::SetPage(int page_index) {
    page = page_index;
    changes++;
}

// Selects a row and shows the page that contains it.
void UITable::SetSel(int selection) {
    sel = selection;
    changes++;
    SetPage(selection / visible);
}

// Unused: only MenuGrid, which is never constructed, asks for entries. Entry i of a list.
TableEntry* GetTableEntry(EntryList* list, int i) { return &list->entries[i]; }

// A spin control would format 0.0004 + (lo + value * (hi - lo)) with up to four decimals derived from
// the step. Inc caps at max and Dec stops at min. GetFrac uses both limits. SetFrac snaps without a final clamp.
FloatValue::FloatValue(f32* target, f32 low, f32 high, f32 step_size, f32 minimum, f32 maximum) {
    value = target;
    lo = low;
    hi = high;
    min = minimum;
    max = maximum;
    decimals = 0;
    f32 x = step_size;
    while (x - (int)x > 0.001f && decimals < 4) {
        x *= 10.0f;
        decimals++;
    }
    step = step_size / (high - low);
}

// Unused: no shipped layout has a spin control, the only control that would ask for this text.
// It would turn the setting's stored 0-to-1 fraction into a number in its range, add 0.0004 and print that
// with as many decimals as the step needs (at most four).
void FloatValue::Format(char* buf, int size) { sprintf(buf, "%1.*f", decimals, 0.0004f + (lo + *value * (hi - lo))); }

// Unused: only the spin controls ask, and no layout has one. The value's place between min and max (0 to 1).
f32 FloatValue::GetFrac(void) { return (*value - min) / (max - min); }

// Sets the value from a 0..1 slider fraction, rounded to the step.
void FloatValue::SetFrac(f32 fraction) {
    f32 s = step;
    *value = s * (int)(0.5f + Lerp(min, max, fraction) / s);
}

// Unused: nothing makes an IntValue. Prints the value with fmt.
void IntValue::Format(char* buf, int size) { sprintf(buf, fmt, *value); }

// A list of names with matching values, one of them current; rows is the count repeated until it reaches at least 5.
CycleList::CycleList(const char** n, const s32* v, int c, int (*f)(void*)) {
    names = n;
    values = v;
    count = c;
    rows = c;
    while (rows < 5) {
        rows += count;
    }
    callback = f;
    cur = 0;
    vertical = 0;
}

// Does nothing; UIEndMode deletes gGenericButtonList, the one CycleList, with it.
CycleList::~CycleList(void) {}

// Unused: only NameAt asks, for ButtonList, which no layout has. The current entry's name.
const char* CycleList::Name(void) { return names[cur]; }

// Unused: only ButtonList's Enter key asks, and no layout has a button list. The current entry's value.
s32 CycleList::Value(void) { return values[cur]; }

// Moves to the next entry, wrapping around.
void CycleList::Next(void) {
    if (++cur >= count) {
        cur = 0;
    }
}

// No US layout builds a button list. Would step back and wrap to the last entry.
void CycleList::Prev(void) {
    if (--cur < 0) {
        cur = count - 1;
    }
}

// Selects entry i, taking count off until it is below count (a negative i is kept as it is).
void CycleList::Set(int i) {
    cur = i;
    while (cur >= count) {
        cur -= count;
    }
}

// Reads the name using Set and restores the previous selection before returning.
const char* CycleList::NameAt(int i) {
    int old = cur;
    Set(i);
    const char* r = Name();
    Set(old);
    return r;
}

// Copies n names into fixed-size buffers and records the selected index.
NameList::NameList(const char** src, int n, int selected) {
    for (int i = 0; i < n; i++) {
        strcpy(names[i], src[i]);
    }
    count = n;
    selected_index = selected;
}

// Sets count to 0; UIEndMode deletes gGenericTabList, the one NameList, with it.
NameList::~NameList(void) { count = 0; }

// Unused: only TopTabDisplay asks, and no layout has one. The number of names.
int NameList::Count(void) { return count; }

// Unused: only TopTabDisplay asks, and no layout has one. The selected name's index.
int NameList::SelectedIndex(void) { return selected_index; }

// Unused: only TopTabDisplay asks, and no layout has one. Name i.
char* NameList::Name(int i) { return names[i]; }

// Returns the stored float pointer and size 4. The default spin control points to gUIDefaultFloatValue.
void FloatValue::GetPtr(void** target, int* size) {
    *target = value;
    *size = 4;
}

// Adds one step, snaps and caps at max. The default spin control steps by 0.01 up to 1.
void FloatValue::Inc(void) {
    f32 v = Snap(*value + step, step);
    *value = (max < v) ? max : v;
}

// Subtracts one step, snaps and floors at min. The default spin control steps by 0.01 down to 0.
void FloatValue::Dec(void) {
    f32 v = Snap(*value - step, step);
    *value = (min > v) ? min : v;
}

// Allows an increment unless the value is within FLT_EPSILON of the maximum.
int FloatValue::CanInc(void) {
    if (NearEq(max, *value)) {
        return 0;
    }
    return 1;
}

// Allows a decrement unless the value is within FLT_EPSILON of the minimum.
int FloatValue::CanDec(void) {
    if (NearEq(min, *value)) {
        return 0;
    }
    return 1;
}

// Unused because no IntValue is constructed. Returns the stored integer pointer and size 4 through the outputs.
void IntValue::GetPtr(void** target, int* size) {
    *target = value;
    *size = 4;
}

// Steps up by 1, kept within min and max.
void IntValue::Inc(void) {
    int cur;
    int hi;
    s32* p;
    int v;
    int lo;
    p = value;
    hi = max;
    cur = *p;
    v = hi < cur + 1 ? hi : cur + 1;
    lo = min;
    if (v > lo) {
        lo = v;
    }
    *p = lo;
}

// Steps down by 1, kept within min and max.
void IntValue::Dec(void) {
    int cur;
    int hi;
    s32* p;
    int v;
    int lo;
    p = value;
    hi = max;
    cur = *p;
    v = hi < cur - 1 ? hi : cur - 1;
    lo = min;
    if (v > lo) {
        lo = v;
    }
    *p = lo;
}

// Unused: nothing makes an IntValue. True unless the value is at max.
int IntValue::CanInc(void) { return max != *value; }

// Unused: nothing makes an IntValue. True unless the value is at min.
int IntValue::CanDec(void) { return min != *value; }

// Unused: nothing makes an IntValue. The value's place between min and max (0 to 1).
f32 IntValue::GetFrac(void) { return (f32)(*value - min) / (f32)(max - min); }

// Unused: nothing makes an IntValue. Sets the value from a 0 to 1 fraction, truncated.
void IntValue::SetFrac(f32 fraction) { *value = min + (int)(fraction * (max - min)); }

/* Unused, so the linker strips its code, while the object keeps its string */
static const char* SubmenuItemName(void) { return "submenu_item"; }
