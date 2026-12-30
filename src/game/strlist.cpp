// Double-null-terminated string lists: clear, append and count.
// Called from: eve, uiapi, widgets.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/strlist.h"




// Starts an empty string list with two zero bytes, ignoring the size argument.
void ClearStringList(char* list, int) {
    list[1] = 0;
    list[0] = 0;
}

// Adds text after the last string of the list, if it still fits. end walks to the end, left is the room behind it.
void AppendStringToList(char* list, int size, const char* text) {
    char* end = list;
    int left = size;
    while (*end != 0) {
        do {
            left--;
        } while (*++end != 0);
        end++;
        left--;
    }
    if (left > 0) {
        SafeStrCopy(end, text, left);
        int len = strlen(end) + 1;
        left -= len;
        if (left >= 1) {
            end[len] = 0;
        } else {
            *(end + len - 2) = 0;
        }
    }
}

// Counts strings in a double-null-terminated string list; uses a
// do-while loop, so it always counts at least one entry.
int CountNullTerminatedStrings(const char* list) {
    int n = 0;
    do {
        n++;
        while (*list++ != 0) {
        }
    } while (*list != 0);
    return n;
}
