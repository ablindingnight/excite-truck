#ifndef GAME_CAPTIONCTX_H
#define GAME_CAPTIONCTX_H
// The caption value stored by a text MenuItem. NoCaption selects the default.

// What a text item's caption is, as the item stores it.
enum CaptionKind { kCaptionNone };

// Holds the caption value that a text MenuItem copies into arg0.
struct CaptionContext {
    int value;
    CaptionContext(int v = 0) : value(v) {}
    CaptionContext(CaptionKind kind) : value(kind) {}
};

// The default caption of a text item: MenuItem(name, text, NoCaption()). It converts to the kind an item stores;
// the item builds its context from that kind (CaptionContext c(none)).
struct NoCaption {
    CaptionKind kind;
    NoCaption(void) : kind(kCaptionNone) {}
    operator CaptionKind() const { return (CaptionKind)kind; }
};

#endif
