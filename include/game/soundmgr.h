#ifndef GAME_SOUNDMGR_H
#define GAME_SOUNDMGR_H

// Sound manager lists and audio subsystem interface (soundmgr.cpp; drives Mixer and GameSound instances).
#include "game/common.h"
#include "game/bgobject.h"
#include "game/listener.h"

class Mixer;
class GameSound;
class Sound;

// A list of game sounds (the manager's 'all' list and one per sound class).
struct SoundList {
    SoundList(void);
    // Each class points into the same sound table. Inserting or removing a sound shifts the starts of later classes.
    GameSound** first;  // offset 0x0
    // Add and Remove update both the class count and the total. Allocation walks only this many sounds in each class.
    s32 count;          // offset 0x4
};

// The sound manager (soundmgr.cpp): a background object that each frame matches the game sounds (sound.cpp) to the
// mixer's voices by class budget and listener distance.
class SoundManager : public BgObject {
public:
    SoundManager(Mixer* mixer);
    virtual ~SoundManager(void);
    virtual void Update(void);

    int Throttle(void);
    void Process(void);
    void ClearOneShots(void);
    void ReapOneShots(void);
    void Allocate(void);
    void CheckPlaying(void);
    void SortClass(SoundList* sound_list);
    void SortClasses(void);
    void Check(void);
    void Add(GameSound* s);
    void Add2D(GameSound* s);
    void Add3D(GameSound* s);
    int IsPositional(int cls);
    void Remove(GameSound* sound);
    Sound* Create(const char* desc, int cls);
    Sound* Create2D(const char* desc, int cls);
    Sound* Create3D(const char* desc, int cls);
    void ReleaseSound(Sound* sound);
    void SetListener(const Listener& listener, int i);
    void SetListenerCount(s32 n);

    // Both mixers return 1 from Begin, so startup proceeds to the music buffer. Destruction clears this flag.
    u8 enabled;                 // offset 0x4
    // When set, only active UI sounds count toward requests for available voices.
    u8 primaryOnly;             // offset 0x5
    // Millisecond stamp of the last accepted update. A gap of exactly 16 ms still skips processing.
    s32 lastUpdate;             // offset 0x8
    // Every sound added: room for 0xF0, new in the constructor; Process and CheckPlaying walk it.
    SoundList all;              // offset 0xC
    // One slice of all per sound class (9): Add inserts at its class's first and moves the later classes up.
    SoundList classes[9];       // offset 0x14
    // Four listener slots start with the same identity transform and zero velocity. Only one starts active.
    Listener listeners[4];      // offset 0x5C
    // Listener count passed to both culling and the later sound step. The manager starts with one.
    s32 numListeners;           // offset 0x8C
    // Mixer supplied at construction. Begin sets enabled. The manager uses it to create sounds and calls End on
    // teardown.
    Mixer* mixer;               // offset 0x90
    // Room for 32 one-shot sounds, always empty: nothing adds one, so reaping and clearing find none.
    GameSound* oneShots[0x20];  // offset 0x94
    // Count stays zero because nothing adds one-shots. ReapOneShots would remove stopped sounds and shift the rest.
    s32 numOneShots;            // offset 0x114
};

#endif
