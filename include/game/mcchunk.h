#ifndef GAME_MCCHUNK_H
#define GAME_MCCHUNK_H

// The event MemCardSystemLoad / MemCardSystemSave (mcsys.cpp) pass to an AddMemCardChunk callback:
// before and after a chunk is copied in, once for all chunks when the load failed with any chunk missing,
// and before and after a chunk is copied out. Some callbacks also handle 5, which mcsys.cpp never sends.
enum MemCardChunkEvent {
    kChunkPreLoad = 0,
    kChunkLoaded = 1,
    kChunkNotLoaded = 2,
    kChunkPreSave = 3,
    kChunkSaved = 4
};

#endif
