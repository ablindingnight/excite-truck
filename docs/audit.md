# The trick audit list

[audit.tsv](audit.tsv) lists every site the clean-up audit has counted: 2,437 places in the game source where a reader
once took the code for a *trick* (something written only to make the compiler produce the right bytes; see the
README), and what became of each. It gives file, line and commit only. It quotes no code and no game data.

| Status | Sites | Meaning |
|---|---|---|
| fixed | 1,539 | The trick is gone; `fixed by` names the commit (or commits) that removed it. |
| open | 0 | Still suspected; nobody has proved it either way. None is left. |
| cleared | 898 | Read again and found not to be a trick; `cleared because` says why. |

The README's counts come from the same list, so the two always agree.

## Columns

- **file, line, read at**: where the site was when it was read. `read at` is the commit the reading looked at, and
  `line` is the line number in that commit's copy of `file`. The first audits read commits from 7 and 8 December 2026;
  later readings each name their own commit. A few files have been renamed or merged since. For those, `file` keeps the
  name it had in that commit.
- **kind**: the audit's tag for what looked wrong, such as `helper-unproven` (a helper nobody proved the developers
  had), `one-use-local`, `folded-literal`, `pragma` or `bare-block`. Sites with two findings on the same line have
  both tags joined by `+`.
- **status**: fixed, open or cleared.
- **fixed by**: for a fixed site, the commit that removed the trick. Two or three commits are given when the fix came in
  steps.
- **line now**: for an open or cleared site, its line in the current source. A fixed site shows `-`, because the line
  that was counted is gone or reworded. So do 201 cleared sites whose counted line was later reworded or moved: the
  site was cleared, but the exact line it was read at no longer stands as it was.
- **cleared because**: for a cleared site, one of three reasons, below (the third has a marked sub-case).

## Why a site was cleared

Every cleared site has a written decision. The list does not publish those notes, which name our working files and
tools. Instead each site gets one public reason, chosen by this rule from its decision note:

1. **a real function** (105): the site is a helper, wrapper or forwarding function, and the decision says the shipped
   game has that function, or that every plain form without it was built and fails to match.
2. **ordinary code** (17): the decision calls the code itself ordinary or natural, for example a plain loop bound, a
   named local or a shared constant that an ordinary programmer would write.
3. **the shipped game does it** (776): everything else. The shipped code itself does the odd thing (stores a value
   nothing reads, tests the same value twice, keeps an unused function for its constants), so the source has to
   say it too. Four of these are marked **(nothing plainer to build)**: every plainer form was built and none gives
   the same code. One is the car physics solver (`cardyn.cpp`, listed under its old name `unk_801BD620.cpp`; line
   241 now), whose hand-expanded statements for each lane look like a matching aid; helper and macro versions were
   built and measured, and only the flat statements give the shipped code.

The rule is applied in that order. It is mechanical, so a few sites could fit a second reason as well.

## How the list is made

The list is the output of the project's audit counter, run on the commit that added this file. The counter merges the
audits and every later reading. It follows each counted line from the commit that was read to the current source and
records the commit that removed it. For 14 fixed sites the decision note named no commit; their `fixed by` is the
first later commit that changed the counted line, checked against its commit message.
