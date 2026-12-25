#ifndef GAME_PHYSMSG_H
#define GAME_PHYSMSG_H

// Physics message ids: AppendPhysMsg(id, ...) in the physics, RegisterEventHandler(handler, id) where they are
// handled. Only these are named so far; the others stay numbers.
enum PhysMsg {
    kPhysMsgBackfire = 4,     // a BackfireEvt (fire.cpp)
    kPhysMsgStuntPower = 15,  // a StuntPowerEv (stuntpart.cpp)
    kPhysMsgStuntSpark = 17   // a StuntSparkEv (stuntpart.cpp)
};

#endif
