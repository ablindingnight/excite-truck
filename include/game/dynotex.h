#ifndef GAME_DYNOTEX_H
#define GAME_DYNOTEX_H

// A list of named textures drawn by id. gart.cpp allocates the entries under the tag "dynotex".
class DynoTex {
public:
    // DynoTex entry storing a resource name, texture and ID. Draw looks up the texture by ID.
    struct Entry {
        char name[0x24];  // offset 0x0
        long tex;         // offset 0x24
        int id;           // offset 0x28
    };

    DynoTex(int max, int flip);
    virtual ~DynoTex(void);
    void Add(int id, const char* name);
    void Draw(int id, int x, int y, int w, int h);

    // Allocated for max entries. Draw takes the first ID match. On a miss current stays -2, so nothing is drawn.
    Entry* entries;      // offset 0x4
    int max;             // offset 0x8
    int count;           // offset 0xC
    long current;        // offset 0x10
    unsigned char flip;  // offset 0x14
};

#endif
