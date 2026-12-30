// Bink Wii AX sound output and DVD streaming file reader.
#include "game/bink_internal.h"
#include <revolution/AX/AXVPB.h>
#include <revolution/OS/OSAddress.h>

// Passes the allocation and free callbacks to RADSetMemory.
void BinkSetMemory(void *malloc_callback, void *free_callback) {
    RADSetMemory(malloc_callback, free_callback);
}

// Clears the voice's AXPBMIX, then sets vL and vR to left and right, the volume envelope's currentVolume to volume
// (currentDelta 0), mixerCtrl to 3, and ORs 0x212 into the voice's sync flags.
static void SetStreamVolumePan(void *vpb, s32 volume, s32 left, s32 right) {
    AXVPB *voice = (AXVPB *)vpb;
    AXPBMIX *mix = &voice->pb.mix;
    memset(mix, 0, sizeof(AXPBMIX));
    mix->vL = left;
    mix->vR = right;
    voice->pb.ve.currentVolume = volume;
    voice->pb.ve.currentDelta = 0;
    voice->pb.mixerCtrl = 3;
    voice->sync |= 0x212;
}

// Sends the track's volume and pans to each voice that is set: voices[0] gets panL on the left and, on the right,
// panR when channels is 1, else 0; voices[1] gets 0 on the left and panR on the right.
static void set_rate_volume_and_pan(void *streamTrack) {
    StreamTrack *track = (StreamTrack *)streamTrack;
    if (track->voices[0] != 0) {
        SetStreamVolumePan(track->voices[0], track->volume, track->panL,
                    track->channels == 1 ? track->panR : 0);
    }
    if (track->voices[1] != 0) {
        SetStreamVolumePan(track->voices[1], track->volume, 0, track->panR);
    }
}

// Zeroes size bytes of a track's voice buffers starting at offset, wrapping to the start of the buffers when the
// range runs past bufSize, and flushes the cache over each cleared range. Two voices: bufL and bufR each get half.
static void clear(void *voices, u32 offset, u32 size) {
    u32 len;
    u32 n;
    StreamTrack *track = (StreamTrack *)((u8 *)voices - offsetof(StreamTrack, voices));
    len = size;
    if (size + offset > track->bufSize) {
        len = track->bufSize - offset;
    }
    if (track->voices[1] != 0) {
        offset >>= 1;
        n = len >> 1;
        memset((u8 *)track->bufL + offset, 0, n);
        DCFlushRange((u8 *)track->bufL + offset, n);
        memset((u8 *)track->bufR + offset, 0, n);
        DCFlushRange((u8 *)track->bufR + offset, n);
        if (len < size) {
            n = (size - len) >> 1;
            memset((u8 *)track->bufL, 0, n);
            DCFlushRange((u8 *)track->bufL, n);
            memset((u8 *)track->bufR, 0, n);
            DCFlushRange((u8 *)track->bufR, n);
        }
    } else {
        memset((u8 *)track->bufL + offset, 0, len);
        DCFlushRange((u8 *)track->bufL + offset, len);
        if (len < size) {
            n = size - len;
            memset((u8 *)track->bufL, 0, n);
            DCFlushRange((u8 *)track->bufL, n);
        }
    }
}

// Applies the requested AX state to each available stream voice.
// Pause passes zero and resume passes one.
static void set_both_state(void **voices, u16 state) {
    void *v;
    if ((v = voices[0]) != NULL) {
        AXSetVoiceState(v, state);
    }
    if ((v = voices[1]) != NULL) {
        AXSetVoiceState(v, state);
    }
}

// Sets each non-null stream voice to AX state 1 and clears the track's stopping flag.
static void resume_stream_voices(void *voices) {
    set_both_state(voices, 1);
    ((StreamTrack *)((u8 *)voices - offsetof(StreamTrack, voices)))->stopping = 0;
}

// Combines the AX voice's high and low current address halves into one position.
static s32 get_pos(void* voice) {
 return ((AXVPB *)voice)->pb.addr.currentAddressLo + (((AXVPB *)voice)->pb.addr.currentAddressHi<<16);
}

// Reads voices[0]'s current address (Hi << 16 plus Lo) three times, repeating until the third read is 0 to 0x3FF
// above the first; returns that third read * 2 minus physL, doubled when voices[1] is set.
static s32 GoodGetCurrentPosition(void **voices) {
    s32 first;
    s32 current;
    s32 result;
    do {
        first = get_pos(voices[0]);
        get_pos(voices[0]);
        result = get_pos(voices[0]);
    } while ((u32)(result - first) >= 0x400);
    current = result * 2 - ((StreamTrack *)((u8 *)voices - offsetof(StreamTrack, voices)))->physL;
    if (voices[1] != 0)
        current *= 2;
    return current;
}

// try_a_mix and Pause set ending to one, resume the voices and save the
// current position and time.
static void start_streaming(void *voices) {
    StreamTrack *track = (StreamTrack *)((u8 *)voices - offsetof(StreamTrack, voices));
    track->ending = 1;
    resume_stream_voices(voices);
    track->lastPos = GoodGetCurrentPosition(voices);
    track->lastTime = RADTimerRead();
}

// Sets each non-null stream voice to AX state 0 and marks the enclosing track as stopping.
static void pause_stream_voices(void *voices) {
    set_both_state(voices, 0);
    ((StreamTrack *)((u8 *)voices - offsetof(StreamTrack, voices)))->stopping = 1;
}

// Moves buffered data from a track's ring into its voice buffers, splitting interleaved stereo into the left and
// right voices.
static void try_a_mix(StreamTrack *track) {
    u16 *src;
    u32 n;
    u16 *l;
    u16 *r;
    u16 *l0;
    u16 *r0;
    u32 i;
    u16 *dst;
    s32 level;
    if (track->available > track->minimum) {
        n = track->pending;
        if (n > track->available) {
            n = track->available;
        }
        if (n + track->writePos > track->bufSize) {
            n = track->bufSize - track->writePos;
        }
        src = (u16 *)track->readPtr;
        if ((u8 *)src + n > track->ringEnd) {
            n = track->ringEnd - (u8 *)src;
        }
        if (track->channels != 1) {
            l = l0 = (u16 *)((u8 *)track->bufL + (track->writePos >> 1));
            r = r0 = (u16 *)((u8 *)track->bufR + (track->writePos >> 1));
            for (i = n >> 2; i != 0; i--) {
                *l++ = *src++;
                *r++ = *src++;
            }
            DCFlushRange(l0, (l - l0) * sizeof(u16));
            DCFlushRange(r0, (r - r0) * sizeof(u16));
        } else {
            dst = (u16 *)((u8 *)track->bufL + track->writePos);
            memcpy(dst, src, n);
            DCFlushRange(dst, n);
            src += n / 2;
        }
        level = OSDisableInterrupts();
        track->available -= n;
        OSRestoreInterrupts(level);
        if ((u8 *)src >= track->ringEnd) {
            src = (u16 *)track->ringStart;
        }
        track->readPtr = (u8 *)src;
        track->writePos += n;
        if (track->writePos >= track->bufSize) {
            track->writePos -= track->bufSize;
        }
        track->pending -= n;
        if (track->ending == 0 && track->pending == 0 && track->stopping == 0) {
            start_streaming(track->voices);
        }
    }
}

// Keeps a track's voices fed: tops them up from the ring, or writes silence while the voices outrun the data.
static s32 Ready(StreamTrack *track) {
    u32 pos;
    u32 now;
    u32 space;
    if (track->stopping != 0 || track->playing == 0) {
        return 0;
    }
    if (track->ending == 0) {
        try_a_mix(track);
        return 0;
    }
    pos = track->lastPos;
    if (RADTimerRead() - track->lastTime <= 12) {
        goto compute;
    }
    for (;;) {
        pos = GoodGetCurrentPosition(track->voices);
        now = RADTimerRead();
        track->lastPos = pos;
        if (now - track->lastTime >= track->interval) {
            track->lastTime = now;
            goto silence;
        }
        track->lastTime = now;
    compute:  // the first turn enters here when the position was read a moment ago
        if (pos < track->writePos) {
            space = pos + track->bufSize - track->writePos;
        } else {
            space = pos - track->writePos;
        }
        space = space < 1024 ? 0 : (space - 1024) & ~3;
        if (space < track->chunk && (track->pending == 0 || space == 0)) {
            goto done;
        }
        if (space < track->threshold) {
            break;
        }
    silence:  // the voices have outrun the data, or a whole interval has passed
        track->dirty = 1;
        clear(track->voices, track->writePos, track->chunk * 2);
        track->writePos += track->chunk * 2;
        if (track->writePos >= track->bufSize) {
            track->writePos -= track->bufSize;
        }
    }
    track->pending = space;
    try_a_mix(track);
done:  // also the way out when there is not yet room for a chunk
    return 0;
}

// Unused AX buffer callback. Returning zero would stop the copy loop before it writes any audio.
s32 NullTrackGetBuffer(void) { return 0; }

// Unused AX commit callback. The getter supplies no buffer and the US movies have no audio tracks.
s32 NullTrackCommit(void) { return 0; }

// AX counts 16-bit samples here. The loop end is inclusive.
static void set_addrs(void **voices, s32 restart) {
    AXPBADDR addr;
    u32 leftBase;
    u32 current;
    u32 leftStart;
    u32 leftEnd;
    StreamTrack *track = (StreamTrack *)((u8 *)voices - offsetof(StreamTrack, voices));
    addr.loopFlag = 1;
    addr.format = 10;
    leftBase = track->physL;
    leftStart = leftBase >> 1;
    leftEnd = ((leftBase + track->voiceSize) >> 1) - 1;
    if (restart != 0)
        current = leftStart;
    else
        current = *(u32*)&((AXVPB *)track->voices[0])->pb.addr.currentAddressHi;
    addr.loopAddressHi = leftStart >> 16;
    addr.loopAddressLo = leftStart;
    addr.endAddressHi = leftEnd >> 16;
    addr.endAddressLo = leftEnd;
    addr.currentAddressHi = current >> 16;
    addr.currentAddressLo = current;
    AXSetVoiceAddr(track->voices[0], &addr);
    if (track->voices[1] != 0) {
        u32 rightBase = track->physR;
        u32 rightStart = rightBase >> 1;
        u32 rightEnd = ((rightBase + track->voiceSize) >> 1) - 1;
        if (restart != 0)
            current = rightStart;
        else
            current = *(u32*)&((AXVPB *)track->voices[1])->pb.addr.currentAddressHi;
        addr.loopAddressHi = rightStart >> 16;
        addr.loopAddressLo = rightStart;
        addr.endAddressHi = rightEnd >> 16;
        addr.endAddressLo = rightEnd;
        addr.currentAddressHi = current >> 16;
        addr.currentAddressLo = current;
        AXSetVoiceAddr(track->voices[1], &addr);
    }
}

// Clamps the stream volume to 0 through 32767 and applies a 5/3
// power curve before updating the voice settings.
static void Volume(StreamTrack *track, s32 volume) {
    s32 value = volume;
    f32 temp;
    if (value < 0) value = 0;
    if (value > 0x7fff) value = 0x7fff;
    temp = (f32) pow((f32)value, 5.0f / 3.0f);
    track->volume = (s32)(0.000976582407f * temp);
    set_rate_volume_and_pan(track);
}

// Clamps pan to 0..0x10000, then sets panL to 32768 times (1 - pan/65536) to the power 0.3f and panR to 32768 times
// (pan/65536) to the power 0.3f, and applies them with set_rate_volume_and_pan. Installed as the track's SetPan.
static void Pan(StreamTrack *track, s32 pan) {
    s32 value = pan;
    f32 fraction;
    f32 leftGain;
    f32 rightGain;
    if (value < 0) value = 0;
    if (value > 0x10000) value = 0x10000;
    fraction = (f32)value / 65536.0f;
    leftGain = (f32)pow(1.0f - fraction, 0.3f);
    track->panL = (s32)(32768.0f * leftGain);
    rightGain = (f32)pow(fraction, 0.3f);
    track->panR = (s32)(32768.0f * rightGain);
    set_rate_volume_and_pan(track);
}

// Run for the track: starting (run != 0 while not playing) sets ending to 0, playing to 1, writePos to 0 and pending
// to prefill. Stopping (run == 0 while playing) sets both voices' state to 0, calls set_addrs(voices, 1), clears the
// whole buffer and sets playing to 0. Returns playing.
static s32 SetOnOff(StreamTrack *track, s32 run) {
    if (run != 0 && track->playing == 0) {
        track->ending = 0;
        track->playing = 1;
        track->writePos = 0;
        track->pending = track->prefill;
    } else if (run == 0 && track->playing != 0) {
        set_both_state(track->voices, 0);
        set_addrs(track->voices, 1);
        clear(track->voices, 0, track->bufSize);
        track->playing = 0;
    }
    return track->playing;
}

// Pauses (paused != 0) or resumes the track and returns the new stopping flag. Pausing stops its voices when
// ending is set; resuming restarts them, or starts streaming when ending is 0 and pending is 0.
// Sets stopping to 1 or 0 to match.
static s32 Pause(StreamTrack *track, s32 paused) {
    s32 *stoppingFlag;
    if (paused != 0) {
        if (track->ending != 0) {
            pause_stream_voices(track->voices);
        }
        stoppingFlag = &track->stopping;
        track->stopping = 1;
    } else {
        if (track->ending == 0) {
            if (track->pending == 0) {
                start_streaming(track->voices);
            }
        } else {
            resume_stream_voices(track->voices);
        }
        stoppingFlag = &track->stopping;
        track->stopping = 0;
    }
    return *stoppingFlag;
}

// Stops and releases the voices of a channel, then frees its sample buffer.
static void Close(void *channel) {
    StreamChannel *ch = channel;
    if (ch->voices[0] != 0) {
        ch->stopping = 1;
        set_both_state(ch->voices, 0);
        if (ch->voices[0] != 0) {
            AXFreeVoice(ch->voices[0]);
        }
        if (ch->voices[1] != 0) {
            AXFreeVoice(ch->voices[1]);
        }
        ((void (*)(void *))gBinkAXMemoryFuncs[1])(ch->bufL);
        gBinkAXTrackCount--;
        ch->voices[0] = 0;
    }
}

// Bink movie header fields used for the sound length.

// Bink sound open for AX: sets up a track of `chans` 16-bit voices at `freq` Hz with a 600 ms buffer, prefilled with
// up to the whole movie's sound, and installs the track callbacks. Returns 0 without an allocator or voices.
static s32 Open(StreamTrack *track, u32 freq, s32 bits, s32 chans, u32 flags, BinkInfo8011 *bink) {
    u32 bps;
    u32 total;
    u32 n;
    void **voice;
    u32 *vs;
    u32 i;
    u8 *buf;

    if (gBinkAXMemoryFuncs[0] == 0) {
        return 0;
    }
    memset(track, 0, sizeof(StreamTrack));
    track->dirty = 0;
    track->rate = freq;
    track->bits = 16;
    track->channels = chans;
    track->voices[0] = AXAcquireVoice(31, 0, 0);
    if (track->voices[0] == 0) {
        return 0;
    }
    if (track->channels != 1) {
        track->voices[1] = AXAcquireVoice(31, 0, 0);
        if (track->voices[1] == 0) {
            AXFreeVoice(track->voices[0]);
            return 0;
        }
    }
    bps = track->channels * (track->rate * 2);
    track->curRate = freq;
    track->bufSize = (bps * 600 / 1000 + 0x3FF) & ~0x3FF;
    track->chunk = (bps * 50 / 1000 + 0xFF) & ~0xFF;
    track->threshold = track->bufSize * 90 / 100;
    track->interval = 0x21C;
    track->latency_ms = 0;
    if (bink->frameRate != 0 && bink->frameRateDiv != 0) {
        u64 len = (u64)bps * bink->frameRateDiv;
        total = len * bink->frames / bink->frameRate;
    } else {
        total = track->chunk;
    }
    // Stereo splits one allocation into left and right halves while fill counts cover both channels
    if (chans != 1) {
        vs = &track->voiceSize;
        *vs = track->bufSize >> 1;
    } else {
        vs = &track->voiceSize;
        *vs = track->bufSize;
    }
    buf = ((void *(*)(u32))gBinkAXMemoryFuncs[0])(track->bufSize);
    track->bufL = (s16 *)buf;
    track->bufR = (s16 *)(buf + *vs);
    track->physL = (u32)OSCachedToPhysical(buf);
    track->physR = track->physL + *vs;
    track->minimum = track->chunk;
    track->volume = 0x7FFF;
    track->panL = 0x67F8;
    track->panR = 0x67F8;
    set_rate_volume_and_pan(track);
    set_addrs(track->voices, 1);
    voice = track->voices;
    for (i = 0; i < track->channels; i++) {
        AXPBADPCM adpcm;
        AXPBSRC src;
        memset(&adpcm, 0, sizeof(adpcm));
        adpcm.gain = 0x800;
        src.ratioHi = 1;
        src.ratioLo = 0;
        src.currentAddressFrac = 0;
        src.last_samples[0] = 0;
        src.last_samples[1] = 0;
        src.last_samples[2] = 0;
        src.last_samples[3] = 0;
        AXSetVoiceSrcType(voice[i], 1);
        AXSetVoiceSrc(voice[i], &src);
        AXSetVoiceSrcRatio(voice[i], track->rate / 32028.666666666668);
        AXSetVoiceAdpcm(voice[i], &adpcm);
    }
    clear(track->voices, 0, track->bufSize);
    n = track->bufSize;
    track->writePos = 0;
    track->ending = 0;
    if (total < n) {
        n = total;
    }
    track->prefill = n;
    track->pending = n;
    track->stopping = 0;
    track->playing = 1;
    track->IsActive = Ready;
    track->GetBuffer = (s32 (*)(StreamTrack *, u8 **, u32 *))NullTrackGetBuffer;
    track->Commit = (void (*)(StreamTrack *, u32))NullTrackCommit;
    track->SetVolume = Volume;
    track->SetPan = Pan;
    track->SetPaused = (void (*)(StreamTrack *, s32))Pause;
    track->Run = SetOnOff;
    track->Close = (void (*)(StreamTrack *))Close;
    gBinkAXTrackCount++;
    return 1;
}

// Installs the sample buffer allocator (0 clears it); returns the stream decode callback.
void *BinkOpenAX(StreamAllocator *allocator) {
    if (allocator == NULL) {
        gBinkAXMemoryFuncs[0] = 0;
        gBinkAXMemoryFuncs[1] = 0;
    } else {
        *(StreamAllocator *)gBinkAXMemoryFuncs = *allocator;
    }
    return (void *)Open;
}

// The byte-reversed load is inline asm, as in the GameCube Bink's intelendian
// (cross-checked against n100f, reference only).
static inline u32 Swap32(register u32 *p) {
    register u32 v;
    register u32 z = 0;
#ifdef __MWERKS__
    asm { lwbrx v, z, p }
#else
    /* a little-endian word load, whatever the host byte order */
    v = ((u8 *)&p[z])[0] | ((u8 *)&p[z])[1] << 8 | ((u8 *)&p[z])[2] << 16 | (u32)((u8 *)&p[z])[3] << 24;
#endif
    return v;
}

// intelendian: byte-swaps `size` bytes (rounded up to words) in place.
void intelendian(u32 *data, u32 size) {
    u32 count = (size + 3) >> 2;
    while (count--) {
        *data = Swap32(data);
        data++;
    }
}

// Reads `len` bytes at `offset` into `dst` through an aligned stack buffer, waiting for each chunk.
// Returns the bytes read, or 0 when the drive reports an error.
u32 radreadngc(void *file, u32 offset, u8 *dest, u32 bytes) {
    u8 buf[0x400 + 31];
    u8 *aligned = (u8 *)(((UPtrInt)buf + 31) & ~31);  // the first 32-byte boundary in buf
    u32 cap = ((UPtrInt)(buf + sizeof(buf)) - (UPtrInt)aligned) & ~31;
    u32 total = 0;
    u32 chunk;
    while (bytes != 0) {
        chunk = (bytes + 31) & ~31;
        if (bytes >= cap) {
            chunk = cap;
        }
        DVDReadAsyncPrio((DVDFileInfo *)file, aligned, chunk, offset, 0, 0);
        while (1) {
            switch (DVDGetDriveStatus()) {
            case 0:
                goto done;
            case -1:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
                return 0;
            }
        }
    done:  // the read has finished
        if (chunk > bytes) {
            chunk = bytes;
        }
        memcpy(dest, aligned, chunk);
        dest += chunk;
        total += chunk;
        bytes -= chunk;
        offset += chunk;
    }
    return total;
}

// Sets the file's cancelling flag, calls DVDCancel on its DVDFileInfo, waits while the drive status is 2 or 1, then
// clears cancelling and doingRead.
void CancelReadRequests(void *io_state) {
    BinkIO8011 *io = (BinkIO8011 *)io_state;
    s32 status;
    BINKFILE(io)->cancelling = 1;
    DVDCancel((DVDCommandBlock *)&BINKFILE(io)->fi);
    do {
        status = DVDGetDriveStatus();
    } while (status == 2 || status == 1);
    BINKFILE(io)->cancelling = 0;
    io->doingRead = 0;
}

// Reads bytes into dest via radreadngc at startOfs + filePos (filePos is set to offset first unless offset is -1);
// a short read sets readError and cancels the pending reads. Advances filePos, sets bufPos to it and curBufSize to
// what remains of the file (at most bufSize), byte-swaps the data read with intelendian and returns the count read.
u32 BinkFileReadHeader(BinkIO8011 *io, s32 offset, void *dest, u32 bytes) {
    u32 result, current, remaining;
    if (offset != -1 && BINKFILE(io)->filePos != (u32)offset) {
        BINKFILE(io)->filePos = (u32)offset;
    }
    result = radreadngc(&BINKFILE(io)->fi, BINKFILE(io)->filePos + BINKFILE(io)->startOfs, dest, bytes);
    if (result != bytes) {
        io->readError = 1;
        CancelReadRequests(io);
    }
    BINKFILE(io)->filePos += result;
    current = BINKFILE(io)->filePos;
    BINKFILE(io)->bufPos = current;
    remaining = BINKFILE(io)->fileSize - current;
    io->curBufSize = remaining < io->bufSize ? remaining : io->bufSize;
    intelendian((u32 *)dest, result);
    return result;
}

// Adds bytes * 0x3E8 / simulate, minus the time since startTime, to simTime, then spins on RADTimerRead until
// simTime has run down to 0 or below.
void dosimulate(void *io, s32 bytes, s32 startTime) {
    s32 remaining, targetTime, readEnd, now, elapsed, waitStart;
    s32 *counter = &((BinkIO8011 *)io)->iodata.file.simTime;
    targetTime = mult64anddiv(bytes, 0x3E8, ((BinkIO8011 *)io)->iodata.file.simulate);
    readEnd = RADTimerRead();
    waitStart = readEnd;
    *counter = *counter + (targetTime - (readEnd - startTime));
    while (*counter > 0) {
        do {
            now = RADTimerRead();
            remaining = *counter;
            elapsed = now - waitStart;
        } while (elapsed < remaining);
        waitStart = now;
        *counter = remaining - elapsed;
    }
}

// RAD's Bink I/O object as the Wii library lays it out (the GameCube one has no slots at 0x18 and 0x50).
// Layout and reader logic cross-checked against the n100f decomp's GameCube Bink (ngcfile.c), used as a
// reference only; the code here is written from this game's own instructions.
// The status fields are volatile: the stream callbacks update them from interrupt context.

// The DVD file reader's state inside BinkIO8011::iodata: a ring buffer filled ahead by async reads.

// DVDReadCallback: an async read of the ring finished. Checks the length (a full 0x8000 block, or the rest
// of the file plus the alignment skip), drops the skip bytes, advances the ring and the counters, then starts
// the next read unless the reader is suspended.
void DVDReadCallback(s32 result, DVDFileInfo *fi) {
    BinkIO8011 *io = ((BinkFile8011 *)fi)->io;

    if (BINKFILE(io)->cancelling)
        return;

    if (result != 0x8000) {
        u32 left = BINKFILE(io)->fileSize - BINKFILE(io)->filePos;
        if (result != left + BINKFILE(io)->skip) {
            io->doingRead = 0;
            io->readError = 1;
            return;
        }
    }

    if (BINKFILE(io)->skip) {
        memmove(BINKFILE(io)->bufTail, BINKFILE(io)->bufTail + BINKFILE(io)->skip, BINKFILE(io)->fileSize - BINKFILE(io)->filePos);
        result -= BINKFILE(io)->skip;
        BINKFILE(io)->skip = 0;
    }

    io->bytesRead += result;
    BINKFILE(io)->filePos += result;
    BINKFILE(io)->bufTail += result;
    if (BINKFILE(io)->bufTail >= BINKFILE(io)->bufEnd)
        BINKFILE(io)->bufTail = BINKFILE(io)->buf;
    BINKFILE(io)->bufEmpty -= result;
    io->curBufUsed += result;
    if (io->curBufUsed > io->bufHighUsed)
        io->bufHighUsed = io->curBufUsed;

    if (BINKFILE(io)->simulate)
        dosimulate(io, result, BINKFILE(io)->readStart);

    BINKFILE(io)->readStart = RADTimerRead() - BINKFILE(io)->readStart;
    io->totalTime += BINKFILE(io)->readStart;
    if (BINKFILE(io)->wasWorking || io->working)
        io->threadTime += BINKFILE(io)->readStart;
    else
        io->idleTime += BINKFILE(io)->readStart;

    io->doingRead = 0;
    if (io->background_suspended == 0)
        ReadKickoff(io);
}

// ReadKickoff: flags a drive error, or (when the drive is idle and no cancel is in progress) starts the next
// async read of up to 0x8000 bytes into the ring's tail; the file's last block is padded to 32 bytes by
// starting the read earlier (`skip`). With no room or nothing left, the current size is what is buffered.
void ReadKickoff(BinkIO8011 *io) {
    s32 status = DVDGetDriveStatus();
    u32 left = BINKFILE(io)->fileSize - BINKFILE(io)->filePos;

    switch (status) {
    case -1:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 11:
        io->readError = 1;
        return;
    }

    if (BINKFILE(io)->cancelling || (status != 0 && status != 10))
        return;
    if (BINKFILE(io)->bufEmpty >= 0x8000 && left) {
        BINKFILE(io)->wasWorking = io->working;
        BINKFILE(io)->readStart = RADTimerRead();
        io->doingRead = 1;
        if (left > 0x8000)
            left = 0x8000;
        else if (left & 31) {
            BINKFILE(io)->skip = -left & 31;
            left += BINKFILE(io)->skip;
        }
        DVDReadAsyncPrio(&BINKFILE(io)->fi, BINKFILE(io)->bufTail, left,
                         BINKFILE(io)->filePos - BINKFILE(io)->skip + BINKFILE(io)->startOfs, DVDReadCallback, 0);
    } else {
        io->curBufSize = io->curBufUsed;
    }
}

// The file reader's idle call: returns 0 at once after a read error or while background reading is suspended.
// Otherwise reads the DVD drive status: status 0 calls ReadKickoff; -1, 3-9 and 11 set readError. Returns doingRead.
u32 BinkFileIdle(BinkIO8011 *io) {
    s32 status;
    if (io->readError != 0) return 0;
    if (io->background_suspended != 0) return 0;
    status = DVDGetDriveStatus();
    switch (status) {
    case 0:  /* END */
        ReadKickoff(io);
        break;
    case -1: /* FATAL_ERROR */
    case 3:  /* COVER_CLOSED */
    case 4:  /* NO_DISK */
    case 5:  /* COVER_OPEN */
    case 6:  /* WRONG_DISK */
    case 7:  /* MOTOR_STOPPED */
    case 8:  /* PAUSING */
    case 9:  /* IGNORED */
    case 11: /* RETRY */
        io->readError = 1;
        break;
    }
    return io->doingRead;
}

// With control & 1, sets background_suspended to 1 and, with control & 0x80000000, waits until doingRead is 0.
// Else with control & 2, sets it to 0 and, with control & 0x80000000, calls BinkFileIdle. Returns the flag.
s32 BinkFileBGControl(void *file, s32 control) {
    BinkIO8011 *io = (BinkIO8011 *)file;
    if (control & 1) {
        if (io->background_suspended == 0)
            io->background_suspended = 1;
        if (control & 0x80000000) {
            // busy-wait until the flag is cleared elsewhere (volatile: re-read every pass)
            while (io->doingRead != 0) {
            }
        }
    } else if (control & 2) {
        if (io->background_suspended == 1)
            io->background_suspended = 0;
        if (control & 0x80000000)
            BinkFileIdle(io);
    }
    return io->background_suspended;
}

// BinkFileReadFrame: reads `size` bytes of frame data at `offset` (-1 = the current position) into dest.
// A seek inside the buffered window just drops the skipped bytes; any other seek cancels the pending reads
// and restarts the ring there. Unbuffered files read directly (synchronously); buffered ones wait on the ring
// (ReadKickoff = ReadKickoff), copying out in at most two pieces around its end. Returns the bytes read,
// byte-swapped to little-endian words like the rest of the file.
u32 BinkFileReadFrame(BinkIO8011 *io, u32 frame, s32 offset, void *dest, u32 size) {
    u32 start, t, avail, chunk, x;
    BOOL enabled;
    u32 amt = 0;
    void *orig = dest;

    if (io->readError)
        return 0;

    start = RADTimerRead();

    if (offset != -1 && BINKFILE(io)->bufPos != offset) {
        if ((u32)offset > BINKFILE(io)->bufPos && (u32)offset <= BINKFILE(io)->filePos) {
            enabled = OSDisableInterrupts();
            x = offset - BINKFILE(io)->bufPos;
            BINKFILE(io)->bufEmpty += x;
            BINKFILE(io)->bufPos = offset;
            io->curBufUsed -= x;
            BINKFILE(io)->bufHead += x;
            if (BINKFILE(io)->bufHead > BINKFILE(io)->bufEnd)
                BINKFILE(io)->bufHead -= io->bufSize;
            OSRestoreInterrupts(enabled);
        } else {
            CancelReadRequests(io);
            enabled = OSDisableInterrupts();
            BINKFILE(io)->filePos = offset;
            BINKFILE(io)->bufPos = offset;
            BINKFILE(io)->bufEmpty = io->bufSize;
            io->curBufUsed = 0;
            BINKFILE(io)->bufHead = BINKFILE(io)->buf;
            BINKFILE(io)->bufTail = BINKFILE(io)->buf;
            OSRestoreInterrupts(enabled);
        }
    }

    if (BINKFILE(io)->buf == 0) {
        t = RADTimerRead();
        amt = radreadngc(&BINKFILE(io)->fi, BINKFILE(io)->filePos, dest, size);
        if (amt < size) {
            io->readError = 1;
            CancelReadRequests(io);
        }
        BINKFILE(io)->filePos += amt;
        BINKFILE(io)->bufPos += amt;
        io->bytesRead += amt;
        if (BINKFILE(io)->simulate)
            dosimulate(io, amt, t);
        x = RADTimerRead();
        io->totalTime += x - t;
        io->foregroundTime += x - start;
    } else {
        // Release ring space after each piece of a wrapped read, with interrupts off only for the counters
        while (size && !io->readError) {
            ReadKickoff(io);
            avail = io->curBufUsed;
            if (avail == 0)
                continue;
            if (avail > size)
                avail = size;
            BINKFILE(io)->bufPos += avail;
            size -= avail;
            amt += avail;
            chunk = BINKFILE(io)->bufEnd - BINKFILE(io)->bufHead;
            if (chunk <= avail) {
                memcpy(dest, BINKFILE(io)->bufHead, chunk);
                dest = (u8 *)dest + chunk;
                avail -= chunk;
                BINKFILE(io)->bufHead = BINKFILE(io)->buf;
                enabled = OSDisableInterrupts();
                io->curBufUsed -= chunk;
                BINKFILE(io)->bufEmpty += chunk;
                OSRestoreInterrupts(enabled);
            }
            if (avail) {
                memcpy(dest, BINKFILE(io)->bufHead, avail);
                dest = (u8 *)dest + avail;
                BINKFILE(io)->bufHead += avail;
                enabled = OSDisableInterrupts();
                io->curBufUsed -= avail;
                BINKFILE(io)->bufEmpty += avail;
                OSRestoreInterrupts(enabled);
            }
        }
        io->foregroundTime += RADTimerRead() - start;
    }

    // The buffer reports full when less than one 32 KiB read fits.
    x = BINKFILE(io)->fileSize - BINKFILE(io)->bufPos;
    io->curBufSize = (x < io->bufSize) ? x : io->bufSize;
    if (io->curBufUsed + 0x8000 > io->curBufSize)
        io->curBufSize = io->curBufUsed;

    intelendian((u32 *)orig, amt);
    return amt;
}

// Rounds a file read buffer up to a 32 KiB boundary. Memory playback skips this size callback.
u32 BinkFileGetBufferSize(BinkIO8011 *io, u32 size) {
    return (size + 0x7FFF) & 0xFFFF8000;
}

// With interrupts disabled, rounds size down to a multiple of 0x8000 and sets the ring (buf, bufHead, bufTail, bufEnd)
// from buf and size, with bufEmpty and bufSize equal to size and curBufUsed 0. Stores fileSize and simulate, and
// io as the file's owner.
void BinkFileSetInfo(BinkIO8011 *io, void *buf, u32 size, u32 fileSize, u32 simulate) {
    s32 level = OSDisableInterrupts();
    size &= 0xFFFF8000;
    BINKFILE(io)->bufEmpty = size;
    io->bufSize = size;
    BINKFILE(io)->buf = buf;
    BINKFILE(io)->bufHead = buf;
    BINKFILE(io)->bufTail = buf;
    // An unbuffered movie passes a null base and zero bytes.
    BINKFILE(io)->bufEnd = (u8 *)((UPtrInt)buf + size);
    io->curBufUsed = 0;
    BINKFILE(io)->fileSize = fileSize;
    BINKFILE(io)->simulate = simulate;
    BINKFILE(io)->io = io;
    OSRestoreInterrupts(level);
}

// Cancels pending read requests and calls DVDClose unless dontClose is nonzero.
void BinkFileClose(BinkIO8011 *io) {
    CancelReadRequests(io);
    if (BINKFILE(io)->dontClose == 0) {
        DVDClose(&BINKFILE(io)->fi);
    }
}

// BinkFileOpen: sets up `io` as a DVD file reader for `name`, or (flag 0x800000) for an already open
// DVDFileInfo passed in place of the name, whose userData is the movie's offset in that file.
s32 BinkFileOpen(BinkIO8011 *io, const char *name, u32 flags) {
    memset(io, 0, sizeof(BinkIO8011));

    if (flags & 0x800000) {
        BINKFILE(io)->fi = *(DVDFileInfo *)name;
        BINKFILE(io)->dontClose = 1;
        BINKFILE(io)->startOfs = (u32)BINKFILE(io)->fi.block.userData;
    } else {
        s32 entry = DVDConvertPathToEntrynum(name);
        if (entry == -1)
            return 0;
        if (!DVDFastOpen(entry, &BINKFILE(io)->fi))
            return 0;
    }

    io->readHeader = BinkFileReadHeader;
    io->readFrame = BinkFileReadFrame;
    io->getBufferSize = BinkFileGetBufferSize;
    io->setInfo = BinkFileSetInfo;
    io->idle = BinkFileIdle;
    io->close = BinkFileClose;
    io->bg_control = BinkFileBGControl;
    return 1;
}

/* .sbss owned by this unit (0x8055DEE0-0x8055DEF0), in REVERSE address order: this C unit emits globals last-defined first. */
s32 lbl_8055DEEC;  /* unreferenced (a gap in the target) */
s32 gBinkAXTrackCount;
PtrInt gBinkAXMemoryFuncs[2];
