#ifndef GAME_BUILDQUERY_H
#define GAME_BUILDQUERY_H

// Which build this is. Name unproven; PROVISIONAL (handoff/dossier/trick_families_2026-12-02/NOTES.md).
//
// At a few places retail is scheduled as if a conditional branch stood between two statements, but no instruction of
// that test is left. MWCC does this for an equality test of a constant that its IRO does not fold: it reaches the
// back end as li/cmpwi/beq, splits the block for the first scheduling pass and is folded before the second
// (FACTS 2026-11-17 02:20). An enum-typed local is such a value: IRO copy propagation does not replace its use
// (the promoted use type differs from the enum), while an int local is folded early. So these places read the build
// kind into a local and test it:
//
//     BuildKind build = BuildMode();
//     if (build == kBuildRetail) { ... }      // always true, leaves no instruction
//
// What the original tested at these places is unknown. The compared value must be 0: in achview's tally run the test
// shares the loop counter's zero register.
enum BuildKind {
    kBuildRetail,  // 0
    kBuildDebug
};

inline BuildKind BuildMode(void) { return kBuildRetail; }

#endif
