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

**Three messages stay hidden.**
The game clears a warning switch when it sets up a driver and never turns it on. Even with the switch on,
the off-road and impact warnings go to an empty print function. The blinking retry prompt has its own
drawing code and can still appear if a mod turns the switch on and triggers a warning.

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

**Computer trucks can shed engine heat and fall more slowly.**
The system that keeps computer trucks near their targets gives them two advantages. The settings in
`orbit.val` turn both on unless a truck is at least 2400 units ahead of its target. This system is off
in Crush and in turtle mode (when the player cannot finish in time). The driver skips the heat clearing
when turbo is forbidden.

With the first advantage, the driver clears engine heat on each control update. With the second, the truck
avoids an increase in the extra downward force after 0.3 seconds fully airborne without an active jump
boost. Pitch and lift still affect the flight. Not tested in the game.

**Crush events skip their win message.**
The win-message timer in a Crush event is built with a length of 0 seconds (the knock-out message timers get 1.5 to
2.0 seconds). When the last rival is crushed, the timer is never active, so the event ends on the very next update
and the win banner never appears. Not tested in the game.

**Backing out of the Controller menu can leave the Wii Remote buzzing.**
Turning rumble on in the Controller menu gives a half-second test buzz. Leaving the menu with the confirm row stops
every remote's motor; backing out with B does not. So if you press B within that half second, the remote keeps
buzzing for up to 5 seconds, until the motor's own time limit stops it. Not tested in the game.

**Rain splashes on the Wolf truck change with the camera.**
On a rainy track, rain splashes off the bodies of the Wolf and its E version, the only trucks made to take them. The
game works out the rain's direction as seen from the camera but compares it with the truck's body as it sits in the
world. So how many splashes land, and where they fly, change with the way the camera faces, most when it looks
sideways or back. Not tested in the game.

**Five trucks are missing one piece of their shadow.**
A truck's shadow model is drawn in numbered pieces. The test for piece number 32 always says "no" on the Wii, and the
shadow models of the Blaster, Raven, Razor, Serpent and Summit, and of their E versions, each have one piece with
that number. So that piece is never drawn, on the truck select screen or in a race. Which piece it is was not looked
at. Not tested in the game.

**One crash sound loses its tail.**
All 16 collision sound slots are created with `crash1.sfx` and keep its 1.18-second stop limit when reused for other
crash sounds. `crash3.sfx` lasts about 1.33 seconds at normal pitch, so roughly its last 0.15 seconds are cut off.
Not tested in the game.

**A new best race time shows no record pop-up.**
Setting a new best race time still saves the time and shows it on the records screen, but the code drops the return
value instead of queuing a pop-up the way the other record paths do. Not tested in the game.

**Backing out of the SD-card song menu keeps the song you moved onto.**
Moving the cursor in the SD-card song menu applies each highlighted song right away. Although the previous song index
is saved when the menu opens, nothing reads it back when you press Back, so there is no cancel. Not tested in the
game.

**Trucks still racing when a race ends may not be ranked.**
When a race ends, every truck that has not finished is marked, the computer trucks too. The game then sorts the
results, but its rule for comparing two such trucks says "the other one first" both ways round. So the order those
trucks are given is whatever the sort happens to leave. Whether the game fixes their places some other way first was
not checked. Not tested in the game.

**Moving track objects hit as if they were 60 times faster.**
Some track objects move along a set path. The game works out their speed correctly and then multiplies it by 59.94
once more before it hands it to the physics. The object itself still moves at the right pace, but a truck that
touches it meets something that seems to move about 60 times faster than it does, and its turning speed is off too.
That could show as a harder shove or a louder hit. Not tested in the game.

**Some camera views lose the shake of a track change.**
When the track changes during a race, the game can shake the camera. In some camera views, the replay's Down and Up
views among them, the camera code clears the shake just before it would be shown, so those views do not shake. Which
other views are affected was not checked. Not tested in the game.

**"Pulse" menu text stays steady.**
Menu text effect 4 (`pulse`, used five times in `styles.val`) draws plain steady colour instead of pulsing; only
effect 1 (`menu_button`) runs the pulse glow calculation. Not tested in the game.

**A two-player roll call closes when a remote drops out.**
On the two-player roll call screen, the game is meant to send a player whose remote drops out back to the join
prompt. But the same code ends the screen on any frame where the first or second remote is missing, so the screen
closes at once instead. Not tested in the game.

**Particles can trail behind moving objects.**
The point that gives off particles follows the object. To work out how much speed the particles inherit,
the game multiplies the distance moved in one step by the time per frame where it should divide. At about
60 frames a second this gives roughly 1/3,600 of the expected contribution. Particles can also have their
own speed. Which objects use this effect and how it looks in play have not been checked.

**Damaged SD-card music can stop or skip.**
On a decoding error the player stops decoding the track if it has no frame length yet in this batch or
if the error count has passed 30. Otherwise it skips ahead by the last good frame length and advances
the sound buffer by one block. A scrap of old audio could play again.

The normal music folder scan can also list a folder ending in `.mp3` as a song. This happens when the
scan has no levels left to descend. A scan with levels left treats it as a folder. Neither effect has
been tested in play.

**Every other truck has the same icon on the track map.**
The game stores each truck's driver colour as its map icon and then never uses it: the map draws one icon for the
truck you are watching and another for every other truck. Whether the map art has an icon for each colour was not
checked. Not tested in the game.

**Saving can freeze the game if the Wii runs out of file entries.**
The very first time the game creates its save, if the Wii's system memory has no free file entries left, the game
shows an error box. But each frame of that box runs the save again, which opens another box on top, one deeper each
frame, until the game hangs or crashes. It is very rare: the game checks for room before it saves, so the entries
would have to run out in between. Not tested in the game.

**Effects never get the texture sharpness they ask for.**
Rain, snow, sparks, skid marks, trails and fire each ask the game to draw their pictures a little sharper or softer
than usual. The function that should do that ignores the request, so they are all drawn at the normal setting. How
much this shows was not judged. Not tested in the game.

**Bits of broken wood fall through the ground.**
When a tree or a sign breaks, its wooden bits fly off and fall. Unlike the other kinds of debris, they never test for
the ground, so they keep falling through it until they vanish after 5 seconds. Not tested in the game.

## For modders

### Five switches that nothing sets

These are one-byte values in `src/game/playcar.cpp`. Nothing in the game ever sets them to anything but 0, so the
shipped game always behaves as "0". They look like switches for the developers' own build. A mod can set them.

| Switch | At 0 (the shipped game) | At 1, as the code reads |
| :--- | :--- | :--- |
| `gShowDriverWarnings` | No driver warnings. | Turn it on after driver setup, which clears it. Off-road and impact warnings go to an empty print function. A warning can still make the retry prompt blink during racing until the driver resets. |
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
stop whose debug message says the locale code should run only in a debug build. A port or mod that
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

### Rivals, trailers, cloth, drones, pickups, mist and jump cameras are still in the code

Several whole or partial systems sit unused behind switches that are never set or files that are not on the disc:

- **Rivals (`carrival`, `carreg`):** `gRivalsEnabled` and `gRivalRatingThreshold` are never set, and the car registry
  (`gCarRegTable`) is never filled. Turning `gRivalsEnabled` on without filling the registry reaches an empty entry.
- **Trailers (`raceload`, `trailer`):** trailers are made only for a race type with bit `0x1000` or `0x400`, and none
  of the four event types has either; no vehicle on the disc sets `is_trailer`. With more than 4 cars, the `0x400`
  path (one trailer per car) would write past the 8 car slots.
- **Cloth flags and banners (`fabric`):** a cloth is made only from the old `track.grf` scene file or from a track
  object with a `fabric` key, and neither is on the disc. Every cloth also needs an `anchor` key, and a missing one
  stops the game.
- **Drones, track modifiers and old strip batches (`drone`, `trackmod`, `mlist`):** these run only when `track.grf`
  is loaded. `mlist` would draw no strips anyway, because `AllocMListDL` always returns 0, and `ScrollingTMH::Add`
  does not check its 16-entry list.
- **Pickups (`pickup`):** made only for an event with a `coin_file` key. Only type 1 pickups score (in `betarace`),
  and all pickups of one type spin in step, because their spin frame comes from the address of the type's record.
- **Mist (`precip`):** made only for a track effect whose name starts with `mist`; its list has room for 4 and is not
  checked.
- **Jump cameras (`jumpcam`):** need a `jump_file` key. Their call to quieten the music is overwritten on every step
  by `UpdateMusicState`.
- **Swell maps (`groundvis`):** need a `swlmap.tex`.
- **Exhaust and camera effects (`smoke`, `cammgr`):** the dark exhaust's `burst` is never raised above 0,
  `gCrashCameraActive` is only ever set to 0, `gCamMountFrom` and `gCamMountTo` are only ever 0, and
  `gShakeCamPosition` is never set.

### Four screens that cannot be reached are still linked in

- **Single race track chooser (`multievt`):** opened only from the main menu's debug track item, which
  `SetUpMainMenu` hides every time, and the menu steps its cursor off hidden items. Inside it, `gUseSoloRace` is
  always 0, and its layout `track1.lyt` has no `#trackmap` or `#course_name` widget for the map pictures it loads.
- **Unlock list (`unlkmenu`):** called only under `case 9` of `RunOptionsScreen`, and no options item returns 9. If
  it were opened, `RepGetRating` always returns 0.
- **Car tuning menu (`tunemenu`):** called only when the garage car dialog returns 3, which it never does. Backing
  out of the tuning dialog keeps the slider changes; that may be meant.
- **In-race garage tweak page (`garagetweak`):** its edit mode is changed only by row 4 of the pause menu's volume
  screen, whose cursor only ever reaches rows 0 to 2. Its restore-defaults command does not copy the left wheels'
  values to the right wheels, as its other steps do.

### Dead option switches and unused `gGameFlags` bits

Only bit 0 of `gGameFlags` is ever toggled (`FlagGuard`), so all 15 option bits stay 0 (including the ball's debug
inputs and AI/sound/sparks test paths). Other switches that stay 0 in retail include `gUseFixedNearFar` (`camproj` /
`graf` `list1`), `gCarUITrackScene` (`minworld`), `gRaceAbortRequested`, `gShowScore` / `gRecords`,
`gRoadOpacityImage` and `gSkipLeftoverMaskedDraw`.

### Model drawing pass 0, deform queues and the shift by 32 on a PC

- `DrawAllTexPriorities` starts at pass 0, which draws and clears every texture node list at once, leaving passes 1
  to 8 and `mrDrawFinalPriority` empty (so band-9 textures draw before shadow volumes and fabric).
- `drsurf`'s three filled deform queues (formats `0x18`, `0x1A` and `0x1B`) get no work from the disc's models (by a
  scan of them), and nothing ever adds to the two-bone queue. A mod model in format `0x18` or `0x1A` would be the
  first to use the queued path, which copies the positions as they are, without the morph or the camera-facing
  offset.
- On the Wii, `1 << 32` gives 0, which hides the bit-32 pieces. On a PC processor the same shift usually gives 1,
  which would draw those pieces whenever the mask's lowest bit is set. Whether the PC port guards this was not
  checked.

### Input, rumble and material dead ends

- `SetControllerRumbleA`, `SetControllerRumbleB` and `SetControllerForceFeedbackEnabled` are empty; only rumble set C
  reaches the Wii Remote's motor. `GetControllerInputKind` always returns 3. With `free_shift` on, every player's
  direct gear buttons would read controller 0; it is off by default and absent from `default.opt`.
- `ConfirmGarageCar`'s locked-car override requires `buttons[5]` and `buttons[6]` held together, but `rjoy` never
  writes `buttons[6]`.
- Per-material texture kinds (2, 5, 6) write `d->flags` in `texture.cpp`, which `drtex` never reads, and
  `CanShareCachedTextureKind` always returns 1.
- `water.cpp` computes `deepWaterSubColor` (`deep_water_sub_color`) and passes it to `BeginWaterMaterial`, which
  ignores its 6th argument and uses a fixed colour.
- Tree shadows in `xlobj` are filed only in the size 4 grid cells and never moved up to size 8 (the test `t != 1 ||
  size <= 4` is always false for them), so the larger cells get no tree shadows. Whether that was meant is not known.

### Modding pitfalls and latent crashes

- **Missing movies.** `OpenBinkMovie` returns a record even when opening the movie fails. The caller
  skips the fallback movie and can retry the unreadable movie on each update. `IsBinkPlaybackFinished`
  always returns 0, so a widget waiting for that signal cannot close itself that way.
- **ADPCM audio.** `GetSpuSample` writes `0xCFFE` into the header immediately before testing for that
  value. A bad file can pass this check. What it sounds like depends on the data.
- **Options and files.** `ParseOptionsFile` copies a value into 16 bytes with `strcpy`. A value of
  16 bytes or more overflows the buffer once the terminator is included. The supplied values fit.
  `FileCreate` returns -1 in the shipped game. `ValidateFileEntry` accepts index 16 in a 16-entry table.
  In the buffered read loop, `FileCD::Read` retries only after a negative result and a nonzero drive
  status. A zero result leaves the loop without a retry.
- **Ground vertices and font shutdown.** At the limit of `0x3000` ground vertices, adding another returns
  the last index. For each font still tracked at shutdown, `FreeFontTracker` destroys the texture entry
  before releasing the font. The texture header is inside the font resource, so freeing it separately
  risks an invalid free. Whether the shipped game reaches this shutdown was not checked.
- **Backwards paths.** A reverse start takes the length before selecting the new path, so it can start
  at the previous path's length. A looping path going backwards does not wrap at zero. The shipped
  callers start forwards.
- **Metric stunt targets.** `GetDefaultStat` divides the jump and drift defaults (350 and 250) by the
  display scale. With the same defaults, a scale of 1 for metres gives distance targets about 3.28 times
  those at the shipped scale of 3.279 for feet.
- **Lap titles and race overlays.** For ordinary lap numbers, `LapTitleOverlay` shows titles only on
  laps 2 and 3. A four-lap race would have no title on its final lap. The separate lap panel needs
  flag `0x40` and fewer than three views. Only the unused single-player `NullArenaMaster` setup supplies
  that flag. Damage and hits have their own flags (`0x10` and `0x20`). Standings need `0x2000` and
  one view. Other rows check `mode == 1`. The timed-lap test alone does not control these displays.
  Whether the shipped game sets the other flags was not checked.

### Six in-race hint pop-ups are switched off

The game loads six race hints from `popups.val` (good landing, three quake hints, heat jump landing and engine
overheat) and calls `TryShowPopup` for them, but `TryShowPopup` accepts only IDs 7 and 8 (tutorial pages). None of
the six race hints ever shows.

### Along two lines through the middle of the world, the ground is read from the wrong side

When the game finds which ground cell a point is in, it rounds toward zero. So in a strip 2 metres wide on the minus
side of the two centre lines, road, surface and water checks read the next cell over. That only matters where the two
cells differ. Nothing was measured, and it was not tested in the game.

### Other small things read from the code (not tested in the game)

- Justified text ends a little short of its right edge, because the space is shared out after the last letter too.
- When a computer truck's way ahead is blocked and the nearest gaps to the left and right are just as far, it picks
  neither for that moment.
- At the start of a replay, the first stunt grade pop-up can be missed or shown twice, because the grades from before
  are kept.
- In the garage, the caption of the fourth stat bar takes its size from memory that was never set, so it can vary.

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
| Blinking retry prompt | `src/game/racing.cpp`, `RacingOverlay::DrawTryAgain` | 0x80016248 |
| Braking push | `src/game/playcar.cpp`, `PlayerDriver::ReadControls` | 0x80191F3C to 0x80192048 |
| Wii Remote flag | `src/game/physdriver.cpp`, `PhysDriver::Init` | 0x8017FEC4 |
| Loose wheel shadow | `src/game/wheelmod.cpp`, `WheelMod::DrawGroundShadow` | 0x801F14D0 |
| Picture boxes | `src/game/widgets.cpp`, `gTextImage::Rect`, `ArtImage::Rect` | 0x802226AC, 0x80222888 |
| Cube chunk | `src/game/mutphob.cpp`, `MutPhob::InitializeShape` | 0x801D44EC to 0x801D4538 |
| Layout save | `src/game/ovlayout.cpp`, `Layout::Save`, `WriteTabularTextLayout`; `src/game/file.cpp`, `FileShutdown`, `CreateFileFromName`; `src/game/locale.cpp`, `LocaleUnXlator` | 0x80148534, 0x80145748; 0x802E353C (the only store to `gWritableFileSystem`, a 0), 0x802E3D68; 0x80131294 |
| Water files | `src/game/waterpool.cpp`, `Load3DWaterPools`, `LoadShallowWater` | names only in main.dol |
| AI following | `src/game/aicar.cpp`, `ScanAiNearbyCars`, `kNearBudget` | 0x802F9578, 0x80196FCC |
| AI every second step | `src/game/aidriver.cpp`, `IsAiUpdateFrame` | 0x80134A44 |
| Drift sound | `src/game/stunts.cpp`, `DriftTracker` | 0x801581DC |
| Count-up sounds | `src/game/stunts.cpp`, `CountSound` | 0x8015847C, 0x8015E4A4, 0x8015E754 |
| `stp` and `cvs` images | `src/game/uiapi.cpp`, `StpImage`, `CvsImage` | vtables 0x8033D528, 0x8033D504 |
| Fire managers | `src/game/fire.cpp`, `InitializeFireSystems`, `ReleaseFireResources` | 0x80297ED8 (makes four of the eight); the only stores to the other four are zeros, 0x80298000 to 0x80298054, in `ReleaseFireResources` |
| `SpawnBigRing` | `src/game/fire.cpp`; its callers are in `src/game/trackobj.cpp` | 0x802981EC; 0x801FB84C, 0x801FBCBC |
| Engine fire | `src/game/fire.cpp`, `UpdateFireCarEffects`; `src/game/cardmg.cpp`, `ApplyCarImpactDamage` | 0x8029C084; 0x8018F194, 0x8018EFB0 |
| Tutorial challenges | `src/game/tutorial.cpp`, `CreateTutorialChallenges`, `FreestyleChallenge` | event codes are sent at 0x8018E368, 0x80185290, 0x80184B50, 0x80155AB4, 0x8014AAB4 |
| Score-screen switches | `src/game/evpath.cpp`, `ShowCupEventScreen` (`ScoreTally`, `ScoreAccumulator`), `BrowseCareerEvent`; `src/game/achview.cpp`, `TallyRunAchievements`, `MenuDoAchievementsViewer` | 0x802820F8, 0x80281370; 0x80284134; 0x8025A2B0, 0x8025A5AC |
| AI infinite turbo and low gravity | `src/game/orbit.cpp`, `UpdateCar` (inlined in `UpdateOrbitPositions`); `src/game/aicar.cpp`, `UpdateAiCarControls` | 0x80166D0C to 0x80166D6C; 0x80198AB0, 0x80198C30 |
| Crush win message | `src/game/crushmaster.cpp`, `CrushMaster` (its constructor, inlined in `CreateCrushMaster`) | 0x80172C68 |
| Controller menu rumble buzz | `src/game/contmenu.cpp`, `MenuDoControlUnified`; `src/game/rjoy.cpp`, `UpdateRumbleMotor` | 0x802634E4, 0x80263550 to 0x8026356C; 0x802E7988 |
| Rain splashes on Wolf | `src/game/precip.cpp`, `SplashRainOnCars` | 0x802A53B0 |
| Bit-32 shadow piece and pass 0 | `src/game/model.cpp`, `DrawModelElements`, `DrawModelShadowVolume`, `mrDrawScrollingModelInRange`, `DrawAllTexPriorities` | 0x802C5824, 0x802C7D10, 0x802C7F6C; 0x802C7A60 |
| Clipped crash sound | `src/game/voicesnd.cpp`, `VoiceSound::Rebind`; `src/game/collisionsound.cpp` | 0x8020B874 |
| Race-time record pop-up | `src/game/awards.cpp`, `PushCarRaceTime` | 0x801CD7BC |
| SD song menu Back | `src/game/trackmusic.cpp`, `gTrackMusicPrevIndex` | 0x80211418 |
| Unfinished race sort | `src/game/recordmgr.cpp`, `CompareRaceResults` | 0x801AEAA4 |
| Path object 60x velocity | `src/game/pathman.cpp`, `PathMan::Update`; `src/game/path.cpp`, `PathFollower::Eval` | 0x801DAF88, 0x801DB004 to 0x801DB02C |
| Camera shake cleared | `src/game/cammgr.cpp`, `UpdateCameraTracking` | 0x80267A44, 0x80267A80 |
| "Pulse" menu text | `src/game/uistyle.cpp`, `DrawStyledText`, `DrawStyledLabel` | 0x8022BAD0 (the wrapper), 0x8022BD40 (only effect 1 reaches the glow call at 0x8022BDDC) |
| Six race hint pop-ups | `src/game/popup.cpp`, `TryShowPopup` | 0x801DF080 to 0x801DF098 |
| Roll call disconnect | `src/game/mroll.cpp`, `JoinLeaveWidget::Update` | 0x80242B1C |
| Particle motion inherited from an object | `src/game/partemit.cpp`, `UpdateParticleEmitters` | 0x8029F1F8, 0x8029F230, 0x8029F244, 0x8029F264 |
| SD MP3 bad frame and `.mp3` folder | `src/game/sdmp3.cpp`, `PumpMp3Frames` (inlined in `Mp3ThreadMain`), `ScanMp3Folder` | 0x802EAB28, 0x802EA5D4 |
| Minimap driver icons | `src/game/trackmap.cpp`, `PrepareTruckIcons` and `TruckDraw::DrawIcon` (both inlined in `DrawTrackMap`) | 0x8001A31C, 0x8001ACEC, 0x8001ACF4 |
| Ground grid centre strip | `src/game/groundvis.cpp`, `Grid` (inlined in `IsPositionOffRoad`, `GetGroundSurfaceType`, `IsOverWater`) | 0x802B0350, 0x802B045C, 0x802B057C |
| Full-NAND save re-entry | `src/game/rmemcard.cpp`, `Writer::Update` | 0x802E939C to 0x802E93D0 |
| Texture LOD bias | `src/game/mrender.cpp`, `SwapTexLodBias`; `src/game/drtex.cpp`, `drGetTextureLodBias` | 0x802C9A4C, 0x802D93E0 |
| Justified text gap | `src/game/gtext.cpp`, `DrawTextJustified` | 0x802254D8 (caller in `widgets.cpp`) |
| AI gap tie | `src/game/aiobst.cpp`, `FindGap` (inlined in `FindAIObstacleGap`) | 0x8015FF90, 0x80160020 |
| Replay grade reset | `src/game/stdoverlay.cpp`, `GradeOverlay::Reset` | 0x8001E964 |
| Garage fourth stat bar | `src/game/garage.cpp`, `SelectVehicleAndColor`, `DisplayCarUnlockScreen`; `include/game/statbar.h`, `StatBar::Draw` | 0x8024DAE0, 0x8024FBD8; 0x8024122C (reads the flag at 0x802412F8) |
| Rivals and car registry | `src/game/carrival.cpp`, `gRivalsEnabled`; `src/game/carreg.cpp` | 0x8027AA64, 0x8027AD28 |
| Trailers | `src/game/raceload.cpp`, `FillCarDefs` / `src/game/trailer.cpp`, `FillTrailerDamageEntries` and `Trailer::Init` | 0x80009EF4, 0x80009F38 / 0x801B9188, 0x801B931C |
| `mlist` strips | `src/game/mlist.cpp`, `FlushRenderQueue`; `src/game/stub15.cpp`, `AllocMListDL` | 0x802CDCCC, 0x802DB2A8 |
| Pickups and jump cam ducking | `src/game/betarace.cpp`, `CreateBetaMaster` / `src/game/pickup.cpp`, `DrawPickups` / `src/game/phystask.cpp`, `UpdatePhysicsTick` (calls `UpdateJumpCams` at 0x80177FD8 and `UpdateMusicState` at 0x80177FE4) / `src/game/jumpcam.cpp`, `src/game/menumus.cpp` | 0x8014DFFC / 0x8016826C / 0x80177FD8, 0x80177FE4 |
| Crash cam and mount blend | `src/game/cammgr.cpp` | 0x802677F0, 0x80268B94, 0x80266580 |
| Unreachable screens | `src/game/multievt.cpp`; `src/game/popwarn.cpp`, `MenuDoDemo`; `uioptions.cpp`, `garage.cpp`, `garagetweak.cpp`; `src/game/voldash.cpp` (the row 4 case) | 0x80247580 (in `MenuDoDemo`), 0x80239D90, 0x8024E5A4, 0x801DE70C (the restore-defaults code) |
| `gGameFlags` and dead switches | `src/game/flags.cpp`, `camproj.cpp`, `caruimod.cpp`, `sysupdate.cpp` | 0x8000D7DC, 0x801EA370, 0x8025565C, 0x80127438 |
| Deform queues | `src/game/drsurf.cpp`, `DrawDirectionalSurf`, `DrawYMorphSurf`, `DrawDirYMorphSurf` and `ProcessDeformQueues` | 0x802D45F4, 0x802D49DC, 0x802D50E8, 0x802D6CA8 |
| Rumble A/B and input kind | `src/game/rjoy.cpp`, `SetControllerRumbleA`, `GetControllerInputKind` | 0x802E85AC, 0x802E85B0 |
| Water sub colour | `src/game/gndtex.cpp`, `BeginWaterMaterial` | 0x802DCFCC |
| Missing Bink and notify | `src/game/tevbink.cpp`, `OpenBinkMovie`, `IsBinkPlaybackFinished`; `src/game/movieinfo.cpp`, `OpenMovieInfo`; `src/game/widgets.cpp` | 0x802ECDC4, 0x802240B8 |
| ADPCM magic check | `src/game/spu.cpp`, `GetSpuSample` | 0x802E5BEC, 0x802E5BF0 |
| Options buffer and file checks | `src/game/options.cpp`, `ParseOptionsFile`; `src/game/file.cpp`, `ValidateFileEntry`; `src/game/filecd.cpp`, `FileDisk::Create` | 0x80133CF0; 0x802E3410; 0x802E4070 |
| Ground cap and font shutdown | `src/game/gmat.cpp`, `AddGMatVertex`; `src/game/gtext.cpp`, `FreeFontTracker` | 0x802B127C; 0x802324D8 |
| Backwards paths | `src/game/pathman.cpp`, `PathGroup::Start` | 0x801DACD8 to 0x801DAD44 |
| Metric stunt defaults | `src/game/stats.cpp`, `GetDefaultStat` | 0x8001CB8C |
| Lap titles and race overlays | `src/game/stdoverlay.cpp`, `LapTitleOverlay::Draw`; `src/game/racing.cpp`, `IsTimedLap` | 0x8001E9B4; 0x80014ADC |
| Wood chunks | `src/game/chunks.cpp`, `WoodChunks::Step` | 0x80294780 (the function) |
