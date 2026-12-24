# MWCC code-generation rules for matching decompilation

This is a reference for people matching GameCube and Wii code built with Metrowerks CodeWarrior for
PowerPC. It collects the compiler behaviour this project had to understand to match its game code, written as
rules you can apply to your own near-misses: what the symptom looks like in a diff, why the compiler does it,
and which source change moves it.

It complements [compiler.md](compiler.md), which records *which* compiler and flags each part of this
project uses. This document is about *how* that compiler turns source into the exact instructions you are
trying to reproduce.

If you are writing or fixing code and want the short version, start with the quick guide just below. The numbered
sections after it are the reference.

## Quick guide: writing code that this compiler keeps matching

### G1. What counts as a trick

The test, from the README and the team rule: *would a developer at the original studio plausibly have typed this, for a
reason of their own?*

- **Trick**: it is only there to steer the compiler. Example: `x = x;` to keep a register, a hand-made byte walker with
  casts where a plain loop would do, a type invented only to change numbering.
- **Fine**: ordinary code whose exact spelling we cannot prove. Named locals, declaration order, small readable helpers,
  `MIN`/`MAX` macros, cleanup `goto`s.

Being hard to fix does not make a trick fine. When in doubt, write it the plain way first, and keep it only if it matches.

### G2. Look at the neighbours before you invent a helper

If a function nearby or a header already has the thing you are about to write (a clamp, a blend, an endian swap, a
vector step, a unit macro), that is the team's own habit and it is not a trick. Search the headers first. Sometimes only that
exact helper gives the right registers, because the helper's own parameter order sets the order of the values.

```cpp
// Instead of three named locals for a fade...
float a = 0.0f, b = 1.0f, r = hi - lo;
...
// ...use the clamp helper the team already has, and pass the expressions straight in:
alpha = LerpRange(lo, hi, from, to, x);
```

### G3. Names, numbers and registers

The compiler gives every value a number, and the registers are handed out in an order that follows those numbers (section 1
has the details). If the instructions are right but two registers are swapped, the numbering is usually the cause. These parts of the order are measured:

1. Arguments come first, then your named locals, then the compiler's own temporaries.
2. Among named locals, the one declared **first** gets the **higher** number (so it is served first and tends to get
   the higher saved register). The last declared gets the lowest.
3. A temporary made by the compiler (from an inline call's result, a `new`, a `?:`) sits above every named local.

```cpp
int a = Read();   // declared first
int b = Read();   // declared last
```
Swapping these two declarations can swap their registers. Try the other order before trying anything exotic.

### G4. A local used once disappears

With the optimiser on, `x = expr;` is folded into its single later use when all of this holds: the use is in the
**same block**, x is read **once**, x is not used in another block, and nothing in between (a store, a call) changes what
`expr` depends on. After that the local no longer exists, so naming it changes nothing. (From the compiler source, and
agreeing with measurements.)

```cpp
int t = a * b;      // assigned once...
out = t + c;        // ...read once, same block: this is the same code as out = a * b + c;
```

What *keeps* a local: a second read, a read in another block, or a second assignment. So if the original has a named
value where your version has an expression, a second assignment in one variable is the form to try:

```cpp
int i = h - 1 - z;
i = x + i * w;      // i assigned twice: it stays a real variable
px[i] = c;
```

A plain copy `x = y;` between variables of the same type is different: every read of x becomes y.

### G5. A copy between different whole-number types stays

`int b = a;` costs nothing (the compiler just uses `a`). `u32 b = a;` or an enum from an int does not vanish: `b` gets its
own register. If the original code has a value sitting in two registers, look for two named variables of different types
(an enum and the int it came from). Changing the type directly on a call result, or in the middle of an expression, does
not do it. (Measured. Note that the code never says which type it was; pick one that has a reason in the file.)

### G6. Inlining has a size limit, and it counts the source tree

Only functions marked `inline` (or defined inside their class) are pasted in. An inline call written directly in your
function is always pasted, whatever its size. The limit decides something else: when an inline F is pasted, the inline
calls *inside* F are pasted too only if F's size estimate, with everything it calls counted in, is at most 512 (section
5.1; in a very big function the compiler lowers this cutoff). Over the limit, F's own body still goes in, but every
inline call inside it stays a call, even an empty constructor.

The estimate counts the source tree, not the generated code. The weights, as measured:

- each operator costs 1 (`+`, `=`, `+=`, `++`, `<`, `*p`, `?:`, a call);
- a variable or a constant costs 0;
- each expression statement, `if` and jump costs 1; a `return` costs 0;
- a call to an inline function costs 1 plus that function's whole estimate.

So small rewrites change the count: `a = a + b` costs one more than `a += b`, and a named local that only holds a value
adds its assignment and its statement.

```cpp
inline int Next(int a) { return a + 1; }                  // estimate 1
inline int NextNamed(int a) { int b = a + 1; return b; }  // estimate 3: the named local adds 2
```

Two things to remember: moving code into a non-inline function removes its weight from the estimate, but moving it into
another inline function does **not** (the callee is added back); and in a very large function only one level of
inlining is pasted (section 5 has the budgets). If a call stayed a call and you expected it pasted, find the inline it
sits inside and measure that one's estimate before changing anything else.

### G7. An inline function that was not pasted in sits behind its caller, in reverse order

When the compiler decides not to paste an inline function, it writes the function out of line, **right behind the
function that called it**, and the last call comes first. So a run of small functions behind one caller, in reverse
call order, was a group of inline methods; they are not separate free functions. (A function template that is not
`inline` sits right behind its *first* caller instead, in first-use order; section 4.3.)

```cpp
void Run(Queue* q) { q->Push(1); q->Pop(); }
// A build that did not paste the methods lays out:  Run, Queue::Pop, Queue::Push
```
Check against one more sign: an out-of-line copy of an inline function has its own copy of its strings, while a plain
function's strings sit in the file's shared pool. (From measurement; not a proof for a single pair.)

### G8. `const T&` bound to an expression is a temporary

`const float& angle = 6.28f * x;` makes `angle` a compiler temporary (numbered above every named local), while
`float angle = 6.28f * x;` makes a named local (numbered below). If registers swap in a function with a const reference,
this is the first thing to compare. (Measured; the cause is item G3's numbering.)

### G9. Plain vector steps

Three lines that do the same to x, y and z give the same code as one step on the whole vector, so write the step
(`a += b`, `a -= b`, `a *= s`, `a = b`). For the forms with two operands the team's own helpers in `vec3_inl.h`
(add, subtract, scale, add-scaled) match where operators did not, in a sample of 40 places. Use the helper.

```cpp
// not three lines of floats:
out.x = a.x + b.x;  out.y = a.y + b.y;  out.z = a.z + b.z;
// the vector helper:
AddVec3(&out, a, b);
```

### G10. Copy, then update (one thing to try, not a rule)

Where `r.x = a.x + b.x` gives the right instructions but the wrong registers or order, try copying the whole vector first
and then updating in place:

```cpp
r = a;
r += b;
```
It matched or clearly improved several places, and the copy's stores are deleted late, after the scheduler and register
allocation have seen them. It did not help everywhere, so treat it as a try-first, not a fix.

### G11. A sum nested to the right in an odd order is the compiler's grouping

For `+` and `*` on ints and floats, the compiler moves the cheaper operand to the left (a plain name costs 1, a product
more, a sum one more than its dearest part). So a decompiled `x*x + (y*y + (w*w + z*z))` was typed by a person as one
flat sum in the order `w*w + z*z + y*y + x*x`. Read the terms from the innermost pair outwards and type them as one
flat sum in that order before you look for a lost helper.

### G12. Yes/no functions are `bool`

If the callee says it returns a `char` but the caller does not extend the result again, it is a `bool`. A `bool`
function returning a `bool` variable does no conversion; one reading a `u8` field does. The variable or field that takes
the answer should be `bool` too. This also tells you the type of the field.

```cpp
bool IsReady(void) { return state == 2; }   // callers use the register as it is
```

### G13. A subscript in a loop turns into a walking pointer, but not always

An integer counter changed exactly once per loop pass by `++`, `--`, `+=`, `-=` is an induction variable. The compiler
turns `base + counter * size` into a pointer that steps along, whatever the base. It does **not** for
`invariant + counter` when the invariant side is one plain variable, and it stops when the counter is converted to a
different signedness at the same size (`values[(unsigned)i]` with an `int i`; see 3.5). If a loop has the right instructions but
one extra register copy or a different address sum, check the counter's type against the offset's type. (From the
compiler source, measured on two loops.)

### G14. One block is at most 100 instructions

When a block holds more than 100 instructions, the next statement starts a new one. Values stored before the cut and
read after it come back as a fresh load, because store-to-read forwarding works inside a block. In a long table of
rows (about 12 instructions each) this cuts around row 8, so a form that is exact for a short function can differ by
one instruction in a long one for this reason alone. Do not read it as a wrong form.

### G15. A two-way 1/0 flag has no branch

An `if/else` or `?:` that sets a 1/0 flag, each arm one assignment, always becomes branch-free code.
Only a `switch`, a real one-pass loop, or an inline helper that returns from inside the `if`
(`if (c) return 1; return 0;`, section 3.8) keeps a branch. So when retail has a branch for such a flag, look for one of
those and not for another way to spell the `if`.

### G16. A constant stored and read back

A constant assigned to a local flows straight into its use. It does not flow if the types differ, if it is `volatile`
or a bit field, or if the read goes through an address that is not a bare object. A pointer cast is the plain way to
make that happen, which is why a cast `*(int*)&size` can be the real code where a union, reference or accessor changes it.
When you cite such a habit, say whether it reinterprets bits (a float read as an int) or only moves a whole number
through memory; those are different cases.

### Working a near miss

1. Say what differs: instructions, registers only, or order. Registers only: items G3, G4, G5, G8 and G10.
   Extra or missing copies: items G4, G5, G13. A call that stayed a call or a function that moved: items G6 and G7.
2. Change **one** thing at a time and rebuild. When it matches, check that the result is a thing the developers would type
   (item G1). A compiler setting or pragma in one function is a *suspect*: remove it and try the plain form first.
3. Look for one shared cause across several files before you try one-off spellings in one row.
4. Never add lines only to reach an inline limit. Check first that the new form gives the right code where the function is
   also written out.
5. Write down what you tried, including the misses. The next person starts from your list.

The numbered sections below are the full reference: what each symptom looks like in a diff, why the compiler does it, and
the measurements behind it.

## Scope and how the rules were established

- **Compiler:** GC/3.0a5 (`mwcc` 4.2 build 60422), at `-O4,p`. Game code here uses
  `-proc generic -fp_contract off -inline noauto`; the scheduler therefore runs its 603 machine model.
  Most rules also hold for the neighbouring 3.0a3/3.0a5.2 builds. Where a rule is known to differ between
  versions or flags it says so.
- **Evidence:** every rule below was measured against real compiler output, usually in a small test file
  compiled with the same flags as the unit, and then confirmed on a real function from the game that went
  to an exact match. Many were also confirmed by running the GC 3.0a5 compiler itself under a debugger to dump
  its intermediate state: virtual register numbers, the interference graph, each colouring round, and both
  scheduling passes.
- **Witnesses:** function names such as `AddSkidRibbonSegment` are from this game and are given only so a rule can be
  traced back to a case. You do not need them to use the rule.
- **Corrections:** some rules were revised after more measurement. Only the corrected form is given here;
  the [corrections](#corrections-to-earlier-readings) section lists what changed, in case you saw the old
  version elsewhere.

## Vocabulary

| Term | Meaning |
|---|---|
| **vreg** | Virtual register number. Every value gets one before register allocation. Its number decides colouring order. |
| **object** | A variable the compiler tracks by name: a named local, a parameter, or a compiler-made `@N` object (an inline's formal or local, a parse-time temporary, an optimiser temporary). |
| **ISEL temp** | A value that exists only as the result of an instruction made during instruction selection. Numbered after every object. |
| **IRO** | The tree-level ("IR") optimiser that runs before instruction selection: propagation, CSE, loop-invariant motion, unrolling, strength reduction, lifetime splitting. |
| **back end** | The PCode-level optimiser after instruction selection: value numbering, code motion, add/copy/constant propagation, peephole, scheduling, colouring. |
| **pass 1 / pass 2** | The two list-scheduling passes, before and after register colouring. |
| **K** | The number of allocatable registers of a class (29 in the GPR colouring dumps we read). |

## The pipeline, in the order that matters

Knowing what runs before what explains most of the rules below. For one function at `-O4`:

1. **Front end:** parsing, constant folding of literal arithmetic, inline expansion (level by level), creation
   of parse-time `@` objects.
2. **IRO:** linearisation (creates force-load and `?:`/`&&`/`||` temps), propagation, loop detection and
   depth, IRO unrolling, IRO loop-invariant motion, IRO strength reduction, CSE, expression regeneration
   (if/else into selects), lifetime splitting.
3. **Literal and string creation:** float constants are pooled after IRO, strings when TOC references are
   expanded at code generation, both in the order of the optimised statements.
4. **Instruction selection:** named locals and `@` objects get vregs first, then ISEL temps are numbered as code
   is generated. A new block is started at a statement boundary when the current one exceeds 100 PCodes.
5. **Back end:** block-local store forwarding, value numbering (several runs, over chains of single-predecessor
   blocks), loop-invariant code motion, constant propagation (turns some `frsp` into `fmr`), block merging,
   strength reduction, add and copy propagation, back-end unrolling.
6. **Scheduler pass 1** on virtual registers.
7. **Colouring** (simplify, select, spill and retry if needed).
8. **Post-colouring value numbering and peephole**, which can delete copies and address adds that the allocator
   still had to colour.
9. **Scheduler pass 2** on physical registers.

Two consequences recur everywhere: **the allocator sees code that is not in the final binary** (step 8 deletes
it), and **pass 1 schedules on a block structure that may no longer exist** in the final code.

---

## 1. Register allocation and colour order

### 1.1 How a register is chosen

- **Rule.** Simplify pushes values onto a stack; select pops them, so the colour order is the reverse of the
  push order. Each popped value takes the *lowest already-claimed* register that no neighbour holds; if none is
  free it claims the next new callee-saved register (`r31`, then `r30`, ...; `f31`, `f30`, ...).
- **Consequence.** A register swap with identical instructions is a question of *numbering*, not of the
  interference graph. Find the order that gives the target's colours, then find the source construct that
  produces that numbering.

### 1.2 The simplify sweeps and the cascade

- **Rule.** Simplify is not "high degree first". It sweeps the values in **ascending vreg
  order**, again and again, pushing a value in the first sweep in which its remaining degree is below K at
  the moment it is visited. Pushing a value lowers its neighbours' degrees, so later values in the same sweep
  can be pushed too.
- **The cascade.** When the last round reduces to one dense group (every value at about K-1 neighbours), the
  first value in the sweep with fewer neighbours triggers a cascade that pushes every *higher* vreg of the group
  in that sweep. The lower ones wait for the next sweep, are pushed last, and are therefore coloured first and
  get the low registers. Which value is the lowest-numbered trigger decides which locals get `f0`..`fN`.
- **Stuck values.** If a full sweep pushes nothing, the remaining values are scored spill-cost / degree and the
  lowest score is pushed first. Values with many uses in deep loops and few neighbours are pushed last and
  coloured first.
- **Lever.** To colour a value *earlier*, it must be pushed *later*: give it more residual degree at its sweep
  visit, or number it above the values that unblock it. A single low-numbered object more or less (for example
  `f32 ndx = -dx;` as a named local) can flip a value sitting at exactly K-1 between sweeps.

### 1.3 Vreg numbering bands

Values are numbered in bands. Within the function, from lowest to highest number:

1. **Parameters.**
2. **Named locals, in reverse declaration order** (the first declared local gets the highest number of the band).
   So "the replay wants this local numbered later" means *declare it earlier*.
3. **`@` objects, newest first** (the object created last gets the lowest number). This band holds inline copies
   (formals, locals, `this`, return objects), parse-time temporaries (the pointer of a `new`, struct returns, `?:`
   values) and optimiser temporaries. Because IRO runs after the front end and the inliner, its objects are the
   newest, so from the bottom of the band up:
   - **IRO objects** (CSE temps, strength-reduction walkers, lifetime-split pieces) sit at the bottom, just above
     the named locals, below every inline object. A walker or a CSE'd index is therefore coloured *after* the
     inline objects and just *before* the named locals;
   - **linearisation temps**, including force-load temps (`EFORCELOAD`, see 1.5), are created after inline
     expansion and before later IRO passes create CSE, walker and split objects. Surviving force-load objects
     therefore sit below the older inline objects and above those later optimiser objects. Other linearisation
     temps can interleave with them; this is not an exclusive, contiguous force-load band;
   - **inline and other front-end objects** above them. For one inline, the **locals take the lower numbers, with
     the first-declared local lowest** (the opposite of named locals), and the formals that got an object sit just
     above them, the first formal (`this` first) highest. So an inline's formals are coloured before its locals,
     and its first-declared local is coloured last of them;
   - inlines are expanded **level by level**: every top-level inline's objects are older than any object of an
     inline called *inside* an inline, so nested-inline objects are newer (lower) than all of the function's other
     inline objects;
   - `@` objects for one inline helper follow the helper's **definition** order relative to other inlines, not
     the call site's position.
4. **ISEL temps**, in the order instructions are generated. Always numbered highest. A local that IRO regenerates
   into a select is the exception that numbers last of all (see 1.6).

Since colouring pops the highest numbers first, ISEL temps grab registers first, then the inline objects, then
IRO's temps, and **named locals are coloured last**. If you read the compiler's own `@N` labels, remember they count
in creation order, the reverse of the number colouring uses.

- **Symptom → lever.** A loop counter coloured last (high callee-saved register just below the named pointers)
  is the function's own named local; a counter coloured early (low volatile register) is an inline's local.
  Move the loop into or out of an inline accordingly.
- **No declaration order can move a value across bands.** If a replay says a value must sit among the `@`
  objects, it was an inline formal/local or a compiler temp in the original, not a named local, and vice versa.

### 1.4 Objects versus plain loads

- **Rule.** In a dense group, every *object* (a named local, an inline formal fed by a load, a helper's return
  temp) numbers below the plain ISEL loads, and among objects the later-created gets the lower number. Each
  helper formal or return temp you add therefore pushes the plain loads' colours down.
- **The inliner's substitution rule.** A by-value inline parameter that the body never modifies gets **no
  object** when its argument is a constant, a plain local, or an offset-0 read of a local whose address is not
  taken. The argument is pasted at each use and its load becomes an ISEL temp, generated where the body uses it.
  Any other argument (`p->x`, `s.y`, a call, a side effect) becomes a parameter object, loaded at the call.
- **`const T&` formals** turn a loaded argument back into a plain load (no object).
- **Const reads are generated first.** A pasted argument that is a const read (a member of a `const` local, or a
  `const f32` formal) is wrapped in a type conversion, so it is no longer a leaf and is generated before its
  sibling operand.
- **Small integer conversions.** Assigning a load to a local of a type narrower than 4 bytes (`u8`, `u16`)
  goes through a fresh temp and a copy that is later deleted, so the local is numbered as an ISEL temp at that
  statement. `int` and `float` assignments load straight into the local's register.

### 1.5 Inline returns can create force-load objects

- **Rule.** An inline return whose expanded expression still contains an indirect read or call can be wrapped
  in `EFORCELOAD`. Linearisation materialises a non-void wrapper as an assignment to a compiler-created object.
  Creation does **not** guarantee survival: propagation, folding and later optimisation can eliminate that
  object before vreg assignment. Check the actual initial assignments rather than inferring an allocator node
  from the source helper alone.
- **Numbering.** A surviving force-load object belongs to the linearisation part of the generated-object band
  (1.3). Creation labels increase with time; assigned vreg numbers run in the opposite direction, within a
  register class. In a nested float fixture, inline result objects `@24`/`@25` receive `f86`/`f85`, force objects
  `@28`/`@32` receive `f84`/`f82`, and a later split object `@61` receives `f80`. Other linearisation objects
  occupy `f83` and `f81`: the force objects do not form a separate contiguous band.
- **A named return local is not a universal escape.** Both `return *p * 3.0f;` and
  `float result = *p * 3.0f; return result;` create a force-load object that survives in the tested accumulation
  loop. In the second case the wrapper reads the inline result object. Use a named result only when a trace
  demonstrates the intended effect for that caller.
- **Accessor example.** `struct Buffer { int* data; int* At(int i) { return &data[i]; } };` creates a force-load
  object in the tested call, but that object is gone by initial assignment. The accessor spelling alone proves
  neither its final number nor that it survives. Likewise, a repeated expression is a CSE candidate, not a
  guarantee of a particular surviving object.
- **Evidence (2026-12-02, E1 completion).** `bands.cpp` and `nested.cpp`, compiled with the unchanged
  `game/crushmaster` GC3.0a5 flags. Read-only native traces observe the kind-8 creator at `0x5bbd28`, its real
  returned object, and the same object's initial assignment by address and name in one invocation. Three
  accessor/integer-return objects disappear; one direct float-return object, one named float-return object and
  two nested-return objects survive. The corresponding older-source paths are `CInline_ReturnCheck` and
  `GenerateForceLoadTempAssignment`; those source names are explanatory counterparts, not GC3.0a5 symbols.
- **Inline returning an aggregate by value.** Its unnamed result object can sit at the bottom of the frame,
  below temporaries. This is a separate stack-layout observation, not evidence of a retained scalar force-load
  register object.

### 1.6 Named, unnamed, and how to switch

| You want the value to be ... | Write |
|---|---|
| a named local (low number, coloured late) | a plain declared local; for flags use `bool flag = ...` (an `int flag = a == b` used twice is folded into a temp) |
| an ISEL temp born at a statement | the expression in place, or `field = expr; T v = field;` (the reload is forwarded, `v` becomes unnamed) |
| an object between named locals and ISEL temps | an inline formal, a cast copy, or a two-statement inline (linearisation temp) |
| a value numbered *last of all* | an if/else assignment into a local that IRO regenerates into a select (`if (a > K) r = a; else r = K;`) |

- **Ternaries versus two assignments.** `steps = s > 1 ? s : 1;` makes a temp; `steps = 1; if (s > 1) steps = s;`
  keeps `steps` named. Same instructions.
- **Declaration order and assignment order act separately.** Named locals get vregs at declaration (reverse
  order), before any IRO temp; ISEL values follow assignment order.
- **Compound assignment does not split a float local; plain reassignment does.** `x = x * k` (or `x = x + e`)
  splits a float local in two: the first value keeps the name and the result becomes a new `@` object.
  `x *= k` / `x += e` keeps one named object for both values. Integer locals did not split in either spelling.
- **A non-const named local pins a constant.** A float constant retail loads early and keeps live across a branch
  is a plain `f32 hi = 0.26f;`. `const` locals, `static const`, and inline formals all fold to the use
  (except a `const` float with an integer initialiser, 3.2).

### 1.7 Variables that split

- **Self-assigned locals split per unrolled copy.** A single-use named *integer* local is propagated before
  unrolling and disappears. A self-assigned one (`u32 a = c.b[3]; a <<= 8;`) is not; after IRO unrolling, lifetime
  splitting creates one object per copy, numbered below every per-copy ISEL temp. `u8` self-assigns fold; 32-bit
  types work.
- **Float locals are not propagated.** A single-use named *float* local (`f32 t = p[i] * 2.0f; q[i] = t;`, or a
  plain `f32 t = p[i];`) survives and splits per unrolled copy just like a self-assigned integer. So for floats,
  "named or not" is decided by whether you write the local at all.
- **A local assigned in two exclusive branches** gets a new `@` object for the second assignment, numbered among
  the inline objects. If the target wants it in the named band, it was a branch-local variable.
- **A function-level `int i` reused by two sequential loops stays one value.** A second loop counter in a volatile
  register where yours shares the first loop's saved register means the second loop had its own `for (int i ...)`.
- **A reused dead variable** (`best = b->size - n;` instead of a new `rest`) gives a value numbered between two
  compiler temps.

### 1.8 Hidden nodes: values the allocator sees but the binary does not

Peephole runs after colouring, so the allocator colours instructions that are later deleted. If a colour replay
needs a neighbour that no visible instruction provides, suspect one of these:

- **ADDI folded into a displacement.** For a load/store based on `addi X,base,k`, post-colouring peephole folds
  `k` into the displacement and deletes the `addi` (when `X` is otherwise dead, `base` unchanged, offset fits in
  16 bits). A further case folds a multi-use `addi` by rewriting every access. So the source may have had
  single-use address temps you cannot see.
- **Load into one register then `fmr`.** `lfs A; fmr B,A` with `A` coloured is retargeted to `lfs B` and the `fmr`
  deleted after colouring. The copy survives to colouring only if it was not coalesced (only two front-end temps
  are coalesced; a named local blocks it) and not copy-propagated (refused when the source is redefined before a
  use: a *reused* variable, `w = load; base = w; w = other; ... base + w`). Lifetime splitting would normally split
  such a variable; it is off under `#pragma opt_lifetimes off`.
- **A reload after a store** (see 2.6).

### 1.9 Constants in variables

- **Rule.** The back end merges equal `li`/`lis` only when the destination is a compiler temp. All literals of one
  block chain go through one temp, so **every literal 0 in a chain is one register**. An `li` into a real
  variable's register is never merged with an older equal constant; later equal literals in the chain *do* ride on
  the variable while it still holds the value.
- **Symptom.** A fresh `li rN,0` where a saved register already holds 0, shared by a few equal stores.
- **Levers.** A running index: `i = 0; Set(&items[i++], ...); Set(&items[i++], ...);` (the addresses fold, the
  `li` stays). Or an enum-typed local: constants assigned to an enum local are not propagated by IRO (3.9)
  (`u8`, `int`, `bool`, pointers and one-member structs are), so `Shown s = kHidden;` gives a fresh `li` at the
  declaration.
- **A literal bound to a `const T&` parameter** is a pooled constant that is *loaded* (`lbz r0,@N`), never `li`.
  An unexplained small-constant load from `.sdata2` means exactly that.

### 1.10 Hoisted invariants and loop form

- **Rule.** A hoisted value keeps the vreg it was born with; which code-motion pass moves it does not matter. To
  move a hoisted value's number or spill slot, change *when its temp is born* (front end, then linearisation,
  then IRO loop phase).
- **Several instances, first one survives.** Calls kill all CSE, so every stretch between calls reloads its
  constants; code motion hoists them all and the next value numbering keeps the first one in the preheader.
  Preheader order is loop scan order, header **last**. So:
  - a `do`/`while` (first statement in the header block) keeps the *second* statement's copy, a `for` keeps the
    first statement's copy;
  - writing *one late use* of an invariant held in a named local as its underlying expression
    (`ident.y + x` instead of `t + x`) makes a high-numbered temp the survivor and moves the invariant up one
    saved register. Do not convert every use: each extra read is another PCode and moves block cuts (2.2).

### 1.11 Spill slots and spill choice

- **Slot order.** Spill slots are created once per *failed* colouring round, in ascending vreg order within that
  round, not in spill-pick order. A node keeps its slot across rounds, so all of round 1's slots precede round
  2's. A retail spill area that contradicts vreg order means the first values were spilled in an earlier round.
- **Constants.** Hoisted float constants spill in birth order; birth is the first use in IR order. Reordering two
  statements so a constant is used first moves its slot.
- **Spill cost** weights each use by 8^loop-depth. Loop depth is not fixed early: in two traced functions 3.0a5
  calculated it five times, and the depths followed when the flow graph changed.
- **A failed round you never see.** A debugger dump of the *successful* round can hide that an earlier round
  failed and rematerialised a constant (an unroll guard `lis 0x8000`), which changes every later colour. If a
  block has a 30-value clique, check the failed round.

### 1.12 Parameters copied to locals

A parameter keeps its low number and is coloured after every local. A parameter whose register sits *above*
some locals was copied into a local declared at that position (`u8* dst = dstIn;`).

### 1.13 Surviving `fmr` copies

- Coalescing merges a move only if both ends are temps (or both physical). Named-to-named and named-to-temp
  moves are never coalesced; inline formals are temps, so they are.
- Copy propagation refuses when a use is itself a move, another definition reaches a use, the source is redefined
  before a use, or the copy is not available on all paths.
- Value numbering also runs *after* colouring, on physical registers: it turns a recomputation into
  `fmr dst,holder` and skips any instruction whose destination is also an operand. So retail-only `fmr` copies of a
  recomputed value mean the source computed it twice and the copies stayed separate until colouring.

---

## 2. Instruction scheduling

### 2.1 The model

- Two list-scheduling passes: pass 1 on virtual registers before colouring, pass 2 after. Game code built with
  `-proc generic` uses the 603 model; `-proc gekko` reorders differently.
- **Selection.** The first ready instruction in program order is the candidate; another replaces it if it is
  deadline-critical and the current one is not, else if it uncovers more successors, else if it has a longer path
  to the end, else (pass 1 only) if its opcode rank is lower. Ties keep program order, so **source order is the
  tie-breaker**.
- **Stores are fillers.** A store with no dependent load has the smallest height, so it issues only in a slot
  nothing else wants, one store per two cycles (the load/store unit's write rule), in original order among ready
  stores. Loads always beat it. The position of a store in the final code says little about the source; what
  matters is how many fillers are queued ahead of it.
- **Store run order is source order.** Stores to distinct locals come out in statement order at the end of a
  pass-1 block. Order statements by the target's *store* run, not by its arithmetic order.

### 2.2 The 100-PCode block cut

- **Rule.** At the start of every statement, if the current block already holds **more than 100 PCodes**
  (counted at instruction selection, before later deletions), a new block starts. Scheduler pass 1 never moves
  code across it, and constants and copies are rematerialised after it.
- **Symptom.** A schedule-only near-miss inside a long straight-line run (inlined constructors, table fills,
  unrolled loop bodies), or a duplicated constant load, where the original's cut fell one statement earlier or
  later.
- **The cut is not always final.** Two neighbouring cut blocks are merged again before the second value
  numbering if their combined size has shrunk to 100 or less. Confirm a cut in a pass-1 dump, not only at ISEL.
- **Unrolled copies are statements**, so the rule cuts inside IRO-unrolled loops too.
- **Levers.** Anything that changes the ISEL PCode count before the cut without changing the final code: a cast
  on a store (`(s16)` on a `u16` store adds PCodes later removed), a two-statement inline instead of a one-line
  one, the argument form of a constructor (default by-value argument versus a constant), passing literals once
  as an enclosing inline's parameters instead of a per-product helper. A score-only search over statement moves
  can silently re-split a cut; check that cut positions agree before trusting a gain.

### 2.3 Argument order is prototype order

The EABI assigns integer and float arguments independently, so moving an `int` parameter among `float`
parameters changes no argument register, but instruction selection emits the argument computations in
prototype order. A swap between an `lwz` and an `lfs` feeding the same call is fixed by the callee's real
parameter order, applied to every caller.

### 2.4 Aliasing decides what may be reordered

- **Store/store.** Stores that may alias get scheduler edges and keep source order. Stores to distinct offsets of
  one known object never alias. A store becomes "whole object" or worst-case when its offset is past the object's
  type size, when its base register has two reaching definitions, or when its base has no alias information.
- **Aliases are sticky.** Once a pointer's alias is the whole object it stays so: a small loop that IRO declines to
  unroll but the back end unrolls keeps whole-object aliases on its stores, so they stay in source order. IRO
  declines when an `int` counter runs against an *unsigned* bound (`i < ARRAY_SIZE(a)`); a signed literal bound
  lets IRO unroll and the stores reorder.
- **Const pointers get their own alias class.** A pointer to `const` (or `restrict`) gets a distinct virtual
  object: loads through `const T* p` never wait for local stores, loads through `T* p` do. If retail's loads are
  ordered against local stores, the parameter was not const; if they float above them, it was. This also applies
  to the frame `stwu`: a load through a `const T*` parameter may issue before it.
- **Local arrays in the worst-case set.** A back-end-unrolled loop reading a 2-D local array `uv[i][k]` puts that
  array in the worst-case alias set, so loads through call-returned pointers order its stores. The flat form
  `f32 uv[8]` read as `uv[i*2]` stays out.
- **Const methods.** A member loaded *above* the prologue's register saves means a const method or a
  `const T*` `this`.

### 2.5 Serialising instructions

An instruction with side effects, or one the machine model marks serialising, is ordered against every earlier
and later instruction in its block. Inline `asm { }` statements produce such instructions; ordinary C does not
(apart from calls). If independent instructions are never hoisted above one unusual instruction (carry tricks
like `subfc`/`subfe`, a variable used as its own dummy operand), the source had an `asm` statement there. In the
603 model a CR-bit read used for a compare result is also a full barrier; `mfcr` is not.

### 2.6 Hidden work in pass 1

- **Overwritten stores.** A store overwritten later in the same block (`a[0] = p[0]; a[0] += k;`) is not removed
  before pass 1 when the array's address escapes. It leaves no instruction, but it was one more filler ahead of
  the later stores and kept values live longer. If all instructions and saved registers match but volatile
  colours are shifted from the stored values onwards, count the overwritten stores.
- **Reloads after a store.** `q = map[i]; ... table[q]` with `q` a member makes pass 1 schedule a reload of the
  member right after its store; peephole deletes it after colouring, but its latency already moved other stores.
  Reading into a local first (`int k = map[i]; q = k; ... table[k]`) removes it.
- **Late-folded equality compares.** Block merging never joins a block ending in a conditional branch.
  `li r,K ... cmpwi r,M; beq` on a register defined by `li` in the block is not folded until the peephole after
  pass 1, so pass 1 saw two blocks and pass 2 sees one. The front end folds such tests on plain locals; it cannot
  see constants that went through memory (an object passed by value to an inline, a zero-initialised local array).
  Symptom: one instruction earlier in retail than any ordering of your block allows.
- **Diagnosis.** If the final code matches but pass-1 order or colours do not, look for store→reload pairs in the
  pass-1 dump. If substituting the target's registers into your pass-2 input reproduces the target's order, the
  remaining order differences are only a consequence of colours.

### 2.7 Check surviving copies and the walker's initial expression

- **Repeated constants do not always leave a dead copy.** For
  `p[0] = 0; p[1] = x + 17; p[2] = 0; p[3] = x * 3;`, instruction selection emits two zero definitions.
  Before pass 1, the second definition has disappeared and both stores use the first. No replacement `mr`
  remains. The earlier claim that every repeated `li` leaves an `mr` until colouring was too strong.
- **A copy absent from final code may still be in pass 1.** The float-return harness has an unused parameter
  copy in pass 1 that disappears by pass 2. The walker harness below has a live pointer copy that also
  disappears later. A producer-to-copy edge can lengthen a scheduling path, but it need not change the common
  instructions' order. Deleting these two observed copies only in a copied scheduler input did not change that
  order. Inserting an invented copy into a simulator establishes a hypothetical effect, not that source code
  or retail contained it.
- **A constant hidden behind a by-value temporary can leave an unfused walker at instruction selection.**

  ```cpp
  struct Pair { int x, y; };
  struct Seed { int value; Seed(int v) : value(v) {} };
  inline int Start(Seed s) { return s.value; }
  // Compare with the same loop starting at plain 0.
  for (int i = Start(Seed(0)); i < n; ++i) {
      sum += p[i].x;
      Consume(i, sum);
  }
  ```

  The struct form reaches instruction selection as a load of the start, a shift by 3, and an addition to the
  base. The plain-zero form already uses the base directly. Before pass 1, the struct form folds to extra `li`
  definitions plus `mr walker,base`: eight preheader instructions versus five. It does **not** universally
  produce `mr temporary,zero`, and the walker copy is live in later blocks, not globally dead. In the 603 replay
  its edge increases the base-copy path height from 1 to 2; that alone does not prove a final-order change.
- **Evidence (2026-12-02, E1 completion).** `walkers.cpp` and `copies.cpp`, unchanged GC3.0a5 game flags,
  `ISEL=1 SCHEDMETA=1 MODEL=603`. Both passes replay exactly in all 26 nonempty blocks of these five functions.
  The complete nine-function set has 112 exact block/pass replays, and every traced whole object equals its
  ordinary build. This verifies the limited mechanisms above; it does not reconstruct AchView's historical
  source or validate the old synthetic-copy explanation for its retail schedule.

---

## 3. IRO and optimiser behaviour

### 3.1 Propagation and what blocks it

- **Single-use locals vanish.** A named local used once is forward-substituted; a single-use `x <<= c` or
  `x *= c` is folded into its use.
- **Blockers** (each keeps a value as its own variable or temp):
  - a type mismatch: `b = a + b` with `b` `unsigned int` and `a` `u32` (an `unsigned long`) stays
    `add b,a,b` with a new split temp, where same types become `add b,b,a`;
  - an arithmetic form IRO cannot simplify: `x = (s32)x >> 8 << 8` keeps the shifts and keeps `x` an object, where
    `x = (x >> 8) << 8` becomes `x &= ~0xFF` and is folded into its use;
  - an `unsigned` index local used twice is not merged with an equal `int` expression in the next unrolled copy;
  - an enum-typed local (1.9);
  - any other change of type: a pointer cast from another struct type keeps its register (`netcar`), and a struct
    passed by value as another struct type keeps its copy (`collisionsound`);
  - `int` against `long`: `k / 2` and `(s32)k / 2` (`s32` is `long`) are computed twice (`sounddash`);
  - a self-assignment (1.7);
  - the address taken through a reference while IRO first scans the function (see 3.3);
  - a cast type in an address: `*(char*)(p + (u32)b)` is not CSE'd with `*(char*)(p + (int)b)`.
- **Front-end propagation needs** `var = constant` of the variable's exact type, available on every path, read
  at the same type.
- **An enum object written as an enum and read as `int` is never forwarded** (2026-12-02, NoCaption, 12 sites). The
  front end folds the enum-to-int conversion into the load (the load itself has type `int`), and IRO forwards a
  constant, a copy or an assigned expression only between identical types (`IRO_is_CPtypeequal`). So a temporary
  whose enum member is set by its constructor keeps the value in memory (a store, then a load), and an enum
  parameter of a nested inline keeps the load where the argument was evaluated. Same root as the late-folded enum
  test (3.9).

### 3.2 Const and loads

- **Const globals are unaliased.** Every read of a `const` global (even one with a run-time initialiser in
  `.sbss`) is treated as unaliased: it is hoisted out of loops that store floats and merged across pointer stores.
  A call still forces a reload. The hoisted load is an ISEL temp; a hand-made copy before the loop is a named
  local with the same instructions but later colours.
- **Const `this` is a different expression.** A member read through a const method or `const T*` is not shared
  with the same member read through the non-const pointer, so it is loaded twice. Retail re-reading a field with
  nothing in between: one read goes through a const getter (or an inline accessor and the other is direct), not
  `volatile`.
- **A `const` float with an integer initialiser is not folded** (18 units). `const f32 k = 2;` (also `= 2u`,
  `= 1 + 1`) stays an object in `.sdata2`, written where it is defined, and is loaded at each use; a global built from it is set
  in `__sinit`. `= 2.0f`, `= 2.0`, `= (f32)2` and `= 4 / 2.0f` all fold. Whole numbers only, and a literal in an
  expression (`2 * x`) still folds. Signature: the unit's first `.sdata2` entry is a whole number with an equal pooled
  literal later, or retail multiplies by a constant the compiler could have folded.
- **`const f32&` parameters stop folding** of a named constant; by value it folds (and divisions become
  multiplies).

### 3.3 Loop-invariant motion

- **Two different mechanisms.** IRO LICM (gated by `opt_loop_invariants`) runs *before* literals and strings are
  pooled, so anything it hoists moves ahead in the pool. Back-end code motion (not gated by that pragma) runs
  later, moves only a unique virtual-register definition and never moves a value computed straight into an argument
  register.
- **Large loops.** In loop bodies over about 25 instructions, back-end motion takes ordinary arithmetic only from blocks
  that dominate the back edge. A conditional `fmuls` was hoisted from loops of 9 and 17 final instructions but not 34 and
  50. Constants and addresses (`li`, `lfs` literals, `lis`, stack `addi`) were hoisted at every size tested, and IRO LICM
  still hoists integer arithmetic from large loops.
- **Order in the preheader.** Inner loops are processed first, then the loop, then its siblings. Within a loop,
  blocks are visited header last and instructions in code order; each move is appended to the preheader, so the
  preheader holds hoisted code in move order. A one-trip inner loop (`for (k = 0; k < 1; k++)`) leaves no code but
  makes its constants enter the outer preheader first.
- **Back-end motion keeps numbers.** An inline-local object whose arithmetic the back end hoists keeps its `@`
  number. To change its colour order it must stop being an object: write the expression at each use.
- **IRO LICM then propagation.** A pre-loop `T v = expr;` used only inside a loop-invariant expression
  (`a + v`) is hoisted as part of that expression and then substituted: `v` disappears and `expr` is emitted at
  the end of the preheader. To keep `v` where it is written, its loop use must not be a hoistable invariant.
- **Address-taken variables are stale.** Binding a variable to a reference inside an inline
  (`const int& b = bar;`) leaves it address-taken when IRO computes call kills, so `bar*4` is not invariant and is
  re-read each iteration, while the variable is still register-allocated afterwards.
- **A named invariant address leaves a second loop test** (about 18 loops, e.g. `treehit`, `carbody` BuildSpringSystem). If the body of a
  plain `for` names an unchanging member address at a nonzero offset (`RVec3& pos = m.pos;`), it is hoisted with its own
  "does the loop run" test; the address then folds back into the loads, and only the test is left. Retail:
  `cmpwi n,0; ble` ahead of the loop's own entry jump. An address at offset 0, of a whole local, or depending on the counter has
  no effect.
- **Strings follow hoisting.** A string literal hoisted out of a loop is created at the preheader it is hoisted
  to (4.2).

### 3.4 Unrolling: IRO versus back end

- Two unrollers exist. IRO unrolls before instruction selection (copies become statements, numbered and cut as
  such); the back end unrolls PCode later (copies share vregs, and aliases are copied unchanged).
- Which one ran is visible: `i < unsigned_bound` makes IRO decline and the back end unroll (2.4).
- `#pragma ppc_unroll_speculative off` (or `ppc_unroll_factor_limit 1`) stops the back-end unroller;
  `opt_unroll_loops off` alone can leave a 2x unroll.
- Small spelling differences change unroll factors: `v.x = v.x + p->x` in a 5-trip loop stayed rolled where
  `v.x += p->x` was fully unrolled; casts written in place versus a `u8*` local gave x4 versus x8.
- A `for (; n > 0; n--) { *out++ = ...; }` loop gives the unguarded `srwi. n,3` x8 form; an `i` counter gives
  the guarded form.

### 3.5 Strength reduction and induction variables

- **IRO strength reduction** turns `invariant + iv` into its own induction variable only when the invariant side
  is an *expression* or a cast, not a named variable, a constant, or `var + const`. Its temps are created per
  indexed stride in order of first use (outer loop first) and their increments are placed just before the
  counter's, so the loop latch lists them in creation order.
- **Back-end strength reduction** handles only `mulli`, `rlwinm` and indexed loads/stores; it never creates an
  induction variable from an add. A register is an induction variable only if every in-loop definition is
  `addi reg,reg,step`. So `arr[n++]` with a local `n` becomes a stepped pointer (no `mulli`), while a *global*
  counter (`arr[g++]`) keeps `mulli` + `add` + an update-form store.
- **Source shape.** One pointer with several displacements means the index was scaled before the field offset
  (`(Vec4*)c + i` then members); `&c->a[i]` and `&c->b[9 + i]` give one induction variable per array. A
  hand-advanced pointer (`p += stride`) is a named local, incremented last.
- **Pointer walker or offset induction** (confirmed with small test files and on `objplace` Shuffle). For `a[i]` in a loop, IRO
  reduces the outermost reducible address expression. `a + (x << c)` counts as reducible only when `x` is a variable
  seen through value-preserving casts (same signedness and not narrower, or unsigned to a wider signed type). An
  `int` index (sign-preserving) gives a stepped pointer (`mr rP,a; lwz 0(rP); addi rP,4`); a `u32` index on a
  signed-long address does not reduce at that level, and the back end then makes the offset induction retail shows
  (`li rO,0; lwzx a,rO; addi rO,4`). If retail has the offset form, check the signedness of the index type:
  `a[(u32)i]` with an `int i`, or an inline accessor taking a `u32` index, gives the offset form; a `u32` loop
  counter does not (no cast is left, so it reduces to a pointer again), nor does an accessor taking an `int`.

### 3.6 Add, copy and constant propagation

- **Add propagation resolves one cross-block link per invocation**, and its third invocation runs only if constant
  propagation changed something. So whether a pointer chain's last `addi` folds before allocation (invisible) or
  survives to post-colouring peephole (a hidden node, 1.8) depends on whether any constant propagation fired
  elsewhere: `(u8*)m + i*4` in an unrolled loop triggers it; `&((u32*)m)[i]` does not.
- **Copy propagation through frame addresses.** A frame address is propagated through a constructor's `this`, a
  plain inline formal, or a named copy, and rematerialised at every use. A *cast* copy (`T* b = (T*)this;`) is not
  propagated, so the address stays live in a saved register. Retail: `addi rS,r1,K` before calls, then
  `mr r3,rS` later.
- **Stack object through a pointer set before a loop.** Retail forming `&local + k` in two steps inside a loop
  reached the object through a pointer assigned *once before* the loop; assigned inside the loop it is hoisted
  with a guarded preheader, and a placement `new` adds a null check.

### 3.7 `frsp` rules

- **Where it comes from.** (a) Instruction selection, for a double-to-float conversion; (b) value numbering,
  forwarding an `lfs` from an earlier `stfs` (store forwarding of a float creates an `frsp`).
- **When it is removed.** Constant propagation turns it into `fmr` (later deleted) when its input's *unique*
  reaching definition, across blocks, is a single-precision instruction. A block boundary or a join does **not**
  keep it.
- **So** an `frsp` right after a single-precision `fadds`/`lfs` in matched code comes from a store-forwarded
  reload created *after* constant propagation: a hoisted invariant load, a back-end unroll, or two addresses that
  only become equal later. Example: a store through `v` reloaded through a multi-use pointer local
  (`f32* w = &v->pos.y; w[0] += ...`): the first value numbering cannot see the addresses are equal, add
  propagation folds the `addi`, and the second value numbering forwards and emits `frsp`. A single-use pointer or a
  reference helper forwards early and gives no `frsp`.
- **Not levers:** `(f32)(f64)x` (folded), inline helpers with double parameters (give `frsp` but with a double
  add), an inline returning `f64` cast to `f32` at the caller (no `frsp`).
- **Peephole** also folds an `frsp` that only feeds an `stfs`.
- **Double abs then narrow.** `f64 d = __fabs(x); ... (f32)d` at the use puts `fabs` and `frsp` in separate
  registers.

### 3.8 Conditional assignments

- An if/else or `?:` min/clamp whose arms are each one assignment of a constant or plain local is turned into a
  speculated select (`li K; bgt; mr`), in every 3.0 build at every `-O`. Retail's branchy form
  (`ble; li; b; mr`) means an arm had a second statement that emits code, or an arm reads through a named
  pointer/reference *variable* (inline parameters are substituted and do not count).
- Clamp shapes: `x >= 0 ? x : 0` gives `srwi/subi/and`; `x < 0 ? 0 : x` gives `srawi/andc`.
- An `if (c1) a = K; else if (c2) a = K2; else a = e;` chain becomes `a = c2 ? K2 : e`, which pools `e`'s
  constants before `c2`'s.
- **Only an if/else of two plain assignments becomes a select** (9414ab4294). IRO rebuilds `?:` from an if/else
  whose two branch blocks each hold exactly one plain assignment to the same variable (`GeneratePossibleCondAss`);
  the back end then speculates one arm. An inline that *returns* from inside the `if`
  (`if (a < b) return a; return b;`) is not rebuilt: both arms stay behind the branch (`cmpwi; ble; li; b; mr`).
  So the branchy retail shape is often just a two-return helper, not a pointer read.

### 3.9 Dead code that leaves traces

- **Ghost stores.** A store overwritten later in the same block is removed only after back-end loop-invariant
  motion, so its constant was already generated and hoisted: a constant in a saved register created earlier than
  its first visible use. Look for a reset helper whose first field the caller immediately overwrites.
- **Dead store position.** A dead store to a local survives if a non-variable memory read or a pointer store sits
  between the variable's last forwarded read and the overwrite.
- **Dead ternaries keep their compare.** `f32 s = a > b ? x : y;` with `s` unused drops the assignments but keeps
  the compare; `(void)(a > b)` loses it.
- **Branches that do nothing.** A kept null test whose inner branch emits nothing is the same value assigned
  again inside it; empty `if` bodies are removed entirely.
- **Inline alias checks** (`if (out == in)`) on two distinct locals are not folded.
- **An always-true test on an enum local splits a block and leaves no instruction** (64aaaba4aa, harness-checked
  over 35 forms). IRO copy/constant propagation replaces a use only when its type equals the definition's
  (`IRO_is_CPtypeequal`); a compare promotes an enum local to `int`, so `Kind k = kA; if (k == kA)` survives IRO.
  It reaches the back end as `li; cmpwi; beq`, ends a block for scheduling pass 1 and is folded before pass 2.
  Retail then looks scheduled around a branch that is not there. `int`, `u8`, `short`, `bool` and pointer locals
  fold in IRO; `const` enum locals, file constants, macros, enum parameters of inlines given a constant, and
  `if (EnumQuery() == kA)` without a local fold in the front end. `!=`, `!k` and `switch (k)` behave the same (a
  switch keeps its skeleton). Signature: one or two instructions sit earlier than any order of a single block allows.
- **Deleted after colouring, yet it held a register** (observation, one witness: `carbody` BuildEngineTorqueCurve). A read and
  write-back of the same field in one block (`m = m / 1.0f;`, `m = 1.0f * m;`, `m = m;`, `Set(Get())`) is removed
  by the peephole pass that runs *after* register colouring: the store-back and then its now-dead load disappear.
  While the interference graph was built the loaded value was live from the load to the store, so it took a
  register and pushed its neighbours up, but it leaves no instruction. Compound forms (`m /= 1.0f`) fold away
  earlier and do nothing. Symptom: every visible register explains itself except one colour that no visible value
  holds (often a missing callee-saved register or frame). The field must not be accessed elsewhere in that block.
- **Const-ness of pointer parameters sets alias classes** (same witness). Accesses through a pointer-to-const
  parameter are not in the worst-case alias set; through a non-const pointer they are. The epilogue's register
  restores carry the worst-case alias, so in pass 2 they may move above stores made through a `const T*` parameter
  but not above stores through a `T*` one. Restores sitting after the last stores in retail means that pointer was
  non-const.
- **A statement with no effect can be the original's.** Developers leave do-nothing statements behind: a field
  set twice, a local that is given a value and never read, an `Init()` whose result is overwritten at once. Many
  of these still change the output through one of the rules above (a ghost store, a register held, a block
  split). The test is one build: remove the statement and compare.

  ```cpp
  limit = limit0;
  ...                 // nothing here reads or writes limit
  limit = limit0;     // looks like a matching aid
  ```

  If the function becomes shorter than retail without it, or differs at the same size, the statement was in the
  original source and should stay, with no comment excusing it. If the function is still exact without it, the
  statement is yours and should go. Keep the measurement (the two instruction counts) in your notes, not in the
  source.

### 3.10 Operand order of commutative operations

The compiler orders the operands of commutative float operations itself, so spelling rarely matters. What
matters is the *kind* of each operand:

- **A float literal is generated first**, whichever side it is written on: `x * 0.5f` and `0.5f * x` both give
  `fmuls d,K,x`. Retail's `fmuls d,x,K` means the constant arrived as a value: an inline's by-value parameter
  (`Scale(v, -1.0f)`), a compound assignment (`x *= K`), or a division: `x / 2.0f` gives `fmuls d,x,0.5`. Only
  power-of-two divisors become multiplies.
- **`x + K`** generates the constant first; **`x - K`** generates the load first. A non-leaf read (`(f32)x`)
  is generated first.
- **The separately formed value comes first.** `a + b + c` compiles as `c + (a + b)`; retail's `(a + b) + c`
  is `x = a + b; x += c;`. A call result held in a named local moves to the first side.
- **Integer multi-term sums**: leaf loads are numbered in the order the source names them, and the adds are
  reassociated by the compiler; try leaf orders, not parentheses.
- **Address sums**: IRO orders terms by value number; reading through an inline whose base pointer is a formal
  changes the order where no spelling does.
- **On a tie the left operand is generated first**; otherwise the costlier one.

---

## 4. Data layout

### 4.1 Literal pool (`.sdata2`)

- **Order = creation order after IRO**, function by function in *compilation* order (which is not always
  definition order, see 4.3). This makes the pool a cheap oracle for source order: dump the target's `.sdata2`
  for the unit and compare.
- Within a statement, nested inline calls create their constants first. Within a function, non-const locals and
  nested helpers create literals in text order (`Max(Min(1.0f, e), 0.0f)` creates 1.0 before `e`'s literals);
  `const` locals do not move anything.
- One expression `a*0.9f + b*0.05f + 0.1f` creates the trailing addend first; separate statements create in
  statement order.
- **Local array initialisers of an inline are pooled when the inline is parsed**, not where it is expanded.
- **One object never holds the same pooled constant twice.** A repeated constant (0.0, 1.0, the int-to-float
  bias) in a "unit"'s pool marks an object boundary: split the unit there.
- **Unused `static` functions still create their constants** at their position in the file; the linker drops
  the code but keeps the constants that live code uses. A constant pooled before its first user's neighbours
  came from such a function.
- **A constant a unit reads from another unit's `.sdata2`** is a named `extern const` defined in that other unit.
- **Floats one ulp off** a literal were written as a product (`0.1f * 0.1f`).
- **Pool entries are created before dead code is removed** (confirmed with small test files and on `carbody`). A float literal's
  `.sdata2` entry is made when the front end lowers the expression, before IRO deletes dead code. So a dead use
  (`(void)(-2.0f * a);`, a store to a local that is overwritten later) places the literal in the pool at that point
  and emits nothing else. `const f32 k = -2.0f;` and `if (0) ...` fold away first and do not. Use it when every
  function matches but the unit's `.sdata2` order does not: retail created that literal earlier than its first
  real use.

### 4.2 Strings

- **Created at code generation, in the order of statements in the optimised IR**, not parse order. A named
  `const char*` local's statement stays at the function top, so a local alone moves its string earlier. Making all
  of a function's new strings ordered locals keeps `.data` identical while computing the addresses early.
- **Within one statement, strings are created in textual order**, even though arguments are evaluated right to
  left.
- **A hoisted string is created at its preheader.** `const char* key = "curve";` at the top of the block that
  becomes the preheader reproduces a string address held in a saved register across a loop.
- **Inline members.** A string in an *in-class* inline member of a class outside an unnamed namespace is a weak
  `@STRING@` object of that function, emitted with the class's other weak strings, even when inlined. A free
  `static inline` or an inline in `namespace { }` gives an ordinary literal in the caller's pool. Weak strings are
  emitted after every ordinary literal and after the vtables.
- **Out-of-class inline functions** emit their strings in reverse definition order (in-class: definition order).
- **Default arguments** of inline helpers create their strings when the deferred body that uses them is
  generated, which can put a string after a vtable batch.
- **Two functions sharing one string object** share an inline helper that owns it; duplicating the text in two
  inline members doubles it.
- **Strings of stripped functions**: write them in a never-called static function, not a `static const char*`
  array (the array is real `.data`).
- **Classes in an unnamed namespace pool their inline functions' literals** (confirmed with small test files; `ovlayout`, `stunts`).
  In-class members of a class declared in `namespace { }` are local, not weak, so their string literals join the
  unit's ordinary pool and are shared with identical strings elsewhere in the unit, where the same members of a
  named class would get their own weak copies. Thunks and vtables without a key function stay weak.

### 4.3 Function emission order

- **Plain functions** are emitted where they are defined.
- **Deferred functions** (inline methods only a vtable references) are emitted after the first vtable batch: class
  by class in class declaration order, each class's members in class-body declaration order, followed by the base
  functions its table was first to need. Implicit destructors come first, last-defined class first.
- **Un-expanded inlines** get out-of-line weak copies right after the function that called them, in **reverse
  first-use order**.
- **Non-inline function templates** are never inlined; their instance is emitted right after the first caller, in
  first-use order, ahead of the un-expanded inlines. Members of class templates land at the end of the TU batch.
  Explicit specialisations (`template <> inline void A<T>::Push(...)`) are plain inlines with template mangling,
  so each can be placed right after its first caller.
- **An inline referenced out of line before its definition** is emitted at its definition, in definition order.
- **Weak inline functions referenced from plain code** come right after their first referencing function.
- **`#pragma defer_codegen on`**: functions defined in the region are emitted in reverse definition order as soon
  as the next ordinary function after the region is compiled. Their constants are created at definition, so code
  moves later than data by exactly one region.
- **`.rodata` images** for brace-initialised locals are created when the owning function body is compiled, at its
  definition position, even if its code is emitted later. To move an image, move the definition.
- **Pragma state.** In-class inline method bodies take the `#pragma` state in force at the class's *closing
  brace*; `inline_depth` and `inline_max_size` for deferred functions take the state at the end of the file.
  `dont_inline` is read at the definition.
- **A base class's inline destructor** that derived destructors expand comes out right after the first function that
  constructs a derived object (`obstacles`, `sphcoll`, `widgets`). One that sits mid-unit with no such constructor ahead of it had
  a constructor there that the linker stripped.
- **A preceding function's shape can leak** (observation, one witness). A function exact when compiled alone but not in its unit can depend on
  the preceding function's source form.
- **Members of class templates compile at the end of the unit** (`drone`, confirmed with small test files).
  Non-inline members of a class template (`template <...> R X<...>::f()` written outside the class) are
  instantiated at the end of the translation unit, after the vtables ordinary code needed, and are not inlined.
  They come out in passes, and vtables first needed by template code are written between those passes, so the
  retail signature is a tail of functions whose strings sit after a vtable batch, called with `bl` from early
  functions, with literals shared between instances of the same template. A function template defined before its
  first use is the other case: it follows its caller.
- **A virtual call emits the inline copy right after its caller** (confirmed with small test files; `crushmaster`). Calling
  a virtual slot whose implementation is an inline function makes the compiler emit that inline's weak out-of-line
  copy right after the calling function (in the end-of-unit batch if the caller itself is deferred), although the
  call goes through the vtable. Across units the first such copy in link order is the one kept. A tiny stub
  function stranded in an unrelated unit is usually the inline default of a base-class slot, emitted where some
  unit first called that slot virtually. Inline virtuals that nothing calls are not emitted this way, and a slot
  already emitted by an earlier caller is not emitted again.

### 4.4 Vtables

- **Emitted in reverse class declaration order**, header classes included, so include order matters. Keep classes
  moved to a shared header in the emitting unit's original order.
- **Written at the end of the TU**; writing one exports its inline virtuals, which are compiled right then, so
  their strings follow the vtables in `.data`. A string after the vtables means its function was inline.
- **Mid-file batches** happen when deferred bodies are drained after a top-level declaration; an earlier
  out-of-line use of a class makes its table eligible for an earlier batch.
- **Multiple inheritance**: this-adjust thunks are weak `@<off>@name` functions at the end of the TU, appended
  after the secondary vtable in declaration order. Overloaded virtuals take slots in reverse declaration order.
- **Every polymorphic base** makes each unit that constructs a derived object emit the base's table as weak data,
  even when the vptr store is optimised away. `__declspec(novtable)` removes both the stores and the table.
- **novtable is the only way to stop that table** (harness-checked, trick-lane 2026-12-01). Every generated
  constructor and destructor references its own class's table in the front end (`CABI_InitVTablePtrs`, no
  exemption for abstract classes), so the weak table is emitted even when the store is dead. An abstract base, no
  key function, a protected inline destructor or a pure interface all still emit it. With `novtable`, even an
  out-of-line destructor emits no table. A unit without the base's table, next to one that owns it, compiled the
  base as novtable (an ATL-style `NO_VTABLE` macro switched off in the owning unit).

### 4.5 What the linker keeps

- **Weak functions**: the first definition in link order is kept.
- **Weak vtables: first definition wins, later copies become zero blocks.** The linker resolves a weak table to
  its first definition. A later copy in an object whose `.data` is addressed from the section start keeps its bytes
  but gets no relocations, so it appears as an all-zero block of `8 + 4*slots` bytes (plus a 4-byte pad in front
  when the table is 8-aligned). A first copy in an object without section-base addressing is stripped, yet later
  copies are still blanked. A zero block therefore means "an earlier-linked unit emitted this weak table", never just
  "unused". A strong table (non-inline key function) is never blanked.
- **Unreferenced globals are stripped**, even ones the object defines. MWCC folds `const f32 x = 2.0f;` into a
  pooled literal at its only use, so nothing references the global: the object scores exact but the linked
  `.sdata2` is 4 bytes short. Reading it through `const f32& r = x;` keeps the symbol load.
- **Small-data alignment.** Aggregates (even one-byte structs) are 4-aligned in `.sbss`/`.sdata`; scalars keep
  natural alignment. A separate unused placeholder byte is stripped.
- **`.sbss`/`.bss` order** follows definition order.
- **Wrong call targets can score 100.** A `bl` to an adjacent function can look matched when relocations are
  compared loosely; only the link catches it.

### 4.6 Stack layout

- **Size classes.** Memory locals are placed in passes for sizes ≤1, 2, 4, 8, 16, ... bytes, smallest class at the
  lowest offsets. Within a class, list order: **reverse declaration order** (the first declared local gets the
  highest slot of its class). Inline locals land at the bottom of their class.
- **Inside an inlined body the order flips.** The objects of an inlined body get slots in *ascending* declaration
  order (first constructed lowest), and its temporaries come after its named locals, also ascending. A plain
  function body gives the same objects in reverse order, with its temporaries lowest. So retail slots that ascend
  in construction order, where your source needs the locals declared in reverse to match, mean the body (or the
  loop body) was an inline function: move it into one and declare each object where it is constructed.
  Extended temporaries (`const T& x = T(...)`) count as named objects.
- Moving a declaration never moves an object across classes. A small object above a big one is probably a field
  of the big one, hidden in its padding.
- **Code-generation temps** (int/float conversion doubles, struct `?:` results) come after every class, at the
  top. They are reused by type and freed only at labels, branches and returns, so two separate conversion slots
  mean a branch between the conversions or two different types.
- **Same-size temps** get slots in reverse creation order; arguments are evaluated right to left, so a by-value
  copy in the second argument is created before a constructor temp in the first.
- **An unread struct local is split into new temps** (2875b21fd6). Homes are given per size bucket in the
  order of the function's locals list (named locals in declaration order, then temps; `assign_locals_to_memory`);
  use counts and lifetimes play no part. But `IRO_SplitLifetimes` (-O4) gives each web of definitions without a
  common use its own new temp object of the same type: a struct whose fields are stored and never read becomes
  the original plus one new object per extra field store, appended to the list, so the frame grows and every
  home shifts. Any surviving use that emits no code (`(void)v.x;`, an unused `f32 len2 = Dot(v, v);`) keeps it
  whole; `&v`, an unused reference or an empty inline taking `const T&` does not.

---

## 5. Inlining

### 5.1 The nested-inline budget

- **Rule.** Each inline function has a size estimate in syntax-tree units that includes every inline it calls,
  recursively (virtual ones too, observed on `stunts`). When an inline F is expanded, the calls *inside* F are expanded only if F's estimate is at most 512
  (the default `inline_max_size`). Over 512, F's own body is still expanded but **nothing F calls is**. It is
  all-or-nothing per F.
- **Direct callees always expand** whatever their size, at any depth, with any `-inline` setting (only `-O4,s`
  differs).
- **Signature.** A function where even an empty constructor or a 2-instruction helper is a `bl`, followed by a run
  of tiny weak helpers in reverse first-use order: the function is one big inline body over the budget. Its stack
  slots ascend in order of use (an inlined body's locals) where a plain function's descend.
- **A per-function total budget, too** (observation, one witness: `IntegrateCarDynamics`). Besides the 512 per-inline
  limit, the whole function has a budget (`inline_max_total_size`, default 10,000 units). Nested expansions run
  after all first-level ones, so in a function already over the total, every inline that calls an inline stays a
  `bl` (even a forwarding one-liner or a constructor called from an operator); first-level calls still expand.
  The witness is about 10.5k units: `#pragma inline_max_total_size(50000)` makes the nested call expand, while
  `inline_depth` and `inline_max_size` do not. A retail function this big with no such calls had only leaf inlines.

### 5.2 Evaluation order

- **Arguments are evaluated right to left**, for calls, constructors and inlines. A struct assigned z, y, x is
  `Vec3(x, y, z)` direct-initialised; three `rand()` results landing z, y, x are one call with `(x, y, z)`.
- **Inline formals are created right to left** as a comma chain, but only formals that get an object (1.4) show
  it. Permuting a helper's parameter list is a real lever when it does.
- **Arguments that are inline calls** have their bodies expanded in *left-to-right* order. To get the z block
  first, put z's inline call in an earlier parameter position.
- **An inline's arguments are set up before its body.** If the 100-PCode cut falls inside an inlined constructor,
  an assignment written in an argument lands in the earlier block, the same assignment in the body in the later
  one. Back-end CSE keeps the first identical value.
- **ISEL is otherwise left to right**; the order flips only when the right operand contains a call.

### 5.3 Constructors, destructors, `new`

- **`new` null checks.** A class `new` wraps the constructor call in a null check (`addic.; beq`) unless the
  class's constructor allocates itself; every placement `new (p) T(...)` gets one. No null check in retail means no
  placement new.
- **Inline destructors** on local objects lose their own `if (this)`, and in the plain case (a base class with an
  inline destructor) the base destructor's test folds too, for a single local and for every array element. A
  surviving base test needs something more. Both tests survive when the destructor passes `this` to a `const T&` (or `T* const&`) parameter of
  another inline, which forces a real local for `this`.
- **A by-value class with a destructor blocks inlining.** An inline function that takes or returns by value a
  class with a destructor (even an empty `~T() {}`) is never inlined. Its weak copy is emitted after the first
  caller, several of them in reverse first-use order. The same helper on a class without a destructor inlines.
- **Base vptr stores** are dead-store-eliminated when the derived constructor reads no memory before its own vptr
  store.
- **A destructor stores its own vtable pointer only if its body, as written, contains a call** (measured on about
  fifteen forms of one destructor, and seen in two handlers in the game). It behaves as if the decision is made
  before dead code is removed: a call in a branch that can never run still counts, and so does a call to an inline
  function that leaves no code. A body with statements but no call is treated like an empty body.

  ```cpp
  ~A() {}                          // no store
  ~A() { if (p) {} }               // no store: a statement, but no call
  ~A() { if (false) { p = 0; } }   // no store
  ~A() { if (false) { delete p; } }   // store kept: the dead branch holds a call
  ~A() { if (!HasP()) {} }         // store kept: the test calls an inline accessor
  ```

  Symptom: retail's destructor is three instructions longer than yours (`lis`, `addi`, `stw` of the class's own
  table before the base destructor runs) and no visible statement explains them. The original body had a call
  that was switched off or compiled to nothing: a disabled `delete`, a debug hook, an empty inline. Write that,
  not a trick that forces the store.
- **`new` of an abstract class is always an error** (9a957827e0). `CanAllocObject` (CDecl.c) rejects any class with
  a pure virtual (set at `= 0` or inherited at class completion); no option or pragma skips it. A 0 in a retail
  vtable slot means a pure virtual in the unit that emitted the table. If another unit creates objects of that class
  with a plain new-expression, that unit saw a declaration without the `= 0`: the original had two declarations.
- **Inlined constructors register member/base destroy actions** even with exceptions off and emit unreferenced
  out-of-line copies of inline destructors, which the linker strips. Ignore them when comparing objects.

### 5.4 Copies

- Assigning a struct with named float members copies with `lfs/stfs`; a struct whose member is an array, or a
  constructor-less (POD) struct being *initialised*, copies with `lwz/stw`.
- A copy of a constructor-less struct is emitted one top-level member at a time; the seams between members are
  visible as two consecutive stores, which tells you the member sizes.
- A brace initialiser with non-constant members zero-fills every field with `stw rZero` and then stores the
  non-constant ones.

---
- **A `const T&` parameter copies only computed arguments** (observation, one witness: `IntegrateCarDynamics`). Passing a
  computed value (`f(a * b)`) to an inline that takes `const f32&` makes a hidden object and returns it by value:
  two register copies before the result is used. Passing a plain variable or field (`f(v.x)`) adds nothing. This
  matters when counting instructions against a block cut (2.2): each computed argument through
  such a helper costs two.

## 6. Workflow

1. **Classify the diff first.** Compare with relocations and registers masked, then raw.
   - Masked differences (opcodes, instruction count, block structure): a source-shape or optimiser question
     (sections 3 to 5). Count mnemonics on both sides first: a different mix is a behaviour difference, not a
     register puzzle.
   - Raw-only differences with identical opcodes: registers. These are numbering and object-kind questions
     (section 1), never "try random declaration orders".
   - Order-only differences: scheduling (section 2). Check whether pass 1 already differs; if pass 1 matches,
     the order follows from colours.
2. **For register-only near-misses, replay the colouring.** We used a colouring replay tool: take the compiler's
   interference graph for your build, map your values to the target's registers, and search for the vreg order
   that reproduces the target. The answer is a *band* or *kind* ("this value must be an inline object", "this one
   must be numbered after the nested inline temps"), which you then translate into source with the tables above.
   Move several values together when single moves find nothing; check that the solution is unique before building
   on it.
3. **Check what you cannot see.** Hidden `addi`, `fmr` and reloads (1.8, 2.6), failed colouring rounds (1.11) and
   block cuts (2.2) all change colours without leaving instructions.
4. **Use data as an oracle.** `.sdata2`, string and `.rodata` order tell you source order and compilation order
   cheaply, and a link (not just an object diff) catches stripped globals, zero blocks and wrong call targets.
5. **Prefer natural code.** Every rule here was resolved into an ordinary source form: a helper, a loop shape, a
   const qualifier, a declaration position. A trick that matches (a cast through a local's address, a scoped
   pragma, a hand-tuned store order) usually stands in for one of these; keep looking for the real form, and
   treat a pragma as genuine only when the function is exact with it and not without it. Whole-unit flag changes
   are almost always wrong for most functions.
6. **Verify every variant really differs.** A "no change" result from a variant that silently did not apply has
   misled us more than once.
7. **Widen a declaration before you cast around it.** When a call site needs a cast to compile, the declaration
   is often narrower than what the original code did with it, and the cast is covering that up. Two forms we
   met, each fixed in the declaration with the output unchanged:
   - A call through a function-pointer cast that passes one more argument than the prototype has. The function
     took that argument and ignored it:

     ```cpp
     ((void (*)(const char*, int))TimerEnd)("load", 0);   // before
     void TimerEnd(const char* name, int);                // the declaration it wanted
     TimerEnd("load", 0);                                 // after
     ```

   - Several unrelated record types cast to `const char*` at every call of one function. The parameter was a
     `const void*`; the casts go and only the mangled name in the symbol list changes.

   A wider declaration changes the function's mangled name, so update the symbol list and anything else that
   names the old one, and link to confirm.

---

## Corrections to earlier readings

If you have seen older notes from this project, these replace them:

- **"Loop depth is frozen once, so merged statements inherit a depth": wrong for 3.0a5** (1.11).
- **"Loop size does not matter for hoisting" and "`li` is never hoisted from a large loop": both too broad** (3.3).
- **`frsp` from an inline returning `f64`: wrong.** That form never produced an `frsp`; it changed instruction
  order. Use 3.7: `frsp` survives only when its input has no unique single-precision definition at constant
  propagation, typically through a late store-forward.
- **"An `frsp` after a single-precision op in the same final block means a block boundary in the source":
  wrong.** Constant propagation looks across blocks at the unique reaching definition.
- **"A zero block after a vtable is an all-pure interface or an unreferenced table": incomplete.** It is a weak
  table whose first definition was in an earlier-linked unit (4.5).
- **"Which LICM pass hoists a value sets its number": wrong.** Hoisting never renumbers; birth time does (1.10).
- **"Locals are numbered in declaration order": inverted.** Named locals are numbered in reverse declaration order.
- **"IRO temps and walkers are numbered above the inline objects" and "an inline's formals sit below its
  locals": inverted** (both confirmed with small test files). In the numbers colouring uses, IRO's temps are the
  lowest `@` objects and an inline's formals sit above its locals (1.3). The older notes read the compiler's
  creation-order `@N` labels, which count the other way.
- **"`x *= k` splits with the result keeping the name": not reproduced.** In small test files the compound form
  never splits; only `x = x * k` does, and there the first value keeps the name (1.6).
- **"An inlined formal's parameter order never matters": wrong** for formals that get an object (5.2).
- **"Unused static functions are dropped by the compiler": wrong.** They are compiled and emitted; the linker
  drops the code and keeps the constants live code uses.
- **"Simplify pushes high-degree values first": wrong.** It sweeps ascending vreg numbers repeatedly (1.2).
- **"Every inline read result remains an object" and "return a named local to avoid the temp": too strong.**
  Creation and survival are separate; a named-result return can retain a force-load object (1.5).
- **"Every repeated `li` leaves a dead `mr` until colouring": not universal.** A minimal source counterexample
  removes the redundant definition before pass 1. A by-value loop start can remain unfused until instruction
  selection, but its later copies and constants must be observed rather than assumed (2.7).
