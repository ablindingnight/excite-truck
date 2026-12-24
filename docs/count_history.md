# How the trick count grew

This is the long form of the count in the [README](../README.md). The numbers below are from the days they were written;
the current ones are in the README and the [audit list](audit.md).

The number of open sites went up on 2026-12-16 because a fresh reading of the source added 41 sites, nearly
half of them already fixed, and again on 2026-12-17, when a reading of the 320 files no audit had covered added 80 more (such as a test
that is always true, or a constant like 0.39999998f that nobody would type). A closer look at the candidates from that reading
added 43 more the same day and 18 more on 2026-12-18; a fresh reading of every file that day added 131 more. Most of them are only suspected. On 2026-12-22 two fresh readings with the newest rules added 63 more (39 tricks, 24 that the shipped game really does); 36 were fixed the same day. A reading of the headers that afternoon added 22 more (14 tricks, 8 that the shipped game really does), and a search for local values read in reverse order (usually the arguments of one of the team's own helper calls) added 108 (74 tricks, 34 that the game really does). On 2026-12-22 the count reached 0 open; that night a last line-by-line reading of every file by two teams (A to M and N to Z) added about 270 more, and many fell to plain forms at once. Leftover matching hacks in library code (the Nintendo SDK, MSL and code from other projects) are kept on a separate list and are not in these numbers. The list is still not complete. By the end of 2026-12-23 the count had come back to 0 open.

Our count has been wrong before, so here is how it was corrected. Until 2026-12-16 the README said 798 fixed of 1,005. That was too high: the tool
took a site as fixed when its line had moved or been reworded, and some sites were listed twice. Reading the doubtful ones again put
the number at 749 of 983; the work since then is on top of that. Earlier checks on 2026-12-09 reopened 18 sites we had called fixed
and 147 we had called real code. Every site and what became of it is in the [audit list](audit.md).

Casts between our own look-alike vector and matrix types are counted separately: 983 became 278 on 2026-12-09.
