#ifndef GAME_PRELOAD_H
#define GAME_PRELOAD_H
// Tree shadows and Ring Challenge ground markings share one list. A separate list sets the order
// in which the game asks each job to count its entries, then to add them once space is available.
// Each job has three operations in its table. The tree and Ring Challenge jobs each supply their own
// count and load operations. The third operation destroys the job and removes it from the list.
// The word just after the base class table is padding.
#include "game/common.h"

// A job joins the loading order when created and leaves when destroyed.
class Preloader {
public:
    // The job that follows this one in both passes.
    Preloader* next;  // offset 0x0

    Preloader(void);
    virtual s32 Size(void) = 0;  // 0x08
    virtual void Load(void) = 0;  // 0x0C
    virtual ~Preloader(void);     // 0x10
};

void LoadAllPreloaders(void);
void ResetPreloaders(void);

#endif
