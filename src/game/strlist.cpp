// Double-null-terminated string lists (0x8022D0D8-0x8022D228): clear, append and count. Names are guesses.
// Called from: eve, uiapi, widgets.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"

extern "C" u32 strlen(const char* s);



extern "C" {

void ClearStringList(char* list, int) {
    list[1] = 0;
    list[0] = 0;
}

void AppendStringToList(char* list0, int size0, const char* s) {
    char* list = list0;
    int size = size0;
    while (*list != 0) {
        do {
            size--;
        } while (*++list != 0);
        list++;
        size--;
    }
    if (size > 0) {
        SafeStrCopy(list, s, size);
        int len = strlen(list) + 1;
        size -= len;
        if (size >= 1) {
            list[len] = 0;
        } else {
            *(list + len - 2) = 0;
        }
    }
}

int CountNullTerminatedStrings(const char* list) {
    int n = 0;
    do {
        n++;
        while (*list++ != 0) {
        }
    } while (*list != 0);
    return n;
}

}  // extern "C"
