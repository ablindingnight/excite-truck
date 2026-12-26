# Reading the source

A tour of how the game is built, in the order that is easiest to read. It is for someone who has just opened the
code and wants to know where to start. Each part names the files and the main functions, with a sentence or two on
what they do.

All game code is in [src/game](../src/game), with its headers in [include/game](../include/game). The game shipped
without symbols, so most names here are this project's reading of the code (the [README](../README.md) says which
ones are not). Every file starts with a comment that says what it holds and which files it talks to; read that
first.

The short version: the game starts in `main`, sets itself up, and runs the menus as ordinary function calls. Picking
an event calls `RunRace`, which runs the race and returns to the menu that called it. Inside a race, a fixed-rate
simulation ("physics") owns the trucks, the computer drivers, the race rules and the cameras. The drawing side
("world") asks it for a packet of state each frame, and draws from that.

```
main                              kernel.cpp
  KernelInit                      memory, files, pads, sound, graphics
  AppMain                         app.cpp
    AppInit                       resources, options, video, UI, game tables
    RunFrontEnd                   mmain.cpp
      MenuDoDemo                  popwarn.cpp: the main menu loop
        ... RunSinglePlayerEvent  gamedo.cpp
              SetupGameDo         loading screen, race setup, start loading
              RunRace             gameloop.cpp: the race loop
              ReturnFromRace      unload, back to the menus
    AppShutdown
  ShutdownSystems
```

## 1. Start-up

- [kernel.cpp](../src/game/kernel.cpp): `main` calls `ParseCommandLine`, `KernelInit`, `AppMain` and then
  `ShutdownSystems`. `KernelInit` brings up the low-level systems one after another: the file layer, memory, the
  background tasks, save storage, the pads, sound and graphics. `ShutdownSystems` undoes them, mostly in reverse.
- [app.cpp](../src/game/app.cpp): `AppMain` calls `AppInit`, picks what to run, and calls `AppShutdown` at the end.
  Normally it runs `RunFrontEnd`; switches can pick a graphics test, a model viewer, a numbered list of test events
  or a jump straight into one event (`direct_to_track`). `AppInit` queues the resource sets that stay loaded for the
  whole run (`LoadResidentRes`), reads the options, starts video, sound and the UI, and sets up the game's tables:
  leagues, drivers, tracks, stats, achievements, unlocks and the rest.
- [bg.cpp](../src/game/bg.cpp) and [sysupdate.cpp](../src/game/sysupdate.cpp): the background tasks. A system that
  needs a call every frame adds itself with `RegisterBackgroundTask` or `RegisterBgTaskObject`; the list holds ten.
  Pad polling, the sound manager, music, saving and background resource loading all run this way.
  `FinishVideoFrame` ([vidsetup.cpp](../src/game/vidsetup.cpp)) runs the tasks at the end of every drawn frame, through
  `UpdateSystemNow`. Long loading code calls `KeepSystemAlive` again and again so that the tasks keep running while
  nothing is drawn; it runs them only when more than 16 ms have passed since the last run.
- [res.cpp](../src/game/res.cpp) and [valtable.cpp](../src/game/valtable.cpp): worth knowing early, because
  everything uses them. `QueueResourceSet` starts loading a resource set in the background, `WaitForResourceSet` waits
  for one, and `ReleaseResourceSet` lets it go. Value tables are named nodes of key and value strings, read with
  typed getters such as `GetInt`, `GetFloat` and `GetString`. Most tuning is read from them, so when you wonder where
  a number comes from, search for the key string.

## 2. The menus

The menus are not a state machine. Each screen is a function that returns when the player has chosen, and a deeper
screen is a deeper call.

- [mmain.cpp](../src/game/mmain.cpp): `RunFrontEnd` loads the save file, sets up the controls and calls
  `MenuDoDemo`. (With the kiosk demo switch it runs the kiosk loop in `InitDemoMode` instead.)
- [popwarn.cpp](../src/game/popwarn.cpp): `MenuDoDemo` is the main menu loop, whatever its name says. It calls
  `ShowMainMenu`, which returns the player's choice, and switches on it: `RunCareer`, `MenuDoChallengeMode`,
  `StartHeadToHeadMode`, `ShowOptionsMenu`, `HandleTutorialMenu`, `HandleRecordsMenu`, `ShowCredits` and so on.
  `ShowMainMenu` is a good first example of how a screen is written: a list of `MenuItem`s that tie named parts of a
  layout to result numbers, a `MenuDesc` that names the layout file, and one call to `UIDoMappedDialog`. Both types
  are in [menuitem.h](../include/game/menuitem.h).
- [uiapi.cpp](../src/game/uiapi.cpp): `UIDoMappedDialog` builds a `Window` from the description
  (`OpenMappedWindow`), runs it with `RunWindow`, deletes it and returns the result.
- [widgetwin.cpp](../src/game/widgetwin.cpp): `RunWindow` is the loop every menu screen sits in. It fades the window
  in, runs frames (`RunWidgetWindowFrame`) until a widget sets a result (`SetWidgetWindowResult`), fades the window
  out and returns the result. `ProcessWidgetWindowUpdate` draws one frame of the open windows and ends it with
  `FinishVideoFrame`, so the background tasks run in the menus too.
- [window.cpp](../src/game/window.cpp) and [window.h](../include/game/window.h): `Window` holds up to 256 widgets,
  routes the pointer and the keys to them, and shows, hides or disables them in groups.
- [widgets.cpp](../src/game/widgets.cpp): the widget classes (buttons, sliders, lists, text input, model views).
  They derive from `UIWidget` ([uiwidget.h](../include/game/uiwidget.h)). A screen that needs its own behaviour
  passes a `UICustomControl` ([menustate.h](../include/game/menustate.h)); `ModeList` in `ShowMainMenu` is a small
  one.
- [autolyt.cpp](../src/game/autolyt.cpp) loads the layout files, and [uianime.cpp](../src/game/uianime.cpp) plays
  the animations that move a screen's parts in and out.
- [joy.cpp](../src/game/joy.cpp) and [keybd.cpp](../src/game/keybd.cpp): the menus read keys, not pads. `JoyUpdate`
  (a background task) turns pad buttons into key events and puts them in a queue; readers use `IsKeyWaiting` and
  `ReadKey`.

From the main menu to a race:

- Career: `RunCareer` in [pathcareer.cpp](../src/game/pathcareer.cpp) calls `RunCareerPath`, the loop that lets the
  player browse events, pick a truck and race; `RunCareerEvent` starts the race. The career and challenge paths
  themselves are in [eventpath.cpp](../src/game/eventpath.cpp).
- Challenge: `MenuDoChallengeMode` and `RunChallengeEvent` in [chalpath.cpp](../src/game/chalpath.cpp).
- Two players: `StartHeadToHeadMode` and `RunMultiplayerEvents` in [gamedo.cpp](../src/game/gamedo.cpp).

All three end in `RunSinglePlayerEvent`.

## 3. Starting a race

- [gamedo.cpp](../src/game/gamedo.cpp): `RunSinglePlayerEvent` is three calls. `SetupGameDo` shows the loading
  screen, shuts the menu UI, fills in a `RaceSetup`, decides who drives which truck (`DAVMap::Build`,
  [davmap.cpp](../src/game/davmap.cpp)) and calls `PreloadRace`. `RunRaceOrSolo` calls `RunRace`. `ReturnFromRace`
  unloads the race and brings the menus back.
- [racesetup.h](../include/game/racesetup.h): `RaceSetup` is the whole description of a race: the track name, up to
  eight `CarDef`s (who drives what, and whether a player or the computer) and a `RaceOpts`
  ([raceopts.h](../include/game/raceopts.h)). The event kinds are in
  [eventtype.h](../include/game/eventtype.h): `kEventExcite` is the main race; `kEventZone`, `kEventFreestyle` and
  `kEventCrush` are the challenge kinds.
- [raceload.cpp](../src/game/raceload.cpp): `PreloadRace` starts loading the track, each truck, the in-race screens
  and the music, without waiting for them. `UnloadRace` releases them.
- [gameloop.cpp](../src/game/gameloop.cpp): `RunRace` first calls `gameloop_begin`, which calls `BeginWorld`.
- [world.cpp](../src/game/world.cpp): `BeginWorld` calls `WorldBeginCommon`, the best single list of what a race is
  made of. In order it starts the physics set-up (`BeginPhysicsInit`), the effects, the race rules
  (`InitializeArenaMaster`), the computer drivers (`InitRaceAi`) and the track objects (`InitTrackObjects`); loads the
  ground, the track and the walls; makes the trucks (`CreateRaceObjects`, `CreateRaceCars`); and finishes the physics
  set-up (`FinishPhysicsInit`). `WorldEndCommon` takes it all down again.

How the drawn objects and the physics objects meet is worth reading once:

- [animobj.cpp](../src/game/animobj.cpp): every drawn object that physics moves derives from `AnimObj`. When it is
  made, `AnimObj::Bind` writes a description of the object into a stream (`PhysicsAddMessage` in
  [physics.cpp](../src/game/physics.cpp)) and gets back an offset.
- [phystask.cpp](../src/game/phystask.cpp): when `FinishPhysicsInit` runs, `InitializeRacePhysics` reads that stream
  back and makes the physics object for each entry. `CreatePhobOfType` looks the entry's four-letter kind up in
  `gPhobTypes` (`PCAR` is a player's truck, `ACAR` a computer truck). From then on the physics object writes its
  state at that offset in each packet, and the drawn object reads it from there.

## 4. One frame of a race

`RunRace` runs frames until the race ends. Around that loop it has an inner loop for "retry", an optional replay, and
an outer loop for "restart". One frame is `game_loop` followed by `DrawRaceFrame`, both in
[gameloop.cpp](../src/game/gameloop.cpp).

`game_loop`:

1. Passes each view's camera choice on (`SetCameraNextMode`).
2. `UpdateWorld` ([world.cpp](../src/game/world.cpp)). It calls `PhysicsGetStatePacked`, which runs the physics and
   returns the new state packet. Then it copies each view's camera out of the packet, updates every `AnimObj` from
   it, updates the effects (`UpdateAllEfx`), hands the events that physics queued to their handlers
   (`DispatchEventQueue`, [event.cpp](../src/game/event.cpp)), updates the other world objects and loads the terrain
   around the player.
3. Runs the current screen's update function (see part 10).
4. `UpdateGameInput`: HOME button pause, the missing controller screen, then one key from the queue
   (`HandleGameKey`).
5. Ends the loop when `GetRaceState()` is 3 or the race was aborted.

`DrawRaceFrame`: `BeginRenderFrame`; `DrawWorld`, which calls `DrawWorldView` once for each split-screen view and
then draws the current screen (the HUD) on top; `FinishRenderFrame`; `FinishVideoFrame`.

One thing to know: in normal play `PhysicsGetStatePacked` waits until at least one new physics tick has run. That
wait is what paces the game.

## 5. Physics

- [physics.cpp](../src/game/physics.cpp): the outer layer. `UpdatePhysicsState` is a small state machine (set-up,
  running, applying a new mode, after the race, ended). `StartPhysicsMode` asks for a new race mode and
  `RestartPhysics` for a restart, usually through a fade.
- [phystask.cpp](../src/game/phystask.cpp): the tick. `RunPhysicsTicks` asks `GetPhysicsTicksToRun` how many ticks
  are due by the clock and calls `UpdatePhysicsTick` that many times. One tick is 1/59.94 of a second (`kFrameTime`
  in [common.h](../include/game/common.h)). In order, a tick updates the race rules (`UpdateArenaMaster`), the
  computer drivers' bookkeeping (`UpdateAICarStates`), the players' input (`UpdatePhysDrivers`), the collisions
  between objects (`CollidePhobs`), every object (`UpdatePhobs`, which calls `StepCarBodies` for the trucks) and the
  lap crossings (`ProcessLapCrossings`).
- `PackPhysicsState`, in the same file, builds the `StatePacket`
  ([statepacket.h](../include/game/statepacket.h)): each view's camera, every object's draw state, the race status,
  the terrain morph weights and the queued events. The cameras are worked out here, on the physics side:
  it calls `UpdateCameraTracking` ([cammgr.cpp](../src/game/cammgr.cpp)) for each view.
- The objects ("phobs" in the code): `CollVolume` ([collvol.h](../include/game/collvol.h)) is the base, `RigidBody`
  ([rigid.h](../include/game/rigid.h)) adds mass and velocity, and `CarBody`
  ([carbody.h](../include/game/carbody.h)) is a truck.
- Collision: [physcol.cpp](../src/game/physcol.cpp) pairs the objects up (`CollidePhobs`), and
  [sphcoll.cpp](../src/game/sphcoll.cpp) has the shapes and the tests between them.
- Ground: [heightfld.cpp](../src/game/heightfld.cpp) is the height grid, [ground.cpp](../src/game/ground.cpp) has
  the queries most code uses (`GetGroundAt`), and [surftype.cpp](../src/game/surftype.cpp) has each surface's grip,
  slip and drag.
- Physics tells the drawing side about sparks, crashes and the like with `AppendPhysEvent`. The events travel in
  the packet, and the effect code that registered for them (`RegisterEventHandler`) gets them in `UpdateWorld`.

## 6. Trucks

A truck is two objects: a physics one and a drawn one.

- [carbody.cpp](../src/game/carbody.cpp): `CarBody` is the physics truck. `StepCarBodies` is one step for all of
  them: it reads the players' controls, runs the computer drivers, runs `CarBody::PreStep` for each truck (timers,
  stunt and landing forces, boost and overheat), solves the motion (`PostUpdateAllCars`), then applies drag, boost
  and air control and works out the limits on throttle and steering.
- [masslist.cpp](../src/game/masslist.cpp) and [cardyn.cpp](../src/game/cardyn.cpp): `PostUpdateAllCars` calls
  `CarPostUpdate` for each truck, which runs `IntegrateCarDynamics`: the rigid body, the four-wheel suspension, the
  driveline and the tyres. It is the longest function in the game's own code; its names come from reading the maths.
- [springcar.cpp](../src/game/springcar.cpp): `SpringCar` derives from `CarBody` and is the class of both the
  players' and the computer's trucks. It adds the driver object and the soft walls that push a truck back onto the
  course. `Trailer` ([trailer.cpp](../src/game/trailer.cpp)) and `NetCar` ([netcar.cpp](../src/game/netcar.cpp))
  also derive from `CarBody`.
- [idriver.h](../include/game/idriver.h): `IDriver` is what drives a truck. The difference between a player's truck
  and a computer truck is mostly which driver it is given.
- [playcar.cpp](../src/game/playcar.cpp): `BuildLocalPlayerCar` makes a player's truck with a `HybridDriver`, which
  holds a `PlayerDriver` and a second driver and can switch between them, so the game can take the truck over and
  give it back. `PlayerDriver::ReadControls` turns the controller into steering, throttle and brake and adds the
  in-air pitch and roll control. The input goes through a `Recorder`, which stores it for replays.
- [physdriver.cpp](../src/game/physdriver.cpp) smooths the raw input (`PhysDriver`), and
  [rjoy.cpp](../src/game/rjoy.cpp) reads the Wii Remote and turns its tilt into a steering value.
- [carmodel.cpp](../src/game/carmodel.cpp): `CarModel` is the drawn truck, an `AnimObj`. `CreateRaceCars` in
  [world.cpp](../src/game/world.cpp) makes one for each racer.
- [cardmg.cpp](../src/game/cardmg.cpp) is damage and parts that break off; [wheel.cpp](../src/game/wheel.cpp) is
  the wheels a crashing truck throws.

## 7. Computer drivers

- [aidriver.cpp](../src/game/aidriver.cpp): set-up. `InitRaceAi` reads the event's settings for the computer
  drivers and starts the helper systems. `CreateAICar` makes a computer truck (a `SpringCar`) with the driver the
  event needs: a parked driver when the truck's entry asks for one, and an `AIDriver` otherwise. (A master could
  supply its own driver through `GameMode::CreateDriver`, but none does.)
- [aicar.cpp](../src/game/aicar.cpp): `AIDriver` is the driver. `UpdateAiDrivers` is called every tick (from
  `StepCarBodies`); on every other tick it takes each driver through the same steps: refresh its state, look at the
  trucks nearby, pick where to drive, and set the controls. This is the file to read for how a computer truck follows
  the line, passes, and uses its turbo.
- [idealline.cpp](../src/game/idealline.cpp): `IdealFollower` tracks a position along the track's line. The
  overseer of part 8 uses it as well, to know how far round each truck is.
- [proxer.cpp](../src/game/proxer.cpp) tracks how close each pair of trucks is along the track, and
  [aiobst.cpp](../src/game/aiobst.cpp) is the list of things to steer around.
- [orbit.cpp](../src/game/orbit.cpp) is the rubber band: each computer truck aims for a target distance to the
  player. [catchupval.cpp](../src/game/catchupval.cpp) scales speed by the gap,
  [aiskill.cpp](../src/game/aiskill.cpp) spreads the drivers' speeds apart, and
  [difficulty.cpp](../src/game/difficulty.cpp) reads the difficulty levels.

## 8. Race rules, scores and awards

- [amaster.cpp](../src/game/amaster.cpp) and [gamemode.h](../include/game/gamemode.h): each race has one `GameMode`
  object, the "master", that holds the rules of that kind of event. `InitializeArenaMaster` makes it by event kind:
  `BetaMaster` ([betarace.cpp](../src/game/betarace.cpp)) for the main race, `ZoneMaster`
  ([zone.cpp](../src/game/zone.cpp)) for the gate challenge, the ring master
  ([ringchal.cpp](../src/game/ringchal.cpp)) and the crush master
  ([crushmaster.cpp](../src/game/crushmaster.cpp)). The rest of the code reaches it through `GetGameMode()` or small
  forwarding functions in amaster.cpp, such as `UpdateArenaMaster` and `DrawArenaOverlay`.
- [betarace.cpp](../src/game/betarace.cpp): the main race. `BetaMaster::Update` steps it each tick, and `BetaCar` is
  one truck's score and state. Start here for scoring, pickups and the results screen.
- [stunts.cpp](../src/game/stunts.cpp): one tracker class for each stunt (`AirTracker`, `DriftTracker`,
  `SpinTracker`, `CloseCallTracker` and more). A tracker times or counts its stunt and rates it.
- [deity.cpp](../src/game/deity.cpp): the overseer that every event kind shares. One `DeityCar` per truck follows it
  round the track (`DeityCar::Update`). `ProcessGreenFlagActivation` starts the race, `ProcessLapCrossings` counts
  laps and sorts the places, and `TeleportCarToTrack` puts a crashed or stuck truck back.
- [crashmode.cpp](../src/game/crashmode.cpp) is the shake-to-recover game after a crash, and
  [boostman.cpp](../src/game/boostman.cpp) is the boost areas.
- When the frame loop ends, `gameloop_postrace` ([gameloop.cpp](../src/game/gameloop.cpp)) calls
  `FinalizeRaceResults` and `FillRaceStandings` ([recordmgr.cpp](../src/game/recordmgr.cpp)) to get the standings.
  `RunRace` then calls `SubmitAwards` and `AchievementsCommitRace`, but only when the race was finished and not
  aborted.
- [awards.cpp](../src/game/awards.cpp) watches a race's numbers for records (`PushAwardIntStat`, `PushStatReal`) and
  shows the record pop-ups. [stats.cpp](../src/game/stats.cpp) keeps the records and high scores,
  [grades.cpp](../src/game/grades.cpp) the grades, [achieve.cpp](../src/game/achieve.cpp) the achievements and
  [unlocks.cpp](../src/game/unlocks.cpp) what gets unlocked.

## 9. Courses

- [eve.cpp](../src/game/eve.cpp) and [race.cpp](../src/game/race.cpp): the lists. race.cpp holds the track list and
  the names of the event kinds; eve.cpp holds each track's contests (an event is an "eve" in the code).
  `FindTrackEvent` returns one contest of a track.
- [heightfld.cpp](../src/game/heightfld.cpp): the ground is a grid of heights (`load_ground`), sampled smoothly for
  height and slope. It also has layers that can be blended in by weight, which is how the terrain changes shape
  during a race.
- [mgroup.cpp](../src/game/mgroup.cpp): the morph groups that drive those weights (`SetWorldMorphWeight`). Physics
  puts the weights in every packet and `ApplyWorldMorphWeights` ([world.cpp](../src/game/world.cpp)) gives them to
  the drawing side.
- [terchunk.cpp](../src/game/terchunk.cpp): the drawn terrain is cut into chunks. `UpdateTerrainChunkStreaming`
  loads the ones around the player as the race goes on.
- [trackobj.cpp](../src/game/trackobj.cpp): the objects placed on a course, with their shapes, animations and
  sounds. `InitTrackObjects` loads their classes.
- [actseq.cpp](../src/game/actseq.cpp) runs a course's scripted sequences, and
  [interlude.cpp](../src/game/interlude.cpp) the scripted intros and outros.

## 10. In-race screens and the HUD

There are three layers here, and the first has a confusing name.

- [gameloop.cpp](../src/game/gameloop.cpp): `gGameModeTable` is a table of 25 screens, each a set of functions
  (draw, key, update, enter, leave). `SetGameMode` switches between them. Entry 0 (`kModeRace`) is the normal race
  screen, entry 1 (`kModeEscapeMenu`) is the pause menu ([escape.cpp](../src/game/escape.cpp)), and most of the
  others are debug screens. This table has nothing to do with the `GameMode` class of part 8.
- [overlay.cpp](../src/game/overlay.cpp): the race screen is itself a set of "overlays", one chosen for each
  player. `ChooseOverlays` picks by where the race is: intro, pre-race, racing, the closure when a player finishes,
  then the results. `DrawRaceOverlay` (entry 0's draw function) draws them through `DrawOverlays`.
  `CreateOverlays` shows the full set.
- [racing.cpp](../src/game/racing.cpp): `RacingOverlay::Draw` is the HUD while driving: laps, timer, place, the
  track map and the temperature gauge. The master adds its own part (`GameMode::DrawOverlay`);
  [stdoverlay.cpp](../src/game/stdoverlay.cpp) has pieces the event kinds share.
- [ovlayout.cpp](../src/game/ovlayout.cpp) and [dashhelper.cpp](../src/game/dashhelper.cpp): the HUD's positions
  come from layout sets: ovlayout.cpp loads them, and both files draw with them.
- [gtext.cpp](../src/game/gtext.cpp) draws text and [locale.cpp](../src/game/locale.cpp) looks up the strings for
  the current language (`LocString`). Both the menus and the HUD use them.
- [loading.cpp](../src/game/loading.cpp) is the loading screen; `LoadingUpdate` keeps it moving while the race
  starts behind it. [popup.cpp](../src/game/popup.cpp) is the hint pop-ups.

## Where to go next

| To understand | Start with |
| :--- | :--- |
| Cameras | [cammgr.cpp](../src/game/cammgr.cpp) (`UpdateCameraTracking`) |
| Effects | [efxman.cpp](../src/game/efxman.cpp), then [event.cpp](../src/game/event.cpp) |
| Replays | [replay.cpp](../src/game/replay.cpp), [physreplay.cpp](../src/game/physreplay.cpp) |
| Options | [options.cpp](../src/game/options.cpp) |
| Career progress | [eventpath.cpp](../src/game/eventpath.cpp), [pathcareer.cpp](../src/game/pathcareer.cpp) |
| Slips and leftovers in the original game | [retail_quirks.md](retail_quirks.md) |

Things that trip people up:

- `MenuDoDemo` is the real main menu.
- "Game mode" means two things: a screen in `gGameModeTable`, and the `GameMode` rules class.
- The cameras are worked out on the physics side, in `PackPhysicsState`.
- Players' and computer trucks are the same class, `SpringCar`, with different drivers.
