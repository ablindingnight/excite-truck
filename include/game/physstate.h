#ifndef GAME_PHYSSTATE_H
#define GAME_PHYSSTATE_H

// gPhysicsState (physics.cpp): the physics task's state machine, stepped by UpdatePhysicsState.
// The panics name the waits: "can't get physics out of init" (1), "can't get physics to end" (8),
// "can't get physics to restart" (5).
enum PhysicsState {
    kPhysOff = 0,            // not running (init / shutdown)
    kPhysInitRequested = 1,  // run InitializeRacePhysics on the next update
    kPhysInitDone = 2,       // initialised, waiting for start
    kPhysRunning = 3,        // RunPhysicsTicks
    kPhysApplyMode = 4,      // apply gNextPhysicsMode, then back to running
    kPhysPostRaceStart = 5,  // post-race setup, then kPhysPostRace
    kPhysPostRace = 6,       // post-race ticks
    kPhysEndRequested = 7,   // CleanupRaceSession, then kPhysEnded
    kPhysEnded = 8
};

// gPhysicsPauseRequest: written by PausePhysics / ResumePhysics, applied and cleared by
// ApplyPhysicsPauseRequest (phystask.cpp).
enum PhysicsPauseRequest {
    kPauseReqNone = 0,
    kPauseReqPause = 1,   // pause (stops rumble)
    kPauseReqResume = 2
};

// RaceMode::mode, the low byte of StartPhysicsMode's argument (the bits above it are flags). Names
// 0-3 come from PrintPhysicsMode's list.
enum PhysicsMode {
    kPhysModeLongIntro = 0,
    kPhysModePlayerDrives = 1,
    kPhysModePackOffTrack = 2,
    kPhysModeImmediate = 3,
    kPhysModeRestart = 4  // RestartPhysics: restart with the current mode (not in the name list)
};

#endif
