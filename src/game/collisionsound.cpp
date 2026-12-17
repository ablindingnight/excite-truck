// Collision sounds and their replay messages (0x801B32C8-0x801B45E0).
// "CollisionSoundMan": picks and plays crash and scrape sounds from contacts, from pooled sound slots,
// and registers replay message handlers so they replay too.
// Talks to: sound, physreplay, deity, carbody.
#include "game/raceopts.h"
#include "game/amaster.h"
#include "game/mem.h"
#include "game/physics.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/common.h"
#include "game/trailevent.h"
#include "game/phystask.h"
#include "game/physreplay.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/mathutil.h"

#include "game/rigid.h"
#include "game/carbody.h"
#include "game/collshape.h"
#include "game/sound.h"

// A collision-sound value (vtable lbl_80335DAC; class name unproven).
struct Entry {
    inline Entry(void);  // inline member constructor
    virtual inline ~Entry(void);
    ValVec3 pos, vel;
    Sound3D* sound;
    const CollShape *key1, *key2;
    float time;
};
struct SoundTuple;
struct SndPool {
    SoundTuple* items;
    int count, index;
};
struct Node {
    u32 key;
    SndPool* pool;
    Node* left;
    Node* right;
};
// PROVISIONAL natural containment hypothesis; original type names unknown.
struct CollisionSoundSlot { Entry value; };
struct CollisionSoundManager {
    CollisionSoundManager(void);
    ~CollisionSoundManager(void);
    SndPool pools[6];
    Node nodes[43];
    Node* root;
    CollisionSoundSlot entries[16];
    int next;
};
typedef char EntrySize[(sizeof(Entry) == 0x2c) ? 1 : -1];
typedef char ManagerSize[(sizeof(CollisionSoundManager) == 0x5c0) ? 1 : -1];
struct SoundInfo {
    const char* name;
    int pool;
    float gain;
};
struct SoundTuple {
    const char* name;
    float gain;
};
struct KeyInfo {
    u32 Key(void) const;
    int pool, first, second;
};

extern "C" {
extern const SoundInfo gCollisionSoundInfo[13];
extern const KeyInfo gCollisionKeyInfo[43];


void __destroy_arr(void*, void*, int, int);
void qsort(void*, unsigned long, unsigned long, int (*)(const void*, const void*));
extern int gCollisionEffectFrames[kRaceCarSlots];
extern CollisionSoundManager* gCollisionSoundManagerPtr;

void __construct_array(void*, void*, void*, int, int);

void ResetCollisionSoundHistory(CollisionSoundManager* self);
void InitializeSoundPools(CollisionSoundManager* self);
void BuildCollisionSoundTree(CollisionSoundManager* self);
void InitializeCollisionSounds(CollisionSoundManager* self);
void ClearCollisionEntries(CollisionSoundManager* self);
Node* FindNodeByKey(CollisionSoundManager* self, Node* node, u32 key);


struct SoundMessage {
    int type;
    RVec3 position;
    float amplitude;

    SoundMessage(int code, RVec3 p, float gain) : position(p), amplitude(gain) {
        type = code;
    }
};
typedef char SoundMessageSize[(sizeof(SoundMessage) == 0x14) ? 1 : -1];
void PhysReplayRecordMessage(int, const void*, int);
void NotifyDeityCarContact(CarBody*, CarBody*, const RVec3*, const RVec3*);
int IsCollisionSoundRecent(CollisionSoundManager* self, const CollShape* first, const CollShape* second);
void PlayCollisionSound(CollisionSoundManager* self, const RVec3* position, CollShape* first, CollShape* second,
                        int secondKind, float amplitude);
int CompareNodeKeys(const Node* a, const Node* b);
Node* BuildCollisionSoundSubtree(CollisionSoundManager* self, Node* nodes, int count);
SoundTuple* NextCollisionSound(CollisionSoundManager* self, u32 key);
inline void ScaleVInto(const RVec3& p, float f, RVec3& result) {
    result.x = p.x * f;
    result.y = p.y * f;
    result.z = p.z * f;
}

int IsCarAgainstWorld(const CollShape* self, int kind) {
    int result = 0;
    int kinds[2];
    kinds[0] = self->surface;
    int selected = -1;
    kinds[1] = kind;
    if (kinds[0] == 109)
        selected = 0;
    else if (kinds[1] == 109)
        selected = 1;
    if (selected != -1) switch (kinds[!selected]) {
            case 1:
            case 110:
                result = 1;
                break;
        }
    return result;
}

CarBody* GetCarBodyFromContact(CollShape* self) {
    CollVolume* owner = self->owner;
    if (owner && IsCar(owner)) {
        return static_cast<CarBody*>(owner);
    }
    return 0;
}

s32 SkipCollisionSoundEvent(u8*, s32) {
    return 0x14;
}

int SendCollisionMessage(const CollisionMessage* input) {
    CollisionMessage message = *input;
    AppendPhysMsg(1, &message, sizeof(message));
    return sizeof(message);
}

// DUMP_DATA gCollisionSoundInfo {cstr,s32,f32}
extern const SoundInfo gCollisionSoundInfo[13]={
#include "dumpdata/gCollisionSoundInfo.inc"
};
void InitializeCollisionSoundManager() {
    CollisionSoundManager* manager = new ("CollisionSoundMan") CollisionSoundManager;
    gCollisionSoundManagerPtr = manager;
    SetEventHandler(kReplaySound, SkipCollisionSoundEvent);
    SetEventHandler(kReplayCollision, (ReplayEventHandler)SendCollisionMessage);
}

void ResetCollisionSounds() {
    ResetCollisionSoundHistory(gCollisionSoundManagerPtr);
    memset(gCollisionEffectFrames, 0, 0x20);
}

void ProcessCollisionResponse(CollShape* first, CollShape* second, const RVec3& position, const RVec3& inputA,
                              const RVec3& inputB, int kind) {
    RVec3 vectorA = inputA;
    RVec3 vectorB = inputB;
    if (!first->owner) {
        CollShape* temp = first;
        first = second;
        second = temp;
        ScaleVInto(vectorA, -1.0f, vectorA);
        ScaleVInto(vectorB, -1.0f, vectorB);
        if (second) kind = second->surface;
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
    relative.x = firstVelocity.x - secondVelocity.x;
    relative.y = firstVelocity.y - secondVelocity.y;
    relative.z = firstVelocity.z - secondVelocity.z;
    float impact = PSVECDotProduct(&vectorB, &vectorA);
    bool allowed = true;
    int special = 0;
    u32 offset = (u32)kind - 107u;
    if (offset <= 3u) {
        if ((1u << offset) & 13u) special = 1;
    }
    if (!special && kind >= 8) allowed = false;
    CarBody* firstCar = GetCarBodyFromContact(first);
    if (firstCar && allowed && impact * impact > 25000000.0f && PSVECDotProduct(&relative, &relative) > 64.0f) {
        CarBody* secondCar = second ? GetCarBodyFromContact(second) : 0;
        CollisionMessage message;
        float ay;
        float ax;
        float bx;
        float sumy;
        float by;
        float bz;
        float sumx;
        float az;
        float sumz;
        float firstX = firstVelocity.x;
        float half = 0.5f;
        ax = firstX * half;
        ay = firstVelocity.y * half;
        az = firstVelocity.z * half;
        bx = secondVelocity.x * half;
        by = secondVelocity.y * half;
        bz = secondVelocity.z * half;
        sumx = ax + bx;
        sumy = ay + by;
        sumz = az + bz;
        message.velocity.x = sumx;
        message.velocity.y = sumy;
        message.velocity.z = sumz;
        message.vectorA = vectorA;
        message.position = position;
        message.vectorB = vectorB;
        message.kind = kind;
        message.car = firstCar->index;
        AppendPhysMsg(1, &message, 0x38);
        CollisionMessage queued = message;
        PhysReplayRecordMessage(kReplayCollision, &queued, 0x38);
        if (secondCar) {
            ScaleVInto(message.velocity, -1.0f, message.velocity);
            message.car = secondCar->index;
            AppendPhysMsg(1, &message, 0x38);
            CollisionMessage queuedOther = message;
            PhysReplayRecordMessage(kReplayCollision, &queuedOther, 0x38);
        }
    }
    if (PSVECDotProduct(&firstVelocity, &firstVelocity) > 25.0f && IsCarAgainstWorld(first, kind)) {
        SurfaceMessage surface;
        surface.position = position;
        surface.velocity = firstVelocity;
        surface.material = first->owner->hint[0];
        surface.car = firstCar ? firstCar->index : -1;
        AppendPhysMsg(0, &surface, 0x20);
    }
    if (firstCar && kind < 8 && gCollisionEffectFrames[firstCar->index] < gPhysicsFrame) {
        TrailEvent effect;
        effect.pos = position;
        effect.vel = firstVelocity;
        effect.dir = vectorB;
        effect.force = impact;
        effect.who = firstCar->index;
        effect.surface = kind;
        AppendPhysMsg(5, &effect, 0x30);
        gCollisionEffectFrames[firstCar->index] = gPhysicsFrame;
    }
    if (firstCar && kind == 109) {
        CarBody* other = GetCarBodyFromContact(second);
        HandleCarContact(firstCar, other, &position, &vectorA);
        NotifyDeityCarContact(firstCar, other, &position, &vectorA);
    }
    RVec3 magnitudeVector;
    if (kind == 110)
        ScaleVInto(vectorA, 0.65f, magnitudeVector);
    else
        magnitudeVector = vectorA;
    if (!IsCollisionSoundRecent(gCollisionSoundManagerPtr, first, second)) {
        bool loud = PSVECDotProduct(&magnitudeVector, &magnitudeVector) > 250000.0f;
        if (loud) {
            float magnitude = PSVECMag(&magnitudeVector);
            float capped = MinF(35000.0f, magnitude);
            float amplitude = 0.3f + 0.7f * (capped / 35000.0f);
            SoundMessage message(1234, position, amplitude);
            PhysReplayRecordMessage(kReplaySound, &message, 0x14);
            PlayCollisionSound(gCollisionSoundManagerPtr, &position, first, second, kind, amplitude);
        }
    }
}

void CollisionSoundWaterEntry(CollShape* shape, const RVec3* at, const RVec3* velocity) {}

void UninstallCollisionSoundHandlers() {
    PhysReplayUninstallEventHandler(SkipCollisionSoundEvent);
    PhysReplayUninstallEventHandler((ReplayEventHandler)SendCollisionMessage);
    delete gCollisionSoundManagerPtr;
    gCollisionSoundManagerPtr = 0;
}

inline Entry::Entry(void) {
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    vel.x = 0.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;
    sound = 0;
}
inline Entry::~Entry(void) {
    if (sound) {
        delete sound;
        sound = 0;
    }
}

CollisionSoundManager::CollisionSoundManager(void) {
    InitializeSoundPools(this);
    BuildCollisionSoundTree(this);
    InitializeCollisionSounds(this);
}


CollisionSoundManager::~CollisionSoundManager(void) {
    for (int i = 0; i < 6; i++)
        operator delete[](pools[i].items);
}

void ResetCollisionSoundHistory(CollisionSoundManager* self) {
    ClearCollisionEntries(self);
}

int IsCollisionSoundRecent(CollisionSoundManager* self, const CollShape* first, const CollShape* second) {
    CollisionSoundSlot* entry = self->entries;
    int found = 0;
    int i = 0;
    while (found == 0 && i < 16) {
        found = 0;
        if (entry->value.key1 == first && entry->value.key2 == second && entry->value.time > gPhysicsTime - 0.5f)
            found = 1;
        entry++;
        i++;
    }
    return found;
}

inline u32 PairKey(int first, int second) {
    if (first < 0 || second < 0) return (u32)-1;
    u32 key = (second << 16) | (first & 0xffff);
    if (first < second) key = (first << 16) | (second & 0xffff);
    return key;
}

void PlayCollisionSound(CollisionSoundManager* self, const RVec3* position, CollShape* first, CollShape* second,
                        int secondKind, float amplitude) {
    u32 key = PairKey(first->surface, secondKind);
    SoundTuple* choice = NextCollisionSound(self, key);
    Entry* entry = &self->entries[self->next].value;
    const char* name = choice->name;
    Sound* device = entry->sound->dev;
    if (device->State() != 3) device->Stop();
    if (device->Rebind(name)) {
        entry->key1 = first;
        entry->key2 = second;
        entry->time = gPhysicsTime;
        float gain = MinF(1.0f, amplitude * choice->gain);
        RVec3 zero;
        zero.x = 0.0f;
        zero.y = 0.0f;
        zero.z = 0.0f;
        entry->vel.x = zero.x;
        entry->vel.y = zero.y;
        entry->vel.z = zero.z;
        entry->pos.x = position->x;
        entry->pos.y = position->y;
        entry->pos.z = position->z;
        if (entry->sound) {
            entry->sound->SetVolume(gain);
            entry->sound->Play();
        }
        self->next = (self->next + 1) % 16;
    }
}

}  // extern "C"

extern "C" {

void InitializeSoundPools(CollisionSoundManager* self) {
    int pool = 0;
    unsigned int at = 0;
    for (; pool < 6; pool++) {
        int first = at;
        while (at < 13 && gCollisionSoundInfo[at].pool == pool)
            at++;
        int count = at - first;
        if (count < 1) GamePanic("collide: sound pool %d is empty!", pool);
        self->pools[pool].items = (SoundTuple*)operator new[](count * 8, "sound pool");
        self->pools[pool].count = count;
        self->pools[pool].index = 0;
        for (int i = 0; i < count; i++) {
            SoundTuple* item = self->pools[pool].items + i;
            item->name = gCollisionSoundInfo[first + i].name;
            item->gain = gCollisionSoundInfo[first + i].gain;
        }
    }
}

inline u32 KeyInfo::Key(void) const {
    int second = this->second;
    int first = this->first;
    if (first < 0 || second < 0) return (u32)-1;
    u32 key = (second << 16) | (first & 0xffff);
    if (first < second) key = (first << 16) | (second & 0xffff);
    return key;
}

void BuildCollisionSoundTree(CollisionSoundManager* self) {
    for (int i = 0; i < 43; i++) {
        self->nodes[i].key = gCollisionKeyInfo[i].Key();
        self->nodes[i].pool = self->pools + gCollisionKeyInfo[i].pool;
        self->nodes[i].left = 0;
        self->nodes[i].right = 0;
    }
    qsort(self->nodes, 43, 16, (int (*)(const void*, const void*))CompareNodeKeys);
    self->root = BuildCollisionSoundSubtree(self, self->nodes, 43);
}

void InitializeCollisionSounds(CollisionSoundManager* self) {
    const char* name = gCollisionSoundInfo[0].name;
    for (int i = 0; i < 16; i++) {
        Entry* entry = &self->entries[i].value;
        entry->sound = Create3DSound(name, kSndClassCrash, &entry->vel, &entry->pos);
        entry->key1 = 0;
        entry->key2 = 0;
        entry->time = -5.0f;
    }
    self->next = 0;
}

void ClearCollisionEntries(CollisionSoundManager* self) {
    for (int i = 0; i < 16; i++) {
        self->entries[i].value.key1 = 0;
        self->entries[i].value.key2 = 0;
        self->entries[i].value.time = -5.0f;
    }
}

int CompareNodeKeys(const Node* a, const Node* b) {
    if (a->key < b->key) return -1;
    if (a->key > b->key) return 1;
    GamePanic("collide: tree nodes can't have the same key");
    return 0;
}

Node* BuildCollisionSoundSubtree(CollisionSoundManager* self, Node* nodes, int count) {
    if (count == 1) return nodes;
    int middle = count / 2;
    if (middle > 0) nodes[middle].left = BuildCollisionSoundSubtree(self, nodes, middle);
    int remaining = count - middle - 1;
    if (remaining > 0) nodes[middle].right = BuildCollisionSoundSubtree(self, nodes + middle + 1, remaining);
    return nodes + middle;
}

Node* FindNodeByKey(CollisionSoundManager* self, Node* node, u32 key) {
    if (key < node->key) {
        if (node->left) return FindNodeByKey(self, node->left, key);
        return 0;
    }
    if (key > node->key) {
        if (node->right) return FindNodeByKey(self, node->right, key);
        return 0;
    }
    return node;
}

SoundTuple* NextCollisionSound(CollisionSoundManager* self, u32 key) {
    SndPool* pool = &self->pools[0];
    Node* node = FindNodeByKey(self, self->root, key);
    if (node) {
        pool = node->pool;
    }
    SoundTuple* result = pool->items + pool->index;
    pool->index = (pool->index + 1) % pool->count;
    return result;
}

}  // extern "C"

// Collision sound pools and the table of material pairs.
extern "C" {
// DUMP_DATA gCollisionKeyInfo {s32,s32,s32}
extern const KeyInfo gCollisionKeyInfo[43]={
#include "dumpdata/gCollisionKeyInfo.inc"
};
}

extern "C" {
int gCollisionEffectFrames[kRaceCarSlots];
CollisionSoundManager* gCollisionSoundManagerPtr;
}
