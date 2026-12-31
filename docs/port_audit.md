# Port audit (64-bit PC readiness) - generated 2026-11-13, counts refreshed 2026-12-15

Counts of source patterns that assume the Wii's 32-bit, big-endian layout. They compile identically for matching
but must become real types/symbols before a 64-bit port (see docs/porting.md sections 1, 2 and 4). Counts are
pattern matches, so treat them as a guide. The 2026-11-13 counts were far higher (4,850 raw-offset uses in 20 files);
the macro uses fell a lot (not checked how each was replaced). The 12-15 counts come from a simple regex over `src/game` with `//` comments
removed, so they are not exactly comparable with the old ones.

## Rechecked 2026-12-31 (at b11dc044c8)

The same kind of count. The sections after this one are the 2026-12-15 counts, kept as a record.

- Raw-offset field macros: 1 use, `F32(m, 0xC)` in `AttachedSphereShape::UpdatePosition` (`src/game/sphcoll.cpp`), which
  also reads a vector at `m + 0x30`.
- `reinterpret_cast<int>` and fixed-label pointer casts: none. Pointers are still narrowed to `int`, though:
  `src/game/widgets.cpp` passes a window result as `(int)reinterpret_cast<PtrInt>(context)` in 9 places.
- Hand byte offsets are not all gone, and a simple pattern does not find all of them (for example the Bink header
  arrays at `name + sizeof(hdr)` in `src/game/binkcore.c`). A low macro count does not mean the layout assumptions are
  gone.

## Raw-offset field macros (F32/S32/U32/S16/U16/U8/S8/PTR(p, 0xNN)): 17 uses in 4 files

- `src/game/playcar.cpp`: 8
- `src/game/popwarn.cpp`: 6
- `src/game/carbody.cpp`: 2
- `src/game/sphcoll.cpp`: 1

## Byte-offset pointer arithmetic ((u8*)p + 0xNN): 91 uses in 10 files

- `src/game/binkax.c`: 37
- `src/game/binkcore.c`: 34
- `src/game/binkdec.c`: 8
- `src/game/uiapi.cpp`: 4
- `src/game/deity.cpp`: 2
- `src/game/garage.cpp`: 2
- `src/game/carbody.cpp`, `drsurf.cpp`, `springcar.cpp`, `trackmod.cpp`: 1 each

## reinterpret_cast to int: 9 uses in 1 file

- `src/game/widgets.cpp`: 9

## Pointer casts of fixed labels ((T*)lbl_..): none found by this pattern

The 2026-11-13 count was 210 uses in 47 files; this simple pattern finds none now (not checked further).

## Priorities

1. **Bink (binkcore, binkax, binkdec)**: byte-offset arithmetic and `u32` pointer fields in the decoder state
   need real structs with pointer-sized fields.
2. **widgets / evpath**: pointers carried in `int`/`s32` (window context, bar handles) are known 64-bit bugs.
3. Byte-swapping loaders (sphcoll Swap32, path, drtex Fix): keep them, but mark them as big-endian data readers.
4. The earlier priority (carbody, aicar, sphcoll, playcar structs) is largely done.
