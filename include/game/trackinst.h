#ifndef GAME_TRACKINST_H
#define GAME_TRACKINST_H
// A per-scene track-model instance (trackmod.cpp's lists, fabric's fabric instances, drone's drone managers):
// slot 0x0C steps it (the drone managers advance their pools, the fabric instances forward to their manager's
// Update), 0x14 draws it.

class MList;  // mlist.cpp: the batched render list

// An object on an MList. The list updates these objects and sorts them by draw pass.
class TrackInst {
public:
    // Unused track instance destructor. Leaves instance storage such as RotList's rotation array to derived classes.
    virtual ~TrackInst(void) {}
    virtual void Update(MList* list) = 0;           // 0x0C
    // Returns -1, excluding rotation and facing-test instances from all five draw passes in the unused track graph.
    virtual int DrawPass(void) { return -1; }     // 0x10: which of the list's five passes draws it
    // Unused draw hook. No track graph ships and the default pass of -1 excludes these instances even with a graph.
    virtual void Draw(MList* list) {}               // 0x14
};

#endif
