#ifndef GAME_TRACKINST_H
#define GAME_TRACKINST_H
// A per-scene track-model instance (trackmod.cpp's lists, fabric's fabric instances, drone's drone managers):
// slot 0x0C steps it (the drone managers advance their pools, the fabric instances forward to their manager's
// Update), 0x14 draws it. Names unproven.
//
// Every slot is inline or pure (no key function), so each unit that builds an instance emits a weak table:
// trackmod's copy is the one the linker keeps, and the dead copies in fabric and drone stay as zero blocks (their
// .data is addressed from the section start, FACTS 2026-11-17 08:29; WEAK-TABLE-FIRST-DEFINITION-WINS), as in retail.

class TrackInst {
public:
    virtual ~TrackInst(void) {}
    virtual void Update(void* ctx) = 0;           // 0x0C
    virtual int DrawPass(void) { return -1; }     // 0x10: which of the list's five passes draws it
    virtual void Draw(void* ctx) {}               // 0x14
};

#endif
