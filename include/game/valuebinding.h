#ifndef GAME_VALUEBINDING_H
#define GAME_VALUEBINDING_H
// A named value bound to an ArtAnimManager animation element. type: 1 text, 2 int (model mapping), 3 int/signal (dst),
// 4 model name, 5 scale (xform), as LoadArtAnim looks them up; a table ends with gBindingEnd.
#include "game/common.h"

struct ValVec4;

// Entry in a caller's art animation binding table. The name and type identify
// the value or object referenced by the pointer.
struct ValueBinding {
    // Zero ends the binding list. Lookup returns the first entry with the requested kind and exact name.
    s32 type;          // offset 0x0
    // Borrowed name. The art loader takes the first binding with both a matching type and a case-sensitive name.
    const char* name;  // offset 0x4
    // The bound value (a string, s32, model name or ValVec4, by type); LoadArtAnim takes it into the element.
    const void* ptr;         // offset 0x8
};

// One function for each type of value.
inline ValueBinding CreateCommandWithText(const char* name, const char* text) {
    ValueBinding command;
    command.type = 1;
    command.name = name;
    command.ptr = text;
    return command;
}

// Binds the model group number to an integer pointer with type 2. Drawing reads the current group through it.
inline ValueBinding MakeModelIntCmd(const char* name, s32* v) {
    ValueBinding command;
    command.type = 2;
    command.name = name;
    command.ptr = v;
    return command;
}

// Binds the named integer or signal destination to its pointer with binding type 3.
inline ValueBinding MakeIntCmd(const char* name, s32* v) {
    ValueBinding command;
    command.type = 3;
    command.name = name;
    command.ptr = v;
    return command;
}

// Makes a type 4 binding that points to the supplied model name.
inline ValueBinding MakeModelNameCmd(const char* name, const char* model) {
    ValueBinding command;
    command.type = 4;
    command.name = name;
    command.ptr = model;
    return command;
}

// Binds a type 5 transform by name. Art animation reads the first float as scale and the other three as position.
inline ValueBinding MakeVec4Cmd(const char* name, ValVec4* v) {
    ValueBinding command;
    command.type = 5;
    command.name = name;
    command.ptr = v;
    return command;
}

extern const ValueBinding gBindingEnd;

#endif
