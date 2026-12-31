#ifndef GAME_DYNOTEX_H
#define GAME_DYNOTEX_H

// A list of named textures drawn by id. gart.cpp allocates the entries under the tag "dynotex".
class DynoTex {
public:
    // DynoTex entry storing a resource name, texture and ID. Draw looks up the texture by ID.
    struct Entry {
        // For existing textures Add saves up to 32 name bytes plus a terminator. Draw looks up the ID instead.
        char name[0x24];  // offset 0x0
        // Texture handle for this id. Draw touches the first match and the destructor forgets each stored handle.
        long tex;         // offset 0x24
        // First matching ID selects and touches its texture. Missing resources add no entry, so a miss keeps current.
        int id;           // offset 0x28
    };

    DynoTex(int max, int flip);
    virtual ~DynoTex(void);
    void Add(int id, const char* name);
    void Draw(int id, int x, int y, int w, int h);

    // Allocated for max entries. Draw takes the first ID match. On a miss current stays -2, so nothing is drawn.
    Entry* entries;      // offset 0x4
    // Unread allocation count. Add advances count without checking this limit, and destruction clears it.
    int max;             // offset 0x8
    // Textures added (names whose resource exists); Draw finds them by id, the destructor forgets them.
    int count;           // offset 0xC
    // Fallback handle for an unmatched id. It stays at -2 here, so a miss draws nothing.
    long current;        // offset 0x10
    // Reverses the left and right U coordinates for a horizontal mirror. The cup event maps use mirror_mode.
    unsigned char flip;  // offset 0x14
};

#endif
