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

    // Unused SW2 timer. After 1000 / fps milliseconds it would advance one frame and discard any excess time.
    unsigned long lastTime;  // offset 0x0
    // Reset leaves playback enabled whenever data is present. No US layout requests a SWF movie.
    unsigned char playing;   // offset 0x4
    // Unused SWF loop flag. Reset sets it so a frame past the end would wrap to the first frame.
    unsigned char loop;      // offset 0x5
    // Current picture. A timed step past last wraps to first when looping and holds at last otherwise.
    unsigned long frame;     // offset 0x8
    // No US layout builds an SW2 movie. Reset and Load would set the first frame of the loop to zero.
    unsigned long first;     // offset 0xC
    // Inclusive end frame. Looping stays on, so advancing past this frame wraps to first. The hold branch is unused.
    unsigned long last;      // offset 0x10
    // Unused: no US layout has an SW2 movie (widget kind 52). The "SWF2" resource, swapped in place on first load.
    Sw2* data;               // offset 0x14
};

#endif
