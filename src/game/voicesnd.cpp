// VoiceSoundMixer is the default mixer for sound effects. It can hold 512 VoiceSound objects.
// Playback draws from a separate pool of 32 SPU voices. A sound needs its .sfx sample and looks
// for a second channel with the same stem and the ending .2.sfx. If it finds one, playback needs
// two voices. Failure to get the second releases the first. Even a failed start sets the playing state.
// The race load reads 57 volume entries from sounds.val and loads racesnd.res. Names match ignoring
// case and missing volume entries give a multiplier of one. Race unload clears the count and samples.
// Each update sends open voices the volume, pan, depth, pitch and Wii Remote speaker choices set for them.
// Pausing frees the SPU voices. Resuming tries to play again without resetting the time already played.
// That time grows by at most 200 ms an update and stands still while paused or at zero pitch.
// A one-shot stops once that time exceeds 100 ms plus 102 percent of the first sample's duration.
// Rebind can replace the first sample and volume entry but keeps the other channel and old time limit.
// Shutdown requires every sound slot to be free.
// Source: github.com/orangedude27/excite-truck, CC0, src/auto/text_8020A6AC_.c, rewritten as C++
// using the class names in the game's strings and the virtual function tables.
// Talks to: mixer, soundmgr, sound, spu, raceload, collisionsound.
#include "game/cmdline.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/kernel.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/pool.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/strcopy.h"
#include "game/spu.h"

#include "game/soundsample.h"
#include "game/voicesnd.h"

extern MixerCaps gVoiceMixerCaps;
extern int gVoiceUpdateCount;
extern int gVoicePauseCount;
extern unsigned int gVoiceDeltaTime;
extern s32 gSoundSampleCount;
extern int gVoiceSoundPoolUsers;
extern Pool* gVoiceSoundPool;

extern SoundSample gSoundSamples[64];

class VoiceSound;

// The voice mixer: 512 sound slots.
class VoiceSoundMixer : public Mixer {
public:
    VoiceSoundMixer(void);
    // Unused: nothing calls the mixer's vf3C slot. Does nothing.
    virtual void vf3C(void) {}
    // Does nothing; ShutdownMixer deletes the voice mixer with the rest of the mixer list.
    virtual ~VoiceSoundMixer(void) {}
    // Returns "Voice Mixer"; AddSoundMixer tests it for the bogus Dream name, and sound startup prints it silently.
    virtual const char* Name(void) { return "Voice Mixer"; }
    // Reports pan support with hasPan set to 0x20 and both noPositional and has3D cleared.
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
    virtual void LoadSamples(const char* name);
    virtual void CacheSample(const char* package, const char* sample);
    virtual void LoadPackage(const char* package);
    virtual void ReleaseSamples(void);
    // Unused: nothing calls the mixer's vf40 slot. Calls the empty fn_802E5824.
    virtual void vf40(void) { fn_802E5824(); }
    // Unused: nothing calls the mixer's vf44 slot. Calls the empty fn_802E5828.
    virtual void vf44(void) { fn_802E5828(); }
    void FreeSlot(Sound* s, int slot);

    VoiceSound** voices;  // offset 0x4: 0x200 slots
    s32 lastTime;         // offset 0x8: last update time (ms)
};

extern VoiceSoundMixer* gVoiceSoundMixer;
extern f32 gEffectsVolume;
extern f32 gVoiceVolumeScale;
SoundSample* FindSoundSample(const char* name);

// A voice: a stream played through one sound handle, or two (left and right) for stereo samples.
class VoiceSound : public Sound {
public:
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);
    VoiceSound(const char* name, int slot, u8 unscaled);
    virtual ~VoiceSound(void);
    virtual int IsValid(void);
    // Deletes the voice; SoundManager::ReleaseSound calls it as ~GameSound lets its device sound go.
    virtual void Destroy(void) { delete this; }
    // Clears the loop flag and calls Begin to request one-shot playback.
    virtual void Play(void) {
        looped = 0;
        Begin();
    }
    // Sets the loop flag and calls Begin to request looping playback.
    virtual void PlayLooped(void) {
        looped = 1;
        Begin();
    }
    // Replaces the left stream and the sample entry; the right stream, length and maxTime stay the first sample's.
    virtual int Rebind(const char* name) {
        int result = 0;
        SpuSample* created = GetSpuSample(name);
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
    // Calls Release, then sets state to 3 and clears paused even if there was no first voice handle.
    virtual void Stop(void) {
        Release();
        state = 3;
        paused = 0;
    }
    // State() tests through it and then returns the field directly.
    int Playing(void) const { return state == 1; }
    // Reports 2 for a paused voice in state 1. Otherwise returns the stored state.
    virtual int State(void) {
        if (Playing() && paused != 0) return 2;
        return state;
    }
    // GameSound pauses the voice here unless it is stopped or already
    // paused. A new pause increments the counter and releases the handles.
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
            if (Playing() && handle0 == 0) {
                Open();
                if (handle0 != 0) {
                    Apply();
                }
            }
        }
    }
    // Stores the pitch for the voice update; GameSound::Update and the Sound3D Doppler mix set it.
    virtual void SetPitch(f32 v) { pitch = v; }
    // Stores the volume before sample and effects scaling; GameSound::Update and Sound3D::Update (its gain) set it.
    virtual void SetVolume(f32 v) { volume = v; }
    // Returns 0, so Sound3D::Update mixes gain, pan, depth and Doppler itself and never calls Set3D.
    virtual int Has3D(void) { return 0; }
    // Stores the pan (-1 left to 1 right); Sound2D::Update and the Sound3D mix set it.
    virtual void SetPan(f32 v) { pan = v; }
    // Stores the surround depth; Sound2D::Update and the Sound3D mix set it.
    virtual void SetDepth(f32 v) { depth = v; }
    // Stores effect parameter 0; GameSound::Apply sends it when flagged (the constructor and SetParam0 flag it).
    virtual void SetParam0(f32 v) { param0 = v; }
    // Stores effect parameter 1; GameSound::Apply sends it at most once, as only the constructor flags it.
    virtual void SetParam1(f32 v) { param1 = v; }
    // Stores effect parameter 2; GameSound::Apply sends it at most once, as only the constructor flags it.
    virtual void SetParam2(f32 v) { param2 = v; }
    // Stores the Wii Remote speaker mask; GameSound::Update sends it after each SetMask.
    virtual void SetRemotes(u32 mask) { remote_mask = mask; }
    // Unused: Sound3D::Update calls it only when Has3D, which is 0 here. Would stop the game (GamePanic).
    virtual void Set3D(const ValVec3* vel, const ValVec3* pos) { GamePanic("SndVoice::Set3D"); }
    // The sample's length in seconds; the Sound2D and Sound3D constructors copy it into their unread length.
    virtual f32 GetLength(void) { return length; }
    // Unused: nothing calls a sound's vf58 slot. Does nothing.
    virtual void vf58(void) {}
    // Unused: GameSound passes on its event only when nonzero, and the event is always 0. Does nothing.
    virtual void Event(s32* ev) {}

    // Frees each live voice handle and clears its slot, starting with
    // handle 1. Release and the destructor stop playback separately.
    void CloseHandles(void) {
        if (handle1 != 0) {
            FreeSpuVoice(handle1);
            handle1 = 0;
        }
        if (handle0 != 0) {
            FreeSpuVoice(handle0);
            handle0 = 0;
        }
    }

    // Stops both handles and closes them.
    void Release(void) {
        if (handle0 != 0) {
            SpuStopVoice(handle0);
            if (handle1 != 0) SpuStopVoice(handle1);
            CloseHandles();
        }
    }

    // Opens a handle for each stream that does not have one yet.
    void Open(void) {
        if (stream0 != 0 && handle0 == 0) {
            handle0 = SpuAllocVoice(stream0);
            if (handle0 == 0) {
                LogSoundGrabFailure(SpuGetSampleName(stream0));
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
            side = -pan + 1.0f;
            side = Clamp(side, 0.0f, 1.0f);
            SetSpuVoiceVolume(handle0, gain * side);
            SetSpuVoicePan(handle0, -1.0f);
            side = 1.0f + pan;
            side = Clamp(side, 0.0f, 1.0f);
            SetSpuVoiceVolume(handle1, gain * side);
            SetSpuVoicePan(handle1, 1.0f);
        } else {
            SetSpuVoiceVolume(handle0, gain);
            SetSpuVoicePan(handle0, pan);
        }
        for (i = 0; i < 2; i++) {
            SpuVoice* handle = i == 0 ? handle0 : handle1;
            if (handle != 0) {
                SetSpuVoiceDepth(handle, depth);
                SetSpuVoiceParam0(handle, param0);
                SetSpuVoiceParam1(handle, param1);
                SetSpuVoiceParam2(handle, param2);
                SetSpuVoicePitch(handle, pitch);
                SpuSetVoiceRemotes(handle, remote_mask);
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

    // Opens the voice and starts it (once or looped). It is marked playing even when no handle opens; only an open
    // handle resets elapsed.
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
    // SPU voice for stream0 (the left one for stereo), or null when closed or no voice was free.
    SpuVoice* handle0;        // offset 0x8
    // SPU voice for stream1 (the right channel); null for a mono sample.
    SpuVoice* handle1;        // offset 0xC
    // The named .sfx; null if it does not load, and Rebind replaces it.
    SpuSample* stream0;        // offset 0x10
    // The same name with ".2.sfx": the right channel when it exists (26 ship), else null.
    SpuSample* stream1;        // offset 0x14
    // The sounds.val entry for the name; its volume multiplies volume in Apply.
    SoundSample* sample;  // offset 0x18
    // Volume from the game sound, 0 at first; times the sample's, the effects volume unless unscaled.
    f32 volume;           // offset 0x1C
    // -1 left to 1 right; for a stereo pair it sets each side's volume instead of a pan.
    f32 pan;              // offset 0x20
    // Playback rate factor, 1 at first; at 0 the elapsed clock stops.
    f32 pitch;            // offset 0x24
    // Surround depth, 1 at first; the SPU keeps it only in surround mode (else 1).
    f32 depth;          // offset 0x28
    // Effect parameter 0, sent by GameSound::Apply when set; the SPU ignores it.
    f32 param0;          // offset 0x2C
    // Effect parameter 1; the SPU ignores it.
    f32 param1;          // offset 0x30
    // Effect parameter 2; the SPU ignores it.
    f32 param2;          // offset 0x34
    // Wii Remote speaker mask, 0 at first; the SPU uses the low two bits.
    s32 remote_mask;          // offset 0x38
    u8 unscaled;          // offset 0x3C: volume not scaled by the effects volume
    // Set by PlayLooped, cleared by Play; a looped voice never times out.
    u8 looped;            // offset 0x3D
    // Set by Pause, which drops the SPU voices; Resume reopens them if still playing.
    u8 paused;            // offset 0x3E
    // Index in the mixer's 512 voices; the destructor frees it.
    s32 slot;             // offset 0x40
    // Mixer updates since Begin while playing, paused ones too; never read.
    s32 frames;           // offset 0x44
    // stream0's length in seconds (0 if it did not load); maxTime is 1.02 times it plus 0.1 s.
    f32 length;           // offset 0x48
    u32 maxTime;          // offset 0x4C: ms; an unlooped voice stops once elapsed passes it
    u32 elapsed;          // offset 0x50: ms played (paused or zero-pitch time not counted)
};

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

// Registers the voice mixer after the null mixer and skips the trial startup and shutdown.
void CreateVoiceSoundMixer(void) {
    AddSoundMixer(new ("Voicemixer") VoiceSoundMixer, 0);
}

// Returns the loaded sample count for the unused sound dashboard's list, selection limits and save loop.
s32 GetSoundSampleCount(void) {
    return gSoundSampleCount;
}

// Unused: only the sound dashboard (game mode 10, never selected) asks. Sample i of gSoundSamples.
SoundSample* GetSoundSample(int i) { return &gSoundSamples[i]; }

// Voices are 0x54-byte blocks from a shared pool, created on first use and deleted with its last block.
void* VoiceSound::operator new(size_t size, const char* tag) {
    if (gVoiceSoundPoolUsers == 0) {
        gVoiceSoundPool = new ("VoiceSound::pool") Pool("VoiceSound::pool", 0x200, sizeof(VoiceSound));
    }
    void* p = gVoiceSoundPool->Alloc();
    if (p) {
        gVoiceSoundPoolUsers++;
    }
    return p;
}

// Returns the voice to its pool and deletes the pool when the user count reaches zero.
void VoiceSound::operator delete(void* p) {
    gVoiceSoundPool->Free(p);
    if (--gVoiceSoundPoolUsers == 0) {
        delete gVoiceSoundPool;
        gVoiceSoundPool = 0;
    }
}

// Starts with a null voice table and leaves allocation of the 512 slots to Begin.
VoiceSoundMixer::VoiceSoundMixer(void) {
    voices = 0;
}

// Sets the global mixer, clears 512 voice slots and calls InitDtk even when OptNoSound sets volume scale to zero.
int VoiceSoundMixer::Begin(void) {
    gVoiceVolumeScale = OptNoSound() ? 0.0f : 1.0f;
    gVoiceSoundMixer = this;
    voices = new ("snd_table") VoiceSound*[0x200];
    memset(voices, 0, 0x200 * sizeof(VoiceSound*));
    InitDtk();
    return 1;
}

// Calls DtkEnd, panics if any of the 0x200 voice slots is still set, frees the voices table, clears gVoiceSoundMixer.
void VoiceSoundMixer::End(void) {
    DtkEnd();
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

// Loads the "samples" table (name and volume of each voice sample) from the sound config.
void VoiceSoundMixer::LoadSamples(const char* name) {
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
    LoadSpuSampleSet(name);
}

// Unused: nothing calls the mixer's CacheSample slot. Caches one sample of a package (SpuCacheSample).
void VoiceSoundMixer::CacheSample(const char* package, const char* sample) { SpuCacheSample(package, sample); }

// Loads a sound package (LoadSpuPackage); LoadSoundPackage calls it for the track music song.
void VoiceSoundMixer::LoadPackage(const char* package) { LoadSpuPackage(package); }

// Zeros the sample count before releasing SPU samples and packages.
void VoiceSoundMixer::ReleaseSamples(void) {
    gSoundSampleCount = 0;
    ReleaseSpuSamplesAndPackages();
}

// The mixer's per-update pass (SoundManager::Update; listeners is not used): takes the effects and master volumes and
// the time step, then for each voice sets the output mode and pushes its volume, pan, depth, params, pitch and
// remotes, stopping an unlooped voice that has played past maxTime.
void VoiceSoundMixer::SetListeners(void* listeners) {
    VoiceSound* p;
    int i;
    SpuVoice* handle;
    f32 volume, x, v;
    gEffectsVolume = GetEffectsVolume();
    gVoiceMasterVolume = GetMasterVolumeModifier();
    gVoiceUpdateCount++;
    int now = GetMilliseconds();
    gVoiceDeltaTime = now - lastTime;
    if (gVoiceDeltaTime > 200U) gVoiceDeltaTime = 200;
    lastTime = now;
    for (i = 0; i < 512; i++) {
        p = voices[i];
        if (p) {
            int mode = kSoundStereo;
            switch (GetSoundMode()) {
            case kSoundMono:
                mode = kSoundMono;
                break;
            case kSoundStereo:
                break;
            case kSoundSurround:
                mode = kSoundSurround;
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
                // Paired voices vary volume and request opposite pans. Mono centers both.
                if (p->handle1) {
                    x = -p->pan + 1.0f;
                    x = Clamp(x, 0.0f, 1.0f);
                    SetSpuVoiceVolume(handle, volume * x);
                    SetSpuVoicePan(p->handle0, -1.0f);
                    x = 1.0f + p->pan;
                    x = Clamp(x, 0.0f, 1.0f);
                    SetSpuVoiceVolume(p->handle1, volume * x);
                    SetSpuVoicePan(p->handle1, 1.0f);
                } else {
                    SetSpuVoiceVolume(handle, volume);
                    SetSpuVoicePan(p->handle0, p->pan);
                }
                for (int j = 0; j < 2; j++) {
                    SpuVoice* h;
                    if (j == 0) h = p->handle0;
                    else h = p->handle1;
                    if (h) {
                        SetSpuVoiceDepth(h, p->depth);
                        SetSpuVoiceParam0(h, p->param0);
                        SetSpuVoiceParam1(h, p->param1);
                        SetSpuVoiceParam2(h, p->param2);
                        SetSpuVoicePitch(h, p->pitch);
                        SpuSetVoiceRemotes(h, p->remote_mask);
                    }
                }
            }
            // Paused voices in the playing state still count frames while their timeout clocks stand still
            if (p->Playing()) {
                p->frames++;
                if (!p->paused && !(FAbs(p->pitch) <= FLT_EPSILON)) p->elapsed += gVoiceDeltaTime;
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
    depth = 1.0f;
    param0 = 0.0f;
    param1 = 0.0f;
    param2 = 0.0f;
    remote_mask = 0;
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
    CloseHandles();
    if (stream1 != 0) ReleaseSpuSample(stream1);
    if (stream0 != 0) {
        ReleaseSpuSample(stream0);
        gVoiceSoundMixer->FreeSlot(this, slot);
    }
}

// True when the sample's stream loaded; CreateSound deletes a voice that fails it.
int VoiceSound::IsValid(void) { return stream0 != 0; }

// Empties a sound's slot (the sound is being destroyed).
void VoiceSoundMixer::FreeSlot(Sound* s, int slot) { voices[slot] = 0; }

SoundSample gSoundSamples[64];  // the sample table
MixerCaps gVoiceMixerCaps;        // Caps() result

/* Module statics; their constructors are this unit's __sinit. */
int gVoiceUpdateCount;
int gVoicePauseCount;
unsigned int gVoiceDeltaTime;
VoiceSoundMixer* gVoiceSoundMixer;
s32 gSoundSampleCount;
int gVoiceSoundPoolUsers;
Pool* gVoiceSoundPool;
static const u32 kHalfBlack = ARGB(0x7F, 0, 0, 0);  // nothing in the shipped code reads it
