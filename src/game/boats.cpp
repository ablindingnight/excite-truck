// Draws bobbing boats in the track scenery. Canada places two boats, Fiji ten and Finland eleven.
// When the scenery loads, the game reads each boat's model and position and picks a random time
// offset for that boat. The same offset sets the starting point for both motions. Each boat rises
// and falls once every two seconds of simulation time and rocks once every four seconds.
// Pausing the simulation freezes the boats. Resetting the simulation clock to zero without reloading
// the scenery restores each boat's starting height and tilt with the same random offset.
// In each view the game draws, boats come after the water and before the trees.
// Talks to: world, model, valtable, random, physics.
#include "game/physics.h"
#include "game/common.h"
#include "game/random.h"
#include "game/model.h"
#include "game/valtable.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/mtx33.h"
#include "game/simplearray.h"
#include "game/math_types.h"
#include <math.h>
#include "game/vec3_inl.h"
#include "game/mathutil.h"
#include "game/boats.h"


// Mtx33: mtx33.h.
struct Boat {
    // The 32 static slots start empty. Loading each boat supplies its model, position and random starting phase.
    Boat(void) {}
    s32 model;    // offset 0x0
    // Position from "pt"; DrawBoats draws it there, bobbing 0.6 about half a unit up.
    ValVec3 pos;  // offset 0x4
    // Random 0 to 10 s offset so the boats bob and roll out of step.
    f32 phase;    // offset 0x10
};


FixedSimpleArray<Boat, 32> gBoats;

// Fills gBoats from "_boat.val": for "boat0", "boat1", ... under "boats", up to the first missing one, loads its
// "model", reads "pt" as pos and picks a random phase in 0..10. (groundvis.cpp calls it.)
void LoadBoatData(void) {
    ValueTable* table;
    gBoats.count = 0;
    table = TryLoadValueTable("_boat.val");
    if (table) {
        ValueNode* boats = table->FindChild("boats");
        char name[32];
        int i = 0;
        ValueNode* node;
        SafeSprintf(name, sizeof(name), "boat%d", i++);
        node = boats->FindChild(name);
        while (node) {
            Boat* boat = gBoats.Add();
            boat->model = mrModelLoad(node->GetValue("model"), 0, 0);
            boat->pos = node->GetVec3("pt");
            boat->phase = GetRandomFloatInRange(0, 0.0f, 10.0f);
            SafeSprintf(name, sizeof(name), "boat%d", i++);
            node = boats->FindChild(name);
        }
        FreeValueTable(table);
    }
}

// ShutdownGroundVis unloads the boat models here and resets the count.
void UnloadBoatModels(void) {
    int i;
    for (i = 0; i < gBoats.count; i++) {
        mrModelUnload(gBoats[i].model);
    }
    gBoats.count = 0;
}

// Draws each of gBoats at its pos, bobbing around 0.5 above it and rocking up to 6 degrees about x and z, both
// timed by gPhysicsTime plus its phase. (world.cpp calls it.)
void DrawBoats(void) {
    for (int i = 0; i < gBoats.count; i++) {
        Boat boat = gBoats[i];
        ValMatrix frame;
        Mtx33 rot;
        ValVec3 ang;
        f32 roll;
        ValVec3 off;
        f32 bob;
        frame.Identity();
        bob = sin(M_PI * (boat.phase + gPhysicsTime));
        f32 now = gPhysicsTime;
        f32 s = sin(0.5f * (M_PI * (boat.phase + now)));
        roll = DegToRad(6.0f * s);
        ang.x = roll;
        ang.y = 0.0f;
        ang.z = roll;
        TurnEuler(&frame.rot, ang);
        ValVec3& pos = frame.pos;
        AddVec3(&pos, pos, boat.pos);
        off.x = 0.0f;
        off.y = 0.5f + 0.6f * bob;
        off.z = 0.0f;
        AddVec3(&pos, pos, off);
        DrawWholeModel(boat.model, &frame);
    }
}
