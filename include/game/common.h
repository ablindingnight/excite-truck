#ifndef GAME_COMMON_H
#define GAME_COMMON_H
// Things every Excite Truck / Monster Games engine unit seems to share. Each unit's .sbss starts with
// an 8-byte object whose inline constructor links it into a global list, which
// suggests a header-level static; the real names are unknown.
#include <types.h>
#include "game/argb.h"
#include "game/valvec3.h"

class ModuleTag;
void RegisterModuleTag(ModuleTag* tag);

class ModuleTag {
public:
    ModuleTag(void) { RegisterModuleTag(this); }

    u8 flag;          // offset 0x0, set to '1'
    ModuleTag* next;  // offset 0x4
};

class ValueNode;

// A parsed .val file (root): its entries are ValueNodes. Slot names are guesses.
class ValueTable {
public:
    virtual ValueNode* FindChild(const char* name);  // 0x8
    virtual ValueNode* GetChild(int index);          // 0xC
    virtual int HasChild(const char* name);          // 0x10
};

// ValVec3: game/valvec3.h.

// A 2D point or vector (game/v2.h adds the constructors). ValPoint is its older name.
struct V2 {
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
};
typedef V2 ValPoint;

static inline ValPoint CopyValPoint(ValPoint point) {
    return point;
}

// The older name of Mat3 (valvec3.h): one class since the matrix merge of 2026-12-08.
typedef Mat3 MatRows;

// The game's 0x30 pose: the rotation (a Mat3: three rows), then the origin. A whole pose copies as 9 words then 3; a
// Mat3 alone copies a row at a time. Mat() is the rotation through a same-type cast: five lines that take the
// address of a local or global pose's rotation need it (gx Invert x2, namedcam, racerslot, soundmgr Ident; retail
// evidence, spelling unproven). Everywhere else write .basis.
struct ValMatrix {
    ValMatrix(void) {}
    MatRows basis;
    ValVec3 origin;
    // No rotation, at the origin.
    void Identity(void) {
        basis.x.x = 1.0f;
        basis.x.y = 0.0f;
        basis.x.z = 0.0f;
        basis.y.x = 0.0f;
        basis.y.y = 1.0f;
        basis.y.z = 0.0f;
        basis.z.x = 0.0f;
        basis.z.y = 0.0f;
        basis.z.z = 1.0f;
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
    }
    Mat3& Mat(void) { return *(Mat3*)&basis; }
    const Mat3& Mat(void) const { return *(const Mat3*)&basis; }
};

// The same pose with no constructor, for objects retail never constructs (globals and members of globals that a
// constructor would put in __sinit, e.g. interlude's camera poses).
struct PlainValMatrix {
    MatRows basis;
    ValVec3 origin;
    // No rotation, at the origin.
    void Identity(void) {
        basis.x.x = 1.0f;
        basis.x.y = 0.0f;
        basis.x.z = 0.0f;
        basis.y.x = 0.0f;
        basis.y.y = 1.0f;
        basis.y.z = 0.0f;
        basis.z.x = 0.0f;
        basis.z.y = 0.0f;
        basis.z.z = 1.0f;
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
    }
    Mat3& Mat(void) { return *(Mat3*)&basis; }
    const Mat3& Mat(void) const { return *(const Mat3*)&basis; }
};

// A node inside a .val table (an entry's key/value pairs).
class ValueNode {
public:
    virtual const char* GetName(void);                                // 0x8
    virtual int Has(const char* key);                                 // 0xC
    virtual int GetPair(int index, const char** key, const char** value);  // 0x10
    virtual const char* GetValue(const char* key);                    // 0x14
    virtual const char* GetString(const char* key, const char* def);  // 0x18
    virtual s32 GetIntValue(const char* key);                         // 0x1C
    virtual s32 GetInt(const char* key, s32 def);                     // 0x20
    virtual f32 GetFloat(const char* key);                            // 0x24
    virtual f32 GetFloat(const char* key, f32 def) { return Has(key) ? GetFloat(key) : def; }  // 0x28
    virtual s32 GetBoolValue(const char* key);                        // 0x2C (bool: "yes"/"true")
    virtual int GetBool(const char* key, int def);                    // 0x30
    virtual ValVec3 GetVec3(const char* key);                         // 0x34
    // GetVec3Or / GetPointOr take the default BY VALUE: every retail caller hands over a copy of it, never the
    // object itself (2026-11-17). A constructor temporary is the natural default (ValV3(0.0f, 0.0f, 0.0f)).
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);            // 0x38
    virtual ValPoint GetPoint(const char* key);                       // 0x3C (returned in r3:r4)
    virtual ValPoint GetPointOr(const char* key, ValPoint def);         // 0x40
    virtual ValMatrix GetMatrix(const char* key);                     // 0x44
    virtual ValMatrix GetMatrixOr(const char* key, const ValMatrix& def);  // 0x48
    virtual f32 GetReal(const char* key);                             // 0x4C (base64 float)
    virtual f32 GetRealOr(const char* key, f32 def);                    // 0x50
    virtual int GetEnum(const char* key, const char* names);          // 0x54
    virtual f32 GetScale(const char* key, f32 t);                     // 0x58
    virtual ValueNode* FindChild(const char* name);                   // 0x5C
    virtual ValueNode* GetChildAt(int index);                         // 0x60
    virtual u32 Checksum(void) { return 0; }                          // 0x64
};

#endif
