#ifndef GAME_BUILDQUERY_H
#define GAME_BUILDQUERY_H

// Which build this is.
//
// The game is compiled as if it tested the build kind at a few places, so those places read it into a local and test it:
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
