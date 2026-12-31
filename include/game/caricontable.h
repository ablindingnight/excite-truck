#ifndef GAME_CARICONTABLE_H
#define GAME_CARICONTABLE_H
// The car icon table (caricons.val): two icons per "Car" entry, plain and "_e", each with a texture, overlay
// texture, and UV rectangle. Shared (ref-counted) by garage, carpick, frname, and recscreen.
// Field names follow the .val keys.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/texture.h"
#include "game/strcat.h"
#include "game/valtable.h"
#include "game/uidraw.h"

// A fixed-size name with a bounded append.
template <int N> struct IconName {
    // The name, N bytes with the terminator: the "chassis" key, with "_e" appended (Append) for the second icon.
    char text[N];
    // Gives callers a writable pointer into the icon name's own text buffer.
    operator char*() { return text; }
    // Exposes the same text in place for a const icon name. No game caller uses this overload.
    operator const char*() const { return text; }
    // Appends within the space left in text, counting the terminator against N.
    void Append(const char* s) { StrNCat(text, s, N); }
};

// One icon (0x38).
struct CarIcon {
    IconName<32> name;  // offset 0x0 (the "chassis" key, "_e" appended for the second icon)
    // Base picture drawn before the tint layer. The _e chassis variant uses caricons0e.tex.
    s32 tex;            // offset 0x20
    // The second picture takes the car color over the base. Locked garage slots tint it black.
    s32 overlay;        // offset 0x24
    // Both layers and both chassis variants share this left U coordinate. The US table uses four columns.
    f32 u1;             // offset 0x28
    // The two layers start on the same texture row. The 20 chassis use five V starts spaced one eighth apart.
    f32 v1;             // offset 0x2C
    // Both icon layers end one quarter of the texture width past the starting U coordinate in every US entry.
    f32 u2;             // offset 0x30
    // The bottom V is one eighth past the top V for all 20 chassis, including their _e variants.
    f32 v2;             // offset 0x34
};

// Draws a car icon at a screen rectangle, then its overlay texture in the dimmed colour.
inline void DrawCarIcon(f32 x, f32 y, f32 w, f32 h, const CarIcon* icon, u32 color) {
    f32 u1 = icon->u1;
    f32 v1 = icon->v1;
    f32 u2 = icon->u2;
    f32 v2 = icon->v2;
    DrawTexturedQuad(x, y, w, h, icon->tex, u1, v1, u2, v2, -1);
    DrawTexturedQuad(x, y, w, h, icon->overlay, u1, v1, u2, v2, DimColor(color));
}

class CarIconTable;

extern CarIconTable* gCarIcons;  // the shared table
extern s32 gCarIconsRefCount;  // its reference count

// Shared car icons acquired by the garage and records screens. The table
// owns the icon array and releases both textures for each entry.
struct CarIconTable {
    // Releases both textures for each counted car icon before deleting the icon array.
    ~CarIconTable(void) {
        for (int i = 0; i < count; i++) {
            CarIcon* c = &icons[i];
            gxForgetTexture(c->tex);
            gxForgetTexture(c->overlay);
        }
        delete[] icons;
    }
    static CarIconTable* Acquire(void);
    // Index of the icon for chassis `name`, or -1.
    int Find(const char* name) {
        for (int i = 0; i < count; i++) {
            if (strcasecmp(icons[i].name, name) == 0) {
                return i;
            }
        }
        return -1;
    }

    // IconPool allocates 50 slots and fills two per Car node. The second name gets the _e suffix.
    CarIcon* icons;  // offset 0x0
    // Icons loaded: two per "Car" node of caricons.val (20 ship: 40 of 50 slots); Find and the destructor scan them.
    s32 count;       // offset 0x4

private:
    friend class IconPool;
    // Leaves the icon array pointer and count for the pool loader to set.
    CarIconTable(void) {}
};

// The constructor name appears in the shared allocation and texture-string symbols.
class IconPool {
public:
    // Counts each acquisition and, on the first, loads two icons per Car if the shared table was allocated.
    IconPool(void) {
        if (gCarIconsRefCount == 0) {
            CarIconTable* table = new ("cimgr") CarIconTable;
            if (table) {
                ValueTable* t = LoadValueTable("caricons.val");
                table->count = 0;
                table->icons = new ("cicon") CarIcon[50];
                ValueNode* n;
                for (int i = 0; (n = t->GetChild(i)) != 0; i++) {
                    if (strcmp(n->GetName(), "Car")) {
                        continue;
                    }
                    for (int k = 0; k < 2; k++) {
                        CarIcon* c = &table->icons[table->count++];
                        SafeStrCopy(c->name, n->GetValue("chassis"), 32);
                        if (k) {
                            c->name.Append("_e");
                        }
                        c->tex = LoadTextureByName(k ? "caricons0e.tex" : "caricons0.tex", 0);
                        c->overlay = LoadTextureByName(k ? "caricons1e.tex" : "caricons1.tex", 0);
                        c->u1 = n->GetFloat("u1");
                        c->v1 = n->GetFloat("v1");
                        c->u2 = n->GetFloat("u2");
                        c->v2 = n->GetFloat("v2");
                    }
                }
                FreeValueTable(t);
            }
            gCarIcons = table;
        }
        gCarIconsRefCount++;
    }
};

// Counts a reference through IconPool, which tries to load the table on first use, and returns gCarIcons.
inline CarIconTable* CarIconTable::Acquire(void) {
    IconPool pool;
    return gCarIcons;
}

#endif
