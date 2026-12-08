# Matching methods: from a near-match to a tested source hypothesis

This guide records methods used on 1–2 December 2026 to match PowerPC code built with GC 3.0a5.
The main case is `fn_801BA088` (the project's G10 function). It explains how to choose an experiment,
what to measure, and how far the result supports a conclusion. It does not claim that a matching
reconstruction recovers the original variable names, helper APIs or class hierarchy.

Read [compiler.md](compiler.md) for compiler versions and flags, and
[mwcc_rules.md](mwcc_rules.md) for the compiler rules. This guide links those rules rather than
restating their full catalogue. [matching_aids.md](matching_aids.md) records the separate question
of whether a source construct is justified; a higher score does not settle that question.

## Start with a reproducible baseline

Pin the source commit, compiler and flags, headers, ordinary object, target object and measurement
tools. Compile an unchanged scratch copy first. It must reproduce the baseline before a variant
can explain anything. Keep experiments outside the canonical source tree and use the project's
lock-taking build tools and current coordination protocol.

Record several measurements together:

| Measurement | What it tells you |
|---|---|
| objdiff score | Overall similarity under that comparison configuration. |
| `asmcmp` diff rows | Another view of instruction/order/register differences; useful for ranking alternative bases. |
| `segboard` | Whether segment boundaries and per-segment instruction mixes remain compatible. |
| `g10cutaudit` | Symbolic target-event correspondence, order inversions and spill diagnostics. |
| Native ISEL, scheduler and colouring captures | Which compiler stage actually creates the difference. |
| Whole-unit bytes, relocations and final link | Whether apparently equal code still changes other functions, data or resolved references. |

For the G10 experiments discussed here, the six acceptance guards were **3430 instructions, clean
segboard, unmatched target events 0, inversions 0, equal spill set, and frame size 8480**. Those
numbers belong to this case. Derive another function's baseline and requirements independently.
Spill-set equality is not equality of every spill access or slot assignment. Keep those finer
diagnostics visible instead of silently strengthening or weakening a guard.

## Search statement order and expression form together

Changing only statement order misses an important degree of freedom: equivalent-looking scalar
operations can acquire different compiler owners. A plain expression, output reference, returned
expression and named return local can create different initial Objects, temporary numbers or
copies. Those differences can survive long enough to change scheduling and colouring, even when
some copies disappear from the final binary. See the
[numbering bands](mwcc_rules.md#13-vreg-numbering-bands) and
[force-load qualification](mwcc_rules.md#15-inline-returns-can-create-force-load-objects).

The joint search used four forms of a real operation, illustrated with addition:

```cpp
out = a + b;                  // plain
AddTo(out, a, b);             // helper writes the actual output reference
out = Add(a, b);              // helper returns the expression
out = AddLocal(a, b);         // helper computes and returns a named local

// Illustrative bodies, not recovered API names:
inline void AddTo(float& out, float a, float b) { out = a + b; }
inline float Add(float a, float b) { return a + b; }
inline float AddLocal(float a, float b) { float result = a + b; return result; }
```

These are hypotheses about ownership, not guaranteed ways to obtain a particular register.
Argument substitution, aliasing, intermediate rounding and later optimisation must be checked
in the actual caller. Preserve the operation and its floating-point association; do not add
unused work, identity helpers or fabricated dependencies to steer the compiler. Helper names
and original boundaries remain provisional until supported independently.

The search has three layers:

- **`jblock`** parses a straight-line region into declarations, assignments and fixed statements.
  It offers legal forms and preserves the base's read/write conflicts and declaration order.
  It can separate a scalar constructor's declaration from its movable initialisation. This is
  a restricted parser, not a general C++ semantic-equivalence checker.
- **`janneal`** (a G10 script, kept with that case's notes and not in `tools/scan`) proposes small legal statement moves and form changes together, including exchanges
  of plain and helper forms. Real compiles score each proposal. The chain can visit penalised
  states, but its saved guarded best must satisfy every acceptance guard.
- **`jcycle`** revisits regions on the current whole-file base, merges a region's best state,
  recompiles and re-scores the whole function, and accepts only a guarded whole-function rise.
  It checkpoints and writes candidate files; it does not commit them.

The measured G10 strategy visits regions from the function's end backwards, then revisits earlier
regions after later ones change. This is a useful **case observation** about interacting allocation
orders, not a claim that every compiler pass traverses every function backwards. A locally good
state must be remeasured on the latest base; gains from separate bases cannot simply be added.

Temperature is a search setting, not a compiler rule. The inspected implementation defaults to
`T = 0.6` for the objdiff-oriented objective and `T = 2.0` for its structural/colour-oriented `ms`
objective. It cools linearly to a floor of 15% of the initial value and uses Metropolis acceptance
`exp((new_objective - old_objective) / T)` for a worse proposal. Objective scales differ, so those
temperatures are not interchangeable recommendations. Record the objective, temperature, seed,
base and duration when comparing runs. A plateau or time limit proves no impossibility.

**Evidence:** the workspace log `handoff/dossier/G10_joint_more_2026-12-02/NOTES.md` records guarded
combined candidates, including 97.8767 → 97.9953 on base `2b404e1fcf`. That experiment did not yet
check all sibling functions; it is search evidence, not by itself an adoption receipt. The driver
was introduced in tools commit `9a14a5e`; inspect current `tools/scan/jcycle.py` and `jblock.py`
rather than copying old temporary-directory imports or concurrency settings from historical notes.

## Preserve structurally useful stepping stones

A lower-scoring variant can expose a better search neighbourhood. Preserve a bounded set of
whole-file alternatives with their source base, exact score, diff rows and guard results. Search
from the alternative in scratch, and compare the resulting whole file against current HEAD.
Keep the exploratory chain distinct from `jcycle`'s rule that an adopted search base must rise.

Two **observations**, not a guarantee that lower scores will recover:

- **Block 153 row loads:** the saved row-load stone scored 98.0155 with 600 diff rows on
  `ca569bf613`. Its retail lane order plus a joint order/form search was later merged onto HEAD
  in [f5453e1022](https://github.com/ablindingnight/excite-truck/commit/f5453e1022d8e86ab2a7bbda9c3e1a25be5ada0c),
  raising 98.0545 → 98.0592 with the structural guards held. This does not isolate the lane order
  as the sole cause: the commit includes the subsequent search.
- **Block 170 load order:** writing the real Z product plainly instead of through `Mul2To`
  produced the desired dot-product load order. In
  [86be63daf5](https://github.com/ablindingnight/excite-truck/commit/86be63daf5af0f8fcfc9ca1a5d6ac0310fccde90),
  diff rows fell 642 → 640 and score rose 98.0525 → 98.0545. Measure operand generation and
  final output; the helper spelling alone does not predict that effect elsewhere.

## Use inverse colouring to choose the next question

`colinv` asks whether a captured interference graph can reproduce supported target colours by
changing numbering. It calibrates against the native result, solves an inverse model, then
replays the proposed keys through the allocator model. Keep three distinct outcomes:

| Outcome | Supported conclusion |
|---|---|
| Feasible and full replay agrees | A numbering witness exists in this captured model. Source realization still needs a compile. |
| Optimal partial maximum or hard infeasibility, with required checks | The complete target is unreachable under the stated graph, region, outside-colour and model constraints. |
| Timeout, UNKNOWN, replay mismatch or unsupported input | No reachability verdict. |

The legacy mode holds simplify-pass membership fixed. **`--vary-passes`** also models the earliest
eligible ascending-key visit in each simplify sweep. It requires an independently peelable graph
with no nonempty K-core; cost-selected candidates are unsupported there and are rejected. It is
not a model of arbitrary new spill rounds, changed source graphs or all possible source programs.
Tools commit `a44b1620cfafa7f4b3d3eddd67e20ec5eba6eeca` adds this mode; the workspace evidence is
`handoff/codex_tasks_2026-12-02/REPORT_colinv2.md` and the tools reference is `scan/COLINV2.md`.

There is a simpler, pass-independent certificate: two interfering values cannot share one
physical colour. If both really require that target colour, changing numbering or simplify
membership cannot fix the edge. Change the live range or correct the target correspondence.
This is conditional on the correspondence: a raw `fmap` vote is not enough.

Anchor each endpoint to its **value, exact load address, retained definition, output store and
consumer operand** as applicable. Equal products may need their later consumers to distinguish
them. A PCode removed after colouring has no final instruction from which to infer its retail
colour. Never carry virtual-register IDs or process pointers between captures as identities.

In the corrected G10 analysis on `ca569bf613`, eight raw block-48/153 pairs did not survive as
eight valid target conflicts: six had wrong colour correspondences and one named a deleted
PCode. Re-anchoring established seven supported pairs, one in 48 and six in 153, including pairs
the raw votes missed. The report gives each endpoint's source statement, native birth/last use,
retail evidence and necessary lifetime change. See workspace
`handoff/codex_tasks_2026-12-02/REPORT_g10pairs.md`.

A positive graph witness is also bounded. Keys can cross named-local, generated-Object and ISEL
bands that declaration moves cannot cross. In `REPORT_g10realize.md`, six source trials each for
blocks 190, 4 and 176 produced no guarded block improvement, despite positive graph witnesses.
That closes those eighteen hypotheses, not natural-source matching as a whole.

## Explain a hoist with actual scheduler choices

When a product is already late in the source but executes too early, first locate the change:
compare ISEL, pass-1 input, pass-1 output, final colouring and pass-2 output. A final instruction
listing alone cannot distinguish IRO motion from list scheduling.

The G10 block-153 **native observation** is unusually specific. Two second-stage products entered
pass 1 late but issued at positions 24/26, cycles 16/18. Each would uncover two real snapshot
stores: both store successors had exactly one remaining predecessor. Competing first-stage
products would uncover only one successor. All were ready and issuable; all deadlines were
already critical. The two-successor products therefore won before the longer-path comparison.

The policy observed here considers readiness and machine issue constraints, deadline-critical
status, **uncover count**, height, pass-1 opcode rank, then original order. Uncover counts
successors whose remaining predecessor count is one; it is not the total number of uses or
stores in the source. See [the scheduler model](mwcc_rules.md#21-the-model).

This explains why moving only the product statement can be ineffective. A useful source
hypothesis must change real operand readiness, store dependencies or competing ready operations.
Do not invent a dependency or remove a required snapshot. One complete snapshot-group control
removed two of four supported conflicts but changed the segment mix (`FMR+1 LFD-1`), so it was
rejected despite its local improvement.

**Evidence:** `handoff/codex_tasks_2026-12-02/REPORT_b153sched.md` records whole-equal GC3 captures,
every-choice and 603-pipeline replays. Older `backend/Scheduler.c` paths explain the candidate
policy; they are not assumed to be identical to GC3. Separate Wii IRO comparison traces are
labelled as such and are not substituted for native GC3 evidence.

## Replace a trick by identifying the compiler mechanism

Start with the exact effect the aid supplies: a branch surviving until pass 1, a retained
argument load, a lifecycle callback, or vtable emission. Find the predicate that controls that
effect in the available compiler source. Then test natural language constructs in minimal
same-flags harnesses and in the real caller. Reference-source names explain a hypothesis;
ordinary GC3 output and, where needed, native tracing establish its applicability.

| Case | Compiler path and experiment | Measured result / limit |
|---|---|---|
| Late-folded build query | `IRO_is_CPtypeequal` gates propagation. An enum local is read through an integer promotion by a comparison. Compare it with `int`, `const` enum and direct-query controls. | The enum-local test survives IRO and splits pass 1, then folds before pass 2. See [dead code traces](mwcc_rules.md#39-dead-code-that-leaves-traces), commit `64aaaba4aa`. Do not add an arbitrary enum test solely to manufacture a boundary. |
| Branchy min/clamp | `GeneratePossibleCondAss` rebuilds a suitable if/else with one plain assignment to the same variable in each arm. Contrast that with a helper returning from the branch. | The return form retains the branchy shape in the measured case, removing a pointer-read stand-in. See [conditional assignments](mwcc_rules.md#38-conditional-assignments), commit `9414ab4294`. Other arm shapes still have their own eligibility conditions. |
| Class-array callbacks | `CInit_ConstructClassArray` / `CInit_InitializeClassArray` select element lifecycle functions; `CABI` generates member destruction; visible inline bodies affect expansion. | Real slot containment and early visible Entry lifecycle bodies reproduce the two callbacks naturally. Commit [3648f82f58](https://github.com/ablindingnight/excite-truck/commit/3648f82f58ba025ead69ccbadee07f33e96734ef) preserves all 27 functions and the source-linked retail DOL. Class names remain reconstruction choices. |
| Missing vtable footprint | `CABI_InitVTablePtrs` references the class table in generated constructors/destructors; test abstract, inline, out-of-line and `novtable` controls. | In the documented harness family, omitting the final vptr store is insufficient to omit table emission. `novtable` affects both. See [vtables](mwcc_rules.md#44-vtables) and [linker retention](mwcc_rules.md#45-what-the-linker-keeps). This diagnoses a footprint; it does not establish that adding the attribute is justified in another class. |

Finish with more than a function score: inspect sibling functions, weak emissions, allocated
data, symbol bindings and relocation destinations, then the normal source-linked DOL. A table
or callback can move while every displayed instruction still scores 100. Preserve negative
controls and unresolved original-source assumptions. Commit only reviewed candidates through
the project's guarded commit path; search tools do not replace that review.

## Evidence locations and scope

The `handoff/...` paths above name project-workspace research records; they are not dependencies
of a public checkout. Commit links and [mwcc_rules.md](mwcc_rules.md) provide the public trail.
Companion records include `REPORT_g10orders.md`, `REPORT_g10realize.md`,
`REPORT_tricks.md`, and `handoff/dossier/fable_tricks_2026-12-02/NOTES.md`.
Each record pins its own base and qualification. Do not combine observations from different
commits into an unmeasured current-HEAD result.
