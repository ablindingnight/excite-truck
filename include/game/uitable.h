#ifndef GAME_UITABLE_H
#define GAME_UITABLE_H
// One line of a drop-down menu: its text and what choosing it calls.
struct TableEntry {
    // The unused menu grid would draw this label in yellow for the selected row and black otherwise.
    char label[0x20];          // offset 0x0
    // An unused grid would pass this to the selected action and reuse it as the window result on acceptance.
    void* context;             // offset 0x20
    // A grid action returning zero would block the result. No US menu builds this grid.
    int (*callback)(void*);    // offset 0x24
};

// The lines of one drop-down menu.
struct EntryList {
    // The unused menu grid would index these rows for labels and optional callbacks. No pointer release is queued.
    TableEntry* entries;  // offset 0x0
    // Unused: no US menu builds the grid; never read or written by name either; meaning unknown (int).
    int unknown4;         // offset 0x4
    // Unused menu grid. Would size the drop-down in 10-pixel rows and limit both drawing and pointer selection.
    int count;            // offset 0x8
};

TableEntry* GetTableEntry(EntryList* list, int i);

// The UI table (magic 'UITB'): rows of fixed-width text cells that Column widgets show (uitable.cpp).
class UITable {
public:
    UITable(int row_count, int column_count, const int* column_widths);
    ~UITable(void);
    void Clear(void);
    char* At(int row, int col);
    char* Get(int row, int col, int* flag);
    void Set(int row, int col, const char* text, int flag);
    void SetVisible(int n);
    void SetPage(int page_index);
    void SetSel(int selection);
    // Returns the used row count that the records screen wraps through, independent of table capacity.
    int Rows(void) const { return used; }

    // Row storage. Each cell starts with a flag byte followed by the text, and At returns the flag address.
    char* buf;     // offset 0x0
    // The unused controls menu would walk both columns right to left to set or clear the row highlight.
    signed long cols;      // offset 0x4
    // One past the highest row written since Clear. Set can skip rows, so this includes gaps.
    signed long used;      // offset 0x8
    // Row capacity. Clear zeros the entire allocation and the generic table fills all 20 rows on setup.
    signed long rows;      // offset 0xC
    // Rows per page, initially the full row count. Selection sets the page and drawing stops at the used row count.
    signed long visible;   // offset 0x10
    // Byte stride between rows. Each column adds its width plus one byte to the stride.
    signed long rowSize;   // offset 0x14
    // Text bytes per column including the terminator. Each cell also starts with a separate flag byte.
    signed long* widths;   // offset 0x18
    // Byte offset of each cell's flag in a row. Every preceding column contributes its width plus one byte.
    signed long* offsets;  // offset 0x1C
    // Stays on page zero. Recomputing the page requires a selection, but the selected row stays at minus one.
    signed long page;      // offset 0x20
    // Change counter watched by Column. Selecting a row increments it again through SetPage.
    signed long changes;   // offset 0x24
    // Set to 'UITB' when the table is allocated. No operation checks the tag before accessing rows.
    unsigned long magic;     // offset 0x28
    // Selected row stays at -1. The only SetSel call already needs a nonnegative row, so SetVisible skips it.
    signed long sel;       // offset 0x2C
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char UITableObservedSize48[sizeof(UITable) == 48 ? 1 : -1];
#endif
#endif
