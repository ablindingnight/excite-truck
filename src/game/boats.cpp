// Background boats (0x802C2298-0x802C26F0): reads boat models and positions from _boat.val and
// draws them bobbing and rolling. Names are guesses apart from the value keys.
#include "game/common.h"
#include "game/mtx33.h"
#include "game/arrayref.h"
#include "game/math_types.h"

extern "C" {
ValueTable* TryLoadValueTable(const char* name);  // load value file, quiet
void FreeValueTable(ValueTable* t);
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
s32 mrModelLoad(const char* name, int a, int b);
void mrModelUnload(s32 model);
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
void DrawWholeModel(s32 model, const ValMatrix* m);
double sin(double x);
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

ModuleTag lbl_8055FB58;
BoatList lbl_804C109C;

extern "C" {

void LoadBoatData(void) {
    ValueTable* t;
    lbl_804C109C.count = 0;
    t = TryLoadValueTable("_boat.val");
    if (t) {
        ValueNode* boats = t->FindChild("boats");
        char name[32];
        int i = 0;
        ValueNode* node;
        SafeSprintf(name, sizeof(name), "boat%d", i++);
        node = boats->FindChild(name);
        while (node) {
            Boat* b = lbl_804C109C.Next();
            b->model = mrModelLoad(node->GetValue("model"), 0, 0);
            b->pos = node->GetVec3("pt");
            b->phase = GetRandomFloatInRange(0, 0.0f, 10.0f);
            SafeSprintf(name, sizeof(name), "boat%d", i++);
            node = boats->FindChild(name);
        }
        FreeValueTable(t);
    }
}

void UnloadBoatModels(void) {
    int i;
    for (i = 0; i < lbl_804C109C.count; i++) {
        mrModelUnload(lbl_804C109C.data[i].model);
    }
    lbl_804C109C.count = 0;
}

void UpdateBoatTransforms(void) {
    for (int i = 0; i < lbl_804C109C.count; i++) {
        Boat b = lbl_804C109C.data[i];
        ValMatrix m;
        Mtx33 rot;
        ValVec3 ang;
        f32 roll;
        ValVec3 off;
        f32 bob;
        m.basis[0].x = 1.0f;
        m.basis[0].y = 0.0f;
        m.basis[0].z = 0.0f;
        m.basis[1].x = 0.0f;
        m.basis[1].y = 1.0f;
        m.basis[1].z = 0.0f;
        m.basis[2].x = 0.0f;
        m.basis[2].y = 0.0f;
        m.basis[2].z = 1.0f;
        m.origin.x = 0.0f;
        m.origin.y = 0.0f;
        m.origin.z = 0.0f;
        bob = sin(3.1415927f * (b.phase + gPhysicsTime));
        f32 now = gPhysicsTime;
        f32 s = sin(0.5f * (3.1415927f * (b.phase + now)));
        roll = 0.017453292f * (6.0f * s);
        ang.x = roll;
        ang.y = 0.0f;
        ang.z = roll;
        Mat3FromEuler((Mat3*)&rot, (const Vec3*)&ang);
        Mat3Mul((Mat3*)&m, (const Mat3*)&rot, (const Mat3*)&m);
        ValVec3& pos = m.origin;
        pos.x += b.pos.x;
        pos.y += b.pos.y;
        pos.z += b.pos.z;
        off.x = 0.0f;
        off.y = 0.5f + 0.6f * bob;
        off.z = 0.0f;
        pos.x += off.x;
        pos.y += off.y;
        pos.z += off.z;
        DrawWholeModel(b.model, &m);
    }
}

}  // extern "C"
