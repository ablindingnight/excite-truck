#ifndef GAME_RACER_H
#define GAME_RACER_H
// What a car is built from (0x11C): world.cpp's CreateRaceCars builds one per car on the stack and hands it to
// CarModel/PlayerCarModel (carmodel.cpp), which fill in the tail and send it to the physics (AnimObj::Bind). There
// CarBody::Init gets it as its BodyDesc.
#include "game/common.h"
#include "game/racesetup.h"
#include "game/respawn.h"
#include "game/rigid.h"

// CreateRaceCars sets the car definition, slot and starting state. CarModel adds the model,
// colour and wheel radii before passing the record to physics.
struct CarDesc : RigidDesc {  // kind: 'PCAR' for a player's car; size: sizeof(CarDesc)
    // Initial respawn copied into the car's block. Mode starts at zero, but driver connection clears manualStart.
    Respawn start;     // offset 0x18
    // Copied for car creation. vehicle_groups gives the model flags. Race setup never sets flag 4 (park driver).
    CarDef def;        // offset 0x68
    // Car slot shared by the body and model. The model uses instance zero when the driver index is negative.
    s32 index;         // offset 0xE0
    // Level 1 supplies collision bounds. No US car has a wheel joint at this level, so its base stays at identity.
    s32 lodModel;      // offset 0xE4
    // Copies the selected driver's color into the physics body when the car is created.
    s32 color;         // offset 0xE8
    // Effects mesh path under the car's .car directory. An empty string skips the mesh load.
    char efxMesh[32];  // offset 0xEC
    // Four tire radii from the wheel models. Each radius is subtracted from maximum compression for that wheel.
    f32 wheelSize[4];  // offset 0x10C
};

#endif
