// Builds the list of league names the game checks when reading a track.
// The game adds Dirt, Modified, Truck and Cup in that order and ignores letter case when matching a name.
// Every league setting in the track data says Dirt. If the game finds no setting, it also chooses Dirt.
// A zero byte ends each name and an extra zero ends the list. All four names fit in the space reserved.
// Unused: the game would count menu choices stored in this format, such as the sound quality choices
// in an unused sound menu. The count would be one even for an empty list.
// Talks to: eve, league, valtable, uiapi, widgets.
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

// Append the text after the last name. Shorten the new text if necessary to leave two zero bytes at the end.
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

// Unused: the game would count the choices in a menu list. It would count the first choice
// before checking for the end, so even an empty list would give a count of one.
int CountNullTerminatedStrings(const char* list) {
    int n = 0;
    do {
        n++;
        while (*list++ != 0) {
        }
    } while (*list != 0);
    return n;
}
