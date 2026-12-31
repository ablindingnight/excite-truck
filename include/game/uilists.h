#ifndef GAME_UILISTS_H
#define GAME_UILISTS_H
// Shared list models used by UITable (CycleList and NameList).
class CycleList {
public:
    CycleList(const char** n, const signed long* v, int c, int (*f)(void*));
    ~CycleList(void);
    const char* Name(void);
    signed long Value(void);
    void Next(void);
    void Prev(void);
    void Set(int i);
    const char* NameAt(int i);

    // Unused button list labels. NameAt would temporarily select a row to read its name from this borrowed array.
    const char** names;  // offset 0x0
    // The generic button list gives every choice the value -1. No US layout requests that list.
    const signed long* values;   // offset 0x4
    signed long rows;            // offset 0x8: count, repeated until there are at least five
    // Index shared by names and values. Next and Prev wrap. Set wraps high indices but keeps negative ones.
    signed long cur;             // offset 0xC
    // Names (and values) in the list, from the constructor; Next, Prev and Set wrap at it.
    signed long count;           // offset 0x10
    // Enter would accept the choice unless this function vetoed it. The unused generic list supplies no function.
    int (*callback)(void*);      // offset 0x14
    // Enables Right and Left as next and previous in ButtonList. CycleList sets zero and no game code turns it on.
    unsigned char vertical;         // offset 0x18
};

// Tab names and the selected index for TopTabDisplay.
class NameList {
public:
    NameList(const char** src, int n, int selected);
    ~NameList(void);
    int Count(void);
    int SelectedIndex(void);
    char* Name(int i);

    // The fallback list copies Menu1 through Menu3 out of a local array. No US top tab display asks for them.
    char names[4][0x10];  // offset 0x0
    // Number of names, three for the generic tabs. Only the unbuilt top tab display asks for it.
    signed long count;            // offset 0x40
    // The fallback tabs keep the first title selected. Only the unused top tab display asks for this index.
    signed long selected_index;            // offset 0x44
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CycleListSize28[sizeof(CycleList) == 28 ? 1 : -1];
#endif
typedef char NameListObservedPrefix72[sizeof(NameList) == 72 ? 1 : -1];
#endif
