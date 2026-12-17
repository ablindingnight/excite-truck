#ifndef GAME_TRACKINST_H
#define GAME_TRACKINST_H
// A per-scene track-model instance (trackmod.cpp's lists, fabric's fabric instances, drone's drone managers):
// slot 0x0C steps it (the drone managers advance their pools, the fabric instances forward to their manager's
// Update), 0x14 draws it. Names unproven.
//
// Every slot is inline or pure (no key function), so each unit that builds an instance emits a weak table:
// trackmod's copy is the one the linker keeps, and the copies in fabric and drone stay as zero blocks.

class MList;  // mlist.cpp: the batched render list

class TrackInst {
public:
    virtual ~TrackInst(void) {}
    virtual void Update(MList* list) = 0;           // 0x0C
    virtual int DrawPass(void) { return -1; }     // 0x10: which of the list's five passes draws it
    virtual void Draw(MList* list) {}               // 0x14
};

#endif
