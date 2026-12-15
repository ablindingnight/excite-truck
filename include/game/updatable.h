#ifndef GAME_UPDATABLE_H
#define GAME_UPDATABLE_H
// An object updated every frame (updlist.cpp keeps the list): constructing one registers it, the destructor
// unregisters it. Some units' retail code saw other member forms (a pure or inline destructor); those keep
// their own declaration under __MWERKS__. Slot names unproven.
#include "game/common.h"

class Updatable;
extern "C" void RegisterUpdatable(Updatable* updatable);  // register (updlist.cpp)

class Updatable {
public:
    Updatable(void) { RegisterUpdatable(this); }
    virtual ~Updatable(void);
    virtual void Init(void) = 0;
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void End(void) = 0;
};

#endif
