#ifndef GAME_RACER_H
#define GAME_RACER_H
// What a car is built from (0x11C): world.cpp's CreateRaceCars builds one per car on the stack and hands it to
// CarModel/PlayerCarModel (carmodel.cpp), which fill in the tail and send it to the physics (AnimObj::Bind). There it
// arrives as the CarDesc that CarBody::Init gets. Names unproven.
#include "game/common.h"
#include "game/racesetup.h"
#include "game/respawn.h"
#include "game/rigid.h"

struct Racer : RigidDesc {  // kind: 'PCAR' for a player's car; size: sizeof(Racer)
    Respawn start;     // offset 0x18
    CarDef def;        // offset 0x68
    s32 index;         // offset 0xE0
    s32 lodModel;      // offset 0xE4
    s32 color;         // offset 0xE8
    char xrayMesh[32]; // offset 0xEC
    f32 wheelSize[4];  // offset 0x10C
};

#endif
