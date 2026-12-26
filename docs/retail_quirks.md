# Quirks in the original game

Excite Truck shipped with a few small slips and leftovers in its own code. This project rebuilds the game byte for
byte, so the source keeps every one of them, and the PC port keeps them too unless it says otherwise. This page lists
the ones a player or a modder may care about, in plain words.

Each item was checked against the instructions of the retail game (Wii, US). "Not tested in the game" means the code
was read but nobody has yet watched it happen on screen.

## What a player can notice

**Braking is a little stronger in a straight line.**
While you brake with at least three wheels on the ground, the game adds a small extra braking force to your truck.
The force fades as you steer and is gone at full lock. It is small: at most 1500 newtons. The computer drivers
don't get it.

**A loose wheel can lose its shadow.**
When a crash knocks a wheel off, the wheel rolls away on its own for up to 40 seconds. The game decides whether to
draw that wheel's shadow by measuring from the camera to the wheel's old place on its truck, not to the loose wheel.
That place is the spot where the wheel came off and, once the truck is repaired, the truck itself. So a loose wheel
lying next to you has no shadow once that place is more than about 250 metres from the camera. Not tested in the
game.

**Three messages are in the game but never appear.**
"Don't leave the road!", "Hit object!" and a blinking "Please try again" are all still in the code. A switch that
turns them on is never set, so nobody sees them. The first two could not appear even with the switch on: the
function that would print them is empty in the shipped game.

**A hidden "airlift" control does nothing.**
The game has a control named "airlift" that would lift your truck back onto the track. It has no button by default,
and its switch is never set, so it never runs.

**Computer drivers never tuck in behind another truck.**
The game has code for a computer driver to follow the truck ahead and pick a side to go round it. The setting that
allows it is 0, so that code never runs. The computer drivers only avoid and pass.

**Three stunt sounds are silent.**
A looping drift sound, a looping "count-up" sound and the chime that ends the count-up are all in the stunt code,
and none can play: the drift sound is never created, and the switch that would start the count-up is never turned.

**Trucks never catch fire.**
The game has an engine fire and a ground fire for a wrecked truck, and damage rules that would start them. Those
rules sit behind a setting that no kind of event turns on, so no truck's engine ever catches fire. The ground fire
and the ring fires are never even created. The backfire and boost flame effects are separate and still run.

**The tutorial has only one kind of challenge.**
Every tutorial challenge is a list of stunts to do within a time limit. The code also has a "reach this score"
challenge and coins to collect. Neither is used: the disc's 18 challenges are all stunt lists.

**No pop-ups while your score counts up.**
After an event, the score screen could pop up a box for each car unlock and rank-up as the count passes it, and at
the end a box that says how to unlock the next difficulty. The switches for these are never set. Unlocked cars and
the new difficulty are still shown on later screens.

## For modders

### Five switches that nothing sets

These are one-byte values in `src/game/playcar.cpp`. Nothing in the game ever sets them to anything but 0, so the
shipped game always behaves as "0". They look like switches for the developers' own build. A mod can set them.

| Switch | At 0 (the shipped game) | At 1, as the code reads |
| :--- | :--- | :--- |
| `gShowDriverWarnings` | No driver warnings. | Would print "Don't leave the road!" when a wheel leaves the road and "Hit object!" on a hit, but the print function is empty in the shipped game. So only "Please try again" shows, blinking, until the driver is reset. The game clears the switch each time a driver is set up, so set it after that. |
| `gHideHybridRider` | The driver figure is drawn. | The driver figure is hidden. |
| `gForcePlayerDriver` | The game picks the player or the computer driver for your truck (the computer drives it at some moments, such as right after the truck is placed). | The player always drives. |
| `gDisableLowSpeedSteeringAssist` | Below 10 mph at nearly full throttle, with three wheels down, your truck gets a helping push. | No push. |
| `gAirliftEnabled` | The "airlift" control does nothing. | Pressing it respawns your truck. |

What each one does at 1 is read from the code; none was tried in the game.

### The braking push has a point that does nothing

The extra braking force above is built as "forward plus 0 times up" and applied at a point 2 metres behind the
truck's centre, on the same line as the force. A force along the line through the centre cannot turn the truck, so
the point makes no difference. It may once have been a push that tipped the nose down, with the "up" part later
tuned to 0. That is a guess.

The amount is 3000 times a scale times the brake times (1 - steering squared). The scale is 0.5 in every event type
on the disc. Steering never passes 1 for a player, so the force never turns forward. That holds only because of the
next item: the one steering path that can pass 1 is never taken. A port or mod that opens that path should clamp
the steering, or braking at full lock would push the truck forward.

### Every controller is treated as a Wii Remote

When the game sets up a controller it tests whether it is a Wii Remote, and then stores "yes" anyway. So analog
steering always takes the Wii Remote path: a dead zone and an early full lock, nothing else. The steering curve
option `nonlinear_steering` and a 1.5 times gain for one kind of pad are still in the code but are never reached.
Every controller also gets the Wii Remote's mid-air control: full-strength pitch and roll, where other controllers
were meant to get a quarter. On a Wii this changes nothing. A port with other controllers gets the same steering
path and the same strong air control.

### A loose wheel's shadow, in detail

`WheelMod::DrawGroundShadow` picks the shadow model and the cut-off distance from the wheel's last place *on its
truck*. While the truck is still missing the wheel, that is the spot where the wheel came off. Once the truck is
repaired, it is the truck's new wheel. The shadow itself is drawn under the loose wheel. All seven wheel types
change shadow model at 10 metres and stop at 250 (both scaled by the view's zoom).

### Picture boxes measure their bottom edge from the wrong side

For two kinds of menu picture, the box used for pointer hits has its bottom edge at "x plus height", not "y plus
height". Nothing in the shipped game moves a pointer over them, so a player cannot see it. A mod that adds pointer
input would.

### A cube-shaped chunk does not fit on the Wii

Things a truck knocks over (signs, shrubs, trees) become "chunks" with a collision shape of type sphere, tube,
hinged or cube. On the Wii the room kept for that shape is exactly one sphere. A cube's shape is larger (196 bytes
against 84), so a chunk of type `cube` would write past its own memory. Nothing on the disc uses `cube`: the game
data has four `hinged` chunk types and one `sphere`. A Wii mod should not add one. The PC port keeps room for the
cube.

### Water pools and shallows are in the code, not on the disc

The game can build deep pools from a file named `water3d.val`, shallows from `water2d.val`, and a flat water
surface from `flatwtr.mod`. None of the three is on the disc, so none of it is ever made. Of the water effects only
the wheel splashes run. The code that reads the files is still there, so a mod could supply them. Not tried.

### The layout editor's Save does nothing

Overlay layouts (where on-screen text and pictures sit) can be saved back to a file by a developer tool that is
still in the game. In the shipped game the save writes nothing, because the game has nowhere to create the file.
In a build that can write files it would go one step further and stop: writing a layout's text reaches a deliberate
stop whose debug message reads "LocaleUnXlator - really shouldn't use this in non-DEBUG mode". A port or mod that
gives the game a writable folder should know this.

### The computer drivers think on every second physics step

The computer drivers and the list of who is near whom are updated only on odd physics steps. This is a setting, not
a slip: the code also holds a staggered mode (half the trucks on each step) and an every-step mode, and the shipped
game uses neither.

### One number turns AI following on

The budgets for a computer driver's three checks of nearby trucks sit in one small table: avoid 4, follow 0,
pass 8 (retail address 0x802F9578). The follow code is complete. Changing the 0 would let it run. Not tried.

### Two kinds of menu image never draw

Menu images can be of four kinds by file ending: `img`, `art`, `stp` and `cvs`. The `stp` and `cvs` kinds load,
but their drawing function was given a different shape from the one the menus call, so they show nothing. No menu
on the disc uses them. A mod layout should use `img` or `art`.

### Fire effects that are never made

Of the eight fire managers in `src/game/fire.cpp`, `InitializeFireSystems` makes four: engine, backfire, torch and
boost. `gRingFireMan`, `gRingSlots`, `gBigRingMan` and `gGroundFire` are only ever cleared, so their classes never
run.

`SpawnBigRing` would call through the empty `gBigRingMan` with no check, and crash. It is safe in the shipped game
because the obstacle flag that leads to it (2) is never set. A mod that sets that flag must make the manager first.

### The engine fire and its damage rules are switched off

The engine fire lights only in damage state 11, and the ground fire in state 12. Both states are set in one place,
inside a block that runs only when the race type has the bit 0x4000. The race type is always 0 or one of the game's
four event types, and none has that bit. So the block never runs, and the other eight tests of that bit always go
the other way. What those damage rules would feel like has not been worked out.

### The tutorial's unused challenge kind and coins

`CreateTutorialChallenges` makes a `StuntChallenge` for a challenge of type `stunt` and a `FreestyleChallenge` for
type `freestyle`, which passes when the score reaches its `score_threshold`. The disc has 18 challenges, all of
type `stunt`. A freestyle challenge could not pass anyway: it waits for an event code (5) that nothing sends, so it
could only run out of time. The tutorial's coin tokens are never made either, so the coin model `growcoin.mod` is
never drawn. It only sizes the unused coins, and its load is what lets the finish line's light wall draw.

### Score-screen switches that are never set

The score screen after an event has three switches that the shipped game only ever clears: one in `ScoreTally` for
the car-unlock and rank-up boxes during the count, one in `ScoreAccumulator` for a box at the end that says how to
unlock the next difficulty, and `gAchievementDemo`, which would make the achievement view count 50 past the saved
total. That box still appears after a cup, through another path.

## Also known

These were found earlier:

- **Tail lights:** the light cards are sized with their width where their height was meant, so off-axis they come
  out a little too tall or too short.
- **Ground arrows:** the challenge arrows painted on the ground are laid square (both sides use one number).
- **SD-card music, one loud tone:** a very strong steady tone in an MP3 can come out nearly silent, with its
  overtone heard in its place. Real songs are not affected in practice.
- **SD-card music, song titles:** a title, artist or album stored after a large tag (a cover picture) in an older
  MP3 tag format is skipped.

## Where to look

| Quirk | File | Retail address |
| :--- | :--- | :--- |
| Five switches | `src/game/playcar.cpp` | the only store is at 0x8018FDF8 (a 0) |
| "Please try again" | `src/game/racing.cpp`, `RacingOverlay::DrawTryAgain` | 0x80016248 |
| Braking push | `src/game/playcar.cpp`, `PlayerDriver::ReadControls` | 0x80191F3C to 0x80192048 |
| Wii Remote flag | `src/game/physdriver.cpp`, `PhysDriver::Init` | 0x8017FEC4 |
| Loose wheel shadow | `src/game/wheelmod.cpp`, `WheelMod::DrawGroundShadow` | 0x801F14D0 |
| Picture boxes | `src/game/widgets.cpp`, `gTextImage::Rect`, `ArtImage::Rect` | 0x802226AC, 0x80222888 |
| Cube chunk | `src/game/mutphob.cpp`, `MutPhob::InitializeShape` | 0x801D44EC to 0x801D4538 |
| Layout save | `src/game/ovlayout.cpp`, `Layout::Save`; `src/game/file.cpp`, `CreateFileFromName`; `src/game/locale.cpp`, `LocaleUnXlator` | 0x802E353C, 0x80145748, 0x80131294 |
| Water files | `src/game/waterpool.cpp`, `Load3DWaterPools`, `LoadShallowWater` | names only in main.dol |
| AI following | `src/game/aicar.cpp`, `ScanAiNearbyCars`, `kNearBudget` | 0x802F9578, 0x80196FCC |
| AI every second step | `src/game/aidriver.cpp`, `EvaluateBuildQueryCase` | 0x80134A44 |
| Drift sound | `src/game/stunts.cpp`, `DriftTracker` | 0x801581DC |
| Count-up sounds | `src/game/stunts.cpp`, `CountSound` | 0x8015847C, 0x8015E4A4, 0x8015E754 |
| `stp` and `cvs` images | `src/game/uiapi.cpp`, `StpImage`, `CvsImage` | vtables 0x8033D528, 0x8033D504 |
| Fire managers | `src/game/fire.cpp`, `InitializeFireSystems` | the only stores are zeros, 0x80298000 to 0x80298054 |
| `SpawnBigRing` | `src/game/fire.cpp`; its callers are in `src/game/trackobj.cpp` | 0x802981EC; 0x801FB84C, 0x801FBCBC |
| Engine fire | `src/game/fire.cpp`, `UpdateFireCarEffects`; `src/game/cardmg.cpp` | 0x8018F194, 0x8018EFB0 |
| Tutorial challenges | `src/game/tutorial.cpp`, `CreateTutorialChallenges`, `FreestyleChallenge` | event codes are sent at 0x8018E368, 0x80185290, 0x80184B50, 0x80155AB4, 0x8014AAB4 |
| Score-screen switches | `src/game/evpath.cpp`, `ScoreTally`, `ScoreAccumulator`; `src/game/achview.cpp` | 0x802820F8, 0x80281370, 0x80284134 |
