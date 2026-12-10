// Code 0x8020A6AC-0x8020BCE4: the voice sound mixer (streamed voice/sample sounds) and its sounds, plus the
// sample volume table loaded from sounds.val. Imported from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8020A6AC_.c) as C and rewritten as the classes its vtables prove.
// Class names follow the unit's own strings ("VoiceSoundMixer::End", "VoiceSound::pool"); the rest are guesses.
// VoiceSoundMixer is the real mixer, registered in mixer.cpp; VoiceSound is its device sound.
// Talks to: spu, mixer, kernel; used by soundmgr and sounddash.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/pool.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/strcopy.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal
int strcasecmp(const char* a, const char* b);
int strcmp(const char* a, const char* b);
char* strchr(const char* s, int c);
void* memset(void* dst, int c, size_t n);
f32 GetEffectsVolume(void);
f32 fn_802091CC(void);
int GetSoundMode(void);
s32 GetMilliseconds(void);
void SetSpuOutputMode(int mode);
void UpdateSpuVoices(void);
void InitDtk(void);
void fn_802E6B34(void);
void LoadSpuSampleSet(int a);
void SpuCacheSample(int a, int b);
void LoadSpuPackage(void* a);
void ReleaseSpuSamplesAndPackages(void);
void fn_802E5824(void);
void fn_802E5828(void);
void* GetSpuSample(const char* name);
void ReleaseSpuSample(void* stream);
f32 GetSpuSampleLength(void* stream);
void* SpuAllocVoice(void* stream);
const char* fn_802E6ABC(void* stream);
void LogSoundGrabFailure(const char*);
void FreeSpuVoice(void* handle);
void PlaySpuVoice(void* handle);
void PlaySpuVoiceLooped(void* handle);
void SpuStopVoice(void* handle);
void SetSpuVoiceVolume(void* handle, f32 v);
void SetSpuVoicePan(void* handle, f32 v);
void SetSpuVoiceDepth(void* handle, f32 v);
void SetSpuVoicePitch(void* handle, f32 v);
void fn_802E6234(void* handle, f32 v);
void fn_802E6238(void* handle, f32 v);
void fn_802E623C(void* handle, f32 v);
void SpuSetVoiceRemotes(void* handle, int v);
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
}

int OptNoSound(void);
void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

#include "game/soundsample.h"

extern "C" {
extern MixerCaps gVoiceMixerCaps;
extern int gVoiceUpdateCount;
extern int gVoicePauseCount;
extern unsigned int gVoiceDeltaTime;
extern s32 gSoundSampleCount;
extern int gVoiceSoundPoolUsers;
extern Pool* gVoiceSoundPool;
extern f32 __float_epsilon[];
extern SoundSample gSoundSamples[64];
}

class VoiceSound;

// The voice mixer: 512 sound slots.
class VoiceSoundMixer : public Mixer {
public:
    VoiceSoundMixer(void);
    virtual void vf3C(void) {}
    virtual ~VoiceSoundMixer(void) {}
    virtual const char* Name(void) { return "Voice Mixer"; }
    virtual MixerCaps* Caps(void) {
        MixerCaps* caps = &gVoiceMixerCaps;
        caps->noPositional = 0;
        caps->has3D = 0;
        caps->hasPan = 0x20;
        return caps;
    }
    virtual int Begin(void);
    virtual Sound* CreateSound(const char* name, int mode, int unscaled);
    virtual void SetListeners(void* listeners);
    virtual void End(void);
    virtual void StopAll(void);
    virtual void LoadSamples(int a);
    virtual void CacheSample(int a, int b);
    virtual void LoadPackage(void* a);
    virtual void ReleaseSamples(void);
    virtual void vf40(void) { fn_802E5824(); }
    virtual void vf44(void) { fn_802E5828(); }
    void FreeSlot(Sound* s, int slot);

    VoiceSound** voices;  // offset 0x4: 0x200 slots
    s32 lastTime;         // offset 0x8: last update time (ms)
};

extern "C" {
extern VoiceSoundMixer* gVoiceSoundMixer;
extern f32 gEffectsVolume;
extern f32 gVoiceMasterVolume;
extern f32 gVoiceVolumeScale;
SoundSample* FindSoundSample(const char* name);
}

// A voice: a stream played through one sound handle, or two (left and right) for stereo samples.
class VoiceSound : public Sound {
public:
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);
    VoiceSound(const char* name, int slot, u8 unscaled);
    virtual ~VoiceSound(void);
    virtual int IsValid(void);
    virtual void Destroy(void) { delete this; }
    virtual void Play(void) {
        looped = 0;
        Begin();
    }
    virtual void PlayLooped(void) {
        looped = 1;
        Begin();
    }
    virtual int Rebind(const char* name) {
        int result = 0;
        void* created = GetSpuSample(name);
        if (created != 0) {
            ReleaseSpuSample(stream0);
            stream0 = created;
            sample = FindSoundSample(name);
            result = 1;
        } else {
            DebugPrint("voicesnd: Can't rebind to %s", name);
        }
        return result;
    }
    virtual void Stop(void);
    // Accessor name unproven: State() tests through it and then returns the field directly.
    int Playing(void) const { return state == 1; }
    virtual int State(void);
    virtual void Pause(void) {
        if (paused == 0 && state != 3) {
            paused = 1;
            gVoicePauseCount++;
            Release();
            if (handle0 != 0) SetSpuVoiceVolume(handle0, 0.0f);
            if (handle1 != 0) SetSpuVoiceVolume(handle1, 0.0f);
        }
    }
    // Resumes a voice; a playing voice that lost its handles is reopened and restarted.
    virtual void Resume(void) {
        if (paused) {
            paused = 0;
            if (state == 1 && handle0 == 0) {
                Open();
                if (handle0 != 0) {
                    Apply();
                }
            }
        }
    }
    virtual void SetPitch(f32 v) { pitch = v; }
    virtual void SetVolume(f32 v) { volume = v; }
    virtual int Has3D(void) { return 0; }
    virtual void SetPan(f32 v) { pan = v; }
    virtual void SetDepth(f32 v) { param28 = v; }
    virtual void vf44(f32 v) { param2C = v; }
    virtual void vf48(f32 v) { param30 = v; }
    virtual void vf4C(f32 v) { param34 = v; }
    virtual void SetRemotes(u32 mask) { param38 = mask; }
    virtual void Set3D(void* vel, void* pos) { GamePanic("SndVoice::Set3D"); }
    virtual f32 GetLength(void) { return length; }
    virtual void vf58(void) {}
    virtual void Event(s32* ev) {}

    // Stops both handles and closes them.
    /* Helper name unproven */
    void Release(void) {
        if (handle0 != 0) {
            SpuStopVoice(handle0);
            if (handle1 != 0) SpuStopVoice(handle1);
            if (handle1 != 0) {
                FreeSpuVoice(handle1);
                handle1 = 0;
            }
            if (handle0 != 0) {
                FreeSpuVoice(handle0);
                handle0 = 0;
            }
        }
    }

    // Opens a handle for each stream that does not have one yet.
    /* Helper name unproven */
    void Open(void) {
        if (stream0 != 0 && handle0 == 0) {
            handle0 = SpuAllocVoice(stream0);
            if (handle0 == 0) {
                LogSoundGrabFailure(fn_802E6ABC(stream0));
            } else if (stream1 != 0) {
                handle1 = SpuAllocVoice(stream1);
                if (handle1 == 0) {
                    FreeSpuVoice(handle0);
                    handle0 = 0;
                }
            }
        }
    }

    // Applies volume, pan and effect parameters to the open handles, then plays or pauses them.
    /* Helper name unproven */
    void Apply(void) {
        int i;
        f32 gain;
        f32 v;
        f32 side;

        v = volume * sample->volume;
        if (paused) {
            gain = 0.0f;
        } else {
            gain = gVoiceVolumeScale * (unscaled ? v : v * gEffectsVolume);
        }
        if (handle1 != 0) {
            side = 1.0f + -pan;
            side = MaxF(MinF(1.0f, side), 0.0f);
            SetSpuVoiceVolume(handle0, gain * side);
            SetSpuVoicePan(handle0, -1.0f);
            side = 1.0f + pan;
            side = MaxF(MinF(1.0f, side), 0.0f);
            SetSpuVoiceVolume(handle1, gain * side);
            SetSpuVoicePan(handle1, 1.0f);
        } else {
            SetSpuVoiceVolume(handle0, gain);
            SetSpuVoicePan(handle0, pan);
        }
        for (i = 0; i < 2; i++) {
            void* handle = i == 0 ? handle0 : handle1;
            if (handle != 0) {
                SetSpuVoiceDepth(handle, param28);
                fn_802E6234(handle, param2C);
                fn_802E6238(handle, param30);
                fn_802E623C(handle, param34);
                SetSpuVoicePitch(handle, pitch);
                SpuSetVoiceRemotes(handle, param38);
            }
        }
        if (looped) {
            PlaySpuVoiceLooped(handle0);
            if (handle1 != 0) PlaySpuVoiceLooped(handle1);
        } else {
            PlaySpuVoice(handle0);
            if (handle1 != 0) PlaySpuVoice(handle1);
        }
    }

    // Opens the voice and starts it (once or looped).
    /* Helper name unproven */
    void Begin(void) {
        Open();
        if (handle0 != 0) {
            elapsed = 0;
            Apply();
        }
        frames = 0;
        state = 1;
    }

    s32 state;            // offset 0x4: 1 playing, 3 stopped
    void* handle0;        // offset 0x8
    void* handle1;        // offset 0xC
    void* stream0;        // offset 0x10
    void* stream1;        // offset 0x14
    SoundSample* sample;  // offset 0x18
    f32 volume;           // offset 0x1C
    f32 pan;              // offset 0x20
    f32 pitch;            // offset 0x24
    f32 param28;          // offset 0x28
    f32 param2C;          // offset 0x2C
    f32 param30;          // offset 0x30
    f32 param34;          // offset 0x34
    s32 param38;          // offset 0x38
    u8 unscaled;          // offset 0x3C: volume not scaled by the effects volume
    u8 looped;            // offset 0x3D
    u8 paused;            // offset 0x3E
    s32 slot;             // offset 0x40
    s32 frames;           // offset 0x44
    f32 length;           // offset 0x48
    u32 maxTime;          // offset 0x4C
    u32 elapsed;          // offset 0x50
};

extern "C" {
f32 gEffectsVolume = 1.0f;
f32 gVoiceMasterVolume = 1.0f;
f32 gVoiceVolumeScale = 1.0f;

// The sample used for names missing from the table.
SoundSample gDefaultSoundSample = {{0}, 1.0f};

// Looks a sample up by name in the loaded sample table; unknown names get the default entry.
SoundSample* FindSoundSample(const char* name) {
    SoundSample* entry = gSoundSamples;
    int i;
    for (i = 0; i < gSoundSampleCount; i++) {
        if (strcasecmp(name, entry->name) == 0) {
            return entry;
        }
        entry++;
    }
    return &gDefaultSoundSample;
}

void AddSoundMixer(Mixer* m, int dontCare);

void CreateVoiceSoundMixer(void) {
    AddSoundMixer(new ("Voicemixer") VoiceSoundMixer, 0);
}

s32 GetSoundSampleCount(void) {
    return gSoundSampleCount;
}

SoundSample* GetSoundSample(int i) { return &gSoundSamples[i]; }

}  // extern "C"

// Voices are 0x54-byte blocks from a shared pool, created on first use and deleted with its last block.
void* VoiceSound::operator new(size_t size, const char* tag) {
    if (gVoiceSoundPoolUsers == 0) {
        gVoiceSoundPool = new ("VoiceSound::pool") Pool("VoiceSound::pool", 0x200, 0x54);
    }
    void* p = gVoiceSoundPool->Alloc();
    if (p) {
        gVoiceSoundPoolUsers++;
    }
    return p;
}

void VoiceSound::operator delete(void* p) {
    gVoiceSoundPool->Free(p);
    if (--gVoiceSoundPoolUsers == 0) {
        delete gVoiceSoundPool;
        gVoiceSoundPool = 0;
    }
}

VoiceSoundMixer::VoiceSoundMixer(void) {
    voices = 0;
}

int VoiceSoundMixer::Begin(void) {
    gVoiceVolumeScale = OptNoSound() ? 0.0f : 1.0f;
    gVoiceSoundMixer = this;
    voices = new ("snd_table") VoiceSound*[0x200];
    memset(voices, 0, 0x200 * sizeof(VoiceSound*));
    InitDtk();
    return 1;
}

void VoiceSoundMixer::End(void) {
    fn_802E6B34();
    for (int i = 0; i < 0x200; i++) {
        if (voices[i] != 0) {
            GamePanic("VoiceSoundMixer::End: unfreed sound! (%x)", voices[i]);
        }
    }
    delete[] voices;
    voices = 0;
    gVoiceSoundMixer = 0;
}

// Stops every voice that is not already finished (state 3).
void VoiceSoundMixer::StopAll(void) {
    for (int i = 0; i < 0x200; i++) {
        if (voices[i] != 0 && voices[i]->State() != 3) {
            voices[i]->Stop();
        }
    }
    UpdateSpuVoices();
}

void VoiceSound::Stop(void) {
    Release();
    state = 3;
    paused = 0;
}

int VoiceSound::State(void) {
    if (Playing() && paused != 0) return 2;
    return state;
}

// Loads the "samples" table (name and volume of each voice sample) from the sound config.
void VoiceSoundMixer::LoadSamples(int arg1) {
    ValueTable* list = LoadValueTable("sounds.val");
    if (list != 0) {
        ValueNode* item;
        int index;
        for (index = 0; (item = list->GetChild(index)) != 0; index++) {
            if (strcmp(item->GetName(), "samples") == 0) {
                SoundSample* entry = &gSoundSamples[gSoundSampleCount++];
                SafeStrCopy(entry->name, item->GetValue("name"), sizeof(entry->name));
                entry->volume = item->GetFloat("volume", 1.0f);
            }
        }
        FreeValueTable(list);
    } else {
        GamePanic("can't get sounds.val");
    }
    LoadSpuSampleSet(arg1);
}

void VoiceSoundMixer::CacheSample(int a, int b) { SpuCacheSample(a, b); }

void VoiceSoundMixer::LoadPackage(void* a) { LoadSpuPackage(a); }

void VoiceSoundMixer::ReleaseSamples(void) {
    gSoundSampleCount = 0;
    ReleaseSpuSamplesAndPackages();
}

void VoiceSoundMixer::SetListeners(void* listeners) {
    VoiceSound* p;
    int i;
    void* handle;
    f32 volume, x, v;
    gEffectsVolume = GetEffectsVolume();
    gVoiceMasterVolume = fn_802091CC();
    gVoiceUpdateCount++;
    int now = GetMilliseconds();
    gVoiceDeltaTime = now - lastTime;
    if (gVoiceDeltaTime > 200U) gVoiceDeltaTime = 200;
    lastTime = now;
    for (i = 0; i < 512; i++) {
        p = voices[i];
        if (p) {
            int mode = 1;
            switch (GetSoundMode()) {
            case 0:
                mode = 0;
                break;
            case 1:
                break;
            case 2:
                mode = 2;
                break;
            }
            SetSpuOutputMode(mode);
            handle = p->handle0;
            if (handle) {
                v = p->volume * p->sample->volume;
                if (p->paused) {
                    volume = 0.0f;
                } else {
                    volume = gVoiceVolumeScale * (p->unscaled ? v : v * gEffectsVolume);
                }
                if (p->handle1) {
                    x = 1.0f + -p->pan;
                    x = MaxF(MinF(1.0f, x), 0.0f);
                    SetSpuVoiceVolume(handle, volume * x);
                    SetSpuVoicePan(p->handle0, -1.0f);
                    x = 1.0f + p->pan;
                    x = MaxF(MinF(1.0f, x), 0.0f);
                    SetSpuVoiceVolume(p->handle1, volume * x);
                    SetSpuVoicePan(p->handle1, 1.0f);
                } else {
                    SetSpuVoiceVolume(handle, volume);
                    SetSpuVoicePan(p->handle0, p->pan);
                }
                for (int j = 0; j < 2; j++) {
                    void* h;
                    if (j == 0) h = p->handle0;
                    else h = p->handle1;
                    if (h) {
                        SetSpuVoiceDepth(h, p->param28);
                        fn_802E6234(h, p->param2C);
                        fn_802E6238(h, p->param30);
                        fn_802E623C(h, p->param34);
                        SetSpuVoicePitch(h, p->pitch);
                        SpuSetVoiceRemotes(h, p->param38);
                    }
                }
            }
            if (p->state == 1) {
                p->frames++;
                if (!p->paused && !((f32)__fabs(p->pitch) <= __float_epsilon[0])) p->elapsed += gVoiceDeltaTime;
                if (!p->looped && p->elapsed > p->maxTime) p->Stop();
            } else {
                p->elapsed = 0;
            }
        }
    }
    UpdateSpuVoices();
}

// Sets up a new voice: the left stream is the named file, the right stream the same name
// with its extension replaced by ".2.sfx".
inline VoiceSound::VoiceSound(const char* name, int slot, u8 unscaled) {
    char buf[0x40];
    char* ext;

    length = 0.0f;
    this->slot = slot;
    frames = 0;
    state = 3;
    handle1 = 0;
    handle0 = 0;
    stream1 = 0;
    stream0 = 0;
    looped = 0;
    paused = 0;
    this->unscaled = unscaled;
    stream0 = GetSpuSample(name);
    if (stream0 == 0) {
        return;
    }
    SafeStrCopy(buf, name, sizeof(buf));
    ext = strchr(buf, '.');
    if (ext != 0) {
        if (strcasecmp(ext, ".sfx") != 0) {
            GamePanic("voicesnd: sound %s doesn't end in sfx!", name);
        }
        *ext = 0;
        StrNCat(buf, ".2.sfx", sizeof(buf));
    } else {
        GamePanic("voicesnd: sound %s has no extension!", name);
    }
    stream1 = GetSpuSample(buf);
    sample = FindSoundSample(name);
    length = GetSpuSampleLength(stream0);
    maxTime = 1000.0f * (0.1f + 1.02f * length);
    pan = 0.0f;
    volume = 0.0f;
    pitch = 1.0f;
    param28 = 1.0f;
    param2C = 0.0f;
    param30 = 0.0f;
    param34 = 0.0f;
    param38 = 0;
}

// Creates a voice in the first free slot and initialises it.
Sound* VoiceSoundMixer::CreateSound(const char* name, int mode, int unscaled) {
    for (int i = 0; i < 0x200; i++) {
        if (voices[i] == 0) {
            VoiceSound* voice = new ("Voicesnd") VoiceSound(name, i, unscaled);
            if (!voice->IsValid()) {
                delete voice;
                return 0;
            }
            voices[i] = voice;
            return voice;
        }
    }
    DebugPrint("Out of sounds!");
    return 0;
}

// Voice destructor: releases both sound handles and the two streams, and frees its mixer slot.
VoiceSound::~VoiceSound(void) {
    if (handle0 != 0) SpuStopVoice(handle0);
    if (handle1 != 0) SpuStopVoice(handle1);
    if (handle1 != 0) {
        FreeSpuVoice(handle1);
        handle1 = 0;
    }
    if (handle0 != 0) {
        FreeSpuVoice(handle0);
        handle0 = 0;
    }
    if (stream1 != 0) ReleaseSpuSample(stream1);
    if (stream0 != 0) {
        ReleaseSpuSample(stream0);
        gVoiceSoundMixer->FreeSlot(this, slot);
    }
}

int VoiceSound::IsValid(void) { return stream0 != 0; }

// Empties a sound's slot (the sound is being destroyed).
void VoiceSoundMixer::FreeSlot(Sound* s, int slot) { voices[slot] = 0; }

extern "C" {
/* .bss owned by this unit (0x804892D0-0x80489BE0). */
SoundSample gSoundSamples[64];  // the sample table
MixerCaps gVoiceMixerCaps;        // Caps() result
}

/* Module statics (.sbss 0x8055EDF0-0x8055EE18, in address order); their constructors are this unit's __sinit. */
int gVoiceUpdateCount;
int gVoicePauseCount;
unsigned int gVoiceDeltaTime;
VoiceSoundMixer* gVoiceSoundMixer;
s32 gSoundSampleCount;
int gVoiceSoundPoolUsers;
Pool* gVoiceSoundPool;
u32 lbl_8055EE14 = ARGB(0x7F, 0, 0, 0);
