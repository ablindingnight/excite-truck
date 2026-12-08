# Unused and unexplained data

Every byte of the game's data matches retail. A few of those bytes belong to variables that nothing in the shipped
game uses: the code that did was removed before release. This page lists them, so nobody mistakes our names and
types for known facts. The project chose to keep them (2026-12-07), because the bytes are retail's.

| Address | Size | File | In our source | Sure of | Not known |
|---|---|---|---|---|---|
| `80329F90` | 10 (+6 padding) | prof.cpp | `u8 lbl_80329F90[]` | The bytes fit PC keyboard scan codes: A, B, F, Space, Left, Right, Up, Down, Enter, then 0xFF. The same table in bg.cpp changes the DOL | What it was for (perhaps PC debug controls), what 0xFF means, its name and type |
| `80356478` | 0x1324 | eve.cpp | `UnkEve lbl_80356478[MAX_TRACKS]` | The code caps the make-your-own list before it at 35 entries | That it is an array of 35 at all; the 0x8C entry is inferred from the space |
| `8034F1B0` | 0x200 | race.cpp | `u8 lbl_8034F1B0[0x200]` | At the start of replay.cpp it changes the DOL | Its type, name and use |
| `804B3CC0` | 0x200 | partman.cpp | `u8 lbl_804B3CC0[0x200]` | In sunflare.cpp it changes the DOL | Its type, name and use |

The same commit (d315e04ef4) settled two others on firmer evidence: world.cpp's copy of the empty `CollShapeBase`
table (12 bytes at `80339DFC`), and phystask.cpp's `text[5]` (four characters plus the terminator its `%s` callers need).

## Why unused data is still there

MWCC's linker normally drops what nothing refers to. But when a file reaches its data from the start of the section
(relocations against `...data.0` or `...bss.0`), the linker keeps that whole section, unused variables included. This
is also a test: such a variable can only live in a file that addresses its section that way.

## For the port

Nothing reads these, so the port can leave them out.

## If you find out more

Other builds, demos or the studio's other games may show their use. Update the row and say what the evidence is.
