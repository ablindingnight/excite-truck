// Declarations shared by the Bink units (game/binkcore.c, game/binkdec.c): types, bit-reader macros, externs.
// Generated from the declarations of binkcore.c when the unit was split (2026-11-16, Bink session).
#ifndef GAME_BINK_INTERNAL_H
#define GAME_BINK_INTERNAL_H
// Shared internal Bink player structures imported from github.com/orangedude27/excite-truck (CC0).
#include "game/bg.h"
#include "game/bink.h"
#include <string.h>
#include <types.h>
#include "game/ptrint.h"  // PtrInt in the declarations below
#include <revolution/AX/AXPB.h>
extern f64 cos(f64);
extern f64 sin(f64);
extern const u8 gBinkHuffLookup0[];
extern const u8 gBinkHuffLookup1[];
extern const u8 gBinkHuffLookup2[];
extern const u8 gBinkHuffLookup3[];
extern const u8 gBinkHuffLookup4[];
extern const u8 gBinkHuffLookup5[];
extern const u8 gBinkHuffLookup6[];
extern const u8 gBinkHuffLookup7[];
extern const u8 gBinkHuffLookup8[];
extern const u8 gBinkHuffLookup9[];
extern const u8 gBinkHuffLookup10[];
extern const u8 gBinkHuffLookup11[];
extern const u8 gBinkHuffLookup12[];
extern const u8 gBinkHuffLookup13[];
extern const u8 gBinkHuffLookup14[];
extern const u8 gBinkHuffLookup15[];

extern void read_rle_samples(f32 * samples, s32 count, void * reader, f32 * bandScales, PtrInt bandEdges);
// Bit reader used by the audio and video decoders. Keeps the input start,
// next word, buffered value and number of bits left.
typedef struct {
    u32 value;  // Unread bits, with the next bit at the low end.
    u32 *next;  // Next word to fetch, even while value still holds bits from the last word.
    u32 count;
    u32 *start;  // Unquant measures bytes from here to next and masks the result with 0x1fffffff.
} BitReader8011;

// A decoder bundle: a buffer of values read from the bitstream on demand.
typedef struct Bundle8011 {
    u8 *cur;           // 0x00 next value to use
    // Refill requires cur == end. A zero count can put end back at data and leave cur past it.
    u8 *end;           // 0x04
    s32 valueBits;     // 0x08 bits per decoded value
    s32 signMask;      // 0x0C nonzero for a signed-value bundle
    u8 symbols[16];    // 0x10 Huffman symbol map
    u32 maxBits;       // 0x20 Huffman code length limit
    u8 *lookup;        // 0x24 code -> (length << 4 | symbol index)
    u32 countBits;     // 0x28 width of the value count
    // Base of the decoded values. The 16-bit bundle advances end by two bytes per value.
    u8 *data;          // 0x2C
} Bundle8011;

// Reads one bit from the reader state held in value/avail/next.
#define BINK_GETBIT(bit)        \
    if (avail == 0) {           \
        bit = *next;            \
        avail = 31;             \
        next++;                 \
        value = bit >> 1;       \
    } else {                    \
        bit = value;            \
        value >>= 1;            \
        avail--;                \
    }

// Reads the escape bit; when it is clear, also reads `width` value bits into v.
#define BINK_GETESC(flag, v, width)            \
    if (avail == 0) {                          \
        bit = *next;                           \
        next++;                                \
        if (!(bit & 1)) {                      \
            v = bit >> 1;                      \
            value = bit >> ((width) + 1);      \
            avail = 31 - (width);              \
            flag = 0;                          \
        } else {                               \
            value = bit >> 1;                  \
            avail = 31;                        \
            flag = 1;                          \
        }                                      \
    } else {                                   \
        avail--;                               \
        if (!(value & 1)) {                    \
            if (avail < (width)) {             \
                bit = *next;                   \
                next++;                        \
                value >>= 1;                   \
                v = value | (bit << avail);    \
                value = bit >> ((width) - avail);\
                avail = avail + 32 - (width);  \
                flag = 0;                      \
            } else {                           \
                v = value >> 1;                \
                value >>= (width) + 1;         \
                avail -= (width);              \
                flag = 0;                      \
            }                                  \
        } else {                               \
            value >>= 1;                       \
            flag = 1;                          \
        }                                      \
    }

// Reads `width` bits into v from the reader state held in value/avail/next.
#define BINK_GETBITS(v, width)                                    \
    if (avail < (width)) {                                        \
        u32 word = *next;                                         \
        next++;                                                   \
        v = (value | (word << avail)) & (0xFFFFFFFFU >> (32 - (width))); \
        value = word >> ((width) - avail);                        \
        avail = avail + 32 - (width);                             \
    } else {                                                      \
        v = value & (0xFFFFFFFFU >> (32 - (width)));              \
        value >>= (width);                                        \
        avail -= (width);                                         \
    }

#include <revolution/ARC/arc.h>
#include <revolution/OS/OSAlarm.h>
#include <revolution/OS/OSContext.h>
#include <revolution/DVD/dvd.h>

// One decoded stream feeding a voice: callbacks plus a ring buffer of decoded samples (0x17C bytes).
typedef struct StreamTrack {
    // Track callback tested before fetching a buffer. AX Ready can mix data itself and always returns zero.
    s32 (*IsActive)(struct StreamTrack *t);                    // 0x00
    // Unused with the silent US movies. AX installs a null buffer getter and Ready always returns zero before it.
    s32 (*GetBuffer)(struct StreamTrack *t, u8 **dst, u32 *len); // 0x04
    // Unused AX stub. Would ignore the byte count passed after a buffer copy. US movies have no audio tracks.
    void (*Commit)(struct StreamTrack *t, u32 len);            // 0x08
    // Unused AX hook. It would clamp volume to 0 through 32767 before applying a power curve. US movies have no audio.
    void (*SetVolume)(struct StreamTrack *t, s32 volume);     // 0x0C
    // The unused pan hook would map 0 through 65536 to a fraction for the channel gains. No US movie opens a track.
    void (*SetPan)(struct StreamTrack *t, s32 pan);           // 0x10
    // Unused track pause callback. Close requests pause, but none of the US movies has an audio track.
    void (*SetPaused)(struct StreamTrack *t, s32 paused);      // 0x14
    // Optional track callback given 1 or 0 for the sound request. AX returns the resulting playing flag.
    s32 (*Run)(struct StreamTrack *t, s32 run);                // 0x18
    // Closes track output on setup failure or shutdown. BinkClose releases the audio decoder separately.
    void (*Close)(struct StreamTrack *t);                      // 0x1C
    u8 pad20[0x28 - 0x20];
    // Audio ring capacity in bytes. The track's maximum size rounds up to a multiple of 256 and caps the fill target.
    u32 ringSize;    // 0x28
    // Base of the audio ring. Both cursors start here and a null base removes the track during opening.
    u8 *ringStart;   // 0x2C
    // One byte past the ring. Reads wrap here and the distance from writePtr limits the first copy.
    u8 *ringEnd;     // 0x30
    // Decoded audio write cursor. An exact fit leaves it at ringEnd until the next write wraps to ringStart.
    u8 *writePtr;    // 0x34
    // Next audio byte to consume. Padding moves it back and an overrun skips old bytes.
    u8 *readPtr;     // 0x38
    // Audio decoder returned by BinkAudioDecompressOpen. Frame decoding uses it until BinkClose releases it.
    PtrInt handle;      // 0x3C
    // Buffered audio bytes, including silence added to reach fillTarget. A ring overrun discards older bytes.
    u32 available;   // 0x40
    s32 eightBit;    // 0x44  (16-bit data delivered as 8-bit)
    // After this frame, checksound can drain below the minimum without masking the length to a block boundary.
    s32 deadline;    // 0x48
    u32 fillTarget;  // 0x4C  bytes to keep buffered
    u8 pad50[0x54 - 0x50];
    // AX mixes only when available bytes exceed one chunk. Ready returns zero before the generic deadline test.
    u32 minimum;     // 0x54
    // BinkOpen replaces a zero mask with -1. AX Ready returns zero, so the generic transfer never uses this mask.
    s32 blockMask;   // 0x58
    s32 dirty;       // 0x5C  set when the voices ran dry (silence was written)
    // No US movie has audio. With tracks, zero on the first would allow registration if a sound handler exists.
    s32 unk60;       // 0x60
    // Enables mixing even during prefill. Pause uses the separate stopping flag.
    s32 playing;     // 0x64
    // Unused AX latency of zero would leave 750 ms for the fill target before the ring size cap. No US movie has audio.
    s32 latency_ms;       // 0x68
    s32 gain;        // 0x6C  0x10000 = unity
    u32 rate;        // 0x70  Hz
    // Unused with silent US files. AX would use 16 bits per sample to convert silence padding bytes to milliseconds.
    s32 bits;        // 0x74
    s32 channels;    // 0x78  1 = one voice; otherwise left/right voices fed from interleaved data
    void *voices[2]; // 0x7C  AX voices (left, right)
    s16 *bufL;       // 0x84  voice buffers (bufL is also the allocation freed for both)
    // Stereo right channel in the second half of the allocation. For mono this points just past the buffer.
    s16 *bufR;       // 0x88
    u32 physL;       // 0x8C  physical addresses of the voice buffers
    // Unused right voice address one voice buffer past the left. US movies have no audio tracks.
    u32 physR;       // 0x90
    u32 bufSize;     // 0x94  bytes of interleaved data the voice buffers hold
    u32 voiceSize;   // 0x98  bytes per voice buffer
    // About 50 ms of audio in bytes, rounded up to a multiple of 256. Silence recovery clears two chunks.
    u32 chunk;       // 0x9C
    // The unused AX opener would save the requested frequency here. Buffer sizing uses the separate rate field.
    u32 curRate;     // 0xA0
    // AX opens at 0x7FFF. The power-curve volume callback is installed but never called here.
    s32 volume;      // 0xA4
    // Left gain for voice 0 stays at 0x67F8. AX installs Pan as SetPan, but nothing calls it here.
    s32 panL;        // 0xA8
    // Right gain stays at 0x67F8. Mono uses it on voice 0 and stereo on voice 1. No game call changes pan.
    s32 panR;        // 0xAC
    // Set when streaming starts. With this clear, resume starts the voices only if prefill is complete.
    s32 ending;      // 0xB0
    // Pause sets this flag and resume clears it. Ready returns zero while it is set, even if playing is still set.
    s32 stopping;    // 0xB4
    u32 writePos;    // 0xB8  interleaved byte position in the voice buffers
    u32 pending;     // 0xBC  bytes the voices still need
    // Unused AX restart fill. Would restore pending to the smaller of buffer size and total audio bytes on sound start.
    u32 prefill;     // 0xC0
    u32 lastPos;     // 0xC4  last voice play position
    // Unused AX space limit of 90% of buffer size. Reaching it in Ready would clear two chunks for silence.
    u32 threshold;   // 0xC8
    // Last voice position sample time. Ready reuses a recent position but clears two chunks after a full interval.
    u32 lastTime;    // 0xCC
    // Unused AX timeout. A gap of at least 540 ms between position samples would send Ready to silence.
    u32 interval;    // 0xD0
    u8 padD4[0x17C - 0xD4];
} StreamTrack;

// An audio track's type word in the Bink header (StreamPlayer::audioFlags).
#define AUDIO_VALID(type) ((type) >> 31)
#define AUDIO_16BIT(type) (((type) >> 30) & 1)
#define AUDIO_STEREO(type) (((type) >> 29) & 1)
#define AUDIO_DCT(type) (((type) >> 28) & 1)  // DCT codec (else RDFT)
#define AUDIO_RATE(type) ((type) & 0xFFFF)

// The DVD file reader's state inside BinkIO8011::iodata: a ring buffer filled ahead by async reads.
typedef struct BinkFile8011 {
    DVDFileInfo fi;               // 0x00 (io 0x54)
    volatile u32 filePos;         // 0x3C next file offset to read into the ring
    // Extra leading bytes for a final DVD read rounded up to 32 bytes. The callback shifts the wanted bytes down.
    u32 skip;                     // 0x40
    u32 bufPos;                   // 0x44 file offset of the ring's head
    u8 *bufHead;                  // 0x48 oldest unread byte
    volatile u32 bufEmpty;        // 0x4C free bytes in the ring
    u8 *buf;                      // 0x50 ring start (0 = unbuffered)
    u8 *bufEnd;                   // 0x54 ring end
    u8 *bufTail;                  // 0x58 next byte to fill
    // Always zero. The game opens DVD paths without flag 0x800000, so close cancels reads and closes the file.
    u32 dontClose;                // 0x5C
    // Base added to both read offsets. The game opens by path, so this stays zero. Only supplied DVD info sets it.
    u32 startOfs;                 // 0x60
    // SetInfo stores the header size field plus 8 bytes. Reads subtract filePos and buffering subtracts bufPos.
    u32 fileSize;                 // 0x64
    u32 simulate;                 // 0x68 simulated read rate (bytes/s), 0 = off
    // Unused delay balance in milliseconds. Simulated reads would wait out a positive balance, but the rate stays zero.
    s32 simTime;                  // 0x6C
    volatile u32 cancelling;      // 0x70 set while CancelReadRequests cancels the pending read
    u32 wasWorking;               // 0x74 io->working when the read started
    u32 readStart;                // 0x78 timer at the read's start, then its duration
    struct BinkIO8011 *io;        // 0x7C owner, for the DVD callback
} BinkFile8011;

// RAD's Bink I/O object as the Wii library lays it out (the GameCube one has no slots at 0x18 and 0x50).
// Layout and reader logic cross-checked against the n100f decomp's GameCube Bink (ngcfile.c), used as a
// reference only; the code here is written from this game's own instructions.
// The status fields are volatile: the stream callbacks update them from interrupt context.
typedef struct BinkIO8011 {
    // Header reader. Offset 0 starts the file and -1 continues at the current position for the tables and index.
    u32 (*readHeader)(struct BinkIO8011 *io, s32 offset, void *dest, u32 size);                // 0x00
    // Reads an indexed set. A large enough read buffer triggers one bulk request at open for all frame data.
    u32 (*readFrame)(struct BinkIO8011 *io, u32 frame, s32 offset, void *dest, u32 size);      // 0x04
    // Rounds DVD buffer requests up to 32 KiB before the 90% test for loading the entire movie payload.
    u32 (*getBufferSize)(struct BinkIO8011 *io, u32 size);                                      // 0x08
    // Sets reader buffer and file size with simulation off. Preloading passes a null buffer and zero capacity.
    void (*setInfo)(struct BinkIO8011 *io, void *buf, u32 size, u32 filesize, u32 simulate);   // 0x0C
    // Reader callback used to fill the buffer. Returning zero stops the startup and resync fill loops.
    u32 (*idle)(struct BinkIO8011 *io);                                                         // 0x10
    // Closes the reader on file open cleanup, after loading all frame data or when a streaming player closes.
    void (*close)(struct BinkIO8011 *io);                                                       // 0x14
    // File open installs a suspend and resume hook for background reads. Nothing calls it through this slot.
    s32 (*bg_control)(void*, s32);                                                                                // 0x18
    // Open points the embedded reader back at the allocated player after the copy. This pointer goes unread.
    void *bink;                                                                                 // 0x1C
    // Read length mismatches and certain DVD states stop the buffered loop and make frame reads return zero.
    volatile u32 readError;       // 0x20
    // Set before the asynchronous DVD read. A blocking suspend waits for this flag to clear.
    volatile u32 doingRead;       // 0x24
    // Unread DVD byte total. Completions exclude alignment skips. Direct reads add their length when no ring is set.
    volatile u32 bytesRead;       // 0x28
    // The DVD callback charges read time to threadTime if working was set at kickoff or is set at completion.
    volatile u32 working;         // 0x2C
    // Unread DVD time total. Adds callback intervals with a ring and direct read intervals without one.
    volatile u32 totalTime;       // 0x30
    // Cumulative foreground read time. Decoding saves it in histRead, which has no reader here.
    volatile u32 foregroundTime;  // 0x34
    // Read time with working clear at both kickoff and completion. First decode samples it before clearing it.
    volatile u32 idleTime;        // 0x38
    // Read time charged when working was set at kickoff or completion. First decode samples it before clearing it.
    volatile u32 threadTime;      // 0x3C
    // Ring capacity rounded down to a multiple of 0x8000 bytes. Seeking outside the buffer resets bufEmpty to it.
    volatile u32 bufSize;         // 0x40
    // Peak bytes held in the DVD ring after a read completes. Only the next high-water comparison reads it.
    volatile u32 bufHighUsed;     // 0x44
    // Current read buffer limit. It can shrink to the bytes already held. One refill loop targets 29/32 of it.
    volatile u32 curBufSize;      // 0x48
    // Bytes held in the read buffer: reads add, frames take; under 3/4 of a max frame starts another read.
    volatile u32 curBufUsed;      // 0x4C
    // Stops idle and the completion callback from starting another read. A pending read can finish.
    volatile u32 background_suspended;           // 0x50
    // The DVD reader's state (BinkFileOpen fills it); only binkax.c's reader functions touch it.
    union {
        BinkFile8011 file;        // the DVD file reader's state (BinkFileOpen)
        u8 bytes[160];            // its room on the Wii (the state uses 0x80 of it)
    } iodata;                     // 0x54
    // Null hook: BinkFileOpen zeroes the reader and never sets it; nothing calls it.
    void (*suspend)(struct BinkIO8011 *io);       // 0xF4
    // Null hook, as suspend: never set, never called.
    s32 (*trySuspend)(struct BinkIO8011 *io);     // 0xF8
    // Null hook, as suspend: never set, never called.
    void (*resume)(struct BinkIO8011 *io);        // 0xFC
    // Null hook, as suspend: never set, never called.
    void (*idleOn)(struct BinkIO8011 *io);        // 0x100
    u8 callbacks[0x1C];           // 0x104 RAD callback registration
    // Zeroed with the reader (BinkFileOpen), then never touched; meaning unknown (0x24 bytes after the callbacks).
    u8 unk120[0x24];              // 0x120
} BinkIO8011;


#define BINKFILE(io) ((BinkFile8011 *)(io)->iodata.bytes)

// A Bink movie player (0x388 bytes). Only the fields named here are understood.
typedef struct StreamPlayer {
    // Display width after any doubling. Bundle sizing rounds up to a multiple of 16. Drawing uses the exact width.
    u32 width;                          // 0x00
    // Display height after any doubling. Storage counts 16-row blocks. Drawing uses the exact height.
    u32 height;                         // 0x04
    // Frame count from the header. BinkNextFrame wraps to frame one when the current frame reaches this count.
    u32 numSets;                        // 0x08
    // One-based frame after GotoFrame. Requests for 0 and 1 both select the first frame.
    s32 curSet;                         // 0x0C
    // Unread set number. GotoFrame saves the old set before switching and BinkDoFrame stores the one just decoded.
    s32 prevSet;                        // 0x10
    // Playback rate numerator from the file header. The override stays off here. Zero gives 2000 ms for two frames.
    u32 fpsNum;                         // 0x14
    // Frame rate denominator from the header for timing and audio rate adjustment. The override stays disabled.
    u32 fpsDen;                         // 0x18
    // A reader error sets this flag. The movie update closes the failed player and tries to reopen the movie.
    s32 done;                           // 0x1C
    // Playback flags: BinkOpen's argument (the game passes 0x100400) plus header bits; decode and close test them.
    u32 flags;                          // 0x20
    // Raw header flags passed separately from the playback flags to ExpandBink. Zero in all three US movies.
    s32 videoFlags;                     // 0x24
    // Header file size. BinkOpen uses it for the buffer threshold and adds eight bytes for the reader's full length.
    u32 fileSize;                       // 0x28
    // No named fields: only the whole-player memset and memcpy (BinkOpen, BinkClose) touch these bytes.
    u8 pad2C[0xB4 - 0x2C];
    // Frame processing writes -1 just before counting the decoded frame. No later test reads this word.
    s32 unkB4;                          // 0xB4
    void *video;                        // 0xB8  video decoder (0 = audio only)
    // Per-block buffer cleared before each video decode and passed to ExpandBink. The preserve flag stays zero.
    u8 *frameBuffer;                    // 0xBC
    u32 blocksWide;                     // 0xC0  width in 16-pixel blocks
    // Byte count for the frame buffer clear. Allocation reserves 16 more bytes and a zero follows the counted bytes.
    u32 frameBufferSize;                // 0xC4
    // Largest compressed frame in bytes. Sizes the single-frame allocation only when the payload stays on DVD.
    u32 largestFrame;                   // 0xC8
    u32 numIndex;                       // 0xCC  frame index entries - 1
    int numAudio;                       // 0xD0  audio tracks in the file
    // Default read size from the frame index over histSize frames. Also limits the threshold for calling idle.
    u32 maxFrameSize;                   // 0xD4
    // Start of the first largest jump over the window. The scan skips the final offset. Fallback index is zero.
    u32 peak_rate_frame;                          // 0xD8
    // BinkClose calls BinkPause with 1 to pause every track. No caller requests resume in this build.
    s32 paused;                         // 0xDC
    u8 padE0[0xE4 - 0xE0];
    PtrInt setData;                     // 0xE4  start of the current set's data
    void *memoryData;                   // 0xE8  set when playing from memory
    s32 *setIndex;                      // 0xEC  file offset of each set (low bit is a flag)
    BinkIO8011 reader;                  // 0xF0  the file reader (BinkFileOpen for DVD files)
    // Streaming buffer passed to the reader with setInfo and freed after the reader closes.
    void *readBuffer;                   // 0x234
    // On file input the reader sizes the buffer. A size >= fileSize * 9 / 10 (integer division) requests preload.
    u32 readBufSize;                    // 0x238
    // Original header width. Plane setup pads both full and rounded-up half widths to multiples of eight.
    u32 width2;                         // 0x23C
    // Original header height. Full height and rounded-up half height are each padded to a multiple of eight.
    u32 height2;                        // 0x240
    s32 *trackIds;                      // 0x244  audio track number of each track
    u32 *audioMaxSize;                  // 0x248  per audio track
    // One header word per audio track (rate, 16-bit, stereo and codec flags); BinkOpen opens each sound track by it.
    u32 *audioFlags;  // 0x24C
    // Track IDs read from the file. The game requests only ID 0 and takes its first match.
    s32 *audioIds;                      // 0x250
    u8 pad254[0x258 - 0x254];
    s32 decoded_frame_count;                         // 0x258  frames decoded
    // On zero, BinkDoFrame backdates the prior history slot by one frame and saves the current start time here.
    s32 first_decode_time;                         // 0x25C
    // Frame start in milliseconds. The first decode seeds the previous history slot one file frame earlier.
    s32 frameStart;                     // 0x260
    // Decode end time. timeframe adds the gap since this reading to between_frame_time and clears the reading.
    s32 frameEnd;                       // 0x264
    // Zero lets inittimer start the clock. Resume reconstructs the start from the current timer minus pauseTime.
    s32 startTime;                      // 0x268
    s32 timerStartFrame;                // 0x26C  decoded_frame_count - 1 when the timer started
    // Unread two-frame duration in milliseconds. All US movies give 66 ms. The 2000 ms fallback needs a zero numerator.
    s32 two_frame_duration_ms;                         // 0x270
    // Decode overwrites this start time. Only closing calls endframe, which uses it if nonzero.
    s32 frame_profile_start;                         // 0x274
    // Longest profiled interval. Only close calls the pause routine that compares time since the last frame start.
    u32 slowest_frame_time;                         // 0x278
    // Current set on a new longest interval at close. Its old value moves to the runner-up slot.
    s32 slowest_frame;                         // 0x27C
    // Second-longest duration stays zero. BinkClose ranks at most one interval and no summary reads the result.
    u32 slowest2_frame_time;                         // 0x280
    // Unread second-place set. Stays zero because close makes the only timing comparison against zeroed records.
    s32 slowest2_frame;                         // 0x284
    // Audio running flag. Stall recovery toggles sound off and on only when this is set.
    s32 running;                        // 0x288
    // Always enabled. Decoding still requires the caller's registered video buffers before ExpandBink runs.
    s32 decode_video;                         // 0x28C
    // Counts each requested allocation plus pending storage before allocation succeeds or fails. It sets no limit.
    u32 memUsed;                        // 0x290
    // Cumulative time from the pre-video timestamp to frame end. History samples it before adding this frame.
    s32 decodeTime;                     // 0x294
    // Cumulative time from frame start to the pre-video timestamp, including setup. History stores the prior total.
    s32 idleTime;                       // 0x298
    // Sums gaps from nonzero frame ends to advance or close. Only the unread gap history samples the total.
    s32 between_frame_time;                         // 0x29C
    // Open timestamp replaced by elapsed time after the initial seek and before sound setup. No later reader.
    s32 openTime;                       // 0x2A0
    // Header rate numerator. Matches fpsNum here and divides the one-frame adjustment to timing history.
    u32 rateNum;                        // 0x2A4
    // Header rate denominator. Matches fpsDen here and helps set the audio deadline and frame history.
    u32 rateDen;                        // 0x2A8
    // Length of each timing history: the frame rate rounded to frames per second (at least 1); also the 1 s window.
    s32 histSize;                       // 0x2AC
    // Timing history runs backward. Decode decrements this index and wraps a negative result to histSize minus one.
    s32 histPos;                        // 0x2B0
    // Unread frame starts stored backward. First decode seeds the old slot one nominal frame earlier.
    s32 *histFrameStart;                // 0x2B4
    // Unread snapshots of player idle time before the current frame adds its interval.
    s32 *histIdle;                      // 0x2B8
    // Unread snapshots of cumulative decode time taken before the current frame adds its interval.
    s32 *histDecode;                    // 0x2BC
    // Unread snapshots of the accumulated gaps between frames, taken at the start of each decode.
    s32 *between_frame_time_history;                       // 0x2C0
    // Unread foreground read times. Preloading clears the source counter after closing the reader.
    s32 *histRead;                      // 0x2C4
    // Unread reader idle totals. First decode samples the opening interval before clearing the counter.
    s32 *reader_idle_time_history;                       // 0x2C8
    // Unread totals for reads begun or finished while working. First decode samples before clearing the counter.
    s32 *reader_thread_time_history;                       // 0x2CC
    u8 pad2D0[0x2D4 - 0x2D0];
    // Last completed set number. A matching current set skips decoding and also affects silence on sound shutdown.
    u32 last_decoded_frame;                         // 0x2D4
    s32 firstTime;                      // 0x2D8  time the first set last started
    // Set on a return to the first set after more than 300000 ticks. Decode resets timing and restarts running sound.
    s32 stalled;                        // 0x2DC
    // The decoder's return value is saved but never tested before the decoded frame count advances.
    u32 videoResult;                    // 0x2E0
    // One quarter of the 16 by 16 block count, rounded down. The frame clear uses the full byte count instead.
    u32 frameWords;                     // 0x2E4
    // Counts requested audio IDs found in the movie. A track left without a ring is removed from the count.
    int numTracks;                      // 0x2E8
    // Stays zero without audio. One or more dirty tracks within their deadlines after frame one would count once.
    s32 resyncs;                        // 0x2EC
    // One StreamTrack per chosen sound track: BinkOpen allocates gBinkSoundTrackCount of them, here always 1.
    StreamTrack *tracks;                // 0x2F0
    // Always zero, so each video decode clears the frame buffer before expansion.
    s32 preserve_frame_buffer;                         // 0x2F4
    // Cleared when seeking, decoding and advancing. No named read or nonzero assignment appears in these sources.
    s32 unk2F8;                         // 0x2F8
    u8 pad2FC[0x300 - 0x2FC];
    UPtrInt planeSizes[9];              // 0x300  video plane buffer sizes, then the buffers (pushmalloc)
    u8 pad324[0x328 - 0x324];
    // Always zero and never read directly. Cleared with the timers on stall, pause, sound resync or restart.
    s32 unk328;                         // 0x328
    u8 pad32C[0x330 - 0x32C];
    // Elapsed timer ticks saved on entering pause. Resume subtracts them from the current timer to restore startTime.
    s32 pauseTime;                      // 0x330
    u8 pad334[0x33C - 0x334];
    // Unused sound callback tick. A repeat would give zero priority. Silent US movies never register the callback.
    s32 tick;                           // 0x33C
    u8 queue[0x380 - 0x340];            // 0x340  request queue entry
    // True only if every frame offset is odd. Each US movie marks just its first frame, so two buffers are requested.
    s32 all_keyframes;                         // 0x380
    // Stays null here. The game supplies external video buffers, so BinkOpen skips its own frame allocation.
    void *extra;                        // 0x384
} StreamPlayer;

// The Bink audio decoder's state.
typedef struct BinkAudio8011 {
    u32 frameSize;     // 0x00 samples per transform
    f32 scale;         // 0x04 2 / sqrt(frameSize)
    u32 frameBytes;    // 0x08 output bytes per frame
    // Last sixteenth of a frame in bytes. Saved for the next overlap and excluded from the returned length.
    u32 overlapBytes;  // 0x0C
    // Unused audio decoder channel count. The non-DCT path folds channels into the frame size and decodes as mono.
    u32 channels;      // 0x10
    // Decoded samples. Later frames blend in the previous tail. The returned length excludes the new tail.
    s16 *output;       // 0x14
    s32 first;         // 0x18 no previous frame to overlap yet
    // Unused audio band count. Would count up to 25 critical frequencies below Nyquist for Unquant.
    u32 numBands;      // 0x1C
    u32 *bands;        // 0x20 band edges in coefficients
    // Integer work array passed through Unquant to the DCT or real FFT. A zero first word triggers table setup.
    s32 *quant;        // 0x24
    void *transform;   // 0x28 DCT or RDFT work area
    s16 *previous;     // 0x2C overlap from the last frame
    u32 flags;         // 0x30 bit 0: DCT (per channel) instead of RDFT (interleaved)
} BinkAudio8011;
void BinkAudioDecompress(BinkAudio8011 *decoder, s16 **out, u32 *outLen, u8 *src, u8 **next);
u32 ExpandBink(void *video, PtrInt blockMap, s32 blocksWide, s32 *data, s32 keyframe, PtrInt bufs, s32 flags, s32 videoFlags);
void inittimer(StreamPlayer *p);
void checksound(StreamPlayer *player);

extern void *gBinkCallbackHandler;
u32 RADCB_try_to_suspend_callback(void *handler, void *callback_node);
void RADCB_resume_callback(void *handler, void *callback_node);
s8 *conv16to8(s8 *dst, s16 *src, u32 bytes);

void BinkNextFrame(StreamPlayer *player);
void BinkClose(StreamPlayer *player);
s32 BinkPause(StreamPlayer *player, s32 paused);
s32 BinkSetSoundOnOff(StreamPlayer *player, s32 enabled);
void timeframe(StreamPlayer *p, s32 now);
void endframe(StreamPlayer *p, s32 now);
void GotoFrame(struct StreamPlayer *player, s32 next);
u32 dosilence(struct StreamTrack *track);
s32 RADTimerRead(void);
void close_audio_decoder(PtrInt decoder);
s32 RADCB_unregister_2_callbacks(void *handler1, void *node1, void *handler2, void *node2, s32 flags);
void RADCB_suspend_callback(void *handler, void *callback_node);
void radfree(void *allocation);
#ifndef __cplusplus  /* PORT: C++ units get the C library's void* memset */
#endif

// Takuya Ooura's General Purpose FFT Package (https://www.kurims.kyoto-u.ac.jp/~ooura/fft.html), Copyright
// Takuya OOURA 1996-2001, used under its licence. This is fftsg.c of the Oct. 1999 release (fft.tgz as
// archived on 2001-04-19; the routines cftrec1/2, cftexp1/2 and cftfx42 were dropped in Sep. 2001), in a
// float build: double -> f32, 0.5 -> 0.5f, and cos/sin -> MSL's cosf/sinf with atan(1.0) folded to
// the float constant pi/4 (makewt, makect). Every routine below is otherwise Ooura's text.
void rdft(int n, int isgn, f32 *a, int *ip, f32 *w);  // rdft
void ddct(int n, int isgn, f32 *a, int *ip, f32 *w);  // ddct
void makewt(int nw, int *ip, f32 *w);                     // makewt
void makect(int nc, int *ip, f32 *c);                     // makect
void cftfsub(int n, f32 *a, int *ip, int nw, f32 *w);    // cftfsub
void cftbsub(int n, f32 *a, int *ip, int nw, f32 *w);    // cftbsub
void bitrv2(int n, int *ip, f32 *a);                    // bitrv2
void bitrv2conj(int n, int *ip, f32 *a);                    // bitrv2conj
void bitrv216(f32 *a);                                    // bitrv216
void bitrv216neg(f32 *a);                                    // bitrv216neg
void bitrv208(f32 *a);                                    // bitrv208
void bitrv208neg(f32 *a);                                    // bitrv208neg
void cftf1st(int n, f32 *a, f32 *w);                     // cftf1st
void cftb1st(int n, f32 *a, f32 *w);                     // cftb1st
void cftrec1(int n, f32 *a, int nw, f32 *w);             // cftrec1
void cftrec2(int n, f32 *a, int nw, f32 *w);             // cftrec2
void cftexp1(int n, f32 *a, int nw, f32 *w);             // cftexp1
void cftexp2(int n, f32 *a, int nw, f32 *w);             // cftexp2
void cftmdl1(int n, f32 *a, f32 *w);                     // cftmdl1
void cftmdl2(int n, f32 *a, f32 *w);                     // cftmdl2
void cftfx41(int n, f32 *a, int nw, f32 *w);             // cftfx41
void cftfx42(int n, f32 *a, int nw, f32 *w);             // cftfx42
void cftf161(f32 *a, f32 *w);                            // cftf161
void cftf162(f32 *a, f32 *w);                            // cftf162
void cftf081(f32 *a, f32 *w);                            // cftf081
void cftf082(f32 *a, f32 *w);                            // cftf082
void cftf040(f32 *a);                                    // cftf040
void cftb040(f32 *a);                                    // cftb040
void cftx020(f32 *a);                                    // cftx020
void rftfsub(int n, f32 *a, int nc, f32 *c);             // rftfsub
void rftbsub(int n, f32 *a, int nc, f32 *c);             // rftbsub
void dctsub(int n, f32 *a, int nc, f32 *c);             // dctsub

#define M2C_FIELD(base, type, offset) (*(type)((u8 *)(base) + (offset)))

extern void *radmalloc(s32);
extern f32 gBinkFxpScales[];
extern void CancelReadRequests(void * io_state);
void RADSetMemory(void *malloc_callback, void *free_callback);
extern void *gRadUserMalloc;
extern void *gRadUserFree;
extern void ***gPushedSlots;
extern u32 *gPushedSizes;
extern s32 OSDisableInterrupts(void);
extern s32 OSEnableInterrupts(void);
extern s32 OSRestoreInterrupts(s32);
extern void OSYieldThread(void);
extern int DVDReadAsyncPrio(DVDFileInfo *, void *, s32, s32, DVDAsyncCallback, s32);
extern int DVDClose(DVDFileInfo *);
extern s32 DVDConvertPathToEntrynum(const char *);
extern int DVDFastOpen(s32, DVDFileInfo *);
void UpdateSystem(void);
extern void RunCallbackList(s32);
#include "game/callbacklist.h"
extern const s32 gBinkIntraQuant[];
extern u8 gBinkError[];
extern u32 gPushedCapacity;

extern s64 OSGetTime(void);
extern s64 gBinkTimerStart;  // time of the first call

extern u32 GetBinkPushedTotal(void);
extern void *popmalloc(s32 bytes);

extern u8 gBinkError[];
extern PtrInt (*gBinkSoundSystemOpen)(PtrInt);
extern PtrInt gBinkSoundTrackOpen;
extern s32 gBinkOpenCount;

extern s32 RADTimerRead(void);

u32 mult64anddiv(u32 a, u32 b, u32 d);

struct BinkIO8011;
s32 BinkFileOpen(struct BinkIO8011 *io, const char *name, u32 flags);
BinkAudio8011 *BinkAudioDecompressOpen(u32 rate, u32 channels, u32 flags);
void pushmalloc(void **slot, u32 amount);
void ExpandBundleSizes(void *sizes, u32 width);
void *RADCB_allocate_handler(s32 count);
void RADCB_resume_handler(void *handler);
void RADCB_register_callback(void *handler, void *node, PtrInt tick_callback, PtrInt done_callback);

// Bink file header.
typedef struct BinkHeader8011 {
    u32 magic;         // 'BIKf'..'BIKi' (stored little-endian)
    u32 fileSize;      // 0x04 bytes after the first 8
    // Compressed frame count. Zero aborts opening, otherwise it becomes the number of playable sets.
    u32 frames;        // 0x08
    // The largest encoded frame sets the space reserved for one frame alongside the file read buffer.
    u32 largestFrame;  // 0x0C
    // The file reader reserves and reads one more 32-bit offset than this count to include the end of the last frame.
    u32 numIndex;      // 0x10
    // Source width in pixels. Open copies it twice before scaling and rounds it up in groups of 16 for blocksWide.
    u32 width;         // 0x14
    // Height used for 16-row decode blocks and 8-row frame buffer alignment. US files use 384 or 448 rows.
    u32 height;        // 0x18
    // File rate numerator used for playback and history length. The game never requests a rate override.
    u32 fpsNum;        // 0x1C
    // Supplies both fpsDen and rateDen. Game opens never request a rate override. Also used to size history.
    u32 fpsDen;        // 0x20
    // Copied to videoFlags. The header supplies the 0x70000000 mode bits when the caller supplies none.
    u32 flags;         // 0x24
    // Zero in the US movies. No audio tables need entries and the default request for track zero opens nothing.
    u32 numAudio;      // 0x28
} BinkHeader8011;

extern s32 gBinkFrameRateNum;     // frame rate override (-1 = none)
extern s32 gBinkFrameRateDen;
extern s32 gBinkReadBufferSize;     // read buffer size override (-1 = none)
extern s32 gBinkReaderStartArgOverride;     // reader start argument override (-1 = none)
extern s32 gBinkSoundTrackCount;     // number of requested sound tracks
extern s32 gBinkSoundTrackIds[];   // requested sound track ids
extern s32 (*gBinkOpenReader)(BinkIO8011 *io, const char *name, u32 flags);  // one-shot reader override
typedef s32 (*BinkSoundOpen8011)(StreamTrack *t, u32 rate, s32 bits, s32 chans, u32 flags, struct StreamPlayer *p);

#ifndef __cplusplus  /* PORT: C++ units get the C library's void* memset */
#endif

extern void DCFlushRange(void *, u32);


extern f64 pow(f64, f64);

extern PtrInt gBinkAXMemoryFuncs[];
extern s32 gBinkAXTrackCount;
extern void ReadKickoff(struct BinkIO8011 * io);
extern void TRKGetFreeBuffer(void *);
extern PtrInt gBinkAXMemoryFuncs[2];  // the sample buffer allocator: alloc, free
extern s32 gBinkAXTrackCount;
extern void AXFreeVoice(void *);
typedef StreamTrack StreamChannel;  // the voice side of a track

// Bink movie header fields used for the sound length.
typedef struct BinkInfo8011 {
    // StreamPlayer::width (BinkOpen passes the player as this view); the AX opener never reads it.
    u32 width;
    // StreamPlayer::height through this view; the AX opener never reads it.
    u32 height;
    // The unused AX opener would use the frame count and rate to estimate total audio bytes. US movies are silent.
    u32 frames;        // 0x08
    // StreamPlayer::curSet through this view; the AX opener never reads it.
    u32 frameNum;
    // StreamPlayer::prevSet through this view; the AX opener never reads it.
    u32 lastFrameNum;
    // Unused AX rate numerator. Divides the frame count times bytes per second times frameRateDiv. No US Bink audio.
    u32 frameRate;     // 0x14
    // Unused AX rate denominator. Scales bytes per second for sizing prefill. Either rate term zero selects one chunk.
    u32 frameRateDiv;  // 0x18
} BinkInfo8011;

extern void *AXAcquireVoice(u32 prio, void *callback, u32 context);
s32 NullTrackGetBuffer(void);
s32 NullTrackCommit(void);

typedef struct StreamAllocator {
    // AllocFromBinkHeap (BinkOpenAX copies tevbink's pair whole); only the AX opener calls it. US movies are silent.
    void *(*alloc)(u32 size);
    // FreeToBinkHeap (copied with alloc); only the AX track Close calls it, for a buffer the opener made.
    void (*free)(void *p);
} StreamAllocator;


extern u32 radreadngc(void *file, u32 offset, u8 *dest, u32 bytes);
extern void dosimulate(void * io, s32 bytes, s32 startTime);
extern void intelendian(u32 * data, u32 size);

extern f32 gBinkFxpScales[];

extern u32 BinkFileReadHeader(BinkIO8011 *io, s32 offset, void *dest, u32 bytes);
extern u32 BinkFileReadFrame(BinkIO8011 *io, u32 frame, s32 offset, void *dest, u32 size);
extern u32 BinkFileGetBufferSize(BinkIO8011 *io, u32 size);
extern void BinkFileSetInfo(BinkIO8011 *io, void *buf, u32 size, u32 fileSize, u32 simulate);
extern u32 BinkFileIdle(BinkIO8011 *io);
extern void BinkFileClose(BinkIO8011 *io);
extern s32 BinkFileBGControl(void* file, s32 control);

// RAD's branch-free clamp of v to 16 bits (lo = 0x7FFF8000, hi = 0x80007FFF, d is scratch), in assembly: subfc/subfe
// turn each bound's borrow into a mask. The C form is the same arithmetic for other compilers.
#ifdef __MWERKS__
#define BINK_CLAMP16(v, d, lo, hi) asm {                    \
    xoris v, v, 0x8000 ;                                    \
    subfc d, lo, v ;                                        \
    subfe v, v, v ;                                         \
    andc  d, d, v ;                                         \
    addi  v, d, -32768 ;                                    \
    xoris v, v, 0x8000 ;                                    \
    subfc d, hi, v ;                                        \
    subfe v, v, v ;                                         \
    and   d, d, v ;                                         \
    addi  v, d, 32767 }
#else
#define BINK_CLAMP16(v, d, lo, hi) {                        \
    u64 t_;                                                 \
    (v) ^= 0x80000000;                                      \
    t_ = (u64)(v) - (lo);                                   \
    (d) = (u32)t_ & ~(u32)(t_ >> 32);                       \
    (v) = ((d) - 32768) ^ 0x80000000;                       \
    t_ = (u64)(v) - (hi);                                   \
    (d) = (u32)t_ & (u32)(t_ >> 32);                        \
    (v) = (d) + 32767; }
#endif

extern u8 gBinkAudioRunLengths[];

extern u32 gBinkCriticalBands[];  // critical band frequencies (Hz)

void RADCB_free_handler(void *handler);

#endif
