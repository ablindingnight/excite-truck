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

**1,005** such sites have been found so far: 736 in the first audits and 269 more since, 45 of them from an outside
review on 2026-12-09. As of 2026-12-16, **798 are fixed and 201 are open**, and none wait on a decision. The other 6 were cleared on 2026-12-15 as real functions: the shipped code shows a separate function at those places, and a second check could not write them any ordinary way without one. Their names are ours. The open number went up from 188 because more than 130 newly found sites were added to the list, not because the code got worse: 55 of them came from reading every helper that is used only once and was not on the list yet. Of the open ones, 149 are tricks and 52 are
suspected: mostly helpers used only once, with no proof either way. On 2026-12-09 an outside re-read of every site we had marked fixed
reopened 18, and our own re-read of every site we had cleared as real code moved 147 back: 30 whose own comments admit they shape the
compiler output, and 117 one-use helpers we had cleared without proof (2 of those have since been proven real from Excitebots). One helper we had counted as a trick, in drone.cpp, turned out to be a real function: Excitebike: World Rally, built on the same engine, has it as a function of its own. Casts between our own look-alike vector and matrix types, counted separately by a project script that is not published, went from 983 to 278 the same day. Seven more are approved for
now but still artificial. There are likely a few more not yet listed. These numbers were
corrected after an outside audit: our first count said 179 open, because the tool took a trick as fixed when its
line changed, even if the trick was still there. The audit list is not published yet.
Fixing these, without changing a single byte of the built game, is the remaining work.

PC port: [Nice Crash](https://github.com/ablindingnight/nice-crash) builds this source as a native Windows game
(you supply your own disc). Its latest release is [v0.4.8](https://github.com/ablindingnight/nice-crash/releases/tag/v0.4.8).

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
