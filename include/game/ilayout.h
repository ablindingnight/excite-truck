#ifndef GAME_ILAYOUT_H
#define GAME_ILAYOUT_H
// Screen layout lookup interface (implemented by ovlayout.cpp's Layout): named text, art, box, and
// art-set elements plus layout-editor hooks.
#include "game/common.h"

// What every layout element has.
struct ElemBase {
    // Leaves name, position and anchor unset. The empty event queue keeps the editor's HitTest from running.
    ElemBase(void) {}
    // Shares the name pointer and copies the position and justification when a layout element is copied.
    ElemBase(const ElemBase& o) : name(o.name), pos(o.pos), elemJust(o.elemJust) {}
    // The element's "name" in the layout; Find, FindArt and FindGart match it ignoring case.
    const char* name;  // offset 0x0
    // Layout "x" and "y" in a 640 x 480 page from the top left, y down: a text's anchor or a box's top left.
    V2 pos;            // offset 0x4
    // Wide and letterbox X anchor. Zero picks by position, 1 shifts right and 2 left. Bit 0x20 scales width.
    s32 elemJust;      // offset 0xC
};

// An element with a size (art and boxes).
struct BoxElem : ElemBase {
    // Width in layout units, "wid" in the file; drawing divides it by the widescreen scale when elemJust has 0x20.
    f32 w;  // offset 0x10
    // Height in layout units, "hit" in the file.
    f32 h;  // offset 0x14
};

struct TextElem;
struct ArtElem;
struct GartElem;
struct gArtSet;

// Overlay layout with named text, art, gArt and set lookups, editing and saving.
// LoadOverlayLayout returns NULL if the layout has no table.
class ILayout {
public:
    ILayout(void);
    // Leaves removal from the editor and cleanup of layout data to the concrete Layout destructor.
    virtual ~ILayout(void) {}
    virtual TextElem* Find(const char* name) = 0;
    virtual ArtElem* FindArt(const char* name) = 0;
    virtual GartElem* FindGart(const char* name) = 0;
    virtual gArtSet* FindSet(const char* name) = 0;
    virtual void Edit(void) = 0;
    virtual void ToggleEdit(void) = 0;
    virtual int IsEditing(void) = 0;
    virtual void Save(void) = 0;
};

// A group of drawing commands for a layout (ovlayout.cpp's OverlayCmd).
class IOverlayCmd {
public:
    // Leaves the command lists and any owned layout for OverlayCmd to release before base destruction.
    virtual ~IOverlayCmd(void) {}
    virtual void Draw(void) = 0;
};

#endif
