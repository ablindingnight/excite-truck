#ifndef GAME_CAPTIONCTX_H
#define GAME_CAPTIONCTX_H
// A menu caption's context value (MenuItem's caption constructor; widgets' menu entries). Builtin types only, so
// the raw-typedef widgets.cpp can include it. Name unproven.

// What a text item's caption is, as the item stores it.
enum CaptionKind { kCaptionNone };

struct CaptionContext {
    int value;
    CaptionContext(int v = 0) : value(v) {}
    CaptionContext(CaptionKind kind) : value(kind) {}
};

// The default caption of a text item: MenuItem(name, text, NoCaption()). It holds a caption style and converts to
// the kind an item stores; the item builds its context from that kind (CaptionContext c(none)).
// The style and the kind are two types on purpose; merging them changes the compiled game.
/* Names unproven. */
enum CaptionStyle { kCaptionPlain };
struct NoCaption {
    CaptionStyle style;
    NoCaption(void) : style(kCaptionPlain) {}
    operator CaptionKind() const { return (CaptionKind)style; }
};

#endif
