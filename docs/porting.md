# Porting plan

The decompilation reached 100% by 2026-12-08 (every function matches, and the built `main.dol` is byte-identical to the retail one), and a **legal recompile / PC port** of Excite Truck, [Nice Crash](https://github.com/ablindingnight/nice-crash), now exists beside it. This page began as the plan; the status notes below say what has been done. The port contains code only. Players supply their own copy of the game, and an extractor pulls the assets from it.

A matching decompilation is necessary for this, but not sufficient. The work below made the port much easier, so prefer it during decomp work whenever a match allows.

## 1. Real types instead of raw offsets

Many units once used raw-offset helpers such as `F32(p, 0x1C)` and `PTR(p, 0x24)` to reach matches quickly. They compile identically, but they lock the code to the Wii's 32-bit memory layout. On a 64-bit target, pointers grow and every later offset shifts. Almost all of them are gone: one use of the helpers is left, the `F32(m, 0xC)` read in `AttachedSphereShape::UpdatePosition` in `src/game/sphcoll.cpp` (the `F32` macro is defined there), which also reads a vector at `m + 0x30`.

- Replace the last helper use (sphcoll) with a real `struct`/`class` field when its layout is known; the hand casts left (for example the Bink header arrays at `name + sizeof(hdr)` in `src/game/binkcore.c`) want the same treatment, and new code uses real types. Ghidra struct recovery and cross-references help here.
- Give recovered types and fields descriptive names. Keep an `// offset 0xNN` comment on each field.
- When a raw-offset form is still needed for a match, note the intended type nearby.

## 2. Building with changes

Every unit is built from source, so functions and data can change size. To build a changed game:

    python configure.py --non-matching
    ninja

The result is `build/REXE01/main.dol`. The plain `python configure.py` build checks the DOL against the retail SHA-1,
so with changed code it stops at that check; run it again to go back to a matching build. To try your DOL, put it in
place of `sys/main.dol` in your own copy of the extracted disc and boot that in Dolphin. `DebugPrint` does nothing
in this build (its `DebugVPrint` is empty). `OSReport` output shows in Dolphin's log.

What was tested, all in Dolphin:

- Relinking with 0x100 bytes of dummy code in front of the game's code, and 0x40 bytes of dummy data at the start of
  each data section: the game booted to the menu and drove a tutorial lesson. No hard-coded address into the program
  was found in the linked objects.
- Growing a function that runs every frame, adding a global, a string and a function, and forcing the unlock-all
  flag: an Excite Race ran from the start to its time limit.

Not tested: real hardware, growth by many MB (some SDK code uses fixed addresses above the program, such as
0x81000000 and 0x81400000), adding a new source file, and changing the size of a struct. Small data has about 34 KB
left (`.sdata` and `.sbss`, addressed from r13) and 44 KB (`.sdata2` and `.sbss2`, from r2).

## 3. A clean platform boundary

A port replaces the Wii SDK (GX graphics, AX/DSP audio, WPAD controllers, DVD, NAND/memory card, OS) with PC equivalents and keeps the game code.

- Keep SDK calls named and routed through their real APIs. Don't inline SDK internals into game units.
- Keep held SDK internals (e.g. the AX/SPU range) behind their interfaces.

## 4. Byte order and size assumptions

The Wii is big-endian with 32-bit pointers; typical PC targets are little-endian with 64-bit pointers.

- Mark code that reads raw data files or byte-swaps, e.g. the collision volume constructors in `sphcoll.cpp` that byte-swap fields after loading.
- Mark code that stores pointers in integer fields or assumes `sizeof(void*) == 4`.

## 5. Legal hygiene

- Never commit Nintendo binaries, disc images or extracted assets. `orig/` and extracted files stay local.
- The port reads assets from the player's own disc through an extractor tool.

## 6. Two routes to a PC build

- **Decomp port (our main route).** The finished decompilation is compiled natively for the PC, with the Wii SDK
  replaced by a host layer (section 7). The result is readable, moddable source.
- **Static recompilation (an alternative route, not the one taken).** A tool translates the game's machine code (PowerPC, from the
  player's DOL) into C automatically and compiles it with the same host layer. Hookshot
  (https://git.notrexed.dev/Hookshot/Hookshot, a Switch 2 game recompiled to Windows/Linux) and woohoo-flight-school
  (Pilotwings Resort, 3DS) work this way. It does not need 100% decomp, but the code is not human-readable.
  The two routes can share one host layer, so recompiled functions could be swapped for decompiled ones one at a time.

## 7. Distribution and architecture (modelled on Hookshot)

- **No game data in the repository.** No DOL, no assets, no keys. The player supplies their own Excite Truck disc
  (REXE01) dump. A builder program verifies the dump (hash of the expected version), extracts what it needs, and
  builds or installs locally. It never modifies the player's files.
- **Host layer** (replaces the Wii SDK, keeps the game code unchanged):
  - Graphics: GX calls recorded and replayed on a modern API (Vulkan or OpenGL), TEV stages turned into shaders.
  - Audio: AX/DSP voices mixed on the CPU and played through SDL; the game's own MP3 (TMCC) and Bink audio decoders
    are part of the decompiled code and run natively.
  - Video: RAD Bink 1 decoder is in the decompiled source (binkcore) and runs natively.
  - Input: WPAD (Wii Remote tilt steering, buttons) mapped to controllers through SDL - tilt from a gamepad stick or
    gyro, plus keyboard. Tilt steering is the central control, so its mapping needs real playtesting.
  - Files: DVD reads served from the extracted disc folder; NAND saves stored in a per-user folder.
- **Releases.** The port publishes preview releases (see the Nice Crash releases page). The decompilation source is CC0 (see the README).
- **README shape** (follow Hookshot's): what it is, "no game files included", status table, install and play,
  supplying your dump, troubleshooting, controls/options, build from source, how it works, credits, licence.
