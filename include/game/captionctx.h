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
// MWCC loads an enum object as an int wherever an int is wanted, and its optimizer only forwards a value between
// identical types. So the style stays in the temporary (a store, then a load) and the kind stays in the register it
// was loaded into when the item was entered: retail's 12 instructions per text item at instruction selection, load
// first (the plain default costs 14, a literal 0 costs 10). handoff/dossier/fable_nocaption_2026-12-02.
/* Names unproven. */
enum CaptionStyle { kCaptionPlain };
struct NoCaption {
    CaptionStyle style;
    NoCaption(void) : style(kCaptionPlain) {}
    operator CaptionKind() const { return (CaptionKind)style; }
};

#endif
