## Excite Truck (Wii) Decompilation Project
This is a work-in-progress matching decompilation of the Nintendo Wii game Excite Truck (USA, `REXE01`).

This project is for educational and research purposes only. It contains no game assets, executables or
disc images; you need your own legally obtained copy of the game to build it.

### About this fork

This is an independent fork of [orangedude27/excite-truck](https://github.com/orangedude27/excite-truck),
shared in case the work here is useful to the original project. It is not affiliated with, or endorsed by,
the original author.

- The `runtime-decomp` branch started from orangedude27's project setup (the dtk-template configuration,
  his first commits up to June 2025) and was developed separately from there. Its history is **not** based
  on the original repository's current `main`, which has continued independently since; nothing here
  replaces or rewrites his work, and his commits keep their original authorship.
- Timeline: when this work began on 2026-10-15, the newest commit in our copy of the original repository was
  from 2025-06-10, so the project appeared inactive and this branch was started from that state. On
  2026-10-23 we noticed the original repository had resumed active development (its newer commits are dated
  from August 2026 on) and have credited everything taken from it since.
- Some units and symbol names were later imported from the original repository's newer `main` (CC0). Those
  commits say "imported from upstream (orangedude27/excite-truck, CC0)" or "via upstream" / "with upstream".
- Progress is measured with objdiff (`build/REXE01/report.json`, exact matches only). Every commit on this
  branch rebuilds the game and verifies the DOL's SHA-1 against the original before it is accepted.
- Contact: Discord `ablindingnight`.

### Progress

Exact matches only (objdiff `report.json`), as of 2026-12-02:

| | Exactly matched code | Functions |
| :--- | :--- | :--- |
| **Whole game** | 99.55% (3,036,516 / 3,050,236 bytes) | 13,779 / 13,780 (99.99%) |
| Excite Truck's own code | 99.3% (2,031,512 / 2,045,232 bytes) | 10,144 / 10,145 |
| Nintendo SDK libraries | **100%** (1,005,004 / 1,005,004 bytes) | 3,635 / 3,635 |

One function is left: `fn_801BA088`, a large floating-point routine (about 13.7 KB of code), currently 99.07% similar (3,278 of its 3,430 instructions already identical) and free of matching aids, with its 3430-instruction count, stack frame, spill set and every stack offset matching retail (only register choices and order remain). The SDK is complete: every SDK function is matched and built from source. The RAD Bink video library linked into the game is complete too: all five Bink units match and are built from source. Data matches 99.95871%; 756 of 763 units are fully matched.

Names: about 1,460 fully matched game functions that only had address names (`fn_XXXXXXXX`) now have descriptive names
(proposed by a local model from each function's code, comments and callers, reviewed, confidence 4-5 of 5). Names are
labels only: code and the built game are byte-identical. The old-to-new map is kept with the project notes.

### What's in here

- **The game's own code** (`src/game/`): about 10,000 functions of Excite Truck itself in C and C++, organised by
  the original source units, with real structures and names where they are known: physics, AI drivers, terrain,
  menus, tracks and challenges.
- **A complete Nintendo Revolution SDK build** (`src/revolution/`): every SDK function matched and built from
  source, including libraries other Wii decompilations cover only partly, such as the 2006 Home Button Menu.
- **An MP3 decoder** (`src/sdk_mp3/`): Excite Truck can play your own MP3s from an SD card. Its MPEG-1 Layer III
  decoder (with a fast DCT) is fully matched, and it also compiles and runs on PC as standalone C.
- **RAD Bink video playback**: all five Bink units matched and built from source.
- **Documentation** (`docs/`): how this compiler (MWCC GC 3.0a5) behaves (`compiler.md`), the code-generation
  rules found while matching, such as register numbering, constant pools, template and vtable placement
  (`mwcc_rules.md`, useful for other GameCube/Wii decompilations), porting notes (`porting.md`), and every
  remaining matching trick with its status (`matching_aids.md`).

### Goals

- A 100% matching decompilation: every function compiles back to the original bytes.
- Code that reads like the original source: real structures and names, natural control flow, and no matching
  "tricks" (no register pinning, no `volatile` or fake temporaries added only to steer the compiler). `volatile`
  is used only where the data really is shared with callbacks or interrupts. Compiler `#pragma`s such as
  `dont_inline` or `opt_loop_invariants` are ordinary source controls and are not counted as tricks.
- That goal is not reached yet. The scanner reports **16 game entries** on 2026-12-02: 14 retained entries and 2 OPEN tags (the 12 NoCaption sites, two collision-sound lifecycle sites, panelvol constructor, Pickup angle holder and chalpath path-record assignment and Cardmg linked-point position and the engine falloff-ramp update and G10 snapshot publication and the carbody comparison flag got natural forms). Two additional untagged OPEN name/form records are documented separately, making four existing open records in all (skagbag's At accessor and Dot2 helper were reclassified as natural helpers with unproven names, 2026-12-02) (the heightfield local reference now uses a real cell-size query). This is a scanner count, not a complete census: it counts the header's BuildMode example while missing aidriver's enum selector. See [docs/matching_aids.md](docs/matching_aids.md) for the exact scope, site list and naming debt. The SDK/MSL libraries retain 1 further linker-strip stand-in; 49 tagged sites now have ordinary reference-cross-checked definitions that the linker strips normally. Eight sites rated ordinary source carry a `// NOTE (form unproven, verdict: legitimate source)` comment; the 13 linker-stripped pool-string reconstructions and six novtable sites are rated legitimate under recorded user decisions.
- Logic bugs found while matching are fixed rather than worked around: a function only counts once it does
  what the original does.

### Credits

Code adapted from other projects (all released under CC0):

- [orangedude27/excite-truck](https://github.com/orangedude27/excite-truck): the original project and
  setup this fork builds on, plus units and symbol names imported from its newer work (see above).
- [ogws](https://github.com/kiwi515/ogws), the Wii Sports decompilation: Revolution SDK sources and headers
  (`include/revolution`, `include/MSL`, `include/decomp`, `src/revolution`). Excite Truck ships SDK builds
  from the same 2006 release.
- [zeldaret/tp](https://github.com/zeldaret/tp), the Twilight Princess decompilation: sources under `libs/`
  (Revolution SDK, MSL and runtime headers). Twilight Princess for Wii (RZDE01 rev 0) ships the identical
  September 2006 SDK build.
- [mscharged-decomp](https://github.com/yannicksuter/mscharged-decomp), the Mario Strikers Charged
  decompilation: the MSL C library and Home Button Menu (nw4hbm) sources and headers under `libs/msc/`.
- [wii-ipl](https://github.com/koopthekoopa/wii-ipl), the Wii System Menu decompilation: OSSemaphore and parts
  of the VF / PrFILE2 file-system layer, adapted to Excite Truck's older versions.

Consulted for comparison only (no code copied): [Garigari](https://github.com/SMGCommunity/Garigari),
[Rhae](https://github.com/akiramusic000/Rhae), [bba-wd](https://github.com/vabold/bba-wd),
[pbr-dtk](https://github.com/bgsamm/pbr-dtk), [spm-decomp](https://github.com/SeekyCt/spm-decomp),
[wii-news-channel](https://github.com/hotlandsoftware/wii-news-channel),
[ForecastChannel](https://github.com/WiiLink24/ForecastChannel) and
[muscle-march-recomp](https://github.com/tmcleroy/muscle-march-recomp).

Tools: [dtk-template](https://github.com/encounter/dtk-template),
[decomp-toolkit](https://github.com/encounter/decomp-toolkit) and [objdiff](https://github.com/encounter/objdiff)
(build and diffing), [m2c](https://github.com/matt-kempster/m2c) and
[decomp-permuter](https://github.com/simonlindholm/decomp-permuter) (drafting and permuting functions; their
output was used as a starting point, their code is not included), and Ghidra.

Much of this fork's code was written with AI assistance (Anthropic's Claude, with contributions from
OpenAI's Codex); commits co-authored that way say so. Every change was verified against the original game
binary before being committed.
