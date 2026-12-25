#ifndef GAME_AIFLAGS_H
#define GAME_AIFLAGS_H

// AIDriver::flags: cleared at the start of each ComputeAiDriveTarget, then set by the step's rules and by the deity's
// GetDriveTarget / GetGridTarget. 0x100 and 0x1000 are only seen inside the masks 0x1150 (a full stop: steer 0,
// brake 1) and 0x140 (handbrake), so they stay numbers. Names ours.
enum AiFlag {
    kAiNoDodge = 0x1,         // skip the near-car dodge
    kAiNoFollow = 0x2,        // CheckFollowTarget does nothing
    kAiNoPass = 0x4,          // ConsiderPassTarget does nothing
    kAiNoOffroadLog = 0x8,    // no "offroad" log
    kAiNoLostTime = 0x10,     // skip the lost-time and respawn check (the car counts as on track)
    kAiSteerDamp = 0x20,      // steering yaw damping on
    kAiNoThrottle = 0x40,     // throttle 0
    kAiNoPit = 0x200,         // a disabled car is not pitted
    kAiTurboHeld = 0x400,     // the turbo is pressed this step
    kAiNoTurbo = 0x800        // skip the turbo logic
};

#endif
