#ifndef GAME_BUILDQUERY_H
#define GAME_BUILDQUERY_H

// Which build this is.
//
// A few places in the game read the build kind into a local before testing it, as in the example below.
//
//     BuildKind build = BuildMode();
//     if (build == kBuildRetail) { ... }      // always true
//
// What the original tested at these places is unknown.
enum BuildKind {
    kBuildRetail,  // 0
    kBuildDebug
};

// Returns the retail constant unconditionally. This code never selects kBuildDebug.
inline BuildKind BuildMode(void) { return kBuildRetail; }

#endif
