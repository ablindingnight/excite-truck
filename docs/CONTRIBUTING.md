# How to help

This project rebuilds the code of Excite Truck (Wii) so that it compiles to the game's exact `main.dol`.
It already does. The work now is to make the code read the way the developers would have written it.
Every kind of help is welcome: a fix, a better name, a clearer comment, or a bug report.

## Build it

Follow "Building" in the [README](../README.md). You need your own copy of the game. To try changed code, see
"Building with changes" in [porting.md](porting.md).

## Real match, or matching trick?

A match means the build gives the same bytes as the game. A miss is any difference. A match is not enough by
itself. We want the code the developers would have typed.

Ask one question: **would the developers have typed this, for a reason of their own?**

- **Trick:** it is only there to steer the compiler. Examples: setting a variable to itself, a statement that
  does nothing, a loop that walks raw bytes with casts where a struct would do, a copy of a variable used once
  only to move registers, a helper made up only to change register numbers. If you find one, try to replace it
  with the plain form.
- **Normal code:** it reads naturally and the developers could have written it. Examples: locals a programmer
  would want, small helpers that read well, `MIN` and `MAX`, unused functions (linkers strip those every day).

Hard to fix does not make a trick normal.

## The two-form rule

Sometimes the plain form does not match. We keep the odd form only if you built **at least two different plain
forms** and both missed. "I did not try" and "it looks right" do not count. Write what you tried and how far off
each one was (how many instructions differed). A spot with no such proof stays open.

One more case: if the plain form comes out shorter than the game's code, the game really does that extra work.
Keep the code as it is. That is not a trick.

## How a change is checked

You run `python configure.py` and `ninja`. The build checks the result against the game's `main.dol` for you and
ends with `main.dol: OK`. One byte off fails the change.

The maintainers do the rest before a change lands:

1. A **second reader**, someone other than the author, says if it reads the way the developers would write it.
2. A **full build and test** of the whole game, not just one file.
3. The **PC check**: the game's code is also built for PC, and a change must not break that build.

Small changes are best: one idea per change, with a line saying why.

## Names

- **Evidence first.** Give a real name only when the code shows what the thing is: how it is read, a string the
  developers wrote, or a call it feeds. Put the evidence in your change.
- **Placeholder names are fine.** `unk_80123456`, `lbl_...` and `field80` are honest. A wrong name is worse than
  a placeholder, because it misleads the next reader.
- **Some names are marked `// name unproven`.** They are good guesses we kept on purpose. Leave the marker.
- If you are not sure, say so in a comment and keep what is there.
- New real names get an extra look, and the maintainers have the last word.
- Keep the offset comment on a field whose layout is proven.

## Comments

Write for a reader of the game's code: what the code does and why. Notes about how a match was found do not
belong in the source.

## Where to ask

Open an issue on the repository. For small questions, use the contact in the [README](../README.md). Say which
file and line you mean, and what you tried.
