## Excite Truck (Wii) Decompilation Project
A matching decompilation of the Nintendo Wii game Excite Truck (USA, `REXE01`): C and C++ source that compiles back
to the game's exact `main.dol`.

This project is for educational and research purposes only. It contains no game assets, executables or disc images;
you need your own legally obtained copy of the game to build it.

### Status

As of 2026-12-15 (objdiff `report.json`, exact matches only):

| | Code | Functions | Data |
| :--- | :--- | :--- | :--- |
| **Whole game** | **100%** (3,050,236 / 3,050,236 bytes) | 13,779 / 13,779 | **100%** |
| Excite Truck's own code | 100% (2,045,232 bytes) | 10,144 / 10,144 | |
| Nintendo SDK libraries | 100% (1,005,004 bytes) | 3,635 / 3,635 | |

Every function and every data object matches, and every unit (754 files) is built from source and linked; the
result is byte-identical to the retail DOL. Every commit on this branch rebuilds the game and checks the DOL's SHA-1
before it is accepted.

**Matching is done; clean-up is not.** A function can match byte for byte and still not look like code a person
wrote. We call such a spot a *trick*: something the original developers would not have typed, there only to make
this compiler produce the right bytes. Examples are a temporary that exists only to change register use, a
`volatile` or `register` that the data doesn't need, a cast, a helper function or a `const&` parameter that only
steers code generation, statements in an unnatural order, or an optimisation `#pragma` switched around a single
function. Ordinary code that the original could have had (an unused function, a real helper, a project-wide
compiler setting) is not a trick.

**2,437** such sites have been found so far. As of 2026-12-23, **1,539 are fixed, 0 are open** and 898 were cleared after a second look.
Of the open ones, 0 are tricks and 0 are suspected: every site found so far is fixed or cleared. None are
approved but artificial any more: the last two were fixed or proven to be the developers' own code. The open number went up on 2026-12-16 because a fresh reading of the source added 41 sites, nearly
half of them already fixed, and again on 2026-12-17, when a reading of the 320 files no audit had covered added 80 more (such as a test
that is always true, or a constant like 0.39999998f that nobody would type). A closer look at the candidates from that reading
added 43 more the same day and 18 more on 2026-12-18; a fresh reading of every file that day added 131 more. Most of them are only suspected. On 2026-12-22 two fresh readings with the newest rules added 63 more (39 tricks, 24 that the shipped game really does); 36 were fixed the same day. A reading of the headers that afternoon added 22 more (14 tricks, 8 that the shipped game really does), and a search for local values read in reverse order (usually the arguments of one of the team's own helper calls) added 108 (74 tricks, 34 that the game really does). On 2026-12-22 the count reached 0 open; that night a last line-by-line reading of every file by two teams (A to M and N to Z) added about 270 more, and many fell to plain forms at once. Leftover matching hacks in library code (the Nintendo SDK, MSL and code from other projects) are kept on a separate list and are not in these numbers. The list is still not complete.

The 898 cleared sites are not tricks: 105 are real functions (the shipped code, or a failed attempt to write it any ordinary way
without them, shows that a separate function was there; their names are ours), 17 are ordinary code that only looked odd, and
at 776 places the shipped game itself does something odd, such as storing a value that nothing reads or testing the same value twice.

Our count has been wrong before, so here is how. Until 2026-12-16 this page said 798 fixed of 1,005. That was too high: the tool
took a site as fixed when its line had moved or been reworded, and some sites were listed twice. Reading the doubtful ones again put
the number at 749 of 983; the work since then is on top of that. Earlier checks on 2026-12-09 reopened 18 sites we had called fixed
and 147 we had called real code. Every site and what became of it is in the [audit list](docs/audit.md).

Casts between our own look-alike vector and matrix types are counted separately: 983 became 278 on 2026-12-09.

Fixing the open sites, without changing a single byte of the built game, is the remaining work.

PC port: [Nice Crash](https://github.com/ablindingnight/nice-crash) builds this source as a native Windows game
(you supply your own disc). See its [latest release](https://github.com/ablindingnight/nice-crash/releases/latest).

Names: about 1,460 functions that only had address names (`fn_XXXXXXXX`) were given descriptive names, proposed by
a local model from each function's code and callers and then reviewed. Most names in the game code are our guesses,
not the developers' names (Excite Truck shipped without symbols); comments say "name unproven" where it matters.

### Building

1. Install Python 3 and ninja (see [docs/dependencies.md](docs/dependencies.md); on macOS or non-x86 Linux also wine).
2. Put your own copy of the game's `main.dol` at `orig/REXE01/sys/main.dol`. Only this one file from the disc is
   needed. Its SHA-1 must be `e51685814152f377e5c76a50067d8132e25f672b`.
3. Run `python configure.py`, then `ninja`.

The first build downloads its tools: decomp-toolkit (dtk), the Metrowerks CodeWarrior compilers (GC 3.0a5, from
files.decomp.dev), sjiswrap and objdiff-cli, and on x86 Linux wibo. Success ends with:

    build/REXE01/main.dol: OK

To build the game with your own changes, see "Building with changes" in [docs/porting.md](docs/porting.md).

Some data tables (and the MP3 decoder's tables) are not in the repository: the build generates them from your
`main.dol` (`tools/datagen.py`, `tools/mp3/gentables.py`), which keeps game data out of the source. A few compiler
`# Warning:` lines and six linker warnings about `FORCEACTIVE` symbols are expected.

To compare functions, open the project folder in [objdiff](https://github.com/encounter/objdiff); the build writes
`objdiff.json`.

### What's in here

- **The game's own code** (`src/game/`, `include/game/`): about 10,000 functions of Excite Truck itself in C and
  C++, in the original source units: physics, AI drivers, terrain, menus, tracks and challenges.
- **A complete Nintendo Revolution SDK build** (`src/revolution/`, `libs/`): every SDK function matched and built from
  source, including the 2006 Home Button Menu.
- **An MP3 decoder** (`src/sdk_mp3/`): Excite Truck plays your own MP3s from an SD card. Its MPEG-1 Layer III decoder
  is matched, and also compiles and runs on PC as standalone C.
- **RAD Bink video playback**: all five Bink units matched and built from source.
- **Build configuration** (`config/REXE01/`): the splits and symbols decomp-toolkit uses.
- **Documentation** (`docs/`): how this compiler (MWCC GC 3.0a5) behaves ([compiler.md](docs/compiler.md)), the
  code-generation rules found while matching, such as register numbering, constant pools, template and vtable
  placement ([mwcc_rules.md](docs/mwcc_rules.md), useful for other GameCube/Wii decompilations), and porting notes
  ([porting.md](docs/porting.md)).
- **Tools** (`tools/`): the build's own scripts (`project.py`, `datagen.py`, `mp3/gentables.py`). `tools/refmatch/`
  holds one-off scripts used to import matching units from other decompilations; they are kept for the record.

### About this fork

This is an independent fork of [orangedude27/excite-truck](https://github.com/orangedude27/excite-truck), shared in
case the work here is useful to the original project. It is not affiliated with, or endorsed by, the original author.

- The `runtime-decomp` branch started from orangedude27's project setup (the dtk-template configuration, his first
  commits up to June 2025) and was developed separately from there. Its history is **not** based on the original
  repository's current `main`, which has continued independently since; nothing here replaces or rewrites his work,
  and his commits keep their original authorship.
- Timeline: when this work began on 2026-10-15, the newest commit in our copy of the original repository was from
  2025-06-10, so the project appeared inactive and this branch was started from that state. On 2026-10-23 we noticed
  the original repository had resumed active development (its newer commits are dated from August 2026 on) and have
  credited everything taken from it since.
- Some units and symbol names were later imported from the original repository's newer `main` (CC0). Those commits
  say "imported from upstream (orangedude27/excite-truck, CC0)" or "via upstream" / "with upstream".
- Contact: Discord `ablindingnight`.

### Fun facts about the developers

Rebuilding Excite Truck line by line means reading the code the way its makers wrote it. Along the way we got to know their habits, their jokes, and a few things they left behind.

#### How they built it
- **The tools.** The game was compiled with Metrowerks CodeWarrior for GameCube (version 3.0a5 is the best match so far), against the Wii SDK of September 2006. We use the same compiler, so every function we write has to come out byte for byte the same as theirs. [configure.py, docs/compiler.md]
- **They thought in miles per hour.** Speeds, weights and lengths go through small unit macros: `Mph`, `Lb`, `Ft`, `In`. One mile per hour is stored as exactly 4/9 of a metre per second, slightly rounded. [include/game/units.h]
- **One fade, written the same way everywhere.** When something should fade or ramp between two limits, the team almost always reached for one small helper, `LerpRange`. It turns up in more than 50 files. Matching their code often came down to using it the way they did. [include/game/floatops.h]
- **Little walkers.** For stepping through lists they liked tiny helper objects: a stunt walker, a garage-slot walker, a physics-object walker. [betarace.cpp, garage.cpp, phobnode.h]
- **Lots of safety nets.** The game code has more than 500 places where it stops with a clear message if something goes wrong, for example "the race time was pushed to me twice". The later Excitebots, by the same studio, doesn't have that message or two of its neighbours. [awards.cpp; the count is over src/game]

#### Leftovers and jokes
- **A race-radio spotter nobody hears.** The game carries a whole table of spotter calls with sound names, such as "Pacecar's out" and "Ten to go!". The code that would play them is empty. A stock-car origin is our guess. [spotter.cpp]
- **Every turn is turn 1.** In that table, the calls for turns 1 to 4 all have the same subtitle, "in turn 1". A copy-and-paste slip nobody ever heard. [spotter.cpp]
- **Programmers are people too.** One error message tells a colleague off for drawing text an old way, which it calls "so 1997". Another, deep in the resource loader, just says "wtf!". [gtext.cpp, res.cpp]
- **A cutscene editor inside the game.** The cutscene code still has menus for a debug keyboard and an event list, and can save the script to a text file. [interlude.cpp]
- **A start-up question that never comes.** A boot screen asks "Do you want to use interlaced mode?", but nothing shows it. [romfont.cpp]

#### Secrets in the code
- **Magic concrete.** Next to the normal ground types there is "magic_concrete". When two objects both start with it, the game skips their collision, so they pass straight through each other. Our reading is that this keeps moving obstacles from jamming. [surftype.cpp, physcol.cpp]
- **The champion called SNEAKER.** An entry in a developer menu fills every high-score table, on every difficulty, with "SNEAKER": a score of 500 and a time of 1.1 seconds. [eventpath.cpp, popwarn.cpp]
- **Turtle mode.** If you fall so far behind that you can't finish in time, the game logs "TURTLE ENABLED" and switches off the catch-up helper that keeps the rivals near you. [orbit.cpp]
- **Trucks that do donuts.** The cutscene director can order a truck to park, follow a line, follow another truck, or do a "donut": full throttle, with the script steering. [interlude.cpp]
- **A ball under every track.** Each truck in a race gets a ball parked far below the road. It can be armed, launched and set off, but nothing in the game turns it on. Perhaps a cut weapon, but that's a guess. [ball.cpp]
- **Codes on the menus.** The show-floor demo listens for up, down, left, right, then turns the menu music off. Two more codes on the course screens, left right left right and left left right right, are written out but never checked. [popwarn.cpp, evpath.cpp]

#### Slips we kept on purpose
- **A clean-up that cleans once.** The code that frees leftover backgrounds switches its own loop off after the first one. Harmless, and we kept it: the rebuilt code must match the original exactly. [gback.cpp]
- **A volume that never arrives.** One sound function passes a volume as a decimal number to a function that expects a whole number, so on the Wii the volume never gets through. It does no harm, because the receiving side does nothing in this game. Our PC port keeps the same behaviour on purpose. [spubank.cpp]
- **Code that compiled to nothing.** The drone track handlers' clean-up held a statement that produced no instructions, yet left its mark on the code around it. We had to put it back, an "if" that can never be true, to get identical bytes. [drone.cpp]

### Credits

Code adapted from other projects (all released under CC0):

- [orangedude27/excite-truck](https://github.com/orangedude27/excite-truck): the original project and setup this
  fork builds on, plus units and symbol names imported from its newer work (see above).
- [ogws](https://github.com/kiwi515/ogws), the Wii Sports decompilation: Revolution SDK sources and headers
  (`include/revolution`, `include/MSL`, `include/decomp`, `src/revolution`). Excite Truck ships SDK builds from the
  same 2006 release.
- [zeldaret/tp](https://github.com/zeldaret/tp), the Twilight Princess decompilation: sources under `libs/`
  (Revolution SDK, MSL and runtime headers). Twilight Princess for Wii (RZDE01 rev 0) ships the identical September
  2006 SDK build.
- [mscharged-decomp](https://github.com/yannicksuter/mscharged-decomp), the Mario Strikers Charged decompilation: the
  MSL C library and Home Button Menu (nw4hbm) sources and headers under `libs/msc/`.
- [wii-ipl](https://github.com/koopthekoopa/wii-ipl), the Wii System Menu decompilation: OSSemaphore and parts of
  the VF / PrFILE2 file-system layer, adapted to Excite Truck's older versions.

Consulted for comparison only (no code copied): [Garigari](https://github.com/SMGCommunity/Garigari),
[Rhae](https://github.com/akiramusic000/Rhae), [bba-wd](https://github.com/vabold/bba-wd),
[pbr-dtk](https://github.com/bgsamm/pbr-dtk), [spm-decomp](https://github.com/SeekyCt/spm-decomp),
[wii-news-channel](https://github.com/hotlandsoftware/wii-news-channel),
[ForecastChannel](https://github.com/WiiLink24/ForecastChannel) and
[muscle-march-recomp](https://github.com/tmcleroy/muscle-march-recomp).

Tools: [dtk-template](https://github.com/encounter/dtk-template) and
[decomp-toolkit](https://github.com/encounter/decomp-toolkit) (project setup and build),
[objdiff](https://github.com/encounter/objdiff) (diffing and progress), the CodeWarrior compilers via
[decomp.dev](https://decomp.dev), [sjiswrap](https://github.com/encounter/sjiswrap),
[wibo](https://github.com/decompals/wibo), [ninja](https://ninja-build.org),
[m2c](https://github.com/matt-kempster/m2c) and [decomp-permuter](https://github.com/simonlindholm/decomp-permuter)
(drafting and permuting functions; their output was used as a starting point, their code is not included), and
Ghidra.

Much of this fork's code was written with AI assistance (Anthropic's Claude, with contributions from OpenAI's
Codex); commits co-authored that way say so. Every change was verified against the original game binary before
being committed.

### Licence

This project's own work is released under [CC0 1.0](LICENSE), like the projects it builds on. Two third-party
parts keep their own licences:

- `include/revolution/BTE/`: Broadcom's Bluetooth stack headers, Apache License 2.0 (see its `NOTICE`).
- `libs/msc/src/RVL_SDK/gamespy/`: the GameSpy SDK, under IGN's BSD-style licence (see its `license.txt`).

Excite Truck, Wii and the Revolution SDK are trademarks or property of Nintendo; Bink is a trademark of RAD Game
Tools. This project is not affiliated with or endorsed by them.
