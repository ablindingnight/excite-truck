#ifndef GAME_COMMON_H
#define GAME_COMMON_H
// Things every Excite Truck / Monster Games engine unit seems to share. Each unit's .sbss starts with
// an 8-byte object whose inline constructor links it into a global list, which
// suggests a header-level static.
#include <types.h>
#include <float.h>
#include "game/argb.h"
#include "game/valvec3.h"

// One physics tick is 1/59.94 s. A frame can run several ticks.
#define kFramesPerSecond 59.94f
#define kFrameTime (1.0f / kFramesPerSecond)
// Gravity in m/s^2.
#define kGravity 9.81f
// The cameras' usual field of view, in degrees (used as DegToRad(kDefaultFovDeg)).
#define kDefaultFovDeg 82.5f

class ModuleTag;

void RegisterModuleTag(ModuleTag* tag);

// Module tag inserted at the head of gModuleTags on construction.
class ModuleTag {
public:
    // Calls RegisterModuleTag to mark this unit with '1' and link it to the previous list head.
    ModuleTag(void) { RegisterModuleTag(this); }

    u8 flag;          // offset 0x0, set to '1'
    // Registration puts the new tag at the front and links it to the old head. Nothing walks the chain.
    ModuleTag* next;  // offset 0x4
};

class ValueNode;

// A parsed .val file (root): its entries are ValueNodes.
class ValueTable {
public:
    virtual ValueNode* FindChild(const char* name) = 0;  // 0x8
    virtual ValueNode* GetChild(int index) = 0;          // 0xC
    virtual int HasChild(const char* name) = 0;          // 0x10
};

// ValVec3: game/valvec3.h.

// A 2D point or vector (game/v2.h adds the constructors). ValPoint is its older name.
struct V2 {
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
};
typedef V2 ValPoint;

// The older name of Mat3 (valvec3.h): one class since the matrix merge of 2026-12-08.
typedef Mat3 MatRows;

// The game's 0x30 pose: the rotation (a Mat3: three rows), then the origin. A whole pose copies as 9 words then 3, a
// pose passed by value as 12 straight words, and a Mat3 alone a row at a time.
struct ValMatrix {
    // Leaves rotation and position unset. Call Identity to get an unrotated pose at the origin.
    ValMatrix(void) {}
    // The x row. aiobst's gap search calls it.
    ValVec3* Right(void) { return &rot.x; }
    Mat3 rot;   // offset 0x0
    RVec3 pos;  // offset 0x24
    // No rotation, at the origin.
    void Identity(void) {
        rot.Identity();
        pos.Set(0.0f, 0.0f, 0.0f);
    }
};

// A node inside a .val table (an entry's key/value pairs).
class ValueNode {
public:
    virtual const char* GetName(void);                                // 0x8
    virtual int Has(const char* key);                                 // 0xC
    virtual int GetPair(int index, const char** key, const char** value);  // 0x10
    virtual const char* GetValue(const char* key);                    // 0x14
    // 0x18
    virtual const char* GetString(const char* key, const char* def) {
        if (Has(key)) {
            return GetValue(key);
        }
        return def;
    }
    virtual s32 GetIntValue(const char* key);                         // 0x1C
    // 0x20
    virtual s32 GetInt(const char* key, s32 def) {
        if (Has(key)) {
            return GetIntValue(key);
        }
        return def;
    }
    virtual f32 GetFloat(const char* key);                            // 0x24
    // Looks up the float only when the node has the key, otherwise returning the supplied default.
    virtual f32 GetFloat(const char* key, f32 def) { return Has(key) ? GetFloat(key) : def; }  // 0x28
    virtual s32 GetBoolValue(const char* key);                        // 0x2C (bool: "yes"/"true")
    virtual int GetBool(const char* key, int def);                    // 0x30
    virtual ValVec3 GetVec3(const char* key);                         // 0x34
    // GetVec3Or / GetPointOr take the default by value: every caller hands over a copy of it, never the
    // object itself. A constructor temporary is the natural default (ValV3(0.0f, 0.0f, 0.0f)).
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);            // 0x38
    virtual ValPoint GetPoint(const char* key);                       // 0x3C
    virtual ValPoint GetPointOr(const char* key, ValPoint def);         // 0x40
    virtual ValMatrix GetMatrix(const char* key);                     // 0x44
    virtual ValMatrix GetMatrixOr(const char* key, const ValMatrix& def);  // 0x48
    virtual f32 GetReal(const char* key);                             // 0x4C (base64 float)
    virtual f32 GetRealOr(const char* key, f32 def);                    // 0x50
    virtual int GetEnum(const char* key, const char* names);          // 0x54
    virtual f32 GetScale(const char* key, f32 t);                     // 0x58
    virtual ValueNode* FindChild(const char* name);                   // 0x5C
    virtual ValueNode* GetChildAt(int index);                         // 0x60
    // Returns zero without hashing any values. No game caller asks for this checksum.
    virtual u32 Checksum(void) { return 0; }                          // 0x64
};

#endif
