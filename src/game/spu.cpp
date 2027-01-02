// Play sound effects and streamed music through the Wii sound hardware. Some sounds
// can also play through the speakers on the players' Wii Remotes.
// 1. Reserve 32 playback channels (voices) at startup. Keep up to 256 sounds and streams
//    in one shared list. Several voices can play the same loaded sound.
// 2. On the first sound update after assigning a voice, stop the old sound and mark the
//    voice ready. Start the new sound on a later update if the mixer requests playback.
//    While the HOME menu is open or a disc error is active, set speed and volume to zero.
// 3. When the hardware asks for more audio, request a sound update. As playback crosses
//    the middle or end of a music buffer, refill the half just played. Fill that half
//    with silence during a disc error.
// 4. Only the first two Remotes have separate volume settings for each voice. A timer
//    checks all four Remotes. A speaker remains eligible to receive audio if a voice
//    selected that speaker in any of the last ten sound updates.
// Originally imported from github.com/orangedude27/excite-truck (CC0).
// Talks to: voicesnd, sdmp3, kernel, discerr, homebtn, rjoy, sounddash, sysconfig, res, Wii audio SDK.
#include "revolution/WPAD/WPAD.h"
#include "game/kernel.h"
#include "game/spu.h"
#include <stdio.h>
#include <string.h>
#include <revolution/OS/OSInterrupt.h>
#include <revolution/AX/AXPB.h>
#include <revolution/AX/AXAlloc.h>
#include <revolution/AI/ai.h>
#include <revolution/AX/AX.h>
#include <revolution/AX/AXCL.h>
#include <revolution/AX/AXOut.h>
#include <revolution/OS/OSAddress.h>
#include <revolution/OS/OSTime.h>
#include "game/callhook.h"

#include "game/common.h"
#include "game/ptrint.h"
#include "game/res.h"
#include "game/asyncresset.h"
#include "game/mem.h"
#include "game/discerr.h"
#include "game/homebtn.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/byteswap.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/rjoy.h"
#include "game/round.h"
#include <revolution/AX/AXVPB.h>
#include "game/sysconfig.h"

// The unit owns a ModuleTag registered by its static initializer.
struct SpuSample;
int gSpuPackageCount;
void* gSpuAramAllocation;
void* gSpuAramBase;
unsigned int gSpuAramBufferSize;
PtrInt gSpuZeroAram;
int gSpuOutputMode;
struct SpuSample* gSpuSamples;
struct SpuVoice* gSpuVoices;  // holds the voice table pointer
int gSpuActiveVoiceCount;
struct SpuSample** gSpuCache;
int gSpuCacheCount;
volatile unsigned char gSpuUpdatePending;
unsigned char gSpuRunning;
volatile unsigned char gSpuUpdating;
volatile int gSpuPlayingRemotes;
int gSpuRemotesUsedIndex;
void* gSpuAramBuffer;
volatile unsigned char gSpuRefilling;
char gDtkResetSeen;


extern struct SpuVoice* gSpuVoices;  // holds the voice table pointer
extern struct SpuSample *gSpuSamples;                                  // sample table (256 x 0xB0)

// DSP ADPCM header, as written by the SDK's DSPADPCM tool.
typedef struct DSPADPCMHeader {
    // numSamples, numNibbles, loopFlag, format, currentAddr and the loop yn/predScale are not read.
    unsigned int numSamples;
    unsigned int numNibbles;
    // Hz; read only from a stream's header.
    unsigned int sampleRate;
    unsigned short loopFlag;
    unsigned short format;
    // ADPCM nibble offsets: a voice ends at start + loopEnd - 2; a looping one restarts at start + loopStart.
    unsigned int loopStart;
    unsigned int loopEnd;
    unsigned int currentAddr;
    unsigned short coef[16];
    unsigned short gain;
    unsigned short predScale;
    unsigned short yn1;
    unsigned short yn2;
    unsigned short loopPredScale;
    unsigned short loopYn1;
    unsigned short loopYn2;
    unsigned short pad[11];
} DSPADPCMHeader;

#ifndef __MWERKS__
// PORT: the DSP-ADPCM headers inside the SFX0 sample resources and at the start of a streamed sample are
// big-endian (the DSPADPCM tool's output) and the Wii reads them as they are, while the SFX0 header around them is
// little-endian. A little-endian host byte-swaps every field of the DSP header once after copying it.
static inline void PortSwapDspAdpcm(DSPADPCMHeader* h) {
    unsigned short* s = &h->coef[0];
    int i;
    h->numSamples = __builtin_bswap32(h->numSamples);
    h->numNibbles = __builtin_bswap32(h->numNibbles);
    h->sampleRate = __builtin_bswap32(h->sampleRate);
    h->loopFlag = __builtin_bswap16(h->loopFlag);
    h->format = __builtin_bswap16(h->format);
    h->loopStart = __builtin_bswap32(h->loopStart);
    h->loopEnd = __builtin_bswap32(h->loopEnd);
    h->currentAddr = __builtin_bswap32(h->currentAddr);
    for (i = 0; i < 34; i++) {  // coef[16], gain, predScale, yn1, yn2, loopPredScale, loopYn1, loopYn2, pad[11]
        s[i] = __builtin_bswap16(s[i]);
    }
}
#endif

// A cached sample (the table holds 256). Field names follow their use here and in the voice code.
typedef struct SpuSample {
    char name[0x20];
    // 0 a resource sample, 1 a stream.
    int type;             // 0x20
    bool adpcm;           // 0x24
    bool loop;            // 0x25
    DSPADPCMHeader adpcmInfo; // 0x28
    int (*fill)(void *dst, int size, int arg); // 0x88 streaming samples: refills the buffer
    int fillArg;          // 0x8C
    unsigned char *data;  // 0x90 streaming samples: the buffer
    // Holders of the cache entry, 0 when the slot is free; users counts the voices playing it.
    int refs;             // 0x94
    int users;            // 0x98
    unsigned int addr;    // 0x9C (sample data address in ARAM/MEM)
    unsigned int size;    // 0xA0 (bytes, rounded up to 64)
    float length;         // 0xA4 (seconds)
    float rate;           // 0xA8 (relative to 22050 Hz)
    // The SFX0 resource, released with the last ref.
    struct SpuSampleRes *res; // 0xAC
} SpuSample;

#ifndef __MWERKS__
// PORT: the two places that take a DSP header in (see PortSwapDspAdpcm).
static inline void PortCopyDspAdpcm(DSPADPCMHeader* dst, const DSPADPCMHeader* src) {
    __builtin_memcpy(dst, src, sizeof(*dst));
    PortSwapDspAdpcm(dst);
}

// Port helper for ADPCM streams, which the game never creates. Calls fill for one DSP header and byte-swaps it.
static inline void PortFillDspAdpcm(SpuSample* sample, DSPADPCMHeader* header) {
    sample->fill(header, sizeof(*header), sample->fillArg);
    PortSwapDspAdpcm(header);
}
#endif

// Header of an SFX0 sample resource.
typedef struct SpuSampleRes {
    unsigned int size;    // bytes of sample data
    unsigned char *data;  // offset in the file, a pointer once loaded
    unsigned char loop;
    unsigned char format; // 1 = DSP ADPCM
    unsigned short padA;
    unsigned short magic; // 0xCFFE
    // unkE, unk14, unk18 and unk1C are only byte-swapped on load.
    unsigned short unkE;
    unsigned int rate;    // Hz
    unsigned int unk14;
    unsigned short unk18;
    // Bits per sample: 16 with format not 1 has the data swapped too.
    unsigned short bits;  // 0x1A
    unsigned short unk1C;
    unsigned short pad1E;
    // The DSP header, copied into the SpuSample when format is 1.
    DSPADPCMHeader adpcmInfo;
} SpuSampleRes;


// One of the Spu's 32 voices.
typedef struct SpuVoice {
    // Its index in gSpuVoices; only printed by the panics.
    int channel;
    AXVPB *vpb;            // 0x04 AXVPB
    float volume;         // 0x08
    float pan;            // 0x0C -1 (left) .. 1 (right)
    // Starts as sample->rate, which playback multiplies by again, until set.
    float pitch;          // 0x10
    float depth;          // 0x14 -1 (back) .. 1 (front)
    unsigned int remotes; // 0x18 Wii Remote speakers to play on (bit per remote)
    SpuSample *sample;    // 0x1C
    // Set while the voice is allocated.
    unsigned char active; // 0x20
    unsigned char start;  // 0x21 start requested
    // Set on the first update after a start is asked for; the voice itself starts on a later update.
    unsigned char startAck; // 0x22
    unsigned char play;   // 0x23 should be playing
    unsigned char wasPlaying; // 0x24 play as of the last update
    unsigned char loop;   // 0x25
    char pad26[0x28 - 0x26];
    unsigned int lastPos; // 0x28 playback position at the last refill check
} SpuVoice;


extern char gDtkResetSeen;
extern int gSpuOutputMode;  // SoundOutputMode: mono, stereo or surround
extern void SpuHandleWpadConnect(int channel, int result);
extern float gRemoteSpeakerVolumes[];

int gSpuAppliedOutputMode = kSpuOutputModeUnapplied;  // output mode last applied

extern void OnRemoteSpeakerOn(s32 channel, s32 result);
void MarkRemoteSpeakerReady(s32 chan, s32 result);
// Per-remote speaker state (4 remotes).
typedef struct SpuRemote {
    // Set by MarkRemoteSpeakerReady, cleared on a new WPAD connect.
    unsigned char ready;
    unsigned char wenc[0x20];  // 0x01 WENC encoder state
    char pad21[3];
    int restart;               // 0x24 restart the encoder with the next block
    // Only ever zeroed.
    int unk28;
} SpuRemote;
extern SpuRemote gSpuRemotes[4];
extern char gSpuPackageNames[][0x20];  // names of the loaded sound packages
extern int gSpuPackageCount;
extern int gSpuCacheCount;
extern struct SpuSample **gSpuCache;
extern int CacheSetEntrySample(ResEntry* entry, u32 , ResourceSet* , void* );
extern int LoadSpuSampleToCache(char *name);
extern int gSpuActiveVoiceCount;
extern OSAlarm gSpuSpeakerAlarm;  // 150 Hz alarm that runs SendRemoteSpeakerAudio
extern void *gSpuAramBuffer;
extern unsigned int gSpuAramBufferSize;  // ARAM buffer size
// Copies `size` bytes to "ARAM" (main memory here) and flushes them.
void CopyToAram(void *dst, void *src, int size, int dir) {
    u8* d = (u8*)dst;
    memcpy(d, src, size);
    DCFlushRange(d, size);
}

extern unsigned char gSpuRunning;

// This function has no callers. It keeps four ARAM allocation messages present in the game even though
// the game has no code for this function.
void SpuAramMessages(int i, char *name, int size, unsigned int base, unsigned int end) {
    DebugPrint("reacquire %d!\n", i);
    GamePanic("Spu: Can't fit %s into ARAM (%d bytes)", name, size);
    DebugPrint(" %2d: %16s : 0x%08x %d", i, name, base, size);
    DebugPrint("aram_base: %08x  last_end: %08x", base, end);
}

// Looks up the SFX0 resource `name` (version 3); on the first fetch since it was loaded (ResourceGet's `got`), its
// little-endian header and 16-bit PCM data are swapped, its data offset becomes a pointer and the data is flushed
// for the DSP.
SpuSampleRes *SpuGetSampleResource(const char* name) {
    u32 version;
    bool first;
    bool swapped;
    SpuSampleRes *res;
    unsigned short *p;

    res = (SpuSampleRes *)ResourceGet(name, 'SFX0', &version, 0, &first, &swapped);
    if (res != 0) {
        if (version != 3) {
            GamePanic("Spu: %s has wrong version (%x != %x)", name, version, 3);
        }
        if (swapped) {
            SwapWord(&res->size);
            SwapWord(&res->data);
            SwapHalf(&res->magic);
            SwapHalf(&res->unkE);
            SwapWord(&res->rate);
            SwapWord(&res->unk14);
            SwapHalf(&res->unk18);
            SwapHalf(&res->bits);
            SwapHalf(&res->unk1C);
            res->data = (unsigned char *)res + (unsigned int)res->data;
            if (res->bits == 16 && res->format != 1) {
                p = (unsigned short *)res->data;
                for (int i = 0; i < (int)res->size / 2; i++) {
                    SwapHalf(p);
                    p++;
                }
            }
            DCFlushRange(res->data, res->size);
        }
        return res;
    }
    return 0;
}
typedef struct SpuAdpcmLoop {
    // The stream buffer's first byte, the frame header; yn1 and yn2 are set to 0.
    unsigned short predScale;
    unsigned short yn1;
    unsigned short yn2;
} SpuAdpcmLoop;

extern volatile unsigned char gSpuUpdatePending;
extern volatile unsigned char gSpuUpdating;

extern "C" void AXSetVoiceAdpcmLoop(AXVPB *vpb, SpuAdpcmLoop *loop);

// Not in the game's code: the ARQ and Spu test functions are gone, but their messages are still in the game.
// These bodies only hold those messages.
void SpuTestMessages(void *req, void *pending, unsigned int addr) {
    GamePanic("spu: unknown arq request %p (vs %p)", req, pending);
    DebugPrint("aram addr = %x", addr);
    DebugPrint("copying noise to ARAM...");
    DebugPrint("filled ARAM with noise!");
    DebugPrint("Spu Test!");
    DebugPrint("spotter.sfx");
    DebugPrint("got sample");
    DebugPrint("got channel");
    DebugPrint("going into loop");
    DebugPrint("done with loop");
    DebugPrint("released channel");
    DebugPrint("forgot sample!");
}

// AX frame callback (registered with AXRegisterCallback in SpuBegin): for every started voice on a stream, refills
// the half of its buffer that playback has just left (with silence during a disc error) and flushes it for the DSP;
// then sets gSpuUpdatePending for UpdateSpuVoices.
void RefillStreamingVoiceBuffers(void) {
    int level;
    int i;
    SpuVoice *v;
    SpuSample *s;
    SpuAdpcmLoop loop;

    if (gSpuRunning && !gSpuUpdating) {
        level = OSEnableInterrupts();
        int muted = IsDiscErrorActive();
        gSpuRefilling = 1;
        for (i = 0; i < 0x20; i++) {
            v = &gSpuVoices[i];
            s = v->sample;
            if (v->active && s != 0 && s->type == 1 && !v->start) {
                unsigned int pos = *(unsigned int *)&v->vpb->pb.addr.currentAddressHi;  // high and low word in one read
                if (s->adpcm) {
                    pos >>= 1;
                } else {
                    pos <<= 1;
                }
                unsigned int half = s->size >> 1;
                unsigned int mid = s->addr + half;
                if (pos < v->lastPos) {
                    if (!muted) {
                        s->fill(s->data + half, half, s->fillArg);
                    } else {
                        memset(s->data + half, 0, half);
                    }
                    DCFlushRange(s->data + half, half);
                }
                if (pos >= mid && v->lastPos < mid) {
                    if (!muted) {
                        s->fill(s->data, half, s->fillArg);
                    } else {
                        memset(s->data, 0, half);
                    }
                    if (s->adpcm) {
                        loop.predScale = *s->data;
                        loop.yn1 = 0;
                        loop.yn2 = 0;
                        AXSetVoiceAdpcmLoop(v->vpb, &loop);
                    }
                    DCFlushRange(s->data, half);
                }
                v->lastPos = pos;
            }
        }
        gSpuUpdatePending = 1;
        gSpuRefilling = 0;
        OSRestoreInterrupts(level);
    }
}

// Not in the game's code.
float SpuClampVolume(float volume) { return volume > 1.0f ? 1.0f : (volume < 0.0f ? 0.0f : volume); }
// Converts a 0..1 volume to a remote-speaker mix level (0..0x8000), rounding to nearest.
unsigned short ConvertVolumeToSpeakerMix(float volume) {
    float value = 32768.0f * volume;
    int converted = Round(value);
    return MinI(MaxI(converted, 0), 0x8000);
}

// Wii Remote speaker setup, last step: the speaker is playing, so mark the remote ready and reset its encoder.
void MarkRemoteSpeakerReady(s32 chan, s32 result) {
    if (result == 0) {
        SpuRemote *r = &gSpuRemotes[chan];
        r->ready = 1;
        r->restart = 1;
        r->unk28 = 0;
        memset(r->wenc, 0, sizeof(r->wenc));
        DebugPrint("spu: chan[%d] is ready", chan);
    }
}

// Requests speaker command 4 with MarkRemoteSpeakerReady as the callback only if the preceding command succeeded.
void OnRemoteSpeakerOn(s32 channel, s32 result) {
    if (result == 0) WPADControlSpeaker(channel, 4, MarkRemoteSpeakerReady);
}

// Clears the remote's ready flag. A nonnegative connection result requests speaker control with OnRemoteSpeakerOn.
void SpuHandleWpadConnect(int channel, int result) {
    DebugPrint("spu: WPAD connect callback(%d) : %s", channel,
                 result < 0 ? "disconnect" : "connect");
    gSpuRemotes[channel].ready = 0;
    if (result >= 0) WPADControlSpeaker(channel, 1, OnRemoteSpeakerOn);
}


extern "C" void WENCGetEncodeData(void *, int, short *, int, void *);

extern short gSpuRemoteSamples[];
extern volatile int gSpuPlayingRemotes;
// For each Wii Remote that can accept data and has radio sensitivity above 85, ask
// for 40 samples. Send a full set as 20 encoded bytes if the speaker is ready and
// a voice selected that Remote in the last ten sound updates. If either speaker
// condition fails with all 40 samples available, skip the send and restart the
// encoder the next time this Remote receives audio.
void SendRemoteSpeakerAudio(OSAlarm*, OSContext*) {
    SpuRemote *r = gSpuRemotes;
    short *samples = gSpuRemoteSamples;
    int i;
    int any = 0;
    for (i = 0; i < 4; i++) {
        unsigned char data[0x14];
        int level = OSDisableInterrupts();
        if (WPADCanSendStreamData(i) && GetRemoteSensitivity(i) > 0x55 && AXRmtGetSamples(i, samples, 0x28) == 0x28) {
            any = 1;
            if (r->ready && (gSpuPlayingRemotes & (1 << i))) {
                int flag = r->restart == 0;
                if (r->restart) {
                    r->restart = 0;
                }
                WENCGetEncodeData(r->wenc, flag, samples, 0x28, data);
                WPADSendStreamData(i, data, 0x14);
            } else {
                r->restart = 1;
            }
        }
        OSRestoreInterrupts(level);
        r++;
        samples += 0x28;
    }
    if (any) {
        AXRmtAdvancePtr(0x28);
    }
}

// Calls AXQuit only in phase 1 and returns zero in every phase.
int QuitSpu(int phase, int mode) {
    if (phase == 1) AXQuit();
    return 0;
}

void SetRemoteSpeakerVolume(int channel, float volume);

// Copies the current WPAD speaker volume into the remote speaker volume slots for channels 0 through 3.
void SpuApplySpeakerVolume(void) {
    for (int i = 0; i < 4; i++) {
        SetRemoteSpeakerVolume(i, GetWpadSpeakerVolume());
    }
}

extern void *gSpuAramAllocation;
extern void *gSpuAramBase;
extern PtrInt gSpuZeroAram;  // 128 KB of zeros (all of aram_buf) that non-looping voices loop into at their end

extern "C" long long OSGetTime(void);

extern void RefillStreamingVoiceBuffers(void);
extern void SendRemoteSpeakerAudio(OSAlarm*, OSContext*);

// Starts the Spu: takes a 128 KB MEM2 buffer ("aram_buf") and fills it with zeros, starts AI/AX, allocates the
// sample, voice and cache tables, acquires the 32 voices, registers the stream refill as the AX frame callback,
// starts DTK and the 150 Hz Wii Remote speaker alarm.
void SpuBegin(void) {
    float *vol;
    int i;
    AXVPB *vpb;
    unsigned char *zero;

    DebugPrint("+SpuBegin");
    gSpuOutputMode = kSoundStereo;
    gSpuAramBufferSize = 0x20000;
    UseMem2ForNextAlloc();
    gSpuAramBase = gSpuAramAllocation = gSpuAramBuffer = MemAlloc("aram_buf", gSpuAramBufferSize);
    DCInvalidateRange(gSpuAramBase, gSpuAramBufferSize);
    DebugPrint("spu: aram_base: %x -- %x (%dK)", gSpuAramBase, gSpuAramBufferSize, gSpuAramBufferSize >> 10);
    AIInit(0);
    AXInit();
    AXSetMode(0);
    gSpuSamples = new ("SpuSample") SpuSample[0x100];
    gSpuVoices = new ("SpuChannel") SpuVoice[0x20];
    gSpuCache = new ("Spucache") SpuSample *[0x100];
    gSpuCacheCount = 0;
    memset(gSpuSamples, 0, 0x100 * sizeof(SpuSample));
    memset(gSpuVoices, 0, 0x20 * sizeof(SpuVoice));
    for (i = 0; i < 0x20; i++) {
        vpb = AXAcquireVoice(0x1F, 0, 0);
        if (vpb == 0) {
            GamePanic("Spu: can't acquire voice %d", i);
        }
        AXSetVoiceState(vpb, 0);
        AXSetVoiceType(vpb, 0);
        gSpuVoices[i].channel = i;
        gSpuVoices[i].vpb = vpb;
    }
    gSpuZeroAram = (PtrInt)gSpuAramAllocation + (gSpuAramBufferSize - 0x20000);
    SetMemAlignment(0x20);
    zero = new ("zero_buf") unsigned char[0x20000];
    memset(zero, 0, 0x20000);
    CopyToAram((void *)gSpuZeroAram, zero, 0x20000, 1);
    delete[] zero;
    AXRegisterCallback(RefillStreamingVoiceBuffers);
    InitDtk();
    OSCreateAlarm(&gSpuSpeakerAlarm);
    OSSetPeriodicAlarm(&gSpuSpeakerAlarm, OSGetTime(), OS_NSEC_TO_TICKS(6666667), SendRemoteSpeakerAudio);
    vol = gRemoteSpeakerVolumes;
    for (i = 0; i < 4; i++) {
        *vol++ = 1.0f;
    }
    RegisterResetCallback(QuitSpu, "Spu");
    gSpuRunning = 1;
    SpuApplySpeakerVolume();
}

extern unsigned char gSpuRunning;

// Shuts the Spu down: stops its alarm, frees the 32 voices (reporting any still playing), reports samples still
// referenced, frees the tables and quits AX.
void SpuShutdown(void) {
    int i;
    OSCancelAlarm(&gSpuSpeakerAlarm);
    gSpuRunning = 0;
    DtkEnd();
    for (i = 0; i < 0x20; i++) {
        if (gSpuVoices[i].active != 0) {
            GamePanic("Spu: channel %s still in use", gSpuVoices[i].sample);
        }
        AXFreeVoice(gSpuVoices[i].vpb);
        gSpuVoices[i].vpb = 0;
    }
    for (int j = 0; j < 0x100; j++) {
        if (gSpuSamples[j].refs > 0) {
            GamePanic("Spu: sample %s still in use", gSpuSamples[j].name);
        }
    }
    delete[] gSpuVoices;
    gSpuVoices = 0;
    delete[] gSpuSamples;
    gSpuSamples = 0;
    delete[] gSpuCache;
    gSpuCache = 0;
    AXQuit();
    AIReset();
    gSpuAramBufferSize = 0;
    if (gSpuAramBuffer != 0) {
        MemFreeType1(gSpuAramBuffer);
        gSpuAramBuffer = 0;
    }
}

// Empty. VoiceSoundMixer::vf40 calls it, and nothing calls vf40.
extern "C" void fn_802E5824(void) {
}

// Empty. VoiceSoundMixer::vf44 calls it, and nothing calls vf44.
extern "C" void fn_802E5828(void) {
}

// Loads sample `name` into the next cache slot (256 at most); returns whether it loaded.
int LoadSpuSampleToCache(char *name) {
    if (gSpuCacheCount < 0x100) {
        gSpuCache[gSpuCacheCount] = GetSpuSample(name);
        if (gSpuCache[gSpuCacheCount] == 0) {
            return 0;
        }
        gSpuCacheCount++;
        return 1;
    }
    return 0;
}

// Resource callback: continue while the sample named by this entry loads.
int CacheSetEntrySample(ResEntry* entry, u32, ResourceSet*, void*) {
    return LoadSpuSampleToCache(entry->name);
}

extern char gSpuPackageNames[][0x20];  // names of the loaded sound packages
extern int gSpuPackageCount;
extern int gSpuCacheCount;
extern struct SpuSample **gSpuCache;
extern int LoadSpuSampleToCache(char *name);
// Returns the cache load result for an SFX0 entry's name and returns 1 for other types.
int CacheSetSfx0Entry(ResEntry* entry, u32 type, ResourceSet*, void*) {
    if (type == 'SFX0') return LoadSpuSampleToCache(entry->name);
    return 1;
}

// Records and loads the set, then caches samples by resident entry name until a cache load fails.
void LoadSpuSampleSet(const char *name) {
    SafeStrCopy(gSpuPackageNames[gSpuPackageCount++], name, 0x20);
    LoadResourceSetNow(name);
    ForEachResourceInSet(CacheSetEntrySample, 0, name);
}

// Caches the sample named by format "*%s/%s" with (package, sample).
void SpuCacheSample(const char *package, const char *sample) {
    char name[0x100];
    sprintf(name, "*%s/%s", package, sample);
    DebugPrint("Spu: caching %s", name);
    if (LoadSpuSampleToCache(name) == 0) {
        DebugPrint("Spu: couldn't cache %s", name);
    }
}

// Records and loads the package, then caches resident SFX0 entries until a cache load fails.
void LoadSpuPackage(const char *name) {
    SafeStrCopy(gSpuPackageNames[gSpuPackageCount++], name, 0x20);
    LoadResourceSetNow(name);
    ForEachResourceInSet(CacheSetSfx0Entry, 0, name);
}

// Releases every cached sample and unloads the sound packages.
void ReleaseSpuSamplesAndPackages(void) {
    for (int i = 0; i < gSpuCacheCount; i++) {
        ReleaseSpuSample(gSpuCache[i]);
    }
    gSpuCacheCount = 0;
    for (int i = 0; i < gSpuPackageCount; i++) {
        ResourceSetForget(gSpuPackageNames[i]);
    }
    gSpuPackageCount = 0;
}

extern SpuSampleRes *SpuGetSampleResource(const char* name);

// Returns the cached sample for `name` (its directory stripped), adding a reference; loads it into a free slot
// when it is not cached yet.
SpuSample *GetSpuSample(const char* name) {
    const char *base;
    const char* slash;
    int i;
    int free;
    SpuSampleRes *res;
    UPtrInt addr;
    float length;
    unsigned short magic;

    slash = strrchr(name, '/');
    if (slash != 0) {
        base = slash + 1;
    } else {
        base = name;
    }
    free = -1;
    // Reuse an already-loaded resident sample with the same basename or reserve the first free slot.
    for (i = 0; i < 0x100; i++) {
        if (gSpuSamples[i].refs != 0) {
            if (strcasecmp(base, gSpuSamples[i].name) == 0 && gSpuSamples[i].type == 0) {
                gSpuSamples[i].refs++;
                return &gSpuSamples[i];
            }
        } else if (free < 0) {
            free = i;
        }
    }
    if (free < 0) {
        GamePanic("Spu: out of samples (%s)", name);
    }
    // Load and validate the sample resource, compute playback duration, and populate the slot header. The magic
    // check cannot fire: the game writes 0xCFFE into the header first.
    res = SpuGetSampleResource(name);
    if (res == 0) {
        return 0;
    }
    res->magic = 0xCFFE;
    magic = res->magic;
    if (magic != 0xCFFE) {
        GamePanic("spu: %s is not a GameCube ADPCM format file (%x != %x)", name, magic, 0xCFFE);
    }
    unsigned int size = res->size;
    length = (float)(size >> 1) / 22050.0f;
    unsigned int alignedSize = (size + 0x3F) & ~0x3F;
    if (res->format == 1) {
        length *= 3.488817f;
    }
    float rate = (float)res->rate / 22050.0f;
    SpuSample *s = &gSpuSamples[free];
    memset(s, 0, sizeof(SpuSample));
    addr = (UPtrInt)res->data;
    if (addr & 0x1F) {
        GamePanic("spu: %s is misaligned (%p)!", base, addr);
    }
    s->size = alignedSize;
    s->refs = 1;
    s->type = 0;
    s->adpcm = res->format == 1;
    s->loop = res->loop;
    if (s->adpcm) {
#ifdef __MWERKS__
        memcpy(&s->adpcmInfo, &res->adpcmInfo, sizeof(s->adpcmInfo));
#else
        PortCopyDspAdpcm(&s->adpcmInfo, &res->adpcmInfo);  // PORT: copy, then swap the big-endian DSP header
#endif
    } else {
        memset(&s->adpcmInfo, 0, sizeof(s->adpcmInfo));
    }
    s->users = 0;
    s->rate = rate;
    s->length = length / rate;
    strcpy(s->name, base);
    s->addr = addr;
    s->res = res;
    return s;
}




// Drops a reference to a cached sample, freeing its data with the last one.
void ReleaseSpuSample(SpuSample *smp) {
    if (smp->refs == 1 && smp->users > 0) {
        GamePanic("Spu: sample %s still in use by %d channels", smp, smp->users);
    }
    if (--smp->refs == 0 && smp->res != 0) {
        ReleaseResource(smp->res);
        smp->res = 0;
    }
}

// Creates a streaming sample: a zeroed `size`-byte buffer in a free slot that `fill(arg)` keeps topped up.
SpuSample *CreateSpuStream(const char *name, u32 size, int format, int (*fill)(void *, int, int), int arg) {
    int free = -1;
    SpuSample *s;

    for (int i = 0; i < 0x100; i++) {
        if (gSpuSamples[i].refs == 0) {
            free = i;
            break;
        }
    }
    if (free < 0) {
        GamePanic("spu: out of samples for stream %s", name);
    }
    s = &gSpuSamples[free];
    memset(s, 0, sizeof(SpuSample));
    SetMemAlignment(0x80);
    UseMem2ForNextAlloc();
    s->data = new ("stream_buf") unsigned char[size];
    memset(s->data, 0, size);
    s->loop = 1;
    s->addr = (unsigned int)(UPtrInt)OSCachedToPhysical(s->data);
    s->size = size;
    s->refs = 1;
    s->type = 1;
    s->adpcm = format == 1;
    s->fill = fill;
    s->fillArg = arg;
    s->users = 0;
    s->rate = 1.0f;
    s->length = 1000.0f;
    SafeStrCopy(s->name, name, 0x20);
    return s;
}

// Stop the game if any playback channel still uses the music stream.
// Otherwise free the memory holding the stream's audio.
void FreeSpuStream(SpuSample *smp) {
    if (smp->users > 0) {
        GamePanic("Spu: stream %s still in use by %d channels", smp, smp->users);
    }
    delete[] smp->data;
    smp->data = 0;
    smp->refs = 0;
}


// Give the voice the first sample's duration in seconds, even for a pair. The voice adds a margin
// and uses that time limit only for sounds played without looping.
// A missing sample would give zero. The voice checks for it before asking.
float GetSpuSampleLength(SpuSample *sample) {
    if (sample != 0) return sample->length;
    return 0.0f;
}

extern struct SpuVoice* gSpuVoices;
extern struct SpuVoice* gSpuVoices;
// Takes the first free voice for `sample` (not playing, centered, front, full volume, no remotes, pitch = the
// sample's rate) and marks it for setup by UpdateSpuVoices; returns it, or 0 when all 32 are busy.
SpuVoice *SpuAllocVoice(SpuSample *sample) {
    for (int i = 0; i < 0x20; i++) {
        SpuVoice *v = &gSpuVoices[i % 0x20];
        if (!v->active) {
            OSDisableInterrupts();
            v->active = 1;
            v->sample = sample;
            v->volume = 1.0f;
            v->pan = 0.0f;
            v->depth = 1.0f;
            v->remotes = 0;
            v->pitch = sample->rate;
            v->play = 0;
            v->loop = 0;
            sample->users++;
            v->start = 1;
            v->startAck = 0;
            v->lastPos = 0;
            OSEnableInterrupts();
            gSpuActiveVoiceCount++;
            return v;
        }
    }
    return 0;
}

// A playing voice triggers GamePanic. A stopped voice is freed, reducing the sample user and active voice counts.
void FreeSpuVoice(SpuVoice *v) {
    if (v->play != 0) {
        GamePanic("Spu: channel %d/%s is still playing", v->channel, v->sample);
    }
    v->sample->users -= 1;
    v->active = 0;
    gSpuActiveVoiceCount -= 1;
}

// Clears the voice's loop flag and sets its play request.
void PlaySpuVoice(SpuVoice *v) {
    v->loop = 0;
    v->play = 1;
}

// Sets loop and play to 1 when play is zero. Leaves an existing play request unchanged.
void PlaySpuVoiceLooped(SpuVoice *v) {
    if (v->play == 0) {
        v->loop = 1;
        v->play = 1;
    }
}

// Clears the voice's play flag so the mixer can stop playback without freeing the voice.
void SpuStopVoice(SpuVoice *voice) {
    voice->play = 0;
}

// Stores the voice volume unchanged for the main and remote speaker mixes.
void SetSpuVoiceVolume(SpuVoice *voice, float volume) {
    voice->volume = volume;
}

// Stores the requested voice pan except in mono, which forces zero.
void SetSpuVoicePan(SpuVoice *v, float pan) {
    if (gSpuOutputMode != kSoundMono) {
        v->pan = pan;
        return;
    }
    v->pan = 0.0f;
}

// Stores the requested depth in surround mode and 1 otherwise.
void SetSpuVoiceDepth(SpuVoice *v, float depth) {
    if (gSpuOutputMode == kSoundSurround) {
        v->depth = depth;
        return;
    }
    v->depth = 1.0f;
}

// Stores the voice pitch used to scale the sample rate when the playing voice's AX source ratio is updated.
void SetSpuVoicePitch(SpuVoice *voice, float pitch) { voice->pitch = pitch; }

// Empty in the game.
void SetSpuVoiceParam0(SpuVoice *, f32) {}

// Ignores voice parameter 1 at playback setup and during mixer updates.
void SetSpuVoiceParam1(SpuVoice *, f32) {}

// Discards voice parameter 2 for each handle before the caller sets its pitch.
void SetSpuVoiceParam2(SpuVoice *, f32) {}

// Stores the voice's remote speaker mask. The mixer uses the low two bits to select speaker levels.
void SpuSetVoiceRemotes(SpuVoice *voice, int remotes) {
    voice->remotes = remotes;
}

// Stores a remote speaker volume at the supplied channel index without changing the other channels.
void SetRemoteSpeakerVolume(int channel, float volume) {
    gRemoteSpeakerVolumes[channel] = volume;
}

// Records the requested SPU output mode for the mixer to apply when it differs from the applied mode.
void SetSpuOutputMode(int mode) {
    gSpuOutputMode = mode;
}

extern int gSpuAppliedOutputMode;  // output mode last applied
extern int gSpuRemotesUsedIndex;
extern unsigned int gSpuRemotesUsed[10];  // remotes used in each of the last 10 updates

// Update playback only when the Wii audio hardware has requested an update since
// the last one. Handle repeated requests together. The mixer checks after adjusting
// playing sounds or stopping them all. The game also checks during disc errors.
// Apply output mode changes, then stop or start sounds and set up the audio data
// for playback. Loaded sounds can use PCM16 or ADPCM. SD card music streams use PCM16.
// Set speed, volume, left-right and front-back balance and Remote speaker levels.
// Remember which Remotes the voices selected over the last ten updates.
void UpdateSpuVoices(void) {
    int off;            // byte offset of voice i (and of history entry i)
    unsigned int used;  // remotes used this update
    int level;
    int i;
    SpuVoice *v;
    int wasPlaying;
    SpuSample *s;
    unsigned int start;
    unsigned int loop;
    unsigned int end;

    if (gSpuUpdatePending) {
        gSpuUpdatePending = 0;
        gSpuUpdating = 1;
        used = 0;
        if (gSpuOutputMode != gSpuAppliedOutputMode) {
            gSpuAppliedOutputMode = gSpuOutputMode;
            DebugPrint("spu: switching to mode %d", gSpuOutputMode);
            switch (gSpuOutputMode) {
            case kSoundMono:
            case kSoundStereo:
                AXSetMode(0);
                break;
            case kSoundSurround:
                AXSetMode(2);
                break;
            default:
                GamePanic("spu: bad sound mode %d", gSpuOutputMode);
                break;
            }
        }
        bool muted = IsHomeButtonActive() || IsDiscErrorActive();
        level = OSDisableInterrupts();
        // Acknowledge a fresh start now and load the sample on a later update
        for (i = 0, off = 0; i < 0x20; i++, off += sizeof(SpuVoice)) {
            v = (SpuVoice *)((unsigned char *)gSpuVoices + off);
            wasPlaying = v->wasPlaying;
            int starting = v->start;
            v->wasPlaying = v->play;
            if ((wasPlaying && !v->play) || (starting && !v->startAck)) {
                AXPBVE ve;
                AXSetVoiceState(v->vpb, 0);
                wasPlaying = 0;
                memset(&ve, 0, sizeof(ve));
                AXSetVoiceVe(v->vpb, &ve);
            }
            if (v->active) {
                if (v->start && !v->startAck) {
                    v->startAck = 1;
                    continue;
                }
                if (v->start && v->play) {
                    v->start = 0;
                    wasPlaying = 0;
                    // AX counts PCM addresses in halfwords and ADPCM addresses in nibbles
                    s = v->sample;
                    if (s->type == 0 && !s->adpcm) {
                        AXPBADDR addr;
                        AXSetVoiceType(v->vpb, 0);
                        start = (int)s->addr / 2;
                        memset(&addr, 0, sizeof(addr));
                        addr.loopFlag = v->loop;
                        addr.format = 10;
                        if (v->loop) {
                            addr.loopAddressHi = start >> 16;
                            addr.loopAddressLo = start;
                        } else {
                            loop = gSpuZeroAram / 2;
                            addr.loopAddressHi = loop >> 16;
                            addr.loopAddressLo = loop;
                        }
                        end = start + (int)s->size / 2 - 1;
                        addr.endAddressHi = end >> 16;
                        addr.endAddressLo = end;
                        addr.currentAddressHi = start >> 16;
                        addr.currentAddressLo = start;
                        AXSetVoiceAddr(v->vpb, &addr);
                    } else if (s->type == 0 && s->adpcm) {
                        AXPBADDR addr;
                        AXPBADPCM adpcm;
                        AXSetVoiceType(v->vpb, 0);
                        start = s->addr * 2 + 2;
                        memset(&addr, 0, sizeof(addr));
                        addr.loopFlag = v->loop;
                        addr.format = 0;
                        if (v->loop) {
                            loop = start + s->adpcmInfo.loopStart;
                            addr.loopAddressHi = loop >> 16;
                            addr.loopAddressLo = loop;
                        } else {
                            loop = gSpuZeroAram * 2 + 2;
                            addr.loopAddressHi = loop >> 16;
                            addr.loopAddressLo = loop;
                        }
                        end = start + s->adpcmInfo.loopEnd - 2;
                        addr.endAddressHi = end >> 16;
                        addr.endAddressLo = end;
                        addr.currentAddressHi = start >> 16;
                        addr.currentAddressLo = start;
                        memset(&adpcm, 0, sizeof(adpcm));
                        memcpy(adpcm.a, s->adpcmInfo.coef, sizeof(adpcm.a));
                        adpcm.gain = s->adpcmInfo.gain;
                        adpcm.pred_scale = s->adpcmInfo.predScale;
                        adpcm.yn1 = s->adpcmInfo.yn1;
                        adpcm.yn2 = s->adpcmInfo.yn2;
                        AXSetVoiceAddr(v->vpb, &addr);
                        AXSetVoiceAdpcm(v->vpb, &adpcm);
                    } else if (s->type == 1 && !s->adpcm) {
                        AXPBADDR addr;
                        AXSetVoiceType(v->vpb, 0);
                        start = (int)s->addr / 2;
                        memset(&addr, 0, sizeof(addr));
                        addr.loopFlag = 1;
                        addr.format = 10;
                        end = start + (s->size >> 1) - 1;
                        addr.loopAddressHi = start >> 16;
                        addr.loopAddressLo = start;
                        addr.endAddressHi = end >> 16;
                        addr.endAddressLo = end;
                        addr.currentAddressHi = start >> 16;
                        addr.currentAddressLo = start;
                        AXSetVoiceAddr(v->vpb, &addr);
                        s->rate = 2.0f;
                    } else if (s->type == 1) {
                        AXPBADDR addr;
                        DSPADPCMHeader hdr;
                        AXPBADPCM adpcm;
                        AXSetVoiceType(v->vpb, 1);
                        start = s->addr * 2 + 2;
                        memset(&addr, 0, sizeof(addr));
                        addr.loopFlag = 1;
                        addr.format = 0;
                        addr.loopAddressHi = start >> 16;
                        addr.loopAddressLo = start;
                        end = start + s->size * 2 - 3;
                        addr.endAddressHi = end >> 16;
                        addr.endAddressLo = end;
                        addr.currentAddressHi = start >> 16;
                        addr.currentAddressLo = start;
                        memset(&hdr, 0, sizeof(hdr));
#ifdef __MWERKS__
                        s->fill(&hdr, sizeof(hdr), s->fillArg);
#else
                        PortFillDspAdpcm(s, &hdr);  // PORT: read, then swap the streamed sample's big-endian DSP header
#endif
                        s->rate = (float)hdr.sampleRate / 22050.0f;
                        s->fill(s->data, s->size, s->fillArg);
                        DCFlushRange(s->data, s->size);
                        AXSetVoiceAddr(v->vpb, &addr);
                        memset(&adpcm, 0, sizeof(adpcm));
                        memcpy(adpcm.a, hdr.coef, sizeof(adpcm.a));
                        adpcm.gain = hdr.gain;
                        adpcm.pred_scale = hdr.predScale;
                        adpcm.yn1 = hdr.yn1;
                        adpcm.yn2 = hdr.yn2;
                        AXSetVoiceAdpcm(v->vpb, &adpcm);
                    } else {
                        GamePanic("spu: bad sample type %d", s->type);
                    }
                    AXPBSRC src;
                    memset(&src, 0, sizeof(src));
                    src.ratioHi = 1;
                    src.ratioLo = 0;
                    src.currentAddressFrac = 0;
                    AXSetVoiceSrcType(v->vpb, 1);
                    AXSetVoiceSrc(v->vpb, &src);
                }
                // HOME and disc errors zero both the playback rate and the volume
                if (v->play) {
                    AXPBVE ve;
                    AXPBMIX mix;
                    AXPBRMTMIX rmt;
                    AXSetVoiceSrcRatio(v->vpb, muted ? 0.0f : v->sample->rate * ((22050.0f / 32000.0f) * v->pitch));
                    memset(&ve, 0, sizeof(ve));
                    float vol = v->volume;
                    if (1.0f < vol) {
                        vol = 1.0f;
                    }
                    ve.currentVolume = 0.75f * (32767.0f * vol);
                    ve.currentDelta = 0;
                    if (muted) {
                        ve.currentVolume = 0;
                    }
                    AXSetVoiceVe(v->vpb, &ve);
                    memset(&mix, 0, sizeof(mix));
                    float left = 1.0f - v->pan;
                    left = MinF(left, 1.0f);
                    float right = 1.0f + v->pan;
                    right = MinF(right, 1.0f);
                    float front = 1.0f + v->depth;
                    front = MinF(front, 1.0f);
                    float back = 1.0f - v->depth;
                    back = MinF(back, 1.0f);
                    mix.vL = 32767.0f * (left * front);
                    mix.vR = 32767.0f * (right * front);
                    mix.vS = 32767.0f * (left * back);
                    mix.vAuxCL = 32767.0f * (right * back);
                    AXSetVoiceMix(v->vpb, &mix);
                    unsigned int remotes = v->remotes;
                    used |= remotes;
                    if (remotes) {
                        AXSetVoiceRmtOn(v->vpb, 1);
                    } else {
                        AXSetVoiceRmtOn(v->vpb, 0);
                    }
                    memset(&rmt, 0, sizeof(rmt));
                    if (remotes & 1) {
                        rmt.vAux0 = rmt.vMain0 = ConvertVolumeToSpeakerMix(gRemoteSpeakerVolumes[0] * v->volume);
                    }
                    if (remotes & 2) {
                        rmt.vAux1 = rmt.vMain1 = ConvertVolumeToSpeakerMix(gRemoteSpeakerVolumes[1] * v->volume);
                    }
                    AXSetVoiceRmtMix(v->vpb, &rmt);
                }
                if (v->play && !wasPlaying) {
                    AXSetVoiceState(v->vpb, 1);
                }
            }
        }
        OSRestoreInterrupts(level);
        gSpuRemotesUsed[gSpuRemotesUsedIndex++] = used;
        if (gSpuRemotesUsedIndex >= 10) {
            gSpuRemotesUsedIndex = 0;
        }
        for (i = 0; i < 10; i++) {
            used |= gSpuRemotesUsed[i];
        }
        gSpuPlayingRemotes = used;
        gSpuUpdating = 0;
    }
}

// Not in the game's code: the stream track functions are gone, but their messages are still in the game. These
// bodies only hold those messages.
void SpuStreamMessages(char *name) {
    GamePanic("spu: can't open stream %s", name);
    DebugPrint("spu: queued track %s", name);
    GamePanic("spu: sound stream destroy timeout!");
}

// Returns "!!" for every sample.
const char* SpuGetSampleName(SpuSample *) {
    return "!!";
}

// Sets gDtkResetSeen during phase one of DTK reset. Nothing reads the flag in this build.
void OnDtkReset(void) {
    gDtkResetSeen = 1;
}

// Calls OnDtkReset through the function pointer helper in phase 1. Returns zero in every phase.
int DtkResetHandler(int phase, int mode) {
    if (phase == 1) {
        CallFunctionPointer(OnDtkReset);
    }
    return 0;
}

// Calls the empty OnDtkInit hook and registers DtkResetHandler for system reset.
void InitDtk(void) {
    OnDtkInit();
    RegisterResetCallback(DtkResetHandler, "DTK");
}
// Empty DTK shutdown hook. The SPU and voice mixer each handle their own voice cleanup after it returns.
void DtkEnd(void) {
}

// Writes an empty status string to the caller's buffer for every voice.
void SpuFormatVoiceStatus(int voice, char* text) {
    *text = 0;
}

// Clears speaker readiness for every connection result and requests speaker setup only for nonnegative results.
void SpuNotifyRemoteConnection(int channel, int result) {
    SpuHandleWpadConnect(channel, result);
}

char gSpuPackageNames[8][0x20];
unsigned int gSpuRemotesUsed[10];
float gRemoteSpeakerVolumes[4];
OSAlarm gSpuSpeakerAlarm;
short gSpuRemoteSamples[4 * 0x28];
SpuRemote gSpuRemotes[4];
