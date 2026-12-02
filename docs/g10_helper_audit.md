# G10 helper audit prep (2026-12-02)

This is documentation-only preparation for the final G10 lane, pinned to source snapshot `669a61484a6d1278bd314528254c1ef378fd1da2` (source SHA-256 `0ebbcdbb98c7d78e577a8ed757908df21645ac5df61eb46b67c8c2547c059884`). No helper is renamed, retyped, retagged or otherwise edited. The draft six-column AIDS_VERDICTS rows are in `handoff/codex_tasks_2026-12-02/G10_HELPER_AUDIT_DRAFT.tsv`; all are **OPEN, name unproven**. They do not supersede prior evidence that a body performs a real operation and do not add counted matching tricks. The final lane owns review/adoption after strict exactness.

| Helper | Definition | Direct textual calls in fn_801BA088 | Draft status |
|---|---|---|---|
| `Add2` | src/game/unk_801BD620.cpp:64 | 13 | OPEN: name unproven |
| `Sub2` | src/game/unk_801BD620.cpp:65 | 5 | OPEN: name unproven |
| `Mul` | include/game/mathutil.h:29 | 11 | OPEN: name unproven |
| `AddLV` | src/game/unk_801BD620.cpp:72 | 4 | OPEN: name unproven |
| `MulLV` | src/game/unk_801BD620.cpp:73 | 6 | OPEN: name unproven |
| `SubMul` | src/game/unk_801BD620.cpp:33 | 3 | OPEN: name unproven |
| `SubMulTo` | src/game/unk_801BD620.cpp:67 | 5 | OPEN: name unproven |
| `QMulAdd` | src/game/unk_801BD620.cpp:62 | 0 | OPEN: name unproven |
| `QMulAddTo` | src/game/unk_801BD620.cpp:71 | 3 | OPEN: name unproven |
| `Sum3` | src/game/unk_801BD620.cpp:63 | 1 | OPEN: name unproven |
| `Sum3To` | src/game/unk_801BD620.cpp:66 | 1 | OPEN: name unproven |
| `Mul2To` | src/game/unk_801BD620.cpp:68 | 10 | OPEN: name unproven |
| `Add2To` | src/game/unk_801BD620.cpp:69 | 14 | OPEN: name unproven |
| `Sub2To` | src/game/unk_801BD620.cpp:70 | 7 | OPEN: name unproven |
| `MulR` | src/game/unk_801BD620.cpp:74 | 1 | OPEN: name unproven |
| `SqV` | src/game/unk_801BD620.cpp:75 | 1 | OPEN: name unproven |
| `AbsF` | src/game/unk_801BD620.cpp:59 | 6 | OPEN: name unproven |
| `SqrtF` | src/game/unk_801BD620.cpp:60 | 4 | OPEN: name unproven |
| `SetRow` | src/game/unk_801BD620.cpp:61 | 13 | OPEN: name unproven |

Counts are source-text occurrences in the function body, not preprocessed call counts. For example CROSS_END can add SubMul calls. The vector macro family has one separate OPEN draft row covering `SCALE_ROW`, `SCALE_ROW2`, `F`, `CROSS_BEGIN`, `CROSS_END`, `DOT_BEGIN`, `MXV_END`, `VADD`, `VLOAD`, `VLOAD4`, `VSCALE`, `VSTORE`, `VSUB`, `VSET`, `ROTATE`, `MXV_BEGIN`. Their original class/operator spelling is unknown; the macros expand existing vector operations.

Review notes from the existing playbook:

- Add2To and Sub2To lack explicit name-unproven comments in source. This audit records that fact and leaves source changes to its owner.
- SqrtF here calls fn_8002B0B0. game/sqrtf.h's SqrtF uses `(f32)sqrt(v)`; these bodies differ. The current source comment already records the port trap. A rename must be independently verified by the matching lane.
- SqV is by value; shared Sq takes a reference. Renaming or consolidation is not a docs-only operation.
- To helpers write actual results through references; LV helpers return actual named scalar results. Existing body/shape evidence remains in the ledger/playbook; original API names remain OPEN.
- The existing unused len2 form is separate debt at **unk_801BD620.cpp:1380** (tag at 1378) in fn_801BA088. It is one of the four OPEN tags counted by recount.py. A line reference can move with another lane's source commit; the function and len2 identifier are the durable anchors.

No source comment change, helper-body change, compiler experiment or source adoption was performed for this preparation.
