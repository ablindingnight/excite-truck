// Background boats (0x802C2298-0x802C26F0): reads boat models and positions from _boat.val and
// draws them bobbing and rolling. Names are guesses apart from the value keys.
// Talks to: model, valtable, random; drawn from world.cpp.
#include "game/common.h"
#include "game/random.h"
#include "game/model.h"
#include "game/valtable.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/mtx33.h"
#include "game/arrayref.h"
#include "game/math_types.h"
#include <math.h>

extern "C" {
void DrawWholeModel(s32 model, const ValMatrix* frame);
}

// Mtx33: mtx33.h.
struct Boat {
    Boat(void) {}
    s32 model;    // offset 0x0
    ValVec3 pos;  // offset 0x4
    f32 phase;    // offset 0x10
};

struct BoatList : ArrayRef<Boat> {
    BoatList(void) : ArrayRef<Boat>(storage, 32) {}
    Boat storage[32];
};

extern f32 gPhysicsTime;  // race clock

BoatList gBoats;

extern "C" {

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
            Boat* boat = gBoats.Next();
            boat->model = mrModelLoad(node->GetValue("model"), 0, 0);
            boat->pos = node->GetVec3("pt");
            boat->phase = GetRandomFloatInRange(0, 0.0f, 10.0f);
            SafeSprintf(name, sizeof(name), "boat%d", i++);
            node = boats->FindChild(name);
        }
        FreeValueTable(table);
    }
}

void UnloadBoatModels(void) {
    int i;
    for (i = 0; i < gBoats.count; i++) {
        mrModelUnload(gBoats.data[i].model);
    }
    gBoats.count = 0;
}

void DrawBoats(void) {
    for (int i = 0; i < gBoats.count; i++) {
        Boat boat = gBoats.data[i];
        ValMatrix frame;
        Mtx33 rot;
        ValVec3 ang;
        f32 roll;
        ValVec3 off;
        f32 bob;
        frame.Identity();
        bob = sin(3.1415927f * (boat.phase + gPhysicsTime));
        f32 now = gPhysicsTime;
        f32 s = sin(0.5f * (3.1415927f * (boat.phase + now)));
        roll = 0.017453292f * (6.0f * s);
        ang.x = roll;
        ang.y = 0.0f;
        ang.z = roll;
        Mat3FromEuler(&rot, ang);
        Mat3Mul(&frame.basis, &rot, &frame.basis);
        ValVec3& pos = frame.origin;
        pos.x += boat.pos.x;
        pos.y += boat.pos.y;
        pos.z += boat.pos.z;
        off.x = 0.0f;
        off.y = 0.5f + 0.6f * bob;
        off.z = 0.0f;
        pos.x += off.x;
        pos.y += off.y;
        pos.z += off.z;
        DrawWholeModel(boat.model, &frame);
    }
}

}  // extern "C"
