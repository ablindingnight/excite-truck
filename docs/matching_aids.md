# Matching aids to revisit

Some functions match only with compiler tricks the original developers did not write: `register`
pinning, `volatile` locals, or odd temporaries. They are fine for byte-matching but should be replaced
by natural source when we find the real shape (also better for the PC port).

Compiler `#pragma`s are not aids (project decision, 2026-11-04): they are legitimate source controls and
may be used anywhere. Rows below that mention pragmas are aids only for their other items.

Tagged entries carry a `MATCHING-AID:` comment; other counted families and untagged OPEN debt are listed separately below. List the tags with:

    git grep -n "MATCHING-AID"

## Current list (2026-12-02, reconciled with the live scanner)

Reconciled on 2026-12-02 against `recount.py`, the current source and handoff/AIDS_VERDICTS_2026-11-16.tsv. Historical verdict rows are not a counter: multiple rows can describe the same site, and an OPEN name/form record need not match the scanner's patterns.

**15 scanner-counted entries**: 6 `MATCHING-AID` tags, 1 by-name ctor/dtor call site and 8 BuildMode-pattern entries. Of these, **13 are retained entries and 2 are OPEN tags**. (37 before 2026-12-02: the 12 NoCaption sites, two collision-sound lifecycle sites, panelvol constructor, Pickup angle holder and chalpath path-record assignment and Cardmg linked-point position and the engine falloff-ramp update now have natural forms, see Replaced by natural source.) The four OPEN name/form records below include **two untagged records outside that total**. Historical verdict rows and the old “28 kept + 9 open” split are not a live counter; the heightfield reference was replaced by the real query described below. The six novtable sites were already reclassified by the user-approved 669a61484a (43 -> 37); older 43-site totals predate that change.

The scanner has a known scope defect: its eighth BuildMode entry is the commented example in `include/game/buildquery.h:14`, while the real enum selector `aidriver.cpp::EvaluateBuildQueryCase` is not recognized (`switch`, value 1). Thus 15 is a reproducible scanner total, **not a complete census of every unproven source form**. New G10 helper-name drafts are separate naming debt, not extra counted tricks; see [G10 helper audit prep](g10_helper_audit.md).

The SDK/MSL libraries retain **1** `MATCHING-AID` tag (GXTexture.c 0, MSL 0, db_console 1), excluded from the game scanner. Another 49 SDK/MSL tagged sites now use ordinary reference-cross-checked definitions in `ansi_files.c`, `buffer_io.c`, `direct_io.c`, `file_io.c`, `FILE_POS.c`, `mbstring.c`, `printf.c`, `strtoul.c`, `GXTexture.c`. The original linker strips their unreferenced functions/data normally; per-file and combined native source links are retail-identical. The `db_console` unused Color destructor anchor remains OPEN: the same-family TP reconstruction uses the same workaround, and removing it loses the required destructor. Reference code establishes the library operation, not proof of the historical source spelling. The 13 pool-string reconstructions and six novtable sites remain legitimate under the recorded user decisions.

### Retained scanner entries (13)

| Kind | Count | Sites | Why it is still there |
|---|---|---|---|
| Walker / loop register order | 3 | fire.cpp:1021, treehit.cpp:162, boostman.cpp:170 (artanim ~ArtAnimManager walker removed 2026-12-02: inline FreeAnims with `for (int i = list->Count(); i-- > 0;)`; precip offset/pointer variable removed 2026-12-02: the view records start at +4 in the world state, plain `&world->views[view]`; objplace DynVec self copy removed 2026-12-02: DynVec derives from ArrayRef, whose destructor gives the constructor its own copy of this) | named byte-offset walkers or a self-pointer copy that set retail's loop registers; no natural exact form yet (ATTEMPTS has the mechanisms) |
| One-field struct / cast numbering | 1 | unk_80116BD4.c:1118 (mult64anddiv's remainder slot removed 2026-12-07: plain copy-then-update statements) | a field or cast write that only changes numbering or read order |
| Linker name / by-name ctor, dtor or table | 1 | water.cpp RenderBody (Viewport) | constructors, destructors or tables reached by mangled name; transitional until the shared vector/shape/widget types exist (port task) |
| BuildMode-pattern entries (approved shared spelling; simpler form 2026-12-01) | 8 | seven tests: achview.cpp, aicar.cpp, cardmg.cpp, interlude.cpp, playcar.cpp, recscreen.cpp, tedash.cpp; plus the header example at buildquery.h:14 | an always-true test standing in for retail's late-folded test, now a plain enum local: `BuildKind build = BuildMode(); if (build == kBuildRetail)` (game/buildquery.h: enum + inline query, no class). IRO does not constant-propagate an enum-typed local (IRO_is_CPtypeequal: the promoted use type differs from the def), so the test survives to the back-end fold; an int local folds early. Reclassification as legitimate source is a pending user decision (handoff/MORNING_QUEUE_2026-12-02.md; evidence handoff/dossier/trick_families_2026-12-02/NOTES.md) |

### Existing OPEN name/form records (4; two counted, two outside the scanner)

| Site | Form | Included in scanner total? |
|---|---|---|
| carbody.cpp:344 | dead `-2.0f * a` that sets .sdata2 order (b4fd5348a4) | yes (tag) |
| drone.cpp:1012 | compiled-out delete keeps the dtor's vptr store | yes (tag) |
| mroll.cpp:617 | RollItem(int, s32*& base, s32* d, ...) ctor (form unproven) | no (untagged debt) |
| xlobj.cpp:519 | dead ShadowCellSize(int) for .sdata2 order (form unproven) | no (untagged debt) |

### Carbody comparison uses a real named flag (2026-12-03)

The last `NearZeroD` call in `StepCarBodies` now computes `f32 zeroMagnitude = (f32)__fabs(car->f2650); int isZero = zeroMagnitude <= __float_epsilon[0];` and branches on `!isZero`. This is a narrowed absolute value followed by an ordinary used comparison result; the invented duplicate helper is removed. A bool-local control compiles to the same object. The existing unit already uses named comparison flags (for example `down` in this physics step).

All 88 compiled function bodies (10,748 RAW words), all raw relocations, allocated data/attributes and numeric symbol fields are unchanged; only 92 generated string-name suffixes differ. A complete unchanged 763-input private native source link reproduces retail byte for byte, with the other 762 inputs held. The stock guarded source/docs commit also validates the normal link. This removes one retained scanner tag (17→16, retained15→14); the unrelated carbody slope/pool aid stays OPEN. No volatile, flags, precision change, fabricated operation or extra type was added. This does not recover original local names or imply other helpers are artificial.

### Remaining non-G10 OPEN debts: measured boundaries (2026-12-02)

The remaining unresolved forms below retain their OPEN verdicts. Compiler mechanisms explain an effect; they do not by themselves establish the original helper or justify an invented dead operation.

- **Carbody slope remains OPEN:** the unused `-2*a` emits a literal load and multiply at instruction selection; both disappear before pass-1 scheduling. Removing it preserves the function instructions but cycles three entries in the 720-byte `.sdata2` pool (`-2`, `8000`, `0.3`) and changes relocations. The older reference compiler's `TOC.c::createfloatconstant` interns a typed literal across the translation unit and `ObjGen_DeclareFloatConst` appends its bytes at the first backend request, which need not be the first lexical declaration. Actual GC3.0a5 uses share the same `-2` pool cell across three functions. This explains the pool effect without reconstructing a justified unused operation. The separate self-writeback has been replaced by the complete falloff-ramp operation below.
- **Skag accessor and dot (RECLASSIFIED 2026-12-02, user-approved via TC: natural accessor / 2D dot helpers, names unproven; NOTE comments at skagbag.cpp At and Dot2; exact TP/TWW precedents m_Do_ext.h address accessor and JGeometry 2D dot):** same-capture native Object pointer, name and type joins reach initial variable assignment and allocator graph ownership. Replacing actual `At` calls by direct addresses removes one assigned GPR force-load temporary; replacing `Dot2` calls by their two-product sums removes two assigned FPR force-load temporaries. `CInline_ReturnCheck` and `GenerateForceLoadTempAssignment` explain that materialization route. TP/TWW have ordinary address-returning accessors and 2D dot operations, supporting natural operations but not these original names/signatures. Reclassification remains a proposal for the user, not an applied verdict.
- **RollItem base-output ctor:** moving the used base assignment to the call argument lowers the function to 95.30% despite retaining 549 instructions; member-initializer spelling gives 99.24%. Argument setup precedes the inlined body (`CInline_SetupArgsExpression`); actual initializer chunks are 101/101/102/102 PCodes, versus 101/101/102/103 for the argument-assignment control. `CodeGen.c::newstatement` cuts only after the current block exceeds 100. This does not reconstruct retail's invisible cut or prove the original output-constructor API. It stays OPEN.
- **ShadowCellSize:** removing the unused conversion leaves surviving function instruction bytes but changes the constant pool and relocation records. `Operands.c::convert_integer_to_floating` requests the signed conversion bias through `load_floating_constant` / `createfloatconstant`. Using the helper for the real grid-size conversion instead loses six instructions. No justified earlier caller or source origin was found; the dead helper stays OPEN.

All 22 ordinary source measurements, strict image gates, three calibrated force-load captures, five calibrated stage captures, corpus paths and rejected controls are indexed in `handoff/codex_tasks_2026-12-02/REPORT_opendebts.md`. The force-load observer's first wrong-object diagnostic was retained as rejected; its final wrapper rejects that real mismatch before publishing JSON. Only the final application is evidence. No retail AST, cross-run Object identity, universal temp-survival rule or all-source impossibility is claimed. The reference compiler source is older than the actual GC3.0a5 captures.

### Engine falloff-ramp update replaced the self-writeback (2026-12-02)

`BuildTorqueCurveFromConfig` writes the engine record beginning at `CarElem::f4`. Its relative fields `+0x1C/+0x20` are therefore `CarElem::f20/f24`. Both `ApplyCurve` and `Torque` consume these together as `rate * max(0, rpm - threshold)`. Updating this real threshold/rate pair is an ordinary complete ramp operation: preserve the current threshold and install the calculated `hp / 8000` rate. `SetEngineFalloffRamp` writes both supplied fields through `f32&` outputs; the independent divide-by-one is gone. The helper name and original API boundary remain unproven.

This adds no numeric operation, dummy argument, storage type, cast view, precision control or ABI change. The unchanged threshold is part of the complete pair update. Actual native captures retain its load/copyback during pass 1 and remove the redundant copy before pass 2; the exact unlink caller is not asserted. The final source retains all 88 compiled bodies (10,748 RAW words), 1,410 ordered qualified references, allocated images/attributes, raw relocation records and numeric symbol fields. Only generated names in `.strtab` change, including three explicitly checked static-local suffix pairs. All 80 retail functions and data remain100%, and the full normal source-linked DOL is retail-identical. The unused slope/pool aid remains OPEN.

### Drone boundary and resolved Pickup angle (2026-12-02)

The drone handler delete remains an unproven matching aid. Pickup's one-field angle holder has been replaced by a natural bound scalar reference and explicit translation copy.

- **Drone:** ordinary empty, implicit and nonthrowing empty destructors each give 16 instructions instead of retail's 19 in both handlers. The missing three instructions load and store the handler vtable pointer. Whole-object calibrated native captures show that write already absent at instruction selection; the observed later unlinks remove only register copies. The older reference compiler's `CABI_TransDestructor` / `CABI_InitVTablePtrs` explains vtable initialization, and `scandelete` resolves the manager destructor before constant folding. It does not expose the actual GC3.0a5 predicate that omits the empty handler's write. That frontend predicate and a natural source replacement remain open; adding arbitrary work would merely replace the aid.
- **Pickup angle, resolved:** a lifetime-extended `const f32& angle` holds the real angle, and the complete translation copy writes `m.t.y`, then `.x`, then `.z`. No extra arithmetic or unused work is needed. Both baseline and the former 99.96 reference control enter pass 1 with the same X-before-Y load order; the difference arises after register allocation. In the losing control, Y gets `f1`, whose store must precede the later `fmr f1,angle`. That anti-dependency gives Y-load height5 versus X-load height4 at pass2 cycle1 (uncover1 for both), so Y wins. Copying Y before X gives X `f1`; pass2 then restores retail's X-before-Y load/store sequence. These are the current ValVec3 X/Y fields (stack loads36/40, stores100/104); older notes called them Y/Z. All 224 function bodies, 1,897 qualified text references, section images/attributes and raw relocation records hold. Only compiler-generated local numeric names in `.strtab` change; the full normal source-linked DOL is retail-identical. This is measured GC3.0a5 behavior and a natural reconstruction, not proof of historical source spelling.

Evidence and all nine source controls: `handoff/codex_tasks_2026-12-02/REPORT_tricks.md`. The positive controls use the actual GC3.0a5 executable; the public compiler source is an older reference, not an asserted identical implementation.

### Heightfield local reference replaced by a real cell-size query (2026-12-02)

GenerateHeightField now consumes `HeightCellSize()` instead of a local `const f32&` alias. The query reads the externally declared cell-size constant before its initializer is visible, modeling an ordinary declaration-only header boundary. Its original name/API is unproven; the body performs the actual cell-size read, with no extra or unused operation.

Compiler cause: CInit records an initialized const float as Q_INLINE_DATA; CExpr_RewriteConst replaces a direct read of that object with EFLOATCONST. A query parsed against the extern declaration keeps the named read. Actual GC3.0a5 controls show that a direct read and a query defined after the initializer both retain 177 instructions but change relocations; the declaration-only query preserves all function bytes, allocated data/attributes and raw relocation records. Only generated numeric local names in .strtab change. The complete source-linked DOL is retail-identical. TWW/TP c_m3d.h's inline cM3d_IsZero uses a declared external float constant before its separate definition: a corpus precedent for this source boundary, not proof of the original query name.

### Legitimate source, tag removed (2026-12-01)

AIDS_VERDICTS rates these sites as ordinary source (a named local, a declaration order or a scoped pragma, written
as plain C/C++). Their comment now reads `NOTE (form unproven, verdict: legitimate source)` instead of
`MATCHING-AID:`, with the same reason text; the objects are unchanged. The original spelling is still unproven.

| Site | Form | Verdict |
|---|---|---|
| sparks.cpp:628 (HandleExplosionEvent) | single-use local `f32 x` sets the load order | KEPT LEGITIMATE (row 236) |
| proxer.cpp:415 (ScaleV) | scale copied to a local | KEPT LEGITIMATE (row 238) |
| chunks.cpp:259 (fn_80292698) | declaration order z, x, sn, y | KEPT LEGITIMATE (row 248) |
| tree.cpp:667 (DrawTreeType) | one declaration list in retail's order | KEPT LEGITIMATE (row 192) |
| contmenu.cpp:207 | two named argument locals | KEPT LEGITIMATE (row 123) |
| sdk_mp3/mp3layer3.c:617 (fn_800C1E88) | named product operands in declaration order | KEPT LEGITIMATE (row 131) |
| evpath.cpp:377 (ShowCareerDifficultyUnlocked) | scoped `#pragma opt_propagation off` | LEGIT-SCOPED-PRAGMA (row 1078) |
| deity.cpp:509 (SortByLapTimeAndRank) | named single-use locals `ta`, `tb` set the load order | KEPT LEGITIMATE (row 136; tag changed 2026-12-01) |

### Novtable macros: legitimate source (2026-12-02, user decision)

collshape.h's COLLSHAPE_IFACE_DECL / COLLSHAPE_BASE_DECL (switched off in sphcoll.cpp and betarace.cpp, the units that own
those tables), sdmp3.cpp's Mp3Reader and chalpath.cpp's PathNode use `__declspec(novtable)`. Compiler source and GC 3.0a5
harnesses show it is the only construct that keeps a class's table from being created: every generated ctor/dtor
references its own class's table (CABI_InitVTablePtrs), the weak table is emitted even when the dead base vptr store is
optimised away, and in units whose .data is addressed from the section start the link keeps it (main.dol grows: collshape
+0x20, chalpath +0xA0). A novtable macro that the owning unit switches off is the ATL_NO_VTABLE idiom, so this is the
plausible original form. Comments now read `NOTE (verdict: legitimate source ...)`. Evidence: handoff
TRICK_LANE_HANDOFF_2026-12-01.md (trick-lane-5 novtable section); AIDS_VERDICTS rows "LEGITIMATE (novtable macro)".

### Pool-string reconstructions: legitimate source, invented names and bodies (2026-12-01, user decision)

Retail's .data/.rodata keeps strings (and one MenuState table copy) that no code reads, in creation order at these
places: the original had functions there that the linker dead-stripped. The reconstructions are the natural form;
only their names and bodies are invented. Tags now read `NOTE (legitimate source: invented name and body,
linker-stripped in retail)`. unk_802E4D84's four helpers and widgets' two were never-called `static` functions (the
compiler dropped the code); they are now ordinary global functions that the linker strips, retail's own mechanism
(objdiff unchanged, linked main.dol byte-identical, flipdiff 2026-12-01, trick-lane-4). AIDS_VERDICTS rows:
"LEGITIMATE (invented names/bodies, linker-stripped in retail)".

| Site | Reconstruction |
|---|---|
| ~~chalpath.cpp:68~~ | sBarBot/sBarTop: no longer an unused reconstruction; since the chalpath link (2026-12-01) they are the tables the bar functions copy (see the natural path-record assignment below) |
| eventpath.cpp:775 | ContestDescribe |
| partman.cpp:853 | CreateEditInterface (user-approved 2026-12-02): its warning string survives, and its `new PartTweak` makes the compiler emit TweakBase's all-zero (all-pure) table, retail lbl_8034911C; same pattern as waterpool's WaterCreateEditIface / IWaterIface |
| gx.cpp:1138, 1171, 1297 | GXCheckEnvMap, GXScreenshotNumbered, GXPrintRow |
| multievt.cpp:556 | MultiEvtTestingCheck |
| unk_802E4D84.cpp:230, 290, 368, 1161 | SpuAramMessages, SpuTestMessages, SpuClampVolume, SpuStreamMessages (now global) |
| widgets.cpp:1070, 1769 | WidgetNotifyRemoveUnknown, WidgetGetLineBadRow (now global) |
| profile.cpp (SetupNameEntry) | unused keyboard-state setup (static; builds the MenuState table copy) |

## Older per-function notes (2026-10-23 .. 11-04, kept for history; the current list above supersedes them)

| Function | File | Aid | Source |
|---|---|---|---|
| AddCarTuningEntries (physics tuning sliders) | src/game/carbody.cpp | register pinning, scheduling + opt_propagation pragmas (natural form known: literals + unit-string locals; apply once the unit's earlier strings exist) | upstream orangedude27/excite-truck |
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
| Spu sound layer (3 tagged sites) | src/game/unk_802E4D84.c | 3 `msg` base pointers into the message pool (SpuBegin, GetSpuSample, fn_802E6264) standing in for pooled string literals. The pool also holds strings of linker-stripped functions, so literals can't reproduce its offsets until the unit owns its .data | upstream orangedude27/excite-truck; Claude 2026-10-24 (its scheduling/dont_inline pragmas were no-ops, removed 2026-10-27) |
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

G10's unused `len2` has been replaced by the actual body-row publication on 2026-12-02. The existing scaled XYZ result is copied into the working vector and its snapshot; the three `t[var_r18]` outputs then consume that snapshot instead of independently repeating the same three products. No intervening external read or call is crossed. The snapshot therefore has three real uses and needs no discarded expression to keep it whole. GC3.0a5 ordinary output is byte-identical to the entire 17,040-byte unit object on 1ee89e563c, including code, symbols, relocations and data; native tracing confirms one snapshot lifetime component, three uses and zero splits. The full function is still NonMatching at 98.52915%; this removes its last matching aid without claiming function100. Original local names and API boundaries remain unproven. Evidence: `handoff/codex_tasks_2026-12-02/REPORT_aid_g10_r3.md`.

Cardmg's `DentBodyPoint` linked-point position now uses consumed coordinate results instead of the labelled Y read-ahead: compute the Y position, load the X goal and body coordinates, compute the X position, then install X/Y/Z into the position vector. Each scalar is a real consumed load or sum; arithmetic grouping and stored results are unchanged. The native allocation-order/anchored-target method narrowed five colour differences to zero before correcting the X/Y publication order. All 19 compiled function bodies, allocated data and 298 ordered relocations remain exact; 28 file-local compiler names have explicit numeric-suffix correspondences. The original names and declaration order remain unproven. No unused expression, cast write, qualifier, layout, precision or compiler-policy change was added. Evidence: `handoff/codex_tasks_2026-12-02/REPORT_numberfix2.md`.

Chalpath's declared-only `BarArt::operator=` was replaced on 2026-12-02 by an implemented, used assignment. Each getter copies its actual constant table into a local record; the operator assigns the complete three-pointer `BarArtPaths` payload and returns the destination. Scalar-by-scalar assignment adds an instruction; the complete payload copy preserves all 79 compiled function bodies and allocated data. All 622 ordered relocations and symbol attributes hold under six explicit file-local numeric-suffix correspondences, and the full source-linked DOL is retail-identical. The older reference compiler separates static constant initialization from POD-based safe-const alias handling; whole-object-calibrated GC3.0a5 tracing confirms the assignment expansions are accepted for inlining, without asserting a directly observed POD predicate. Names and original API boundaries remain unproven. No unused declaration, extra stored field, runtime initializer, pragma or compiler-policy change remains. Evidence: `handoff/codex_tasks_2026-12-02/REPORT_chalpath66.md`.

Pickup::Draw's angle holder was removed on 2026-12-02: an ordinary temporary-bound const float reference plus the real Y/X/Z translation assignments reproduces retail. The decisive lane preference is pass2 height after allocation; pass1 original-order ties determine which value receives the call-argument register. No layout, precision, dependency or compiler-policy change.

PanelVol::Init's by-name RagdollShape constructor was removed on 2026-12-02. It now uses the existing shared shape declaration and an ordinary new-expression. A real read-only radius query, parsed against the constant's declaration before its initializer, evaluates the radius before the constructor's other arguments. The plain literal new-expression changes four instructions; the declaration-only query preserves all 40 compiled function bodies, ordered references and allocated data. Native ISEL shows the radius load before the argument setup, with its argument copy removed later. The actual 0.25 value and its pool position are unchanged, and a full native source link is retail-identical. Query/constant names and the original API boundary remain unproven; no argument pass-through, unused work, pragma or layout intervention was introduced.


Collision sound's two linker-name lifecycle sites were removed on 2026-12-02. The manager owns an array of `CollisionSoundSlot`, each containing an `Entry`. With the existing Entry constructor/destructor inline and visible before the manager constructor, MWCC emits the array element callbacks itself: the outer slot destructor supplies the second null check, then the inlined Entry destructor stores Entry's vtable. All 27 function bodies, references, emission offsets and allocated data are unchanged; four provisional function labels become the real C++ lifecycle names. Class/member names remain unproven.

| Function | Aid that was used | Natural form | When |
|---|---|---|---|
| default-context text items (captionctx.h, menu.h, mroll RollItem; 12 recount sites: achview, carpick, frname, garage x2, mroll x2, multievt x2, recscreen) | `NoCaption` as a union written through `int` and read through `unsigned`, and the item constructor reading it through `*reinterpret_cast<const int*>(&none)` into a local context | `NoCaption` holds an `enum CaptionStyle` and converts to `enum CaptionKind` (`operator CaptionKind`); `CaptionContext(CaptionKind)` builds the item's context, `CaptionContext c(none); arg0 = c.value;`. MWCC loads an enum object as `int`, and IRO forwards a value only between identical types (`IRO_is_CPtypeequal`), so the style stays in its temporary (store + load) and the kind stays in the register loaded at argument time: retail's 12 instructions per item. Call sites unchanged. Names unproven. Found by the TC Fable agent (handoff/dossier/fable_nocaption_2026-12-02); all 28 menu.h/captionctx.h units whole-object identical, vardir UNIT=1 no change in the 7 units with sites, DOL unchanged. profile's uncounted sibling (`const CaptionContext&` read through a cast address) stays: its natural version gives identical code but gives the string "demoprofile.lyt" its own .data symbol, which changes the DOL | 2026-12-02 |
| __dt__12CarSoundBaseFv (carbody) | the sound set's destructor written out by its mangled name after ~CarBody (not in the recount) | carbody declares unk_8020DE74's `CarSoundBase` as far as its deletion needs (in-class `virtual ~CarSoundBase() {}`) and ~CarBody deletes f2584 as one: the virtual delete emits the weak copy right after ~CarBody, retail's place. vardir UNIT=1 unit no change, DOL unchanged | trick lane 3 2026-12-01 |
| __dt__6ChunksFv (sparks) | Chunks' destructor written out by its mangled name as an extern "C" function (not in the recount) | sparks' Chunks declares `virtual ~Chunks(void) {}` in class: the virtual `delete` in UninstallEventHandlersAndFreeMemory emits the inline copy right after it (FACTS VIRTUAL-CALL-EMITS-INLINE-COPY), retail's place; the weak copy is the one the DOL keeps. vardir UNIT=1 unit no change | trick lane 3 2026-12-01 |
| fn_801C28A8 / BoxPush (ppsys), ShedPanel WVec (panelvol) | `DefaultConstructVec3(&v)` (vec3_init.h's inline wrapper over the by-name `__ct__11Vec3StorageFv`) on RVec3 locals (ppsys p, q, prev, d) and in WVec's inline constructor (panelvol); 2 recount sites | neither unit needs vec3_init.h's ValVec3-based Vec3Storage: each declares `struct Vec3Storage : RVec3 { Vec3Storage(void); };` (retail's one out-of-line empty constructor, on the RVec3 these units use, as xlobj/ball declare their Vec2) and its vectors are `Vec3Storage` objects (panelvol's WVec is that type). The wrapper is gone from vec3_init.h (no users left). vardir UNIT=1 0 rows, both units no change | trick lane 3 2026-12-01 |
| Ball::Drop (ball, inlined in Update) | `__ct__4Vec2Fv(xz)` by name on an `f32 xz[2]` (a C++ Vec2 could not be declared: the SDK MTX header's `Vec2` typedef was visible) | ball no longer includes revolution/MTX/vec.h (it used two PSVEC calls, now declared on RVec3) and declares the Vec2 that game/spot.h forward-declares, with its out-of-line empty constructor (as xlobj): `Vec2 xz; PickDrop(&xz.x, &h); ... From(xz);`. vardir UNIT=1 0 rows, unit no change | trick lane 3 2026-12-01 |
| UpdateIdealFollower (cammgr) | a flat IdealFollowerData built by `__ct__13IdealFollowerFiP10CenterLine(&f, 0, 0)` and torn down by hand + `__dt__12LineFollowerFv(&f, 0)`, the constructor's returned pointer passed to fn_80134E34 (tag + call: 2 recount sites; "+1 instruction for every form") | fn_80134E34 (aidriver, its only caller is here) never reads a pointer: it is `f32 fn_80134E34(f32 dist)`, and retail's r3 is just the constructor's leftover return. So `IdealFollower f(0, 0);` (implicit destructor inlined as retail) and `ConvertMetersToIdealLinePos(&f, fn_80134E34(lbl_80563C28.value))`; aidriver's definition loses its unused `void*` parameter (code identical). vardir UNIT=1 0 rows, both units no change | trick lane 3 2026-12-01 |
| Obstacle::Init (obstacles) obstacle-wall:box | `operator new(0x74, ...)` + `if (s) { const f32& half = 0.5f; s = __ct__16OrientedBoxShape...(s, ...); }` by linker name (tag + call: 2 recount sites; the tag said a new-expression cannot hold the const-ref temporary) | `shape = new ("obstacle-wall:box") OrientedBoxShape(&mtx, VecAddr(RVec3(0.0f, 0.5f * q->b, 0.0f)), this, 50000.0f, 0.2f, q->a, 0.5f * q->b, q->a);` as the unit's other shapes; the temporary was not needed. vardir UNIT=1 0 rows, unit no change | trick lane 3 2026-12-01 |
| fn_802123B8 (uiapi widget factory) RadioButton / TabButton / ArrowBtn | `operator new(size, tag)` + `if (p) { watched = ...; p = __ct__...(p, ...); }` by linker name (6 calls; the tag said a new-expression swaps saved registers) | plain new-expressions in the factory's case blocks, as its CheckBox case already was: `p = (WidgetFragment*)new ("RadioButton") RadioButton(d->x, d->y, d->field9c, style ? style->value : &lbl_8055EF4C, (OwnedWidget*)new ("rimg") UIImageRef(...));` (also BRadioButton, TabButton, BTabButton and both ArrowBtn). The swap came from the CreateImageRadioButton / CreateImageTabButton inline helpers (the new-expression result is then a helper temp, r23 instead of r28), not from the new-expression. vardir UNIT=1 0 rows, unit no change. gText keeps its by-name call (abstract class) | trick lane 3 2026-12-01 |
| AchievementTrophyModel::Turn (achview) | `__ct__4VPosFfff(side/fwd, ...)` and `InitTrophyVec3` (a macro for `__ct__11Vec3StorageFv`) by name on f32[3] arrays declared at the top of the inline body | each vector is an object declared where it is constructed: `Vec3Storage v;` in the joystick block, `VPos side(1, 0, 0); VPos fwd(0, 0, 1);`, `Vec3Storage a, b, c;` and `f32 r[3]` in the tilt block, `Mat3 spin;` before its use; passed as `&v.x` to the f32* helpers. Turn was already an inline body, so its slots ascend in declaration order as retail. vardir UNIT=1 0 rows, unit no change | trick lane 3 2026-12-01 |
| fn_801C28A8 (ppsys) VPos | `__ct__4VPosFfff(&sum/&force, 0, 0, 0)` by name on RVec3 locals declared at the top in reverse order (retail slots ascend in construction order: sum, force, was, p, q, prev, v, d; block-scoped objects in the function body put the inner ones lowest) | the body is an inline `BoxPush` (name unproven) called by fn_801C28A8: every vector is declared where it is constructed (`VPos sum(0, 0, 0);`, `RVec3 was;` ... `RVec3 d;` in the if block) and `f32 k = Max(...)` at its use; in an inline body the slots ascend in construction order as retail. vardir UNIT=1 0 rows, unit no change. The DefaultConstructVec3 calls on p, q, prev, d stay (their own wrapper site: RVec3 vs ValVec3) | trick lane 3 2026-12-01 |
| MultiFacingTMH::Draw (trackmod) | `__ct__4VPosFfff(&c0..&c4, ...)` by name on five PVec locals declared at the top in reverse order (retail slots: idx lowest, then c0..c4 ascending in construction order) | the five vectors are `VPos` temporaries passed by const reference (CopyVector3Components / TransformPointByMtx take `const PlainRVec3&`) and the loop body is an inline member `DrawFacing(TObj*)` (name unproven): in an inline body the temporaries' slots ascend in construction order with idx below them, as retail; u0, u1, v0, v1 declared in that order. vardir UNIT=1 0 rows, unit no change (in the loop body itself the temporaries come out reversed, 12 stack rows) | trick lane 3 2026-12-01 |
| PostUpdateCar (masslist, PostUpdateAllCars) | `DefaultConstructVec3(&p/&up/&pt)` and `__ct__4VPosFfff(&n, ...)` by name on locals declared at the top next to six named MVec4 scratch vectors t0..t5 (2 recount sites) | t0..t5 were temporaries: a unit-local `MassVec : MVec4` whose two constructors are the out-of-line SetVector3Components / SetVector4Components (renamed `__ct__7MassVecFfff` / `__ct__7MassVecFffff`), passed by const reference to CopyVector4 / fn_801BF164. Temporaries are placed after named locals, so p, up, pt are `Vec3Storage` objects and n a `VPos` object declared where retail constructs them (n inside the loop, after pt) and the frame is retail's. asmcmp ALL 0 rows | trick lane 2 2026-12-01 |
| BinShadows (xlobj) nrm | `DefaultConstructVec3(&nrm)` (vec3_init.h's inline wrapper over the by-name `__ct__11Vec3StorageFv`) on a Vec3; not in the recount | `Vec3Storage nrm;` (Vec3Storage derives from ValVec3 = Vec3 since 2270a44ebc) | trick lane 2 2026-12-01 |
| BuildVisibleGround DrawNode (groundvis), UpdateBoneTransforms (boneset) | `__ct__11Vec3StorageFv(&v)` by name after five `Vec` locals (groundvis) and `DefaultConstructVec3(&tmp)` on a BVec (boneset, not in the recount) | game/vec3_init.h's `Vec3Storage` now derives from the canonical `ValVec3` (game/valvec3.h) and keeps its out-of-line constructor; the locals are `Vec3Storage` objects (each default construction calls it, as retail does) and pass as `ValVec3*`. groundvis's own vector prototypes and locals use `ValVec3` (the NodeVisible / PSVECDotProduct chain stays SDK `Vec`). Every vec3_init.h includer identical (asmcmp ALL with the scratch header). achview's Turn still calls it by name (counted in its VPos site) | trick lane 2 2026-12-01 |
| ShowControlsMenu / fn_8023E078 (controls screen table) | `__ct__7UITableFiiPCi(self, 18, 2, ...)` and `__dt__7UITableFv(&table, 0)` by name on a raw ControlsTableFields struct | `class ControlsTable : public UITable` (game/uitable.h) with `ControlsTable(int controller)` (fn_8023E078 renamed `__ct__13ControlsTableFi`) and an inline empty destructor, as mstats' StatsTable; the local is `ControlsTable table(controller);` - the inlined destructor gives retail's `__dt__7UITableFv(&table, 0)` | trick lane 2 2026-12-01 |
| RotatorTMH::Draw (trackmod), WaterEnvMap::RenderFaces (water) | `__ct__10CamFrame34Fv(&m.r)` / `(&f)` by name on a TMtx / PlainValMatrix local (2 recount sites) | the local is game/camframe34.h's `CamFrame34` (its constructor is already declared out of line), passed on with casts to the unit's matrix types; trackmod declares it after the angle `a` (declared first it moves the call: 78.94) | trick lane 2 2026-12-01 |
| FillA, FillB, BinShadows (xlobj shadows) | `__ct__4Vec2Fv(&v)` by name after each default-constructed Vec2 (3 recount sites) | xlobj's unit-local `Vec2` declares `Vec2(void);` out of line (as boostman's does): every default construction calls the empty constructor, as in retail; the by-name calls are gone | trick lane 2026-12-01 |
| AnimObj::AnimObj (animobj) | basis[0].x/y written twice (verdict rows 113 and 246, one site) | the frame member is a unit-local `AnimFrame : VecMatrix` (name unproven) whose constructor sets the identity, and the AnimObj constructor resets it with `frame.SetIdentity()`: the identity is written twice as in retail and only the first basis[0].x store survives above the vptr store | trick lane 2026-12-01 |
| WriteTabularTextLayout (ovlayout) | helper parameter `dt` assigned before it is read (verdict rows 60 and 240, one site) | `WriteElemLine(l, i, q, just, f)` (name unproven) declaring `TextElem* e = &l->data[i]`, then `dt`, then `js`: inline locals number in reverse declaration order, so `dt` numbers above `e` as retail needs (the old helper got that only by making `dt` a formal, created after the `e` formal) | trick lane 2026-12-01 |
| fn_8017D404 (ball, push the balls near a point) | one-field local struct `sp_.nd` (verdict rows 109 and 225, one site) | physcol's cell iterator: `PhobIter it(cells)` walking `it.w` / `it.nd` over `PhobCell`/`PhobNode` (the grid types of game/phobnode.h); PhobIter moved from physcol into phobnode.h and shared (name unproven). Retail physcol and ball walk the cells the same way | trick lane 2026-12-01 |
| ValueNodeImpl::GetChildAt (valtable) | `self = this` pointer local (verdict rows 134 and 235, one site) | const accessors `Key(i)` / `Value(i)` (names unproven): a const method's read of `pairs` is not shared with the other read, so the pointer is loaded per use as in retail (plain `pairs[i]` twice shares one load: 5 rows) | trick lane 2026-12-01 |
| fn_801BA088 (unk_801BD620, block 48: quaternion normalise + rotation matrix after the sqrt) | 18 `ValueOf` pass-through reads (file 30 -> 12) plus the MulAddR / AddMulAddR / SqSum2 helpers | natural x, y, z, w statement order with by-value helpers (Mul2 / Add2 / Sub2 / SubMul, new QMulAdd for x*x + x*x, name unproven); `V1900.w` carries the scaled w instead of `temp_f16_6`; 93.51 -> 93.65 | Fable research agent + Claude TC lane 2026-12-01 |
| Arena::Deactivate (ringchal) | named byte-offset walker `off` | the object loop as an inline member `ObjSet::DisableObjects()` (plain `infos->data[j]`), called on `ObjSet* s = sets->At(i);` | aids lane 2026-12-01 |
| fn_802CE4F4 (modelpool, slot update) | named byte-offset walker `off` | the loop body as an inline member `ModelPool::Update()` with `ModelSlot* s = &slots[i];`, called from the C wrapper (member locals are inline objects, so the compiler's walker numbers below them) | aids lane 2026-12-01 |
| CheckAiCrowdedSides (aicar, pick waiting car) | volatile reads of the two counts | SideHit struct (valid + Hit + best) with a const `Car()` accessor; a const method's read is not CSE'd with the earlier plain read | Claude 2026-10-27 |
| CloseCallTracker::Rate (stunts) | const f32& bound to 10.0f | `f32 turboLimit = 10.0f;` local | Claude 2026-10-27 |
| LerpVec3 (achview lerp) | two single-use helpers | `SetVec3(out, x, y, z)` inline: arguments evaluate right to left | Claude 2026-10-27 |
| Paint::Add (trail) | copy through x/y/z temporaries | `const TVec*` params + `m->pos = *pos;` (symbol renamed to Add__5PaintFPC4TVecPC4TVecf) | Claude 2026-10-27 |
| PopAnimState (uianime pop) | address of a local | compare the head global directly; load the walk pointer in the else | Claude 2026-10-27 |

## Looked at, kept (likely original or no natural form yet), 2026-10-27

- volatile sweep (each removed in turn, every function compared): bonemgr size/used, cammgr id[12], physics state
  globals, sdmp3 ring fields, crushmaster/ringchal `state` all change code without it (needed / likely genuine
  shared state). camproj's `const volatile` 61.5f: defining the constant after fn_801EA1FC matches the function
  without volatile but reorders .sdata2 (61.5 must precede the DegToRad literal), so it stays.
- eventpath FixedArray::RemoveAt `volatile s32&` replaced by a const `Count()` accessor (same code, 2026-10-27);
  sdmp3 Mp3ThreadMain's `volatile u8 decoded` was wrong (removing it improves the function) and is gone.

- zone ZoneMaster::vf0C `#pragma dont_inline`: in the target nothing at all is inlined into vf0C, while every other
  function (and the weak copies emitted after it) inlines the same helpers; inline-size pragmas don't reproduce it.
  Most likely an original per-function pragma.
- stunts CreateTrackerArray / betarace `#pragma inline_depth(1)`: the factory inlines exactly one level (TrackerArray ctor,
  Add/Get/Num) and calls everything below; also likely original.
- aiobst FindAIObstacleGap region and betarace BetaCar::Update `#pragma dont_inline`: both change the weak copies and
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
- chalpath path-screen loop: `goto start` enters a do-while in the middle. Try `for (;;)` with RunChallengeEvent at the end.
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
| Named walkers: partemit fn_8029FB00 and fn_8029F458, modelpool fn_802CE4F4, model fn_802C729C, eve FixupMyoEves, ringchal Deactivate, artanim ~ArtAnimManager, deity ProcessLapCrossings | partemit.cpp, modelpool.cpp, model.cpp, eve.cpp, ringchal.cpp, artanim.cpp, deity.cpp | named byte or pointer walker in place of a compiler one; the natural form is probably an inline (~LineSet went natural with `FreeLines()`, allocator rule from Codex round 12) | Claude 2026-11-05 |
| Other single sites, see each tag | artanim.cpp, boostman.cpp, contmenu.cpp, eve.cpp, modelpool.cpp, ovlayout.cpp, unk_800241DC.c, unk_8002B0A0.c, unk_8002B0B0.c, unk_80116644.c, unk_8020DE74.cpp, unk_802E4D84.cpp | see the `MATCHING-AID:` comment at the site | various |
| Named offset/cell walkers (walker above the counter, 2026-11-06): replay DrawReplayPrompts, physcol fn_801E22D0, mroll fn_80241820, treehit Hit (also a repeated guard) | replay.cpp, physcol.cpp, mroll.cpp, treehit.cpp | named offset walker in place of the compiler one, see each tag | various |
| Literal kept right of a product (carsetup) and scale copied to a local (proxer), real forms unproven | carsetup.cpp, proxer.cpp | see the `MATCHING-AID:` comment at the site | various |
| MP3 window fn_800C1E88: every product operand a named local, declaration order from esclimb (2026-11-07) | sdk_mp3/mp3layer3.c | named product operands; real names and grouping unknown | various |
| AnimObj::AnimObj (animobj) | src/game/animobj.cpp | axes[0].x/y stored twice (once before the vtable pointer); original source unknown (member or base initialiser?) | Claude, tagged 2026-11 |
| fn_8017D404 (ball) | src/game/ball.cpp | one-field local struct `sp_` so the field is numbered as a temp (structpair.py) | Claude, tagged 2026-11 |
| LayoutBoost inline (crashmode) | src/game/crashmode.cpp | inline helper parameter assigned before it is read; the value only shapes the register allocation | Claude, tagged 2026-11 |
| RotToQuat inline (interlude) | src/game/interlude.cpp | one-use copy of q ranks the register above m; real form unknown | Claude, tagged 2026-11 |
| DrawParticleSystems (partman) | src/game/partman.cpp | one-field local struct `sp_` (structpair.py) | Claude, tagged 2026-11 |
| HandleExplosionEvent (sparks) | src/game/sparks.cpp | single-use float local sets the load order; real form unknown | Claude, tagged 2026-11 |
| ValueNodeImpl ctor loop (valtable) | src/game/valtable.cpp | `self = this` pointer local moves the loop down the register order (selfloop.py); real form unknown | Claude, tagged 2026-11 |
