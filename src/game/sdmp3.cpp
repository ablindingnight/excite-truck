// Play custom race music from an SD card. The game reads the title, artist and album
// from song tags when present, but the music menu shows file names.
// 1. At startup and on card insertion or removal, close any open song and rebuild the list.
//    With a card inserted, look directly inside EXCITE TRUCK first. If the scan finds no .mp3
//    entries there, search the card's root and up to eight folder levels below. List up to 100 songs.
//    A background task copies the new list to the menu once the music thread releases the list.
// 2. With no song open, the music thread can open the next requested song.
//    Decode ahead into a circular buffer. The two audio channels play separate samples
//    for stereo and the same samples for mono. An empty channel supplies silence.
// 3. When playback switches on, mute both channels until the buffer reads at least half full.
//    The background task adjusts speed and volume. Aborting skips to the end of the song and
//    starts a quarter-second fade. A system reset asks the music thread to stop.
// Unused: the game could play three built-in songs from memory, one each for before,
// during and after a race. The race music menu never requests those songs.
// Talks to: trackmusic, kernel, bg, spu, res.
#include "game/sdmp3.h"
#include "game/bg.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/res.h"
#include "game/spu.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include <revolution/OS/OSMutex.h>
#include <revolution/OS/OSThread.h>
#include <revolution/OS/OSTime.h>
#include <string.h>
#include "game/mathutil.h"
#include "game/file.h"

extern "C" {
int OSReport(const char* fmt, ...);
s32 VFInit(u32 config);
s32 VFSetMediaCallback(s32 drive, void (*ins)(int), void (*rem)(int));
s32 VFAttachDrive(s32 a, s32 b, s32 c, void* drive);
// Excite Truck links vf_et_api.c's (drive letter, mode) entry point.
// d_vf.h describes the different (path) SDK interface and cannot replace this declaration.
s32 VFUnmountDrive(char drive, s32 mode);
s32 VFDetachDrive(char drive);
void* VFOpenFile(const char* path, const char* mode);
s32 VFCloseFile(void* fp);
s32 VFGetFileInfo(void* fp, void* info);
s32 VFSeekFile(void* fp, s32 pos, s32 origin);
s32 VFReadFile(void* buf, u32 size, u32 n, void* fp);
s32 VFFindFirst(const char* pattern, s32 attr, void* fd);
s32 VFFindNext(void* fd);
}
// The MP3 library (src/sdk_mp3).
struct MP3Decoder;
struct MP3Info;
extern "C" {
MP3Decoder* TMCCMP3Init(u8* buf, u32 n, u8* heap, s32 size);
void MP3_Delete(MP3Decoder* d);
void TMCCMP3GetInfo(MP3Decoder* d, MP3Info* info);
s32 TMCCMP3Decode(MP3Decoder* d, s16* out, const u8* buf, u32 n, s32 pcm, s32* used, s32 mode);
}


struct MP3Info {
    // From TMCCMP3GetInfo; only handed to DebugPrint, which is silent here.
    s32 mpegVersion;  // offset 0x0
    // Hz.
    s32 sampleRate;   // offset 0x4
    // 1 or 2; others are rejected.
    s32 channelCount; // offset 0x8
    // Only handed to DebugPrint, which is silent here.
    s32 frameSize;    // offset 0xC
    // Bytes of PCM per decoded frame, at most 0x1200.
    s32 pcmSize;      // offset 0x10
};

struct Mp3Track {
    // The folder, and the file's short (8.3) name in it; the path opens the track.
    char dir[0x200];   // offset 0x0
    char file[0x208];  // offset 0x200
    // The long file name when there is one; GetMp3TrackName returns it.
    char name[0x208];  // offset 0x408
};

struct TagInfo {
    // ID3 tags (title starts as the SD file name); written, never read.
    char title[0x20];   // offset 0x0
    char artist[0x20];  // offset 0x20
    char album[0x20];   // offset 0x40
};

struct Res {
    // The 'MMP3' resource LoadMp3Resource got: the race, post-race or pre-race song.
    void* data;  // offset 0x0
    s32 size;    // offset 0x4
};

struct DriveCache {
    void* pages;       // offset 0x0
    void* buffers;     // offset 0x4
    u16 numFatPages;   // offset 0x8
    u16 numDataPages;  // offset 0xA
    u32 fatBufSize;    // offset 0xC
    // Never set by the game, so 0.
    u32 dataBufSize;
};

struct Drive {
    // Not touched by the game.
    u8 part[4];
    DriveCache* cache;  // offset 0x4
    // Filled by VFAttachDrive; used to unmount and detach the drive.
    char drive;         // offset 0x8
    // Bit 4: a card is in.
    u8 stat;            // offset 0x9
    u8 padA[2];
};

struct FindData {
    u8 pad0[0x22C];
    // Bit 0x10 marks a folder.
    u8 attr;              // offset 0x22C
    // The 8.3 name, used to build paths.
    char shortName[0xD];  // offset 0x22D
    // When not empty, used for the .mp3 test and the shown name.
    char longName[0x20E]; // offset 0x23A
};

struct Signal {
    // Starts with a change pending so the first Poll reports a change even before another Raise.
    Signal(void) {
        seen = 0;
        cur = 0;
        Raise();
    }
    // Advances the change counter. The next poll reports one change even if several signals arrived.
    void Raise(void) { cur++; }
    // UpdateMp3 and Mp3ThreadMain check whether a signal changed since the last poll.
    int Poll(void) {
        s32 c = cur;
        if (c != seen) {
            seen = c;
            return 1;
        }
        return 0;
    }
    // Raise counts cur up; Poll reports a change when it differs from seen.
    volatile s32 cur;  // offset 0x0
    volatile s32 seen;  // offset 0x4
};

static u8 gSdReaderStorage[0x40];
static TagInfo gMp3TagInfo;
static Res gMp3Resources[3];
static Drive gSdDrive;
static DriveCache gSdDriveCache;
static u8 gSdCachePages[0x140];
static u8 gSdCacheSectors[0x1000];
static Mp3Track gMp3ScannedTracks[100];  // scanned on the thread
static Mp3Track gMp3Tracks[100];  // the main thread's copy
static u8 gMp3ThreadStack[0x4000] ALIGN(32);  // thread stack
static OSMutex gMp3Mutex;
static u8 gMp3Thread[0x328];   // OSThread
static u8 gMp3Id3Tag[0x80];    // ID3v1 tag

u8 gSdReaderInUse;  // reader in use
volatile u8 gSdInserted;  // SD inserted
volatile u8 gMp3ThreadRunning;  // thread running
volatile u8 gMp3ThreadFinished;  // thread finished
Signal gSdChangedSignal;  // SD changed
Signal gMp3TracksChangedSignal;  // track list changed
s32 gRequestedMp3Track;     // track requested
s32 gScannedTrackCount;     // scanned track count
s32 gMp3TrackCount;     // track count
SpuSample* gMp3Streams[2];  // streams
SpuVoice* gMp3Voices[2];  // voices
MP3Decoder* gMp3Decoder;     // decoder
u8* gMp3DecoderHeap;       // decoder heap
u8* gPcmBuffer;       // PCM ring
s32 gPcmBufferSize;       // PCM ring size
u8* gMp3Buffer;       // MP3 read buffer
s32 gMp3BufferSize;       // MP3 read buffer size
volatile s32 gMp3ReadPositions[2];  // read positions
volatile s32 gMp3WritePosition;  // write position
s32 gMp3BytesBuffered;       // bytes buffered
volatile s32 gMp3Underruns[2];  // underruns
u8 gMp3AbortRequested;        // abort requested
volatile u8 gMp3FadingOut;  // fading out; shared by MP3 thread and UpdateMp3
s32 gMp3FadeStart;       // fade start
volatile u8 gMp3Enabled;  // enabled
volatile u8 gMp3RestartRequested;  // restart

namespace {

// novtable: the game has no table and no destructor of this base.
struct __declspec(novtable) Mp3Reader {
    // Does nothing; ends the MemReader and FileReader destructors that DeleteMp3Reader and a failed OpenMp3File run.
    virtual ~Mp3Reader(void) {}
    virtual int Seek(int pos) = 0;
    virtual int Size(void) = 0;
    virtual int Read(void* buf, int n) = 0;
    // Returns the one static 0x40-byte reader slot, setting gSdReaderInUse (never read); for both reader makers.
    static void* operator new(size_t size) {
        gSdReaderInUse = 1;
        return gSdReaderStorage;
    }
    // Only clears gSdReaderInUse (never read); the slot is static, so nothing is freed. DeleteMp3Reader, OpenMp3File.
    static void operator delete(void* p) { gSdReaderInUse = 0; }
};

struct MemReader : Mp3Reader {
    // Borrows the MP3 data and stores its size. The constructor leaves the read position untouched.
    MemReader(u8* data, int size) {
        this->data = data;
        this->size = size;
    }
    // Unused preset reader. Destruction leaves the borrowed MP3 data alone.
    virtual ~MemReader(void) {}
    // Accepts offsets from zero through size minus one. A failed seek leaves the position unchanged.
    virtual int Seek(int pos) {
        if (pos >= 0 && pos < size) {
            this->pos = pos;
            return 1;
        }
        return 0;
    }
    // Unused preset reader. Returns the full resource size in bytes, regardless of the seek position.
    virtual int Size(void) { return size; }
    // Mp3ThreadMain reads a whole block from memory or leaves the position unchanged.
    virtual int Read(void* buf, int n) {
        if (pos >= 0 && pos + n <= size) {
            memcpy(buf, data + pos, n);
            pos += n;
            return 1;
        }
        return 0;
    }
    u8* data;  // offset 0x4
    s32 pos;   // offset 0x8
    s32 size;  // offset 0xC
};

struct FileReader : Mp3Reader {
    // OpenMp3File needs the file size as well as an open file. A failed info
    // query closes the file so the caller discards the reader.
    FileReader(const char* path) {
        fp = VFOpenFile(path, "r");
        size = 0;
        if (fp) {
            u32 info[7];
            if (VFGetFileInfo(fp, info) == 0) {
                size = info[0];
            } else {
                DebugPrint("mp3: can't get info for %s", path);
                VFCloseFile(fp);
                fp = 0;
            }
        }
    }
    virtual ~FileReader(void);
    // Reports success when the SD file supplies one complete block of n bytes.
    virtual int Read(void* buf, int n) { return VFReadFile(buf, n, 1, fp) == 1; }
    // Seeks to a byte offset from the start of the SD file and reports whether the seek succeeded.
    virtual int Seek(int pos) { return VFSeekFile(fp, pos, 0) == 0; }
    // Returns the SD file length in bytes saved when the file opened.
    virtual int Size(void) { return size; }
    void* fp;  // offset 0x4
    s32 size;  // offset 0x8
};

}  // namespace

// Unused preset path. Wraps the supplied MP3 bytes in the shared reader slot without copying them.
Mp3Reader* CreateMemoryReader(u8* data, int size) { return new MemReader(data, size); }

// OpenMp3Track keeps the file reader only if the file opened.
Mp3Reader* OpenMp3File(const char* path) {
    FileReader* r = new FileReader(path);
    if (r->fp) {
        return r;
    }
    delete r;
    return 0;
}

// If fp is set, calls VFCloseFile and clears fp without checking the close result.
FileReader::~FileReader(void) {
    if (fp) {
        VFCloseFile(fp);
        fp = 0;
    }
}

// Deletes the current MP3 reader, closing an open SD file and freeing the shared slot for reuse.
void DeleteMp3Reader(Mp3Reader* reader) { delete reader; }

volatile s32 gMp3SampleRate = -1;  // decoded sample rate
volatile s32 gMp3PlayRate = -1;  // rate the voices play at
volatile s32 gMp3WantedRate = -1;  // rate wanted
volatile s32 gMp3Channels = 2;   // decoded channels
volatile s32 gMp3RingChannels = 2;   // channels in the PCM ring
f32 gMp3Volume = 1.0f;

const char* gMp3FolderName = "EXCITE TRUCK";

// TMCCMP3Decode's error codes, named by GetErrorString.
enum Mp3Error {
    kMp3NoErr = 0,
    kMp3SyncErr = 8,
    kMp3LayerErr = 13,
    kMp3BitrateErr = 14,
    kMp3SfreqErr = 15,
    kMp3BlockTypeErr = 17,
    kMp3TableSelErr = 18,
    kMp3LengthErr = 19,
    kMp3BytesDiscErr = -10
};

// Supplies the decoder status text for PumpMp3Frames error reports.
const char* GetErrorString(int err) {
    switch (err) {
    case kMp3NoErr:
        return "NO_ERR";
    case kMp3SyncErr:
        return "SYNC_ERR";
    case kMp3LayerErr:
        return "LAYER_ERR";
    case kMp3BitrateErr:
        return "BITRATE_ERR";
    case kMp3SfreqErr:
        return "SFREQ_ERR";
    case kMp3BlockTypeErr:
        return "BLOCKTYPE_ERR";
    case kMp3TableSelErr:
        return "TABLE_SEL_ERR";
    case kMp3LengthErr:
        return "LENGTH_ERR";
    case kMp3BytesDiscErr:
        return "BYTES_DISC_ERR";
    }
    return "???";
}

// Reports the drive letter, marks the SD card inserted and raises the SD change signal.
void OnSdCardInserted(int drive) {
    OSReport(" mp3: SD card inserted (%c)\n", drive);
    gSdInserted = 1;
    gSdChangedSignal.Raise();
}

// Reports the drive letter, clears the SD inserted flag and raises the SD change signal.
void OnSdCardRemoved(int drive) {
    OSReport(" mp3: SD card removed (%c)\n", drive);
    gSdInserted = 0;
    gSdChangedSignal.Raise();
}

// Sets up gSdDriveCache for gSdDrive (8 cache pages and 8 sector buffers; 4 FAT pages, 4 data pages, FAT buffer
// size 1), then calls VFInit(0x20000), registers the SD card insert and remove callbacks and attaches the drive (each
// nonzero result is fatal) and sets gSdInserted from bit 4 of the drive's stat.
void InitSdDrive(void) {
    DriveCache* c = &gSdDriveCache;
    c->pages = gSdCachePages;
    c->buffers = gSdCacheSectors;
    c->numFatPages = 4;
    c->numDataPages = 4;
    c->fatBufSize = 1;
    gSdDrive.cache = c;
    if (VFInit(0x20000)) {
        GamePanic("FAInit fails");
    }
    if (VFSetMediaCallback(0, OnSdCardInserted, OnSdCardRemoved)) {
        GamePanic("FARegistCB fails");
    }
    if (VFAttachDrive(0, 0, 0, &gSdDrive)) {
        GamePanic("FAAttach fails");
    }
    gSdInserted = (gSdDrive.stat >> 4) & 1;
}

// Mp3Shutdown tries to detach the SD drive even if the unmount failed.
void ShutdownSdDrive(void) {
    if (VFUnmountDrive(gSdDrive.drive, 1)) {
        DebugPrint("FAUnmount fails");
    }
    if (VFDetachDrive(gSdDrive.drive)) {
        GamePanic("FADetach fails");
    }
}

// Copies up to n - 1 characters and terminates dst. A byte of 0x80 or more produces one '?' and skips the
// following byte if it is nonzero.
void CopyAsciiString(char* dst, const char* src, int n) {
    while (n > 1 && *src) {
        if ((u8)*src < 0x80) {
            *dst++ = *src++;
            n--;
        } else {
            char c = *++src;
            n--;
            *dst++ = '?';
            if (c) {
                src++;
            }
        }
    }
    *dst = 0;
}

// The "mp3" background task: restarts the voices after a drift stop, copies in the scanned track list when it changed
// (mutex free), applies a restart (once 0x23FE0 bytes are buffered) or rate change as pitch, realigning voices out of
// sync, and sets volume: gMp3Volume (fading out over 0.25 s while gMp3FadingOut), or 0 while disabled or restarting.
void UpdateMp3(void) {
    static u8 channelDrift;
    if (channelDrift) {
        DebugPrint("mp3: trying to restart after channel drift");
        for (int i = 0; i < 2; i++) {
            PlaySpuVoiceLooped(gMp3Voices[i]);
        }
        channelDrift = 0;
    }
    if (OSTryLockMutex(&gMp3Mutex)) {
        if (gMp3TracksChangedSignal.Poll()) {
            gMp3TrackCount = gScannedTrackCount;
            for (int i = 0; i < gMp3TrackCount; i++) {
                gMp3Tracks[i] = gMp3ScannedTracks[i];
            }
            DebugPrint("mp3: %d tracks", gMp3TrackCount);
            for (int i = 0; i < gMp3TrackCount; i++) {
                DebugPrint("%d: \"%s\"", i, gMp3Tracks[i].name);
            }
        }
        OSUnlockMutex(&gMp3Mutex);
    }
    if ((gMp3RestartRequested || gMp3WantedRate != gMp3PlayRate) && (gMp3BytesBuffered >= 0x23FE0 || !gMp3RestartRequested)) {
        DebugPrint("mp3: starting at W%d (R%d, R%d)", gMp3WritePosition, gMp3ReadPositions[0], gMp3ReadPositions[1]);
        if (gMp3ReadPositions[0] != gMp3ReadPositions[1]) {
            DebugPrint("mp3: ==== TWO TRACKS OUT OF SYNC! =====");
            s32 r = gMp3ReadPositions[0];
            for (int i = 0; i < 2; i++) {
                SpuStopVoice(gMp3Voices[i]);
                gMp3ReadPositions[i] = r;
                channelDrift = 1;
            }
        }
        gMp3RestartRequested = 0;
        for (int i = 0; i < 2; i++) {
            SetSpuVoicePitch(gMp3Voices[i], (f32)gMp3WantedRate / 44100.0f);
        }
        gMp3PlayRate = gMp3WantedRate;
    }
    f32 fade;
    if (gMp3FadingOut) {
        fade = LerpRange(0.0f, 0.25f, 1.0f, 0.0f, 0.001f * (f32)(GetMilliseconds() - gMp3FadeStart));
    } else {
        fade = 1.0f;
    }
    for (int i = 0; i < 2; i++) {
        SetSpuVoiceVolume(gMp3Voices[i], (gMp3Enabled && !gMp3RestartRequested) ? gMp3Volume * fade : 0.0f);
        SetSpuVoiceDepth(gMp3Voices[i], 0.4f);
    }
}

// Adds the .mp3 files in dir to gMp3ScannedTracks (short name as file; long name, or the short one when there is none,
// through CopyAsciiString as name), going depth levels into subfolders by their short names; at 100 tracks it prints
// "mp3: too many tracks" and returns. Otherwise returns the last find result.
int ScanMp3Folder(const char* dir, int depth) {
    char pat[0x100];
    char sub[0x200];
    FindData fd;
    char* shortName;
    char* name;
    char* ext;
    Mp3Track* t;
    int r;
    SafeSprintf(pat, 0x100, "%s/*", dir);
    r = VFFindFirst(pat, 0x71, &fd);
    if (r == 0) {
        shortName = fd.shortName;
        do {
            if (gScannedTrackCount < 100) {
                name = fd.shortName;
                if (fd.longName[0]) {
                    name = fd.longName;
                }
                if ((fd.attr & 0x10) && depth > 0) {
                    if (*name && strcmp(name, ".") && strcmp(name, "..")) {
                        if (strlen(shortName) + strlen(dir) + 1 < 0x200) {
                            SafeSprintf(sub, 0x200, "%s/%s", dir, shortName);
                            ScanMp3Folder(sub, depth - 1);
                        } else {
                            DebugPrint("mp3: sub path would be too long");
                        }
                    }
                } else if ((ext = strrchr(name, '.')) != 0 && !strcasecmp(ext, ".mp3")) {
                    t = &gMp3ScannedTracks[gScannedTrackCount];
                    if (strlen(fd.shortName) < 0x208 && strlen(dir) < 0x200) {
                        strncpy(t->file, fd.shortName, 0x207);
                        t->file[0x207] = 0;
                        CopyAsciiString(t->name, name, 0x208);
                        strncpy(t->dir, dir, 0x1FF);
                        t->dir[0x1FF] = 0;
                        gScannedTrackCount++;
                    } else {
                        DebugPrint("mp3: filename too long");
                    }
                }
            } else {
                return OSReport(" mp3: too many tracks\n");
            }
        } while ((r = VFFindNext(&fd)) == 0);
    }
    return r;
}

// Clears the track count. With an SD card, it scans EXCITE TRUCK
// first and searches from the root to depth 8 if it found no tracks.
void InitMp3TrackList(void) {
    gScannedTrackCount = 0;
    if (gSdInserted) {
        ScanMp3Folder(gMp3FolderName, 0);
        if (gScannedTrackCount == 0) {
            ScanMp3Folder("", 8);
        }
    }
}

// Opens track idx for the decoder thread: idx -2 to -4 reads 'MMP3' resource slot 0 to 2 from memory (blank title),
// others the scanned SD track dir/file (its file name as the title). Sets *size and returns the reader; on failure
// returns 0, sleeping 1 s if the thread is running.
Mp3Reader* OpenMp3Track(int idx, s32* size) {
    int k;
    Mp3Reader* r = 0;
    if (idx <= -2) {
        k = -2 - idx;
        if (k >= 0 && k < 3 && gMp3Resources[k].data) {
            r = CreateMemoryReader((u8*)gMp3Resources[k].data, gMp3Resources[k].size);
        }
        if (r) {
            strncpy(gMp3TagInfo.title, "", 0x1F);
            gMp3TagInfo.title[0x1F] = 0;
        }
    } else {
        char path[0x40A];
        char* file = gMp3ScannedTracks[idx].file;
        SafeSprintf(path, 0x40A, "%s/%s", gMp3ScannedTracks[idx].dir, file);
        DebugPrint("+OpenSd(%s)...", path);
        r = OpenMp3File(path);
        DebugPrint("-OpenSD(%s): %p", path, r);
        if (r) {
            DebugPrint("mp3: file %s is %d bytes", path, r->Size());
            strncpy(gMp3TagInfo.title, file, 0x1F);
            gMp3TagInfo.title[0x1F] = 0;
        } else {
            DebugPrint("mp3: can't open %s from SD", path);
        }
    }
    if (r) {
        *size = r->Size();
    } else {
        DebugPrint("mp3: can't open track %d", idx);
        if (gMp3ThreadRunning) {
            OSSleepTicks((s64)(OS_MSEC_TO_TICKS(1000)));
        }
    }
    return r;
}

// At or past the end, copies any overflow to the front of the PCM ring and subtracts one buffer size.
void WrapPcmRingOverflow(void) {
    if (gMp3WritePosition >= gPcmBufferSize) {
        int n = gMp3WritePosition - gPcmBufferSize;
        memcpy(gPcmBuffer, gPcmBuffer + gPcmBufferSize, n);
        gMp3WritePosition -= gPcmBufferSize;
    }
}

// Accepts mono or stereo MP3 frames for the sample rate and PCM size checks.
static inline bool ChannelsOk(const MP3Info* info) { return info->channelCount == 1 || info->channelCount == 2; }
// Accepts decoded PCM sizes from 1 through 4608 bytes per frame.
static inline bool PcmOk(const MP3Info* info) { return info->pcmSize != 0 && (u32)info->pcmSize <= 0x1200; }

// Returns 1 when the decoder's info is usable: 1 or 2 channels, a sample rate of 8000 to 60000 (and only 11025, 22050
// or 44100 when strict) and pcmSize from 1 to 0x1200; otherwise 0.
int ValidateMp3Format(MP3Info* info, int strict) {
    if (strict) {
        switch (info->sampleRate) {
        case 11025:
        case 22050:
        case 44100:
            break;
        default:
            return 0;
        }
    }
    int ok = 0;
    bool format = false;
    if (ChannelsOk(info)) {
        bool validRate = false;
        const s32 rate = info->sampleRate;
        if (rate >= 8000 && rate <= 60000) {
            validRate = true;
        }
        if (validRate) {
            format = true;
        }
    }
    if (format && PcmOk(info)) {
        ok = 1;
    }
    return ok;
}

// The smaller of two ints.
static inline int Min(int a, int b) {
    if (a < b) return a;
    return b;
}

// Decode MP3 frames while the circular audio buffer has room for two more frames.
// Search up to 1024 bytes ahead for a frame start. If a match lies ahead, skip to that
// byte and search again. Otherwise try decoding at the current byte, even with no match.
// Each call starts with zero bytes consumed. Only a successful decode updates that count.
// On a decode error, end the song if the count is zero or the song has over 30 errors.
// Otherwise advance the input by the last successful frame's byte count and the output
// by one frame, even on error. Count a decode as progress only if both positions advance.
static inline void PumpMp3Frames(int n, s32 pcm, const MP3Info& info, int off, int& pos, int& errs, int& done,
                                 bool& decoded, s32 read_position, int& skip, int& i) {
    s32 used = 0;
    while (off + 1 <= n) {
        int space;
        if (gMp3WritePosition < read_position) space = read_position - gMp3WritePosition;
        else space = gPcmBufferSize - (gMp3WritePosition - read_position);
        if (space < pcm * 2) {
            return;
        }
        skip = -1;
        for (i = 0; i < Min(0x400, n); i++) {
            s32 idx = off + i;
            if (gMp3Buffer[idx] == 0xFF && (gMp3Buffer[idx + 1] & 0xE0) == 0xE0) {
                if (i) {
                    DebugPrint("mp3: found inner frame sync at %d (%x,%x,%x,%x)", i,
                               gMp3Buffer[off], gMp3Buffer[off + 1], gMp3Buffer[off + 2], gMp3Buffer[off + 3]);
                }
                skip = i;
                off += i;
                pos += i;
                break;
            }
        }
        if (skip < 0) {
            DebugPrint("mp3: couldn't find sync");
        }
        if (skip > 0) {
            continue;
        }
        s32 rc = TMCCMP3Decode(gMp3Decoder, (s16*)(gPcmBuffer + gMp3WritePosition), gMp3Buffer + off,
                               0x780, info.pcmSize, &used, 0);
        if (rc == kMp3NoErr) {
            pos += used;
            off += used;
            gMp3WritePosition += pcm;
        } else {
            errs++;
            DebugPrint("mp3: TMCCMP3Decode returns %d (%s) c=%d", rc, GetErrorString(rc), used);
            if (!used || errs > 30) {
                done = 1;
                return;
            }
            pos += used;
            off += used;
            gMp3WritePosition += pcm;
        }
        decoded = 1;
        WrapPcmRingOverflow();
    }
}

// Copies up to count characters with strncpy and writes a terminator at dest[count].
static inline void CopyMp3Field(char* dest, const char* text, int count) {
    strncpy(dest, text, count);
    dest[count] = 0;
}

// Copies up to length bytes of ID3v2.3 text, capped at 31 bytes, then terminates dest.
static inline void CopyMp3Text(char* dest, const char* text, int length) {
    ++length;  // Include the terminator.
    int size;
    if (length < 0x20) {
        size = length;
    } else {
        size = 0x20;
    }
    CopyMp3Field(dest, text, size - 1);
}

// Walks ID3v2.2 frames and copies up to 31 bytes for TT2, TP1 and TAL. A zero first ID byte stops the walk.
// The step includes the six-byte header even for an empty payload.
static inline void ReadMp3V22Frames(int n, int& position) {
    while (position + 6 < n) {
        if (!gMp3Buffer[position]) {
            break;
        }
        const char* f;
        const char* txt;
        const int fsz = (gMp3Buffer[position + 5] + (gMp3Buffer[position + 4] << 7)) + (gMp3Buffer[position + 3] << 14) + 6;
        f = (const char*)&gMp3Buffer[position];
        if (f[0] == 'T') {
            txt = f + 7;
            if (!strncmp(f, "TT2", 3)) {
                CopyMp3Field(gMp3TagInfo.title, txt, 0x1F);
            } else if (!strncmp(f, "TP1", 3)) {
                CopyMp3Field(gMp3TagInfo.artist, txt, 0x1F);
            } else if (!strncmp(f, "TAL", 3)) {
                CopyMp3Field(gMp3TagInfo.album, txt, 0x1F);
            }
        }
        position += fsz;
        if (!fsz) {
            break;
        }
    }
}


#pragma push
// The pragma is needed for this function's inlined loops.
#pragma global_optimizer off
// The music thread rescans the card after insertion or removal, reads song tags and
// decodes requested songs. When the sample rate or channel count changes or a fade has
// started, wait until the right channel has supplied silence four times in a row. Then
// wait for playback to match the requested sample rate. Turning off MP3 playback or
// requesting a playback restart ends either wait early. Between passes, sleep 5 ms if
// decoding advanced the audio positions on the last pass and 50 ms otherwise.
void* Mp3ThreadMain(void* arg) {
    OSReport("kerngc/mp3:thread begins!\n");
    Mp3Reader* r = 0;
    s32 size = 0;
    int pos = 0;
    int errs = 0;
    bool decoded = false;
    MP3Info info;
    while (gMp3ThreadRunning) {
        if (decoded) {
            OSSleepTicks((s64)(OS_MSEC_TO_TICKS(5)));
            decoded = 0;
        } else {
            OSSleepTicks((s64)(OS_MSEC_TO_TICKS(50)));
        }
        OSLockMutex(&gMp3Mutex);
        // Reset decoder/reader and rescan tracks on SD card change.
        if (gSdChangedSignal.Poll()) {
            if (gMp3Decoder) {
                MP3_Delete(gMp3Decoder);
                gMp3Decoder = 0;
            }
            if (r) {
                DeleteMp3Reader(r);
                r = 0;
            }
            InitMp3TrackList();
            gMp3TracksChangedSignal.Raise();
            gMp3FadingOut = 0;
        }
        // Open a requested track and read any trailing ID3v1 tag.
        if (!r && gRequestedMp3Track != -1 && gRequestedMp3Track < gScannedTrackCount) {
            pos = 0;
            size = 0;
            r = OpenMp3Track(gRequestedMp3Track, &size);
            errs = 0;
            if (r && r->Seek(r->Size() - 0x80) && r->Read(gMp3Id3Tag, 0x80) &&
                strncmp((char*)gMp3Id3Tag, "TAG", 3) == 0) {
                const char* tag = (const char*)gMp3Id3Tag;
                CopyMp3Field(gMp3TagInfo.title, tag + 3, 0x1E);
                CopyMp3Field(gMp3TagInfo.artist, tag + 0x21, 0x1E);
                CopyMp3Field(gMp3TagInfo.album, tag + 0x3F, 0x1E);
            }
            gRequestedMp3Track = -1;
        }
        // Start fade-out and jump to EOF when track abort is requested.
        if (gMp3AbortRequested) {
            if (!gMp3FadingOut) {
                gMp3FadeStart = GetMilliseconds();
                gMp3FadingOut = 1;
            }
            if (r) {
                pos = size;
            }
            DebugPrint("mp3: aborting current track");
            if (!r) {
                gMp3AbortRequested = 0;
                DebugPrint("mp3: completed aborting current track (trivial)");
            }
        }
        // Input refill up to the end of the track
        if (r) {
            int left = size - pos;
            if (left < 0x780) {
                DebugPrint("mp3: perhaps not enough bytes left?");
            }
            int n = Min(gMp3BufferSize, left);
            int done = 1;
            if (pos >= size) {
                done = 1;
                DebugPrint("mp3: at end of file");
            } else if (r->Seek(pos)) {
                if (r->Read(gMp3Buffer, n)) {
                done = 0;
                int off = 0;
                bool hdr = false;
                // Parse leading ID3v2.2/v2.3 tags and advance past the header.
                if (!gMp3Decoder && strncmp((char*)gMp3Buffer, "ID3", 3) == 0) {
                    int lowBytes;
                    int shiftedHigh;
                    int shiftedLow;
                    int lastOctet;
                    int shiftedMiddle;
                    const u8* b = gMp3Buffer;
                    u16 ver = (b[3] << 8) | b[4];
                    shiftedMiddle = b[7] << 14;
                    shiftedLow = b[8] << 7;
                    lastOctet = b[9];
                    lowBytes = shiftedMiddle + lastOctet;
                    shiftedHigh = b[6] << 21;
                    const int lowThreeBytes = shiftedLow + lowBytes;
                    int tagSize = lowThreeBytes + shiftedHigh;
                    tagSize += 10;
                    if (tagSize < n) {
                        int p = 10;
                        if (ver >= 0x200 && ver <= 0x2FF) {
                            ReadMp3V22Frames(n, p);
                        } else if (ver >= 0x300 && ver <= 0x3FF) {
                            while (p + 10 < n) {
                                if (!gMp3Buffer[p]) {
                                    break;
                                }
                                int shiftedLow;
                                int lowThreeBytes;
                                const int shiftedMiddle = gMp3Buffer[p + 5] << 14;
                                shiftedLow = gMp3Buffer[p + 6] << 7;
                                const int lowBytes = shiftedMiddle + gMp3Buffer[p + 7];
                                const int shiftedHigh = gMp3Buffer[p + 4] << 21;
                                lowThreeBytes = shiftedLow + lowBytes;
                                int fsz = lowThreeBytes + shiftedHigh;
                                const char* f = (const char*)&gMp3Buffer[p];
                                const int tl = fsz - 1;
                                fsz += 10;
                                if (f[0] == 'T' && tl > 0) {
                                    const char* payload = f + 11;
                                    if (!strncmp(f, "TIT2", 4)) {
                                        CopyMp3Text(gMp3TagInfo.title, payload, tl);
                                    }
                                    if (!strncmp(f, "TPE1", 4)) {
                                        CopyMp3Text(gMp3TagInfo.artist, payload, tl);
                                    }
                                    if (!strncmp(f, "TALB", 4)) {
                                        CopyMp3Text(gMp3TagInfo.album, payload, tl);
                                    }
                                }
                                p += fsz;
                                if (!fsz) {
                                    break;
                                }
                            }
                        } else {
                            DebugPrint("mp3: unhandled tag ver %04x", ver);
                        }
                        off = tagSize;
                    } else {
                        DebugPrint("mp3: header is too big for us! (%d >= %d)", tagSize, n);
                    }
                    pos += tagSize;
                    hdr = true;
                }
                // Locate MPEG frame sync and initialize/validate the MP3 decoder.
                if (!hdr) {
                    bool found = false;
                    for (int i = 0; i < Min(0x400, n); i++) {
                        if (gMp3Buffer[i] == 0xFF && (gMp3Buffer[i + 1] & 0xE0) == 0xE0) {
                            if (i) {
                                DebugPrint("mp3: found header frame sync at %d", i);
                            }
                            off = i;
                            pos += i;
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        DebugPrint("mp3: couldn't find sync");
                    }
                }
                if (!gMp3Decoder) {
                    if (!hdr) {
                        gMp3Decoder = TMCCMP3Init(gMp3Buffer + off, n - off, gMp3DecoderHeap, 0x10000 - 0x1280);
                        if (!gMp3Decoder) {
                            DebugPrint("mp3: TMCCMP3Init fails");
                            done = 1;
                        }
                    }
                    if (gMp3Decoder) {
                        memset(&info, 0, sizeof(info));
                        TMCCMP3GetInfo(gMp3Decoder, &info);
                        DebugPrint("mpegVersion = %d", info.mpegVersion);
                        DebugPrint("sampleRate = %d", info.sampleRate);
                        DebugPrint("channelCount = %d", info.channelCount);
                        DebugPrint("frameSize = %d", info.frameSize);
                        DebugPrint("pcmSize = %d", info.pcmSize);
                        DebugPrint("sizeof pcmSize = %d", sizeof(info.pcmSize));
                        if (!ValidateMp3Format(&info, errs > 0)) {
                            MP3_Delete(gMp3Decoder);
                            errs++;
                            gMp3Decoder = 0;
                            if (errs > 16) {
                                DebugPrint("mp3: info is invalid--aborting track");
                                done = 1;
                                OSSleepTicks((s64)(OS_MSEC_TO_TICKS(100)));
                            } else {
                                DebugPrint("mp3: header invalid, skipping forward to retry (%d)", errs);
                                pos += 0x780;
                                OSSleepTicks((s64)(OS_MSEC_TO_TICKS(30)));
                            }
                        }
                    }
                }
                // Sync output format, pump decoded PCM frames, and track buffer fill.
                if (gMp3Decoder) {
                    const s32 channels = info.channelCount;
                    gMp3SampleRate = info.sampleRate;
                    gMp3Channels = channels;
                    const s32 pcm = info.pcmSize;
                    if (gMp3SampleRate != gMp3PlayRate || gMp3Channels != gMp3RingChannels || gMp3FadingOut) {
                        DebugPrint("mp3: waiting for channel to starve");
                        for (int w = 0; gMp3Underruns[1] < 4 && !gMp3RestartRequested && gMp3Enabled; w++) {
                            OSSleepTicks((s64)(OS_MSEC_TO_TICKS(5)));
                        }
                        gMp3RingChannels = gMp3Channels;
                        gMp3WantedRate = gMp3SampleRate;
                        DebugPrint("mp3: waiting for sample rate change");
                        for (int w = 0; gMp3PlayRate != gMp3WantedRate && !gMp3RestartRequested && gMp3Enabled; w++) {
                            OSSleepTicks((s64)(OS_MSEC_TO_TICKS(5)));
                        }
                        DebugPrint("mp3: completed sample rate change");
                        OSSleepTicks((s64)(OS_MSEC_TO_TICKS(50)));
                        gMp3FadingOut = 0;
                    }
                    // PCM output and buffered bytes across wraparound
                    const s32 rp = gMp3ReadPositions[0];
                    int skip;
                    int i;
                    PumpMp3Frames(n, pcm, info, off, pos, errs, done, decoded, rp, skip, i);
                    if (gMp3WritePosition <= rp) {
                        gMp3BytesBuffered = gPcmBufferSize - (rp - gMp3WritePosition);
                    } else {
                        gMp3BytesBuffered = gMp3WritePosition - rp;
                    }
                } else {
                    gMp3BytesBuffered = 0;
                }
                } else {
                    DebugPrint("mp3: FAFread fails");
                }
            } else {
                DebugPrint("mp3: FAFseek fails");
            }
            // Close reader and decoder on EOF or error and clear abort state.
            if (pos >= size) {
                DebugPrint("mp3: done with current file!");
                done = 1;
            }
            if (done) {
                DebugPrint("mp3: closing file");
                if (gMp3Decoder) {
                    MP3_Delete(gMp3Decoder);
                    gMp3Decoder = 0;
                }
                if (r) {
                    DeleteMp3Reader(r);
                    DebugPrint("mp3: did Close");
                    r = 0;
                }
                memset(&gMp3TagInfo, 0, sizeof(gMp3TagInfo));
            }
            if (gMp3AbortRequested && !r && !gMp3Decoder) {
                DebugPrint("mp3: completed aborting current track");
                gMp3AbortRequested = 0;
            }
        }
        OSUnlockMutex(&gMp3Mutex);
    }
    if (r) {
        DeleteMp3Reader(r);
    }
    gMp3ThreadFinished = 1;
    return 0;
}
#pragma pop

// The stream callback of one MP3 voice: copies up to n bytes of its channel's 16-bit samples from the PCM ring into
// dst (every other sample in stereo), wrapping at the ring's end. With nothing buffered, or too little just after an
// underrun, it writes n bytes of silence and counts an underrun. Returns n.
int ReadMp3ChannelSamples(void* dst, int n, int channel) {
    u16* out;
    int avail;
    u16* src;
    s32 nch = gMp3RingChannels;
    s32 wr = gMp3WritePosition;
    if (wr == gMp3ReadPositions[channel]) {
        memset(dst, 0, n);
        gMp3Underruns[channel]++;
    } else if (gMp3ReadPositions[channel] < wr) {
        avail = wr - gMp3ReadPositions[channel];
        if (n * nch < avail) avail = n * nch;
        if (avail < n * nch && gMp3Underruns[channel]) {
            memset(dst, 0, n);
            gMp3Underruns[channel]++;
            return n;
        }
        int cnt = avail / (nch * 2);
        gMp3Underruns[channel] = 0;
        src = (u16*)(gPcmBuffer + gMp3ReadPositions[channel]);
        out = (u16*)dst;
        if (nch == 2) {
            for (int i = 0; i < cnt; i++) {
                out[i] = src[i * 2 + channel];
            }
        } else {
            for (int i = 0; i < cnt; i++) {
                out[i] = src[i];
            }
        }
        gMp3ReadPositions[channel] += avail;
        if (gMp3ReadPositions[channel] >= gPcmBufferSize) {
            gMp3ReadPositions[channel] = 0;
        }
    } else {
        // Read wrapped data, requiring a full request after an underrun
        int used = gMp3ReadPositions[channel] - wr;
        int toEnd = gPcmBufferSize - gMp3ReadPositions[channel];
        int total = gPcmBufferSize - used;
        int got;
        u16* s;
        avail = (n * nch < toEnd) ? n * nch : toEnd;
        if (total < n * nch && gMp3Underruns[channel]) {
            memset(dst, 0, n);
            gMp3Underruns[channel]++;
            return n;
        }
        got = avail / nch;
        int cnt = avail / (nch * 2);
        gMp3Underruns[channel] = 0;
        s = (u16*)(gPcmBuffer + gMp3ReadPositions[channel]);
        out = (u16*)dst;
        if (nch == 2) {
            for (int i = 0; i < cnt; i++) {
                out[i] = s[i * 2 + channel];
            }
        } else {
            for (int i = 0; i < cnt; i++) {
                out[i] = s[i];
            }
        }
        gMp3ReadPositions[channel] += avail;
        if (gMp3ReadPositions[channel] >= gPcmBufferSize) {
            gMp3ReadPositions[channel] = 0;
            if (n > got) {
                ReadMp3ChannelSamples((u8*)dst + got, n - got, channel);
            }
        }
    }
    return n;
}

// Ask the music thread to stop and check every 5 ms whether it has finished.
// Give up waiting once the requested delays total more than one second, even if the
// thread has yet to confirm that it stopped.
void WaitForMp3Thread(void) {
    gMp3ThreadRunning = 0;
    DebugPrint("mp3: waiting for thread to end");
    int t = 0;
    while (!gMp3ThreadFinished) {
        OSSleepTicks((s64)(OS_MSEC_TO_TICKS(5)));
        t += 5;
        if (t > 1000) {
            DebugPrint("mp3: timed out waiting for thread to end");
            break;
        }
    }
    DebugPrint("mp3: thread ended");
}

// Calls WaitForMp3Thread when ev is 1 and returns 0.
int Mp3ResetHandler(int ev, int) {
    if (ev == 1) {
        WaitForMp3Thread();
    }
    return 0;
}

// Sets up the MP3 player: the decoder heap, the PCM ring (0x47FC0 bytes) and the read buffer, two "mp3" streams fed by
// ReadMp3ChannelSamples on voices panned left and right (looping, silent), the SD drive, the decoder thread
// (Mp3ThreadMain) with its reset handler, and UpdateMp3 as the "mp3" background task. Playback starts disabled.
void InitializeMp3Audio(void) {
    gMp3PlayRate = -1;
    gMp3WantedRate = 44100;
    gRequestedMp3Track = -1;
    gMp3SampleRate = gMp3WantedRate;
    gMp3DecoderHeap = new ("mp3_heap") u8[0x10000 - 0x1280];
    gPcmBufferSize = 0x47FC0;
    DebugPrint("mp3: pcm_buf_size = %dK", gPcmBufferSize / 1024);
    gPcmBuffer = new ("pcm_buf") u8[gPcmBufferSize + 0x1200];
    gMp3BufferSize = 0x1E000;
    gMp3Buffer = new ("mp3_buf") u8[gMp3BufferSize];
    gMp3WritePosition = 0x2400;
    for (int i = 0; i < 2; i++) {
        gMp3ReadPositions[i] = 0;
        gMp3Voices[i] = SpuAllocVoice(gMp3Streams[i] = CreateSpuStream("mp3", 0x7FF8, 0, ReadMp3ChannelSamples, i));
        SetSpuVoicePan(gMp3Voices[i], i == 0 ? -1.0f : 1.0f);
    }
    for (int i = 0; i < 2; i++) {
        SetSpuVoiceVolume(gMp3Voices[i], 0.0f);
        SetSpuVoicePitch(gMp3Voices[i], 0.0f);
        PlaySpuVoiceLooped(gMp3Voices[i]);
    }
    gMp3Enabled = 0;
    OSInitMutex(&gMp3Mutex);
    InitSdDrive();
    InitSdFileSystem();
    gMp3ThreadRunning = 1;
    gMp3ThreadFinished = 0;
    if (!OSCreateThread((OSThread*)gMp3Thread, (OSThreadFunc)Mp3ThreadMain, 0, (void*)(gMp3ThreadStack + 0x3FE0), 0x3FE0, 14, 1)) {
        GamePanic("mp3: can't create thread");
    }
    RegisterResetCallback(Mp3ResetHandler, "mp3");
    OSResumeThread((OSThread*)gMp3Thread);
    RegisterBackgroundTask(UpdateMp3, "mp3");
}

// Stops and frees both MP3 voices and their streams, removes the "mp3" background task, waits for the decoder thread
// (WaitForMp3Thread), unmounts and detaches the SD drive and frees the decoder heap, PCM ring and MP3 buffer.
void Mp3Shutdown(void) {
    for (int i = 0; i < 2; i++) {
        if (gMp3Voices[i]) {
            SpuStopVoice(gMp3Voices[i]);
            FreeSpuVoice(gMp3Voices[i]);
        }
        gMp3Voices[i] = 0;
        FreeSpuStream(gMp3Streams[i]);
        gMp3Streams[i] = 0;
    }
    RemoveBackgroundFunction(UpdateMp3);
    WaitForMp3Thread();
    ShutdownSdDrive();
    delete[] gMp3DecoderHeap;
    gMp3DecoderHeap = 0;
    delete[] gPcmBuffer;
    gPcmBuffer = 0;
    delete[] gMp3Buffer;
    gMp3Buffer = 0;
}

// Returns the published SD song count that track music compares with its previous count.
s32 GetMp3TrackCount(void) { return gMp3TrackCount; }

// Returns the display name for the SD song list. File opens use a separate short filename and directory.
const char* GetMp3TrackName(int i) { return gMp3Tracks[i].name; }

// Stores the track index for the MP3 thread to open when it has no reader.
void RequestMp3Track(s32 i) { gRequestedMp3Track = i; }

// Returns the pending MP3 index. At -1 another request can be posted. The four-second delay is never enabled.
s32 GetRequestedMp3Track(void) { return gRequestedMp3Track; }

// Cancels a pending MP3 open by setting the requested index to -1. A playing track can continue.
void ClearMp3TrackRequest(void) { gRequestedMp3Track = -1; }

// Requests an MP3 restart if gMp3Enabled was zero, then sets gMp3Enabled to 1.
void EnableMp3(void) {
    if (!gMp3Enabled) {
        gMp3RestartRequested = 1;
    }
    gMp3Enabled = 1;
}

// UpdateTrackMusic mutes both MP3 voices and clears the pending restart here.
void DisableMp3(void) {
    gMp3Enabled = 0;
    gMp3RestartRequested = 0;
    for (int i = 0; i < 2; i++) {
        SetSpuVoicePitch(gMp3Voices[i], 0.0f);
        SetSpuVoiceVolume(gMp3Voices[i], 0.0f);
    }
}

// Stores vol in gMp3Volume and calls EnableMp3 if gMp3Enabled is nonzero.
void SetMp3Volume(f32 vol) {
    gMp3Volume = vol;
    if (gMp3Enabled) {
        EnableMp3();
    }
}

// Asks the MP3 thread to end the current track. The caller can check the flag for completion.
void RequestMp3Abort(void) { gMp3AbortRequested = 1; }

// Sets gMp3AbortRequested and sleeps in 5 ms steps until the MP3 thread clears it, giving up after 3000 ms.
void WaitForMp3TrackAbort(void) {
    RequestMp3Abort();
    DebugPrint("mp3: blocking until track aborted");
    int start = GetMilliseconds();
    while (gMp3AbortRequested) {
        if (GetMilliseconds() - start > 3000) {
            DebugPrint("mp3: timed out!");
            break;
        }
        OSSleepTicks((s64)(OS_MSEC_TO_TICKS(5)));
    }
}

// Looks up resource name of type 'MMP3' and stores its data and size in gMp3Resources[slot]; prints "mp3: can't open
// resource %s" if it is not found.
void LoadMp3Resource(int slot, const char* name) {
    Res* res = &gMp3Resources[slot];
    u32 ver = 0;
    s32 size = 0;
    void* p = ResourceGet(name, 'MMP3', &ver, &size, 0, 0);
    if (p) {
        res->data = p;
        res->size = size;
    } else {
        DebugPrint("mp3: can't open resource %s", name);
    }
}
