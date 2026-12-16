#ifndef GAME_ILAYOUT_H
#define GAME_ILAYOUT_H
// A screen layout's lookup interface (ovlayout.cpp's Layout implements it): the named text, art, box and art-set
// elements, and the in-game layout editor. One declaration for every unit (port ODR work, 2026-11-16).
#include "game/common.h"

// What every layout element has.
struct ElemBase {
    ElemBase(void) {}
    const char* name;  // offset 0x0
    V2 pos;            // offset 0x4
    s32 elemJust;      // offset 0xC
};

// An element with a size (art and boxes).
struct BoxElem : ElemBase {
    f32 w;  // offset 0x10
    f32 h;  // offset 0x14
};

struct TextElem;
struct ArtElem;
struct GartElem;
struct gArtSet;

class ILayout {
public:
    ILayout(void);
    virtual ~ILayout(void) {}
    virtual TextElem* Find(const char* name) = 0;
    virtual ArtElem* FindArt(const char* name) = 0;
    virtual GartElem* FindBox(const char* name) = 0;
    virtual gArtSet* FindSet(const char* name) = 0;
    virtual void Edit(void) = 0;
    virtual void ToggleEdit(void) = 0;
    virtual int IsEditing(void) = 0;
    virtual void Save(void) = 0;
};

// A group of drawing commands for a layout (ovlayout.cpp's OverlayCmd). Name unproven.
class IOverlayCmd {
public:
    virtual ~IOverlayCmd(void) {}
    virtual void Draw(void) = 0;
};

#endif
