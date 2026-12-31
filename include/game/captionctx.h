#ifndef GAME_CAPTIONCTX_H
#define GAME_CAPTIONCTX_H
// The caption value stored by a text MenuItem. NoCaption selects the default.

// What a text item's caption is, as the item stores it.
enum CaptionKind { kCaptionNone };

// Holds the caption value that a text MenuItem copies into arg0.
struct CaptionContext {
    // What the MenuItem copies into arg0: always kCaptionNone (0), as every text item passes NoCaption().
    int value;
    // Unused integer overload. Stores v unchanged, defaulting to zero if no argument is supplied.
    CaptionContext(int v = 0) : value(v) {}
    // Stores the caption kind as the integer that a text MenuItem puts in arg0.
    CaptionContext(CaptionKind kind) : value(kind) {}
};

// The default caption of a text item: MenuItem(name, text, NoCaption()). It converts to the kind an item stores;
// the item builds its context from that kind (CaptionContext c(none)).
struct NoCaption {
    // Always kCaptionNone (the constructor); the conversion hands it to the text MenuItem.
    CaptionKind kind;
    // Sets kind to kCaptionNone, giving the text item's caption argument a value of zero.
    NoCaption(void) : kind(kCaptionNone) {}
    // Returns the stored kind. This selects CaptionContext(CaptionKind) over the integer overload.
    operator CaptionKind() const { return (CaptionKind)kind; }
};

#endif
