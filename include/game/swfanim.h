#ifndef GAME_SWFANIM_H
#define GAME_SWFANIM_H
// A loaded flash-style animation (swfanim.cpp; widgets' animation widget owns one). It spells out the
// built-in types: unsigned long for u32, unsigned char for u8.

struct Sw2;
struct Sw2Item;

// Tracks SW2 frames, timing and looping. UISW2Movie unloads even a
// borrowed animation, but deletes only the one it created.
class SwfAnim {
public:
    SwfAnim();
    ~SwfAnim();
    void DrawItem(const Sw2Item* item);
    void DrawFrame(unsigned long frame);
    void Reset();
    void LoadFile(const char* name);
    void Update();
    void Draw();
    void Load(const char* name);
    void Unload();

    unsigned long lastTime;  // offset 0x0
    unsigned char playing;   // offset 0x4
    unsigned char loop;      // offset 0x5
    // Current picture. A timed step past last wraps to first when looping and holds at last otherwise.
    unsigned long frame;     // offset 0x8
    // Reset and Load set the first frame to zero. Looping stays enabled, so Update wraps here past last.
    unsigned long first;     // offset 0xC
    // Inclusive end frame. Looping stays on, so advancing past this frame wraps to first. The hold branch is unused.
    unsigned long last;      // offset 0x10
    Sw2* data;               // offset 0x14
};

#endif
