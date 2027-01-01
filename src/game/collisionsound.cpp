// Chooses crash sounds for trucks and other objects and sends physics messages for impacts, sparks
// and trails. Each has its own test. Even a hit too weak to make a sound can tell the race rules
// and the AI that two trucks touched.
// The two surfaces in either order select one of six sound groups. Unlisted pairs use general crashes.
// Each group cycles through its samples. A harder hit raises the volume up to a limit.
// The game rotates through 16 playback slots. Each remembers the two shapes in order and blocks
// another sound for that pair for half a physics second, unless the slot is reused sooner.
// Reversing the order can let the same crash sound again. A truck shape hitting the ground can have
// no second shape, so even a different ground surface can count as a repeat.
// A physics reset forgets those pairs and clears the truck trail counters. It leaves the rotation
// through sounds and slots alone. Sounds and collisions never reach replays: the call that records them does nothing.
// Talks to: sphcoll, phystask, sound, sparks, trail, amaster, deity, physreplay.
#include "game/raceopts.h"
#include "game/amaster.h"
#include "game/mem.h"
#include "game/physics.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/vec3_inl.h"
#include "game/trailevent.h"
#include "game/phystask.h"
#include "game/physreplay.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/mathutil.h"
#include "game/collisionsound.h"

#include "game/rigid.h"
#include "game/carbody.h"
#include "game/collshape.h"
#include "game/sound.h"
#include "game/deity.h"
#include "game/physmsg.h"

// One crash-sound slot: its 3D sound (which reads pos and vel by pointer), the two shapes it last played for,
// and when.
struct Entry {
    inline Entry(void);
    virtual inline ~Entry(void);
    // pos and vel are read by the 3D sound through pointers: Play sets pos to the contact point and vel to 0.
    ValVec3 pos, vel;
    // 3D sound made once per slot with the first table sound; Play rebinds its device to each pick.
    Sound3D* sound;
    // The two shapes it last played for, in order; IsRecent matches both to skip a repeat.
    const CollShape *shape1, *shape2;
    // gPhysicsTime of the last play, -5 while empty; IsRecent counts the pair for 0.5 s after it.
    float startTime;
};
struct SoundTuple;
struct SndPool {
    // This pool's count sounds from the table, made by InitializePools and freed by the destructor.
    SoundTuple* items;
    // NextSound returns items[index] and steps index, wrapping at count.
    int count, index;
};
struct Node {
    // PairKey of the two surface kinds (smaller in the high 16 bits); the tree is ordered by it.
    u32 key;
    // Pool NextSound takes a sound from for this pair.
    SndPool* pool;
    // Subtree of smaller keys, 0 when none.
    Node* left;
    // Subtree of larger keys, 0 when none.
    Node* right;
};
// Wrapper slot for one collision-sound table entry.
struct CollisionSoundSlot { Entry value; };
struct CollisionSoundManager {
    CollisionSoundManager(void);
    ~CollisionSoundManager(void);
    void ResetHistory(void);
    void InitializePools(void);
    void BuildTree(void);
    void InitializeSounds(void);
    void ClearEntries(void);
    int IsRecent(const CollShape* first, const CollShape* second);
    void Play(const RVec3* position, CollShape* first, CollShape* second, int secondSurface, float amplitude);
    Node* BuildSubtree(Node* part, int count);
    Node* FindNode(Node* node, u32 key);
    SoundTuple* NextSound(u32 key);
    // The six sound pools; NextSound falls back to pools[0] for a pair with no node.
    SndPool pools[6];
    // One node per gCollisionKeyInfo surface pair, sorted by key and linked into a search tree.
    Node nodes[43];
    Node* root;
    // The 16 sound slots Play takes in turn; IsRecent scans all of them.
    CollisionSoundSlot entries[16];
    // The slot Play uses next, 0 to 15; it moves on only when Rebind succeeds.
    int next;
};
#ifdef __MWERKS__  // the Wii sizes: the pointers make them larger on a 64-bit PC
typedef char EntrySize[(sizeof(Entry) == 0x2c) ? 1 : -1];
typedef char ManagerSize[(sizeof(CollisionSoundManager) == 0x5c0) ? 1 : -1];
#endif
// A row of the collision sound table: name is its .sfx file, which Play rebinds a slot to when its turn comes.
struct SoundInfo {
    const char* name;
    // Pool 0 to 5 of this row; InitializePools needs the rows grouped by pool, in rising pool order.
    int pool;
    // Volume scale: Play multiplies the contact amplitude by it and caps the result at 1.
    float gain;
};
struct SoundTuple {
    // The .sfx file name copied from the table row; Play rebinds the slot to it.
    const char* name;
    // Volume scale from the table row: Play multiplies the contact amplitude by it, capped at 1.
    float gain;
};
struct KeyInfo {
    int pool, first, second;  // {pool, surface, surface}
};

extern const KeyInfo gCollisionKeyInfo[43];
extern int gLastTrailFrame[kRaceCarSlots];
extern CollisionSoundManager* gCollisionSoundManagerPtr;




struct SoundMessage {
    // 1234 at the only construction; nothing reads the message, as PhysReplayRecordMessage is empty.
    int type;
    // Contact position; never read, as PhysReplayRecordMessage is empty.
    RVec3 position;
    // Contact amplitude (0.3 to 1); never read, as PhysReplayRecordMessage is empty.
    float amplitude;

    // Stores code, position and gain for a collision sound replay message. The recording function is empty.
    SoundMessage(int code, RVec3 p, float gain) : position(p), amplitude(gain) {
        type = code;
    }
};
typedef char SoundMessageSize[(sizeof(SoundMessage) == 0x14) ? 1 : -1];
int CompareNodeKeys(const Node* a, const Node* b);

// Tests surface tags in either order, car (109) against ground type 1 or wall (110).
int IsCarAgainstSparkSurface(const CollShape* self, int otherSurface) {
    int result = 0;
    int kinds[2];
    kinds[0] = self->surface;
    int selected = -1;
    kinds[1] = otherSurface;
    if (kinds[0] == kSurfaceCar)
        selected = 0;
    else if (kinds[1] == kSurfaceCar)
        selected = 1;
    if (selected != -1) switch (kinds[!selected]) {
            case 1:
            case 110:
                result = 1;
                break;
        }
    return result;
}

// The car that owns this shape, or 0 when the shape belongs to something else.
CarBody* GetCarBodyFromContact(CollShape* self) {
    CollVolume* owner = self->owner;
    if (owner && IsCar(owner)) {
        return static_cast<CarBody*>(owner);
    }
    return 0;
}

// Replay handler for recorded sound messages: nothing to play, just skips the 0x14 bytes of the record.
s32 SkipCollisionSoundEvent(u8*, s32) {
    return 0x14;
}

// Replay handler for recorded collisions: queues the message again and skips its bytes.
int SendCollisionMessage(const CollisionMessage* input) {
    CollisionMessage message = *input;
    AppendPhysMsg(kPhysMsgImpact, &message, sizeof(message));
    return sizeof(message);
}

// DUMP_DATA gCollisionSoundInfo {cstr,s32,f32}
extern const SoundInfo gCollisionSoundInfo[13]={
#include "dumpdata/gCollisionSoundInfo.inc"
};
// Creates the manager and hooks the replay events for collision sounds and collision messages.
// Nothing records these messages: PhysReplayRecordMessage is empty, so the handlers never run.
void InitializeCollisionSoundManager() {
    CollisionSoundManager* manager = new ("CollisionSoundMan") CollisionSoundManager;
    gCollisionSoundManagerPtr = manager;
    PhysReplayInstallEventHandler(kReplaySound, SkipCollisionSoundEvent);
    PhysReplayInstallEventHandler(kReplayCollision, (ReplayEventHandler)SendCollisionMessage);
}

// Clears collision sound history and zeros the last trail frame for every car slot.
void ResetCollisionSounds() {
    gCollisionSoundManagerPtr->ResetHistory();
    memset(gLastTrailFrame, 0, sizeof(gLastTrailFrame));
}

// If the first shape lacks an owner, swap the shapes, reverse impulse and normal and take the second
// surface from the new second shape if present. Count a missing or unowned second shape as stationary.
// For an impact message the first shape must belong to a truck and the second surface must be below 8
// (ground), rubber (107), car (109) or wall (110). The impulse along the normal must exceed 5000 in
// magnitude and relative speed at contact must exceed 8 metres per second. For a second truck, keep
// the impulse and normal but reverse the average contact velocity sent to the first.
// Sparks require the first shape's contact point to move faster than 5 metres per second, with one surface
// tagged car (109) and the other ground type 1 or wall (110). Send the first owner's material hint and the
// truck index, or -1 if the first owner is not a truck.
// For trails, a truck on the first side gets one attempt per physics frame on ground, starting after frame 0.
// With a truck first and a car tag second, report contact to the race and to the AI if present,
// regardless of impact strength.
// The sound test below needs no truck. Only a wall tag on the second side scales its impulse by 0.65.
void ProcessCollisionResponse(CollShape* first, CollShape* second, const RVec3& position, const RVec3& impulseIn,
                              const RVec3& normalIn, int secondSurface) {
    RVec3 impulse = impulseIn;
    RVec3 normal = normalIn;
    if (!first->owner) {
        CollShape* temp = first;
        first = second;
        second = temp;
        ScaleVector(&impulse, impulse, -1.0f);
        ScaleVector(&normal, normal, -1.0f);
        if (second) secondSurface = second->surface;
    }
    RVec3 firstVelocity, relative, secondVelocity;
    first->Body()->VelAt(&firstVelocity, &position);
    if (second && second->owner) {
        second->Body()->VelAt(&secondVelocity, &position);
    } else {
        secondVelocity.x = 0.0f;
        secondVelocity.y = 0.0f;
        secondVelocity.z = 0.0f;
    }
    SubtractVec3(&relative, firstVelocity, secondVelocity);
    float impact = PSVECDotProduct(&normal, &impulse);
    bool allowed = true;
    int special = 0;
    u32 offset = (u32)secondSurface - 107u;
    if (offset <= 3u) {
        if ((1u << offset) & 13u) special = 1;
    }
    if (!special && secondSurface >= 8) allowed = false;
    CarBody* firstCar = GetCarBodyFromContact(first);
    if (firstCar && allowed && Sq(impact) > 25000000.0f && GetVec3SquaredLength(relative) > 64.0f) {
        CarBody* secondCar = second ? GetCarBodyFromContact(second) : 0;
        CollisionMessage message;
        ScaleVector(&message.velocity, firstVelocity, 0.5f);
        AddScaledVec3(&message.velocity, message.velocity, secondVelocity, 0.5f);
        message.impulse = impulse;
        message.position = position;
        message.normal = normal;
        message.kind = secondSurface;
        message.car = firstCar->index;
        AppendPhysMsg(kPhysMsgImpact, &message, sizeof(message));
        CollisionMessage queued = message;
        PhysReplayRecordMessage(kReplayCollision, &queued, sizeof(queued));
        if (secondCar) {
            ScaleVector(&message.velocity, message.velocity, -1.0f);
            message.car = secondCar->index;
            AppendPhysMsg(kPhysMsgImpact, &message, sizeof(message));
            CollisionMessage queuedOther = message;
            PhysReplayRecordMessage(kReplayCollision, &queuedOther, sizeof(queuedOther));
        }
    }
    if (GetVec3SquaredLength(firstVelocity) > 25.0f && IsCarAgainstSparkSurface(first, secondSurface)) {
        SurfaceMessage surface;
        surface.position = position;
        surface.velocity = firstVelocity;
        surface.material = first->owner->hint[0];
        surface.car = firstCar ? firstCar->index : -1;
        AppendPhysMsg(kPhysMsgSpark, &surface, sizeof(surface));
    }
    if (firstCar && secondSurface < 8 && gLastTrailFrame[firstCar->index] < gPhysicsFrame) {
        TrailEvent effect;
        effect.pos = position;
        effect.vel = firstVelocity;
        effect.dir = normal;
        effect.force = impact;
        effect.who = firstCar->index;
        effect.surface = secondSurface;
        AppendPhysMsg(kPhysMsgTrailSurface, &effect, sizeof(effect));
        gLastTrailFrame[firstCar->index] = gPhysicsFrame;
    }
    if (firstCar && secondSurface == kSurfaceCar) {
        CarBody* other = GetCarBodyFromContact(second);
        HandleCarContact(firstCar, other, &position, &impulse);
        NotifyDeityCarContact(firstCar, other, &position, &impulse);
    }
    RVec3 soundImpulse;
    if (secondSurface == 110)
        ScaleVector(&soundImpulse, impulse, 0.65f);
    else
        soundImpulse = impulse;
    if (!gCollisionSoundManagerPtr->IsRecent(first, second)) {
        // Request a sound above 500. Amplitude rises from 0.3 by 0.7 times the ratio of the
        // adjusted impulse length to 35000, topping out at 1.
        bool loud = GetVec3SquaredLength(soundImpulse) > 250000.0f;
        if (loud) {
            float magnitude = PSVECMag(&soundImpulse);
            float capped = MinF(35000.0f, magnitude);
            float amplitude = 0.3f + 0.7f * (capped / 35000.0f);
            SoundMessage message(1234, position, amplitude);
            PhysReplayRecordMessage(kReplaySound, &message, sizeof(message));
            gCollisionSoundManagerPtr->Play(&position, first, second, secondSurface, amplitude);
        }
    }
}

// Empty. BoxSphereShape::CollideGround calls it on a surface 7 hit when the shape's in_water flag is clear.
void CollisionSoundWaterEntry(CollShape* shape, const RVec3* at, const RVec3* velocity) {}

// Removes the two replay handlers and frees the manager.
void UninstallCollisionSoundHandlers() {
    PhysReplayUninstallEventHandler(SkipCollisionSoundEvent);
    PhysReplayUninstallEventHandler((ReplayEventHandler)SendCollisionMessage);
    delete gCollisionSoundManagerPtr;
    gCollisionSoundManagerPtr = 0;
}

// Starts with the position and velocity at 0 and no sound.
inline Entry::Entry(void) {
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    vel.x = 0.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;
    sound = 0;
}
// Deletes the sound, if any.
inline Entry::~Entry(void) {
    if (sound) {
        delete sound;
        sound = 0;
    }
}

// Builds the sound pools, the lookup tree over material pairs, and the 16 reusable sound slots.
CollisionSoundManager::CollisionSoundManager(void) {
    InitializePools();
    BuildTree();
    InitializeSounds();
}


// Deletes the item arrays for all six collision sound pools.
CollisionSoundManager::~CollisionSoundManager(void) {
    for (int i = 0; i < 6; i++)
        delete[] pools[i].items;
}

// Resets all 16 collision history entries by clearing both shapes and setting each start time to -5.
void CollisionSoundManager::ResetHistory(void) {
    ClearEntries();
}

// True while a slot still holds this ordered pair from less than half a physics second ago.
int CollisionSoundManager::IsRecent(const CollShape* first, const CollShape* second) {
    CollisionSoundSlot* entry = entries;
    int found = 0;
    for (int i = 0; found == 0 && i < 16; i++) {
        found = entry->value.shape1 == first && entry->value.shape2 == second &&
                entry->value.startTime > gPhysicsTime - 0.5f;
        entry++;
    }
    return found;
}

// A key for an unordered pair of surface kinds: the smaller kind in the high 16 bits. Unknown kinds give -1.
inline u32 PairKey(int first, int second) {
    if (first < 0 || second < 0) return (u32)-1;
    if (first < second) return (first << 16) | (second & 0xffff);
    return (second << 16) | (first & 0xffff);
}

// Take the next sound for the surface pair even if the device cannot switch to it. Stop any unfinished
// sound in the chosen slot first. Only a successful switch records the pair, requests playback at the
// contact point and advances to the next slot. Volume is amplitude times sample gain, capped at 1.
void CollisionSoundManager::Play(const RVec3* position, CollShape* first, CollShape* second, int secondSurface,
                                 float amplitude) {
    u32 key = PairKey(first->surface, secondSurface);
    SoundTuple* choice = NextSound(key);
    Entry* entry = &entries[next].value;
    const char* name = choice->name;
    Sound* device = entry->sound->dev;
    if (device->State() != 3) device->Stop();
    if (device->Rebind(name)) {
        entry->shape1 = first;
        entry->shape2 = second;
        entry->startTime = gPhysicsTime;
        float gain = MinF(1.0f, amplitude * choice->gain);
        entry->vel = RVec3(0.0f, 0.0f, 0.0f);
        entry->pos.x = position->x;
        entry->pos.y = position->y;
        entry->pos.z = position->z;
        if (entry->sound) {
            entry->sound->SetVolume(gain);
            entry->sound->Play();
        }
        next = (next + 1) % 16;
    }
}

// Splits the sound table into 6 pools of consecutive entries that share a pool number; every pool must have a sound.
void CollisionSoundManager::InitializePools(void) {
    int pool = 0;
    unsigned int at = 0;
    for (; pool < 6; pool++) {
        int first = at;
        while (at < 13 && gCollisionSoundInfo[at].pool == pool)
            at++;
        int count = at - first;
        if (count < 1) GamePanic("collide: sound pool %d is empty!", pool);
        pools[pool].items = new ("sound pool") SoundTuple[count];
        pools[pool].count = count;
        pools[pool].index = 0;
        for (int i = 0; i < count; i++) {
            SoundTuple* item = pools[pool].items + i;
            item->name = gCollisionSoundInfo[first + i].name;
            item->gain = gCollisionSoundInfo[first + i].gain;
        }
    }
}

// Sorts the 43 material-pair entries by key and links them into a balanced binary search tree.
void CollisionSoundManager::BuildTree(void) {
    for (int i = 0; i < 43; i++) {
        nodes[i].key = PairKey(gCollisionKeyInfo[i].first, gCollisionKeyInfo[i].second);
        nodes[i].pool = pools + gCollisionKeyInfo[i].pool;
        nodes[i].left = 0;
        nodes[i].right = 0;
    }
    qsort(nodes, 43, sizeof(Node), (int (*)(const void*, const void*))CompareNodeKeys);
    root = BuildSubtree(nodes, 43);
}

// Creates the 16 3D sound slots with no pair assigned (startTime -5 so nothing counts as recent).
void CollisionSoundManager::InitializeSounds(void) {
    const char* name = gCollisionSoundInfo[0].name;
    for (int i = 0; i < 16; i++) {
        Entry* entry = &entries[i].value;
        entry->sound = Create3DSound(name, kSndClassCrash, &entry->vel, &entry->pos);
        entry->shape1 = 0;
        entry->shape2 = 0;
        entry->startTime = -5.0f;
    }
    next = 0;
}

// Sets shape1 and shape2 of the 16 entries to 0 and their startTime to -5 (position, velocity and sounds are kept).
void CollisionSoundManager::ClearEntries(void) {
    for (int i = 0; i < 16; i++) {
        entries[i].value.shape1 = 0;
        entries[i].value.shape2 = 0;
        entries[i].value.startTime = -5.0f;
    }
}

// Orders nodes by key; two nodes with the same key are a fatal error.
int CompareNodeKeys(const Node* a, const Node* b) {
    if (a->key < b->key) return -1;
    if (a->key > b->key) return 1;
    GamePanic("collide: tree nodes can't have the same key");
    return 0;
}

// Links the sorted nodes into a balanced tree, taking the middle node as the root of each part; returns the root.
Node* CollisionSoundManager::BuildSubtree(Node* part, int count) {
    if (count == 1) return part;
    int middle = count / 2;
    if (middle > 0) part[middle].left = BuildSubtree(part, middle);
    int remaining = count - middle - 1;
    if (remaining > 0) part[middle].right = BuildSubtree(part + middle + 1, remaining);
    return part + middle;
}

// Searches the tree from node (node included) for the key; NULL when it is not there.
Node* CollisionSoundManager::FindNode(Node* node, u32 key) {
    if (key < node->key) {
        if (node->left) return FindNode(node->left, key);
        return 0;
    }
    if (key > node->key) {
        if (node->right) return FindNode(node->right, key);
        return 0;
    }
    return node;
}

// Finds the pool for this pair key (pool 0 when the pair has none) and returns its next sound in rotation.
SoundTuple* CollisionSoundManager::NextSound(u32 key) {
    SndPool* pool = &pools[0];
    Node* node = FindNode(root, key);
    if (node) {
        pool = node->pool;
    }
    SoundTuple* result = pool->items + pool->index;
    pool->index = (pool->index + 1) % pool->count;
    return result;
}

// Surface pair -> sound pool.
// DUMP_DATA gCollisionKeyInfo {s32,s32,s32}
extern const KeyInfo gCollisionKeyInfo[43]={
#include "dumpdata/gCollisionKeyInfo.inc"
};

int gLastTrailFrame[kRaceCarSlots];
CollisionSoundManager* gCollisionSoundManagerPtr;
