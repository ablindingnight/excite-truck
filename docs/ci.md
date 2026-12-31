# Checks that need no game disc

Everything below runs without `orig/REXE01/sys/main.dol`, so it can run on a public CI machine. The `no-disc`
workflow (`.github/workflows/no-disc.yml`) runs all of it on every push and every pull request; you can also run the
same steps by hand:

    python tools/ci_hygiene.py                 # nothing that looks like game data is committed
    python configure.py --no-disc              # configure; data tables are filled with zeros
    ninja all_source                           # compile all 754 units with the pinned MWCC
    python tools/ci_headers.py                 # every include/game header compiles on its own
    python -m unittest discover -s tools/ci    # tests of the above

## What it proves

CI compiles the source files of the listed units, checks file types, signatures, sizes and long numeric runs, and
checks that every include/game header compiles on its own. In more detail:

- Every unit in splits.txt that has a configure.py entry and a source file still compiles with the pinned compiler
  and flags, and the data-table markers still agree.
- A header does not depend on something another header happened to include first.
- Apart from the listed exceptions, no tracked file shows the checked signs of a disc file, build output or dumped
  table.

## What it does not prove

It does not link and does not compare bytes. The data tables are zeros, so the objects differ from the real ones
by design. **A green check does not mean the build still matches the retail DOL.** That is checked with your own
`main.dol` by a normal `python configure.py && ninja` (the pre-commit hook does this).

## How it works

`configure.py --no-disc` lists the units from `config/REXE01/splits.txt` instead of a decomp-toolkit split of the
DOL, drops the split and reconfigure rules, and runs `tools/datagen.py --zero` and `tools/mp3/gentables.py --zero`,
which write every generated table as zeros of the right size. Like a normal configure, it stops if a unit in
`splits.txt` is not configured or its source file is missing, so `all_source` always covers every unit. It refuses to run if `orig/REXE01/sys/main.dol` is
present, or if `build/REXE01` holds `config.json`, `asm/` or `obj/` from a real build, so zero tables never mix
into a real build directory.

Do not cache or upload `build/` from any CI job. In a normal build it holds the game's disassembly, objects and
data tables.

`tools/ci/header_allow.txt` and `tools/ci/hygiene_allow.txt` list accepted exceptions, each with a reason. An entry
that is no longer needed fails the run, so the lists stay short. One gap: a `header_allow.txt` entry whose header was
removed or renamed is not noticed.
