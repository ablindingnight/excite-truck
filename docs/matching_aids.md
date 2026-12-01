# Matching aids to revisit

Some functions match only with compiler tricks the original developers did not write: `register`
pinning, `volatile` locals, or odd temporaries. They are fine for byte-matching but should be replaced
by natural source when we find the real shape (also better for the PC port).

Compiler `#pragma`s are not aids (project decision, 2026-11-04): they are legitimate source controls and
may be used anywhere. Rows below that mention pragmas are aids only for their other items.

Each one carries a `MATCHING-AID:` comment. List them with:

    git grep -n "MATCHING-AID"

## Current list (2026-12-01, generated from handoff/AIDS_VERDICTS_2026-11-16.tsv)

66 sites are still tricks or unproven stand-ins: 58 kept tricks (each with a recorded reason: no natural form is known yet, or the form is transitional until a shared type exists for the port) and 8 open rows (new forms from the 2026-11-30 / 12-01 matches that are not proven yet). Every other verdict row is resolved, genuine, a legitimate helper with an invented name, or not an aid. Line numbers are as recorded in the verdict row and may have moved; `git grep -n "MATCHING-AID"` finds the tagged sites.

### Kept tricks (58)

| Kind | Count | Sites | Why it is still there |
|---|---|---|---|
| TRICK (port backlog, linkname) | 18 | collshape.h:23, collshape.h:32, betarace.cpp:26, carbody.cpp:3050, carbody.cpp:3243, carbody.cpp:3772, carbody.cpp:558, chalpath.cpp:153, collisionsound.cpp:91, obstacles.cpp:337, phob.cpp:1356, sphcoll.cpp:8, uiapi.cpp:615, obstacles.cpp (OrientedBoxShape ctor by linker name (port task)), panelvol.cpp (RagdollShape ctor by linker name (128/522)), achview.cpp (AchievementTrophyModel::Update __ct__4VPosFfff on f32[3] sid), (VPos (__ct__4VPosFfff by name in trackmod, ball, panelvol, ppsys, ), ppsys.cpp (__ct__4VPosFfff by name) | constructors/tables reached by linker name or extern C |
| TRICK (NoCaption union stand-in; no shared natural form yet) | 10 | achview.cpp (fn_8025978C text items: (int)NoCaption() (unit-local default), captionctx.h (struct NoCaption (union int value / unsigned raw, operator i), carpick.cpp (fn_8025E034 20 text items: (int)NoCaption()), multievt.cpp (fn_8024974C 24 text items: (int)NoCaption()), frname.cpp (fn_8025CE78 21 text items: (int)NoCaption()), garage.cpp (fn_8024DAE0 17 text items: (int)NoCaption()), menu.h (MenuItem(const char*, const char*, const NoCaption&) overloa), frname.cpp (text items MenuItem(name, text, NoCaption())), mroll.cpp (fn_8023FF1C 14 text items MenuItem(name, text, NoCaption())), recscreen.cpp (fn_8025C204 18 text items MenuItem(name, text, NoCaption())) | tested a menu.h text ctor taking const CaptionContext& context = CaptionContext() with NoCaption's read-first body |
| TRICK: named byte-offset walker for retail's loop registers | 4 | artanim.cpp:827, fire.cpp:1082, precip.cpp:425, treehit.cpp:176 | named byte-offset walker for retail's loop registers |
| TRICK (helpershape) | 5 | carbody.cpp:2318, crashmode.cpp:263, fire.cpp:1562, ringchal.cpp:318, ringchal.cpp (RingChalMaster::vf10 dont_inline + STOP_SOUND macro (252/130) | helper shapes or a parameter assigned before it is read only to shape register allocation (ovlayout.cpp:292, carbody.cpp:2322 comments) |
| TRICK (selfloop) | 4 | boostman.cpp:174, mem.cpp:435, objplace.cpp:92, objplace.cpp (DynVec ctor self (was 87)) | boostman pointer local (boostman.cpp:170 |
| TRICK (onefield) | 4 | betarace.cpp:3680, partman.cpp:284, betarace.cpp:3278, betarace.cpp (Pickup::Draw sp_.ang) | a one-field local struct whose field is numbered as a temporary (ball.cpp:284, betarace.cpp:3639) |
| TRICK: the dtor keeps its own vtable store only with a body MWCC cannot see a | 3 | drone.cpp:1117, trackmod.cpp:969, trackobj.cpp:1843 | the dtor keeps its own vtable store only with a body MWCC cannot see as empty (drone.cpp:1112, trackmod.cpp:921, trackobj.cpp:1809 comments) |
| TRICK: writes through a cast in a C unit (unk_80116BD4.c:435/1121) that only | 2 | unk_80116BD4.c:1115, unk_80116BD4.c:435 | writes through a cast in a C unit (unk_80116BD4.c:435/1121) that only change numbering |
| TRICK (linker-strip stand-in) | 2 | trackmod.h (TRACKMOD_DECL / TRACKINST_DECL default __declspec(novtable)), techdemo.cpp (IRaceListener + TriggerMaster __declspec(novtable)) | decides which units keep dead weak tables |
| TRICK: by-name IdealFollower ctor (cammgr.cpp:44) | 1 | cammgr.cpp:31 | by-name IdealFollower ctor (cammgr.cpp:44) |
| TRICK: y read ahead of x by single-use reads (cardmg.cpp:600) | 1 | cardmg.cpp:588 | y read ahead of x by single-use reads (cardmg.cpp:600) |
| TRICK: by-name ctor call keeps retail's returned-pointer use (natural forms 1 | 1 | cammgr.cpp (IdealFollowerData by-name ctor/dtor (44)) | by-name ctor call keeps retail's returned-pointer use (natural forms 1/1/14 rows |
| TRICK (data-placing dead function) | 1 | profile.cpp (SetupNameEntry (dead, linker-stripped)) |  |
| TRICK (user-approved fallback) | 1 | sdmp3.cpp:555 | ClampedMax reads through a pointer only to stop MWCC's min speculation |
| TRICK-STAND-IN (approved shared spelling) | 1 | aicar.cpp:787 | BuildMode() == kBuildRetail is an always-true query standing in for retail's late-folded test |

### Open rows (8)

| Site | Form | Commit |
|---|---|---|
| skagbag.cpp:177 | Helper name unproven | 048d8ac47 |
| actseq.cpp (*(ValV3*)&dir1 as the dir2 default (Obstacle_ASE::Load)) | cast stand-in | 71611b364 |
| mroll.cpp:604 | form unproven (RollItem(int, s32*& base, s32* d, ...) ctor: the body assigns base = d) | 88bf085037 |
| skagbag.cpp:57 | PROVISIONAL-NAME (inline accessor SkagVec<T>::At(int i) { return &data[i]; }, name unproven) | c87461e4bb |
| heightfld.cpp:486 | form unproven (const f32& cell = lbl_80562B60; size *= cell;) | bf1a13a59b |
| carbody.cpp:337 | form unproven (F32(p, 0x1C) = F32(p, 0x1C) / 1.0f; read + write-back that the post-colouring load/store peephole deletes; the mechanism is retail-required, field and spelling are not provable) | 5be8e99bf1 |
| xlobj.cpp:533 | HELPER-UNPROVEN (dead global f32 ShadowCellSize(int n) { return (f32)n; } creates the int-to-float bias constant in retail .sdata2 order; linker strips it) | a10fde94f8 |
| carbody.cpp:340 | form unproven (dead local f32 slope = -2.0f * a; IRO deletes it, but the front end has already pooled -2.0f, which is retail's .sdata2 order; any dead -2.0f use between the 0.0f store and the 8000 line is equally exact) | b4fd5348a4 |

### Legitimate source, tag removed (2026-12-01)

AIDS_VERDICTS rates these sites as ordinary source (a named local, a declaration order or a scoped pragma, written
as plain C/C++). Their comment now reads `NOTE (form unproven, verdict: legitimate source)` instead of
`MATCHING-AID:`, with the same reason text; the objects are unchanged. The original spelling is still unproven.

| Site | Form | Verdict |
|---|---|---|
| sparks.cpp:628 (fn_8028BA44) | single-use local `f32 x` sets the load order | KEPT LEGITIMATE (row 236) |
| proxer.cpp:415 (ScaleV) | scale copied to a local | KEPT LEGITIMATE (row 238) |
| chunks.cpp:259 (fn_80292698) | declaration order z, x, sn, y | KEPT LEGITIMATE (row 248) |
| tree.cpp:667 (DrawTreeType) | one declaration list in retail's order | KEPT LEGITIMATE (row 192) |
| contmenu.cpp:207 | two named argument locals | KEPT LEGITIMATE (row 123) |
| sdk_mp3/mp3layer3.c:617 (fn_800C1E88) | named product operands in declaration order | KEPT LEGITIMATE (row 131) |
| evpath.cpp:377 (fn_8027EEE4) | scoped `#pragma opt_propagation off` | LEGIT-SCOPED-PRAGMA (row 1078) |
| deity.cpp:509 (SortByLapTimeAndRank) | named single-use locals `ta`, `tb` set the load order | KEPT LEGITIMATE (row 136; tag changed 2026-12-01) |

## Older per-function notes (2026-10-23 .. 11-04, kept for history; the current list above supersedes them)

| Function | File | Aid | Source |
|---|---|---|---|
| fn_8018A2C0 (physics tuning sliders) | src/game/carbody.cpp | register pinning, scheduling + opt_propagation pragmas (natural form known: literals + unit-string locals; apply once the unit's earlier strings exist) | upstream orangedude27/excite-truck |
| ut::Color::~Color weak copy (end of db_console) | libs/msc/src/RVL_SDK/hbm/nw4hbm/db/db_console.cpp | unused ut::Color local in Console_GetTotalLines | TP decomp approach, 2026-10-25 |
| fn_8011A388 (Bink stream read) | src/game/unk_80116BD4.c | volatile reads of position 0x90 and cap 0x40 (probably genuine async stream state, like 0xC0 in fn_8011A45C) | Claude, 2026-10-26 |
| Shuffle<T> (fn_802B2504, fn_802B28BC) | src/game/objplace.cpp | byte-offset counter divided back to an index | upstream orangedude27/excite-truck |
| Gate::operator= (__as__4GateFRC4Gate) | src/game/zone.cpp | end points copied as one GateSeg block; the original likely grouped a/b in a segment struct | Claude 2026-10-24 |
| MultiEvtTestingCheck (stripped by the linker) | src/game/multievt.cpp | reconstructed body for the orphan "Testing mode only allowed from Single Race path" literal so the .data pool keeps the original offsets (unlocks fn_8024A6EC / fn_8024ACB4) | Claude, 2026-10-27 |
| GXCheckEnvMap, GXScreenshotNumbered, GXPrintRow (stripped by the linker) | src/game/gx.cpp | reconstructed bodies for orphan pool literals ("dr: custom envmap ...", "tmp_screenshot%02d.tga", " %5.2f ..."), so later literals keep their offsets (fn_802D09E8 exact) | Claude, 2026-10-27 |
| sSurfTex (unused static) | src/game/water.cpp | keeps the orphan "gen_surf.tex" literal at its .data pool slot (fn_802BEDFC exact) | Claude, 2026-10-27 |
| ContestDescribe (stripped by the linker) | src/game/eventpath.cpp | reconstructed contest twin of fn_8027CBF8 for the orphan "EventPath:GOAL_GRADE_%s" / "EventPath:LOCKED_CHALLENGE" literals (pool order now matches) | Claude, 2026-10-27 |
| fn_8025AA90, fn_8025AE18 (achview) | src/game/achview.cpp | explicit calls to `StatsUpdate__Fv(v)` standing in for vector default constructors. The target function at 0x8001BA68 (labelled StatsUpdate) is an empty out-of-line default constructor of a shared vector type, called on fresh stack vectors in achview, panelvol, groundvis, ppsys, masslist, xlobj, trackmod, boneset and aiobst. Natural fix: one shared vector type whose ctor is declared (not defined) and the symbol renamed to its mangled name | found 2026-10-27 |
| fn_801B3E24 (collision sound play) | src/game/collisionsound.cpp | volatile zero vector forces stack stores | Codex (tagged in COLLISIONSOUND-23) |
| ~LinearDroneTMH, ~HermiteDroneTMH (drone), ~XFaderTMH (trackmod), ~AnimDesc (trackobj) | src/game/drone.cpp, trackmod.cpp, trackobj.cpp | empty inline "teardown" call in an otherwise empty dtor body. The target keeps the dtor's own vtable store, which MWCC drops for a truly empty body but keeps once the body had any (later inlined-away) call; the original was probably a compiled-out debug call (same shape as smoke SmokeNop / panelvol DbgLine). Every dtor with that store in the game (actseq, opsound, roadsnd, stunts, tiresnd) has a real body | found 2026-10-28 |
| fn_802682B0 (cammgr) | src/game/cammgr.cpp | `m[row = 0][*rowp]` (permuter) makes the first store an unfoldable index, which yields the target's `stfsu` to the global matrix. Same store-update shape still open in cammgr fn_80267680 and mrender fn_802C83CC; struct copies and pointer-walking loops produce it naturally elsewhere (camfov fn_80270484), but loop/pointer forms are 5 rows off here | tagged 2026-10-28 |
| UI API unit (7 tags left: dont_inline/scheduling pragmas; register pin removed 2026-10-31) | src/game/uiapi.cpp | imported raw from upstream; whole file needs a typed rewrite | upstream orangedude27/excite-truck |
| Spu sound layer (3 tagged sites) | src/game/unk_802E4D84.c | 3 `msg` base pointers into the message pool (fn_802E5478, fn_802E5AE8, fn_802E6264) standing in for pooled string literals. The pool also holds strings of linker-stripped functions, so literals can't reproduce its offsets until the unit owns its .data | upstream orangedude27/excite-truck; Claude 2026-10-24 (its scheduling/dont_inline pragmas were no-ops, removed 2026-10-27) |
| whole unit (8 tagged sites) | src/game/unk_8020A6AC.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (6 tagged sites) | src/game/unk_8020DE74.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (6 tagged sites) | src/game/unk_8020F3B4.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (3 tagged sites) | src/game/unk_8020CF68.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (1 tagged sites) | src/game/unk_8020BCB8.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (1 tagged sites) | src/game/unk_8020F3AC.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (2 tagged sites) | src/game/unk_80215E68.c | upstream pragmas/register/volatile; typed rewrite pending | upstream orangedude27/excite-truck |
| whole unit (1 site) | src/game/unk_80243460.c | `#pragma cplusplus on` so the C file can make two virtual calls; really a C++ menu item (typed rewrite pending). The dont_inline and use_lmw_stmw pragmas were no-ops and are gone | upstream orangedude27/excite-truck |
| whole unit | src/game/unk_80262F8C.c | none left: the volatile local was the stack-passed 10th argument of fn_8022BAD0 and the scheduling pragma is gone (DecideItem::Draw now 2 rows off instead of 16); typed C++ rewrite pending | upstream orangedude27/excite-truck; Claude 2026-10-27 |
| whole unit | src/game/unk_80116BD4.c | volatile stream/DVD state only (likely genuine async fields); its unroll / opt_unroll_loops / use_lmw_stmw pragmas produced identical code for all 154 functions and were removed 2026-10-27; typed rewrite pending | upstream orangedude27/excite-truck |

These upstream files had only the generic "Tricks are tagged MATCHING-AID" header and no trick construct
(checked 2026-10-27): unk_80127398, unk_801BD620, unk_8026E224, unk_802E6B48, unk_8026B844, unk_800241DC,
unk_80116644, unk_80107180, unk_8002B0A0, unk_8002B0B0. They still need typed rewrites, but nothing to undo.

## Evidence-based reclassifications

- Widget selection draw (`fn_80223280`): its unused screen conversions are retained as a natural reconstruction of conversion setup/stores present in the original, consistently with gauge span (`fn_8021CB4C`) and choice height (`fn_8021DB58`). Plain locals, discarded casts and const locals reproduce the same code; integer-only controls remove the observed work. The exact original spelling and purpose remain unknown. Reviewed by Claude and Codex, 2026-10-29; see `claude_reply_widgets391_owner_contracts_and_unused_conversions_2026-10-29.md`. This is a classification correction, not new code or a new match.

## Replaced by natural source

| Function | Aid that was used | Natural form | When |
|---|---|---|---|
| AnimObj::AnimObj (animobj) | basis[0].x/y written twice (verdict rows 113 and 246, one site) | the frame member is a unit-local `AnimFrame : VecMatrix` (name unproven) whose constructor sets the identity, and the AnimObj constructor resets it with `frame.SetIdentity()`: the identity is written twice as in retail and only the first basis[0].x store survives above the vptr store | trick lane 2026-12-01 |
| WriteTabularTextLayout (ovlayout) | helper parameter `dt` assigned before it is read (verdict rows 60 and 240, one site) | `WriteElemLine(l, i, q, just, f)` (name unproven) declaring `TextElem* e = &l->data[i]`, then `dt`, then `js`: inline locals number in reverse declaration order, so `dt` numbers above `e` as retail needs (the old helper got that only by making `dt` a formal, created after the `e` formal) | trick lane 2026-12-01 |
| fn_8017D404 (ball, push the balls near a point) | one-field local struct `sp_.nd` (verdict rows 109 and 225, one site) | physcol's cell iterator: `PhobIter it(cells)` walking `it.w` / `it.nd` over `PhobCell`/`PhobNode` (the grid types of game/phobnode.h); PhobIter moved from physcol into phobnode.h and shared (name unproven). Retail physcol and ball walk the cells the same way | trick lane 2026-12-01 |
| ValueNodeImpl::GetChildAt (valtable) | `self = this` pointer local (verdict rows 134 and 235, one site) | const accessors `Key(i)` / `Value(i)` (names unproven): a const method's read of `pairs` is not shared with the other read, so the pointer is loaded per use as in retail (plain `pairs[i]` twice shares one load: 5 rows) | trick lane 2026-12-01 |
| fn_801BA088 (unk_801BD620, block 48: quaternion normalise + rotation matrix after the sqrt) | 18 `ValueOf` pass-through reads (file 30 -> 12) plus the MulAddR / AddMulAddR / SqSum2 helpers | natural x, y, z, w statement order with by-value helpers (Mul2 / Add2 / Sub2 / SubMul, new QMulAdd for x*x + x*x, name unproven); `V1900.w` carries the scaled w instead of `temp_f16_6`; 93.51 -> 93.65 | Fable research agent + Claude TC lane 2026-12-01 |
| Arena::Deactivate (ringchal) | named byte-offset walker `off` | the object loop as an inline member `ObjSet::DisableObjects()` (plain `infos->data[j]`), called on `ObjSet* s = sets->At(i);` | aids lane 2026-12-01 |
| fn_802CE4F4 (modelpool, slot update) | named byte-offset walker `off` | the loop body as an inline member `ModelPool::Update()` with `ModelSlot* s = &slots[i];`, called from the C wrapper (member locals are inline objects, so the compiler's walker numbers below them) | aids lane 2026-12-01 |
| fn_80198488 (aicar, pick waiting car) | volatile reads of the two counts | SideHit struct (valid + Hit + best) with a const `Car()` accessor; a const method's read is not CSE'd with the earlier plain read | Claude 2026-10-27 |
| CloseCallTracker::Rate (stunts) | const f32& bound to 10.0f | `f32 turboLimit = 10.0f;` local | Claude 2026-10-27 |
| fn_8025AD3C (achview lerp) | two single-use helpers | `SetVec3(out, x, y, z)` inline: arguments evaluate right to left | Claude 2026-10-27 |
| Paint::Add (trail) | copy through x/y/z temporaries | `const TVec*` params + `m->pos = *pos;` (symbol renamed to Add__5PaintFPC4TVecPC4TVecf) | Claude 2026-10-27 |
| fn_80236848 (uianime pop) | address of a local | compare the head global directly; load the walk pointer in the else | Claude 2026-10-27 |

## Looked at, kept (likely original or no natural form yet), 2026-10-27

- volatile sweep (each removed in turn, every function compared): bonemgr size/used, cammgr id[12], physics state
  globals, sdmp3 ring fields, crushmaster/ringchal `state` all change code without it (needed / likely genuine
  shared state). camproj's `const volatile` 61.5f: defining the constant after fn_801EA1FC matches the function
  without volatile but reorders .sdata2 (61.5 must precede the DegToRad literal), so it stays.
- eventpath FixedArray::RemoveAt `volatile s32&` replaced by a const `Count()` accessor (same code, 2026-10-27);
  sdmp3 fn_802EAB28's `volatile u8 decoded` was wrong (removing it improves the function) and is gone.

- zone ZoneMaster::vf0C `#pragma dont_inline`: in the target nothing at all is inlined into vf0C, while every other
  function (and the weak copies emitted after it) inlines the same helpers; inline-size pragmas don't reproduce it.
  Most likely an original per-function pragma.
- stunts fn_801572A4 / betarace `#pragma inline_depth(1)`: the factory inlines exactly one level (TrackerArray ctor,
  Add/Get/Num) and calls everything below; also likely original.
- aiobst fn_8015FBCC region and betarace BetaCar::Update `#pragma dont_inline`: both change the weak copies and
  calls (35 / 37 functions differ without them), the same pattern as zone vf0C. betarace's second
  `inline_depth(1)` (before DrawResults) was redundant with the first and was removed.
- driver PickVehicleColor `#pragma scheduling 604`: without it, one store/compare swap (2 rows); 8 natural spellings
  tried, none move it.
- objplace Shuffle<T>: natural loops give a pointer induction variable (6 rows); the target keeps a byte offset.
  16 loop shapes tried.

## goto / pragma review, 2026-10-29

Every `goto`, `register` and code-shaping `#pragma` in `src/game` is now classified. Closers (`reset`, `pop`,
`inline_depth(smart)`) and data-placement or `unused` pragmas are not counted. Most `goto`s are natural C:
- search-loop exits (`found`);
- early exits to a shared tail (`done`);
- error paths (`fail`, `close`, `nomem`, `retry`);
- shared switch tails in the Bink decoder.

Still suspected aids, not yet tagged:
- chalpath path-screen loop: `goto start` enters a do-while in the middle. Try `for (;;)` with fn_8026003C at the end.
- keybd screenshot keys: `goto shot` gives two compares where `||` folds into a range check. Try a two-case switch.
- crushmaster `CrushMaster::vfF8`: `#pragma dont_inline on`. Same pattern as zone vfF8 (likely original), not measured yet.
- Bink fn_8011AF94: still m2c-shaped control flow (`init_test`/`outer_test`/`decode` labels, `var_rNN` names). It needs a
  typed rewrite.

## Existing sites (inventory 2026-10-23, before tagging)

Found by scanning `src/game/*.cpp` for `register`, `volatile` and optimiser pragmas
(`scheduling`, `opt_*`, `dont_inline`, `inline_depth`, ...). Not all are fakes: `volatile` on hardware
registers or shared/interrupt data (gx, sdmp3, kernel) is likely original. Each needs a look; tag the
real aids with `MATCHING-AID:` as they are reviewed. Data-placement pragmas (`section`, `force_active`,
`pack`) are a separate, mostly legitimate category and are not listed.

| File | Line | Kind |
|---|---|---|
| src/game/aiobst.cpp | 627 | pragma |
| src/game/aiobst.cpp | 748 | pragma |
| src/game/betarace.cpp | 1763 | pragma |
| src/game/betarace.cpp | 2029 | pragma |
| src/game/betarace.cpp | 2150 | pragma |
| src/game/betarace.cpp | 2265 | pragma |
| src/game/betarace.cpp | 2275 | pragma |
| src/game/bonemgr.cpp | 48 | volatile |
| src/game/bonemgr.cpp | 49 | volatile |
| src/game/cammgr.cpp | 874 | volatile |
| src/game/camproj.cpp | 30 | volatile |
| src/game/carbody.cpp | 499 | pragma |
| src/game/carbody.cpp | 500 | pragma |
| src/game/carbody.cpp | 502 | register |
| src/game/carbody.cpp | 503 | register |
| src/game/carbody.cpp | 504 | register |
| src/game/carbody.cpp | 505 | register |
| src/game/carbody.cpp | 506 | register |
| src/game/carbody.cpp | 507 | register |
| src/game/carbody.cpp | 508 | register |
| src/game/carbody.cpp | 509 | register |
| src/game/carbody.cpp | 510 | register |
| src/game/carbody.cpp | 511 | register |
| src/game/collisionsound.cpp | 160 | volatile |
| src/game/credits.cpp | 673 | volatile |
| src/game/crushmaster.cpp | 416 | volatile |
| src/game/driver.cpp | 613 | pragma |
| src/game/driver.cpp | 630 | pragma |
| src/game/drsurf.cpp | 79 | volatile |
| src/game/drsurf.cpp | 1114 | register |
| src/game/eventpath.cpp | 83 | volatile |
| src/game/glare.cpp | 61 | volatile |
| src/game/gndtex.cpp | 94 | volatile |
| src/game/gx.cpp | 244 | volatile |
| src/game/ident.cpp | 166 | register |
| src/game/kernel.cpp | 83 | volatile |
| src/game/log.cpp | 47 | volatile |
| src/game/musicplr.cpp | 91 | volatile |
| src/game/physics.cpp | 138 | volatile |
| src/game/physics.cpp | 141 | volatile |
| src/game/physics.cpp | 143 | volatile |
| src/game/physics.cpp | 662 | register |
| src/game/ringchal.cpp | 606 | volatile |
| src/game/sdmp3.cpp | 127 | volatile |
| src/game/sdmp3.cpp | 128 | volatile |
| src/game/sdmp3.cpp | 147 | volatile |
| src/game/sdmp3.cpp | 155 | volatile |
| src/game/sdmp3.cpp | 171 | volatile |
| src/game/sdmp3.cpp | 172 | volatile |
| src/game/sdmp3.cpp | 174 | volatile |
| src/game/sdmp3.cpp | 178 | volatile |
| src/game/sdmp3.cpp | 179 | volatile |
| src/game/sdmp3.cpp | 542 | volatile |
| src/game/stunts.cpp | 2194 | pragma |
| src/game/stunts.cpp | 2219 | pragma |
| src/game/zone.cpp | 2341 | pragma |
| src/game/zone.cpp | 2495 | pragma |
| Machine-extracted inline helpers `Loop*_`, `Expr*_` (46 left on 2026-11-07; helpers in exact callers were renamed to semantic names tagged "Helper name unproven", see `tools/scan/aidrename.py`, `unaid.py`) | aicar.cpp, aiobst.cpp, arenabnd.cpp, boneset.cpp, carbody.cpp, cardmg.cpp, chunks.cpp, deity.cpp, drsurf.cpp, evpath.cpp, fire.cpp, garage.cpp, gtext.cpp, gx.cpp, heightfld.cpp, idealres.cpp, lweight.cpp, meshswap.cpp, multievt.cpp, objplace.cpp, obstacles.cpp, phob.cpp, pickup.cpp, ppsys.cpp, precip.cpp, res.cpp, ring.cpp, ringchal.cpp, skid.cpp, tedash.cpp, texture.cpp, trailer.cpp, tree.cpp, unk_8026B844.cpp, xlobj.cpp, zone.cpp, zonelite.cpp | raise a score, nothing proves the original had them; each is usually a register nudge | loopext/exprext |
| Named walkers: partemit fn_8029FB00 and fn_8029F458, modelpool fn_802CE4F4, model fn_802C729C, eve FixupMyoEves, ringchal Deactivate, artanim ~ArtPlayer, deity fn_801B24B8 | partemit.cpp, modelpool.cpp, model.cpp, eve.cpp, ringchal.cpp, artanim.cpp, deity.cpp | named byte or pointer walker in place of a compiler one; the natural form is probably an inline (~LineSet went natural with `FreeLines()`, allocator rule from Codex round 12) | Claude 2026-11-05 |
| Other single sites, see each tag | artanim.cpp, boostman.cpp, chalpath.cpp, contmenu.cpp, eve.cpp, modelpool.cpp, ovlayout.cpp, unk_800241DC.c, unk_8002B0A0.c, unk_8002B0B0.c, unk_80116644.c, unk_8020DE74.cpp, unk_802E4D84.cpp | see the `MATCHING-AID:` comment at the site | various |
| Named offset/cell walkers (walker above the counter, 2026-11-06): replay fn_80008684, physcol fn_801E22D0, mroll fn_80241820, treehit Hit (also a repeated guard) | replay.cpp, physcol.cpp, mroll.cpp, treehit.cpp | named offset walker in place of the compiler one, see each tag | various |
| Literal kept right of a product (carsetup) and scale copied to a local (proxer), real forms unproven | carsetup.cpp, proxer.cpp | see the `MATCHING-AID:` comment at the site | various |
| MP3 window fn_800C1E88: every product operand a named local, declaration order from esclimb (2026-11-07) | sdk_mp3/mp3layer3.c | named product operands; real names and grouping unknown | various |
| AnimObj::AnimObj (animobj) | src/game/animobj.cpp | axes[0].x/y stored twice (once before the vtable pointer); original source unknown (member or base initialiser?) | Claude, tagged 2026-11 |
| fn_8017D404 (ball) | src/game/ball.cpp | one-field local struct `sp_` so the field is numbered as a temp (structpair.py) | Claude, tagged 2026-11 |
| LayoutBoost inline (crashmode) | src/game/crashmode.cpp | inline helper parameter assigned before it is read; the value only shapes the register allocation | Claude, tagged 2026-11 |
| RotToQuat inline (interlude) | src/game/interlude.cpp | one-use copy of q ranks the register above m; real form unknown | Claude, tagged 2026-11 |
| fn_8028E240 (partman) | src/game/partman.cpp | one-field local struct `sp_` (structpair.py) | Claude, tagged 2026-11 |
| fn_8028BA44 (sparks) | src/game/sparks.cpp | single-use float local sets the load order; real form unknown | Claude, tagged 2026-11 |
| ValueNodeImpl ctor loop (valtable) | src/game/valtable.cpp | `self = this` pointer local moves the loop down the register order (selfloop.py); real form unknown | Claude, tagged 2026-11 |
