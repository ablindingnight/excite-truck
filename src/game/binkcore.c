// Code 0x80116BD4-0x80119214 (the rest of Bink is game/binkax.c, game/binkaudio.c and game/binkdec.c).
// Bink video player core imported from github.com/orangedude27/excite-truck (CC0).
#include <types.h>
#include <revolution/AX/AXPB.h>
#include <math.h>
#include "game/bink_internal.h"

// Returns a * b / d with a 64-bit intermediate (the quotient must fit in 32 bits): shifts for a power-of-two d,
// divides directly when the product fits, else uses two-digit long division (Hacker's Delight divlu).
// The high product is one inline-assembly multiply, as in the Bink clamp and byte-swap code.
u32 mult64anddiv(register u32 a, register u32 b, u32 d) {
    u32 p;
    u32 rhat;
    u32 q1;
    u32 vn1;
    u32 vn0;
    u32 un1;
    u32 r;
    u32 q0;
    u32 un21;
    u32 p2;
    u32 r2;
    u32 rhat2;
    register u32 hi;
    u32 lo = a * b;
    u32 s;
    u32 v;
#ifdef __MWERKS__
    asm { mulhwu hi, a, b }
#else
    hi = __mulhwu(a, b);
#endif
    if ((d & (d - 1)) == 0) {
        s = __cntlzw(d);
#ifdef __MWERKS__
        return (hi << (s + 1)) | (lo >> (31 - s));
#else
        /* PPC slw/srw give 0 for shift counts 32-63; x86 masks the count to 5 bits. d == 1 (s = 31) shifts hi by
           32 and d == 0 (s = 32) shifts by 33 and by -1: keep the console's results. */
        return (s + 1 < 32 ? hi << (s + 1) : 0) | (31 - s < 32 ? lo >> (31 - s) : 0);
#endif
    }
    if (hi == 0) {
        return lo / d;
    }
    s = __cntlzw(d);
    v = d << s;
    hi = (hi << s) + (lo >> (32 - s));
    lo <<= s;
    vn1 = v >> 16;
    vn0 = v & 0xFFFF;
    un1 = lo >> 16;
    q1 = hi / vn1;
    rhat = hi;
    rhat -= q1 * vn1;
    r = rhat << 16;
    r |= un1;
    p = q1 * vn0;
    if (r < p) {
        r += v;
        q1--;
        if ((r >= v) && (r < p)) {
            r += v;
            q1--;
        }
    }
    un21 = r - p;
    q0 = un21 / vn1;
    rhat2 = un21 - (q0 * vn1);
    r2 = rhat2 << 16;
    r2 |= lo & 0xFFFF;
    p2 = q0 * vn0;
    if (r2 < p2) {
        r2 += v;
        q0--;
        if ((r2 >= v) && (r2 < p2)) {
            q0--;
        }
    }
    return (q1 << 16) | q0;
}

// Fills `size` 16-bit values at dst with v: size / 2 words of two copies, then one more value when size is odd.
void radmemset16(u32 *dst, u16 v, u32 size) {
    u32 n = size >> 1;
    u32 val = v | (v << 16);
    while (n--) {
        *dst++ = val;
    }
    if (size & 1) {
        *(u16 *)dst = v;
    }
}
// Milliseconds since the first call (60750 timer ticks per ms), divided without a 64-bit division.
s32 RADTimerRead(void) {
    s64 now = OSGetTime();
    u64 delta;
    u64 ms;
    if (!gBinkTimerStart) {
        gBinkTimerStart = now;
    }
    delta = now - gBinkTimerStart;
    ms = (u32)(delta >> 32) * 70699;
    delta -= ms * 60750;
    delta = (delta * 0x8A15866B) >> 47;
    return delta + ms;
}
// Allocates `size` bytes for player p, counting them (plus allocator overhead) in its memory total.
void *bpopmalloc(StreamPlayer *p, s32 size) {
    u32 overhead = GetBinkPushedTotal();
    p->memUsed += size + overhead;
    return popmalloc(size);
}

// Copies the zero-terminated string message, including its terminator, into gBinkError.
void BinkSetError(const u8 *message) {
    const u8 *src = message;
    u8 *dst = gBinkError;
    u8 c;
    do {
        c = *src;
        *dst = c;
        if ((s8)c == 0)
            return;
        dst++;
        src++;
    } while (1);
}
// Registers open as the sound system's open function (returns 0 if it is null), then calls it with param; a nonzero
// result becomes gBinkSoundTrackOpen. A different open than the one registered replaces it only while gBinkOpenCount
// is 0 (BinkOpen raises it per sound track it opens), else it returns 0. Returns whether gBinkSoundTrackOpen is set.
s32 BinkSetSoundSystem(PtrInt (*open)(PtrInt), PtrInt param) {
    PtrInt (*func)(PtrInt);
    PtrInt result;
    if (open == 0)
        return 0;
    func = gBinkSoundSystemOpen;
    if (func == 0) {
        func = open;
        gBinkSoundSystemOpen = open;
    }
    if (func != open) {
        if (gBinkOpenCount == 0) {
            gBinkSoundSystemOpen = open;
        } else {
            return 0;
        }
    }
    result = gBinkSoundSystemOpen(param);
    if (result != 0)
        gBinkSoundTrackOpen = result;
    return gBinkSoundTrackOpen != 0;
}

// Converts `bytes` of 16-bit samples to 8-bit ones (high byte), returning the end of the output.
s8 *conv16to8(s8 *dst, s16 *src, u32 bytes) {
    u32 n;
    for (n = bytes >> 1; n != 0; n--) {
        *dst++ = *src++ >> 8;
    }
    return dst;
}

// Tops a track's buffered data up to its fill target by inserting silence before the read position; returns the
// milliseconds of silence added.
u32 dosilence(StreamTrack *track) {
    u32 need;
    u32 ms;
    u32 wrap;
    u8 *start;
    u8 *ring;
    if (track->available < track->fillTarget) {
        need = track->fillTarget - track->available;
        ms = need * 1000 / ((track->channels * (track->rate * track->bits)) >> 3);
        start = track->readPtr -= need;
        ring = track->ringStart;
        if (start < ring) {
            wrap = ring - start;
            track->readPtr = start + track->ringSize;
            memset(ring, 0, need - wrap);
            memset(track->readPtr, 0, wrap);
        } else {
            memset(start, 0, need);
        }
        track->available += need;
        return ms;
    }
    return 0;
}
extern s32 RADTimerRead(void);
// Feeds every stream track: while a track is playing and has enough data buffered (or its deadline passed),
// copies the next block out of its ring buffer into the buffer it hands out.
// Feeds every stream track: while a track is playing and has enough data buffered (or its deadline passed),
// copies the next block out of its ring buffer into the buffer it hands out.
void checksound(StreamPlayer *player) {
    u32 i;
    u8 *dst;
    u32 len;
    u32 first;

    if (player->tracks[player->numTracks - 1].IsActive != 0 && RADCB_try_to_suspend_callback(gBinkCallbackHandler, player->queue) != 0) {
        for (i = 0; i < player->numTracks; i++) {
            while (player->tracks[i].IsActive(&player->tracks[i]) &&
                   (player->tracks[i].available > player->tracks[i].minimum ||
                    (player->curSet > player->tracks[i].deadline && player->tracks[i].available != 0))) {
                if (player->tracks[i].GetBuffer(&player->tracks[i], &dst, &len) == 0) {
                    break;
                }
                if (player->tracks[i].eightBit) {
                    len *= 2;
                }
                if (len > player->tracks[i].available) {
                    len = player->tracks[i].available;
                }
                if (player->curSet <= player->tracks[i].deadline) {
                    len &= player->tracks[i].blockMask << player->tracks[i].eightBit;
                }
                player->tracks[i].available -= len;
                first = player->tracks[i].ringEnd - player->tracks[i].readPtr;
                if (first < len) {
                    if (first != 0) {
                        if (player->tracks[i].eightBit) {
                            dst = (u8 *)conv16to8((s8 *)dst, (s16 *)player->tracks[i].readPtr, first);
                        } else {
                            memcpy(dst, player->tracks[i].readPtr, first);
                            dst += first;
                        }
                    }
                    if (player->tracks[i].eightBit) {
                        conv16to8((s8 *)dst, (s16 *)player->tracks[i].ringStart, len - first);
                    } else {
                        memcpy(dst, player->tracks[i].ringStart, len - first);
                    }
                    player->tracks[i].readPtr = player->tracks[i].ringStart + (len - first);
                } else {
                    if (player->tracks[i].eightBit) {
                        conv16to8((s8 *)dst, (s16 *)player->tracks[i].readPtr, len);
                    } else {
                        memcpy(dst, player->tracks[i].readPtr, len);
                    }
                    player->tracks[i].readPtr += len;
                }
                if (player->tracks[i].eightBit) {
                    len >>= 1;
                }
                player->tracks[i].Commit(&player->tracks[i], len);
            }
        }
        RADCB_resume_callback(gBinkCallbackHandler, player->queue);
    }
}

// Starts the playback clock only when the start time is zero.
// The starting frame is the decoded count minus one.
void inittimer(StreamPlayer *p) {
 if(p->startTime==0) {
  s32 value=RADTimerRead();
  s32 count=p->decoded_frame_count;
  p->startTime=value;
  p->timerStartFrame=count-1;
  p->pauseTime=0;
 }
}

// Moves a stream player to set `next` (1-based; 0 restarts the first): feeds the tracks, notes when the first set
// starts (flagging a stall after 300000 ticks), and points the data at the set, in memory or through the reader.
void GotoFrame(StreamPlayer *player, s32 next) {
    int set;
    s32 now;
    PtrInt base;
    set = next;
    if (next != 0) set = next - 1;
    player->unk2F8 = 0;
    if (player->numTracks != 0) checksound(player);
    player->prevSet = player->curSet;
    if (set == 0) {
        now = RADTimerRead();
        if (player->firstTime == 0) player->firstTime = now;
        if ((u32)(now - player->firstTime) > 300000) {
            player->firstTime = now;
            player->stalled = 1;
        }
    }
    base = (PtrInt)player->memoryData;
    if (base != 0) {
        player->setData = base + ((player->setIndex[set] & ~1) - (player->setIndex[0] & ~1));
    } else {
        s32 a = player->setIndex[set] & ~1;
        s32 b = player->setIndex[set + 1] & ~1;
        player->reader.readFrame(&player->reader, set, a, (void *)player->setData, b - a);
    }
    if (player->numTracks != 0) checksound(player);
    player->curSet = set + 1;
}

u32 mult64anddiv(u32 a, u32 b, u32 d);
// Over values[0..count], finds the largest values[i + offset] - values[i] (i < count - offset; the first largest wins),
// stores that i in *outIndex and returns the difference; if every difference is 0, returns (values[count] - values[0])
// * offset / count. Sets *outFlag to 1 when bit 0 is set in every values[0..count), else 0.
u32 high1secrate(s32 count, u32 *values, s32 offset, s32 *outIndex, s32 *outFlag) {
    s32 i;
    u32 maxDiff = 0;
    s32 maxIndex = 0;
    s32 allOdd = 1;
    for (i = 0; i < count - offset; i++) {
        u32 *ahead = values + offset;
        u32 diff = ahead[(u32)i] - values[i];
        if (diff > maxDiff) {
            maxDiff = diff;
            maxIndex = i;
        }
    }
    if (maxDiff == 0) {
        maxDiff = mult64anddiv(values[count] - values[0], offset, count);
    }
    for (i = 0; i < count; i++) {
        if ((values[i] & 1) == 0) {
            allOdd = 0;
            break;
        }
    }
    *outFlag = allOdd;
    *outIndex = maxIndex;
    return maxDiff;
}

// Returns zero if tick matches the last sound tick, otherwise -1 minus the stored tick.
s32 bink_get_priority_sound(PtrInt entry, s32 tick) {
    StreamPlayer *p = (StreamPlayer *)((u8 *)entry - ((u8 *)((StreamPlayer *)entry)->queue - (u8 *)entry));
    s32 v = p->tick;
    return v != tick ? -1 - v : 0;
}

// Queue callback: `entry` is the player's queue entry; feeds the player's tracks and stores the tick.
void bink_sound_callback(PtrInt entry, s32 tick) {
    // container-of: the player that owns this queue entry
    StreamPlayer *p = (StreamPlayer *)((u8 *)entry - ((u8 *)((StreamPlayer *)entry)->queue - (u8 *)entry));
    if (p->numTracks) checksound(p);
    p->tick = tick;
}

// Fills the frame buffer description for the player: width and height rounded up to a multiple of 8, the chroma size
// (half, rounded up, then to a multiple of 8), wanted flags for y, cr and cb (and a, from bit 20 of flags), null
// buffers and 0 pitches. count is 1 when all_keyframes is set, else 2 frames described alike.
void BinkGetFrameBuffersInfo(void *player, void *frame_buffers) {
    StreamPlayer *p = (StreamPlayer *)player;
    BinkFrameBuffers8011 *out = (BinkFrameBuffers8011 *)frame_buffers;
    s32 planeValue;
    u32 half;

    out->current_frame = 0;
    out->width = (p->width2 + 7) & ~7;
    out->height = (p->height2 + 7) & ~7;
    half = (u32)(p->width2 + 1);
    out->cWidth = ((half >> 1) + 7) & ~7;
    half = (u32)(p->height2 + 1);
    out->frames[0].y.wanted = 1;
    planeValue = ((half >> 1) + 7) & ~7;
    out->frames[0].cr.wanted = 1;
    out->cHeight = planeValue;
    out->frames[0].cb.wanted = 1;
    planeValue = (p->flags >> 20) & 1;
    out->frames[0].y.buffer = 0;
    out->frames[0].a.wanted = planeValue;
    out->frames[0].cr.buffer = 0;
    out->frames[0].cb.buffer = 0;
    out->frames[0].a.buffer = 0;
    out->frames[0].y.pitch = 0;
    out->frames[0].cr.pitch = 0;
    out->frames[0].cb.pitch = 0;
    out->frames[0].a.pitch = 0;
    if (p->all_keyframes != 0) { out->count = 1; return; }
    out->frames[1].y.wanted = 1; out->count = 2;
    out->frames[1].y.buffer = 0; out->frames[1].y.pitch = 0; out->frames[1].cr.wanted = 1; out->frames[1].cr.buffer = 0;
    out->frames[1].cr.pitch = 0; out->frames[1].cb.wanted = 1; out->frames[1].cb.buffer = 0; out->frames[1].cb.pitch = 0;
    out->frames[1].a.wanted = planeValue; out->frames[1].a.buffer = 0; out->frames[1].a.pitch = 0;
}

// Borrows the movie's frame buffers for decoding. A failed open leaves nothing to register.
void BinkRegisterFrameBuffers(void *player, void *frame_buffers) { if (player) ((StreamPlayer *)player)->video = frame_buffers; }
// BinkOpen: opens `name` (or a file image in memory with flag 0x04000000) and sets up the player, its frame
// buffers, frame index, read buffer and sound tracks. Returns 0 on failure (the reason is in gBinkError).
StreamPlayer *BinkOpen(void *name, u32 flags) {
    BinkHeader8011 hdr;
    BinkFrameBuffers8011 fb;
    StreamPlayer local;
    s32 fromMemory;
    StreamPlayer *p;
    s32 (*open)(BinkIO8011 *io, const char *name, u32 flags);
    s32 startArg;
    u32 i;
    u32 track;
    u32 n;
    s32 any;
    s32 f;
    void *buf;

    // Open the Bink stream (or memory buffer) and validate its header.
    open = BinkFileOpen;
    if (!(flags & 0x4000)) {
        gBinkSoundTrackCount = 1;
        gBinkSoundTrackIds[0] = 0;
    }
    memset(&local, 0, sizeof(local));
    local.openTime = RADTimerRead();
    gBinkError[0] = 0;
    fromMemory = flags & 0x04000000;
    if (fromMemory) {
        memcpy(&hdr, name, sizeof(hdr));
    } else {
        if ((flags & 0x02000000) && gBinkOpenReader != 0) {
            open = gBinkOpenReader;
        }
        gBinkOpenReader = 0;
        if (!open(&local.reader, name, flags)) {
            if ((s8)gBinkError[0] == 0) {
                BinkSetError((u8 *)"Error opening file.");
            }
            return 0;
        }
        local.reader.readHeader(&local.reader, 0, &hdr, sizeof(hdr));
    }
    if ((hdr.magic != 'fKIB' && hdr.magic != 'gKIB' && hdr.magic != 'hKIB' && hdr.magic != 'iKIB') ||
        local.reader.readError != 0) {
        BinkSetError((u8 *)"Not a Bink file.");
    close:  // the shared failure exit
        if (!(flags & 0x04000000)) {
            local.reader.close(&local.reader);
        }
        return 0;
    }
    if (hdr.frames == 0) {
        BinkSetError((u8 *)"The file doesn't contain any compressed frames yet.");
        goto close;
    }
    // Configure video dimensions, scaling/version flags, frame rate, and history size.
    local.width = hdr.width;
    local.height = hdr.height;
    local.width2 = hdr.width;
    local.height2 = hdr.height;
    local.videoFlags = hdr.flags;
    local.blocksWide = (hdr.width + 15) >> 4;
    local.flags = (flags & ~0x70000000) | (hdr.flags & 0x20000);
    if (!(hdr.flags & 0x100000)) {
        local.flags &= ~0x100000;
    }
    if ((flags & 0x70000000) != 0x70000000) {
        if (flags & 0x70000000) {
            local.flags |= flags & 0x70000000;
        } else {
            local.flags |= hdr.flags & 0x70000000;
        }
        switch (local.flags & 0x70000000) {
        case 0x10000000:
        case 0x20000000:
            local.height *= 2;
            break;
        case 0x30000000:
            local.width *= 2;
            break;
        case 0x40000000:
        case 0x50000000:
            local.width *= 2;
            local.height *= 2;
            break;
        }
    }
    if (hdr.magic == 'fKIB' || hdr.magic == 'gKIB') {
        local.flags |= 0x18000;
    } else if (hdr.magic == 'hKIB') {
        local.flags |= 0x8000;
    }
    local.numSets = hdr.frames;
    local.numIndex = hdr.numIndex;
    // Playback rate override and original file rate
    if ((flags & 0x1000) && gBinkFrameRateNum != -1) {
        local.fpsNum = gBinkFrameRateNum;
        local.fpsDen = gBinkFrameRateDen;
        gBinkFrameRateNum = -1;
    } else {
        local.fpsNum = hdr.fpsNum;
        local.fpsDen = hdr.fpsDen;
    }
    local.rateNum = hdr.fpsNum;
    local.rateDen = hdr.fpsDen;
    local.fileSize = hdr.fileSize;
    local.numAudio = hdr.numAudio;
    local.largestFrame = hdr.largestFrame;
    local.frameBufferSize = local.blocksWide * ((local.height + 15) >> 4);
    local.frameWords = local.frameBufferSize >> 2;
    local.histSize = (hdr.fpsNum + (hdr.fpsDen >> 1)) / hdr.fpsDen;
    if (local.histSize == 0) {
        local.histSize = 1;
    }
    // Allocate player, timing histories, bundle buffers, and frame/audio index tables.
    pushmalloc((void **)&local.frameBuffer, local.frameBufferSize + 16);
    pushmalloc((void **)&local.histFrameStart, local.histSize * 4);
    pushmalloc((void **)&local.histIdle, local.histSize * 4);
    pushmalloc((void **)&local.histDecode, local.histSize * 4);
    pushmalloc((void **)&local.between_frame_time_history, local.histSize * 4);
    pushmalloc((void **)&local.histRead, local.histSize * 4);
    pushmalloc((void **)&local.reader_idle_time_history, local.histSize * 4);
    pushmalloc((void **)&local.reader_thread_time_history, local.histSize * 4);
    pushmalloc((void **)&local.tracks, (gBinkSoundTrackCount != 0 ? gBinkSoundTrackCount : 1) * sizeof(StreamTrack));
    pushmalloc((void **)&local.trackIds, gBinkSoundTrackCount * 4);
    ExpandBundleSizes(local.planeSizes, (local.width + 15) & ~15);
    pushmalloc((void **)&local.planeSizes[0], local.planeSizes[0]);
    pushmalloc((void **)&local.planeSizes[1], local.planeSizes[1]);
    pushmalloc((void **)&local.planeSizes[2], local.planeSizes[2]);
    pushmalloc((void **)&local.planeSizes[3], local.planeSizes[3]);
    pushmalloc((void **)&local.planeSizes[4], local.planeSizes[4]);
    pushmalloc((void **)&local.planeSizes[5], local.planeSizes[5]);
    pushmalloc((void **)&local.planeSizes[6], local.planeSizes[6]);
    pushmalloc((void **)&local.planeSizes[7], local.planeSizes[7]);
    pushmalloc((void **)&local.planeSizes[8], local.planeSizes[8]);
    if (!fromMemory) {
        pushmalloc((void **)&local.setIndex, (local.numIndex + 1) * 4);
        pushmalloc((void **)&local.audioMaxSize, local.numAudio * 4);
        pushmalloc((void **)&local.audioFlags, local.numAudio * 4);
        pushmalloc((void **)&local.audioIds, local.numAudio * 4);
    }
    p = bpopmalloc(&local, sizeof(StreamPlayer));
    if (p == 0) {
    nomem:  // also reached from freeplayer below
        BinkSetError((u8 *)"Out of memory.");
        goto close;
    }
    memcpy(p, &local, sizeof(StreamPlayer));
    p->reader.bink = p;
    *p->histIdle = 0;
    *p->histDecode = 0;
    *p->between_frame_time_history = 0;
    *p->histRead = 0;
    *p->reader_idle_time_history = 0;
    *p->reader_thread_time_history = 0;
    // Audio tables and frame index from memory or the reader
    if (fromMemory) {
        p->audioMaxSize = (u32 *)((u8 *)name + sizeof(hdr));
        p->audioFlags = (u32 *)((u8 *)name + p->numAudio * 4 + sizeof(hdr));
        p->audioIds = (s32 *)((u8 *)name + p->numAudio * 8 + sizeof(hdr));
        p->setIndex = (s32 *)((u8 *)name + p->numAudio * 12 + sizeof(hdr));
    } else {
        p->reader.readHeader(&p->reader, -1, p->audioMaxSize, p->numAudio * 4);
        p->reader.readHeader(&p->reader, -1, p->audioFlags, p->numAudio * 4);
        p->reader.readHeader(&p->reader, -1, p->audioIds, p->numAudio * 4);
        p->reader.readHeader(&p->reader, -1, p->setIndex, (p->numIndex + 1) * 4);
        if (p->reader.readError) {
            BinkSetError((u8 *)"Error reading Bink header.");
            goto close;
        }
    }
    p->maxFrameSize = high1secrate(p->numSets, (u32 *)p->setIndex, p->histSize, (s32 *)&p->peak_rate_frame, &p->all_keyframes);
    // Allocate Y, Cr, Cb, and optional alpha frame buffers unless caller supplies them.
    if (!(flags & 0x400)) {
        BinkGetFrameBuffersInfo(p, &fb);
        any = 0;
        for (f = 0; f < fb.count; f++) {
            u32 cPitch = (fb.cWidth + 15) & ~15;
            if (fb.frames[f].y.wanted) {
                pushmalloc(&fb.frames[f].y.buffer, fb.width * fb.height);
                any = 1;
                fb.frames[f].y.pitch = fb.width;
            }
            if (fb.frames[f].cr.wanted) {
                pushmalloc(&fb.frames[f].cr.buffer, cPitch * fb.cHeight);
                fb.frames[f].cr.pitch = cPitch;
                any = 1;
            }
            if (fb.frames[f].cb.wanted) {
                pushmalloc(&fb.frames[f].cb.buffer, cPitch * fb.cHeight);
                fb.frames[f].cb.pitch = cPitch;
                any = 1;
            }
            if (fb.frames[f].a.wanted) {
                pushmalloc(&fb.frames[f].a.buffer, fb.width * fb.height);
                any = 1;
                fb.frames[f].a.pitch = fb.width;
            }
        }
        for (; f < 2; f++) {
            fb.frames[f].cr.buffer = 0;
            fb.frames[f].cb.buffer = 0;
            fb.frames[f].y.buffer = 0;
        }
        if (any) {
            p->extra = buf = bpopmalloc(p, sizeof(fb));
            if (buf == 0) {
            freeplayer:  // frees the player, then reports no memory
                radfree(p);
                goto nomem;
            }
            p->video = buf;
            memcpy(buf, &fb, sizeof(fb));
        }
    }
    // Set up streaming read buffer or full memory preload, then seek to frame 1.
    if ((flags & 0x01000000) && gBinkReadBufferSize != -1) {
        p->readBufSize = gBinkReadBufferSize;
        gBinkReadBufferSize = -1;
    } else {
        p->readBufSize = p->maxFrameSize;
    }
    if ((flags & 0x00400000) && (startArg = gBinkReaderStartArgOverride) != -1) {
        gBinkReaderStartArgOverride = -1;
    } else {
        startArg = 0;
    }
    if (fromMemory) {
        p->memoryData = (u8 *)name + (p->setIndex[0] & ~1);
    } else {
        p->readBufSize = p->reader.getBufferSize(&p->reader, p->readBufSize);
        if (p->readBufSize >= p->fileSize * 9 / 10) {
            flags |= 0x2000;
            p->flags |= 0x2000;
        }
        if (flags & 0x2000) {
            n = p->fileSize + 8 - (p->setIndex[0] & ~1);
            p->memoryData = bpopmalloc(p, n);
            if (p->memoryData == 0) {
                if (p->video != 0) {
                    radfree(p->video);
                }
                goto freeplayer;
            }
            p->reader.setInfo(&p->reader, 0, 0, p->fileSize + 8, startArg);
            p->reader.readFrame(&p->reader, 0, p->setIndex[0] & ~1, p->memoryData, n);
            p->reader.close(&p->reader);
            p->reader.foregroundTime = 0;
        } else {
            pushmalloc((void **)&p->setData, p->largestFrame);
            p->readBuffer = bpopmalloc(p, p->readBufSize);
            if (p->readBuffer == 0) {
                p->readBufSize = 0;
            }
            p->reader.setInfo(&p->reader, p->readBuffer, p->readBufSize, p->fileSize + 8, startArg);
        }
    }
    p->frameBuffer[p->frameBufferSize] = 0;
    p->curSet = -1;
    if (p->fpsNum != 0) {
        p->two_frame_duration_ms = mult64anddiv(2000, p->fpsDen, p->fpsNum);
    } else {
        p->two_frame_duration_ms = 2000;
    }
    p->decode_video = 1;
    GotoFrame(p, 1);
    p->openTime = RADTimerRead() - p->openTime;
    // Match requested sound tracks and open their output rings and audio decoders.
    p->tracks->gain = 0x10000;
    p->numTracks = 0;
    if (p->numAudio != 0 && gBinkSoundTrackCount != 0) {
        for (i = 0; i < gBinkSoundTrackCount; i++) {
            s32 j;
            for (j = 0; j < p->numAudio; j++) {
                if (p->audioIds[j] == gBinkSoundTrackIds[i]) {
                    p->trackIds[p->numTracks++] = j;
                    break;
                }
            }
        }
    }
    gBinkSoundTrackCount = 1;
    gBinkSoundTrackIds[0] = 0;
    for (track = 0; track < p->numTracks;) {
        StreamTrack *t;
        p->tracks[track].ringStart = 0;
        if ((AUDIO_VALID(p->audioFlags[p->trackIds[track]]) || AUDIO_DCT(p->audioFlags[p->trackIds[track]])) &&
            gBinkSoundTrackOpen != 0) {
            // Audio rate adjustment for playback speed
            u32 rate = AUDIO_RATE(p->audioFlags[p->trackIds[track]]);
            if (local.fpsNum != 0 && local.fpsDen != 0) {
                rate = (s32)((f64)(s32)local.rateDen * ((f64)(s32)rate * (f64)(s32)local.fpsNum) /
                             ((f64)(s32)local.fpsDen * (f64)(s32)local.rateNum));
            }
            if (((BinkSoundOpen8011)gBinkSoundTrackOpen)(&p->tracks[track], rate, AUDIO_16BIT(p->audioFlags[p->trackIds[track]]) * 8 + 8,
                                                         AUDIO_STEREO(p->audioFlags[p->trackIds[track]]) + 1, p->flags, p)) {
                s32 latency;
                if (p->tracks[track].blockMask == 0) {
                    p->tracks[track].blockMask = -1;
                }
                p->tracks[track].ringSize = (p->audioMaxSize[p->trackIds[track]] + 0xFF) & ~0xFF;
                p->tracks[track].ringStart = bpopmalloc(p, p->tracks[track].ringSize);
                t = &p->tracks[track];
                if (t->ringStart == 0) {
                    t->Close(t);
                } else {
                    latency = 750 - t->latency_ms;
                    if (latency < 0) {
                        latency = 0;
                    }
                    t->eightBit = AUDIO_16BIT(p->audioFlags[p->trackIds[track]]) * 8 + 8 == 8;
                    p->tracks[track].ringEnd = p->tracks[track].ringStart + p->tracks[track].ringSize;
                    p->tracks[track].writePtr = p->tracks[track].ringStart;
                    p->tracks[track].readPtr = p->tracks[track].ringStart;
                    p->tracks[track].fillTarget = mult64anddiv(rate * (AUDIO_STEREO(p->audioFlags[p->trackIds[track]]) + 1) * 2, latency, 1000) & ~3;
                    if (p->tracks[track].fillTarget > p->tracks[track].ringSize) {
                        p->tracks[track].fillTarget = p->tracks[track].ringSize;
                    }
                    p->tracks[track].handle = (PtrInt)BinkAudioDecompressOpen(
                        AUDIO_RATE(p->audioFlags[p->trackIds[track]]), AUDIO_STEREO(p->audioFlags[p->trackIds[track]]) + 1,
                        !AUDIO_VALID(p->audioFlags[p->trackIds[track]]) && AUDIO_DCT(p->audioFlags[p->trackIds[track]]));
                    if (p->tracks[track].handle == 0) {
                        p->tracks[track].Close(&p->tracks[track]);
                        p->tracks[track].ringStart = 0;
                    }
                    gBinkOpenCount++;
                    p->tracks[track].deadline = p->numSets - (p->rateNum * 3) / (p->rateDen * 4);
                    p->tracks[track].available = 0;
                }
            }
        }
        if (p->tracks[track].gain == 0) {
            p->tracks[track].gain = 0x10000;
        }
        if (p->tracks[track].ringStart == 0) {
            p->numTracks--;
            memcpy(&p->trackIds[track], &p->trackIds[track + 1], (p->numTracks - track) * 4);
        } else {
            track++;
        }
    }
    // Register the audio callback handler and prime the file reader before returning.
    if (p->numTracks != 0) {
        p->running = 1;
        if (p->tracks[0].unk60 == 0) {
            if (gBinkCallbackHandler == 0) {
                gBinkCallbackHandler = RADCB_allocate_handler(-13);
                if (gBinkCallbackHandler != 0) {
                    RADCB_resume_handler(gBinkCallbackHandler);
                }
            }
            if (gBinkCallbackHandler != 0) {
                RADCB_register_callback(gBinkCallbackHandler, p->queue, (PtrInt)bink_get_priority_sound, (PtrInt)bink_sound_callback);
            }
        }
    }
    if (p->memoryData == 0 && !(flags & 0x200000)) {
        while (p->reader.idle(&p->reader)) {
        }
    }
    return p;
}

// Decodes the current frame of a stream player: updates the timing history, copies each audio track's decoded
// packets into its ring (dropping the oldest data on overflow), then decodes the video. Returns 1 when playback is
// done, otherwise 0.
s32 BinkDoFrame(StreamPlayer *player) {
    s32 i;
    s32 old;
    u8 *data;
    s32 locked = 0;
    u32 size;
    u32 remaining;
    s32 j;
    u32 room;
    u32 over;
    u8 *src;
    s16 *out;
    u32 len;
    s32 now;
    s32 level;
    StreamTrack *t;

    if (player == 0) {
        return 0;
    }
    if (player->last_decoded_frame == player->curSet) {
        return 0;
    }
    if (player->stalled) {
        player->stalled = 0;
        if (player->running) {
            BinkSetSoundOnOff(player, 0);
            BinkSetSoundOnOff(player, 1);
        }
        player->startTime = 0;
        player->pauseTime = 0;
        player->unk328 = 0;
    }
    if (player->paused) {
        player->startTime = 0;
        player->pauseTime = 0;
        player->unk328 = 0;
    }
    player->unk2F8 = 0;
    player->reader.working = 1;
    // Walk the timing history backward and seed the previous slot one frame earlier on the first decode
    player->frameStart = RADTimerRead();
    old = player->histPos;
    if (--player->histPos < 0) {
        player->histPos = player->histSize - 1;
    }
    player->histFrameStart[player->histPos] = player->frameStart;
    player->histDecode[player->histPos] = player->decodeTime;
    player->histIdle[player->histPos] = player->idleTime;
    player->between_frame_time_history[player->histPos] = player->between_frame_time;
    player->histRead[player->histPos] = player->reader.foregroundTime;
    player->reader_idle_time_history[player->histPos] = player->reader.idleTime;
    player->reader_thread_time_history[player->histPos] = player->reader.threadTime;
    if (player->first_decode_time == 0) {
        player->histFrameStart[old] = player->frameStart - mult64anddiv(1000, player->rateDen, player->rateNum);
        player->first_decode_time = player->frameStart;
        player->reader.threadTime = 0;
        player->reader.idleTime = 0;
    } else if (player->numTracks != 0) {
        checksound(player);
    }
    data = (u8 *)player->setData;
    player->frame_profile_start = player->frameStart;
    if (player->reader.readError) {
        player->done = 1;
    }
    if (player->done) {
        return 1;
    }
    // Skip unselected audio packets by size and suspend the callback once for the selected data
    for (i = 0; i < player->numAudio; i++) {
        size = *(u32 *)data;
        data += 4;
        for (j = 0; j < player->numTracks; j++) {
            if (i == player->trackIds[j]) {
                goto found;
            }
        }
        j = -1;
    found:  // j is the output track that plays sound i, or -1
        if (j != -1 && size != 0) {
            src = data;
            remaining = *(u32 *)src;
            src += 4;
            if (!locked) {
                locked = 1;
                RADCB_suspend_callback(gBinkCallbackHandler, player->queue);
            }
            while (remaining != 0) {
                room = player->tracks[j].ringSize - player->tracks[j].available;
                BinkAudioDecompress((BinkAudio8011 *)player->tracks[j].handle, &out, &len, src, &src);
                if (len > remaining) {
                    len = remaining;
                }
                remaining -= len;
                if (len > room) {
                    over = len - room;
                    player->tracks[j].readPtr += over;
                    level = OSDisableInterrupts();
                    t = &player->tracks[j];
                    t->available -= over;
                    OSRestoreInterrupts(level);
                    if (player->tracks[j].readPtr >= player->tracks[j].ringEnd) {
                        player->tracks[j].readPtr -= player->tracks[j].ringSize;
                    }
                }
                // Count the new bytes once, then split the copy only if it crosses the ring end
                level = OSDisableInterrupts();
                t = &player->tracks[j];
                t->available += len;
                OSRestoreInterrupts(level);
                room = player->tracks[j].ringEnd - player->tracks[j].writePtr;
                if (room < len) {
                    if (room != 0) {
                        memcpy(player->tracks[j].writePtr, out, room);
                        len -= room;
                        out = (s16 *)((u8 *)out + room);
                    }
                    memcpy(player->tracks[j].ringStart, out, len);
                    player->tracks[j].writePtr = player->tracks[j].ringStart + len;
                } else {
                    memcpy(player->tracks[j].writePtr, out, len);
                    player->tracks[j].writePtr += len;
                }
            }
        }
        data += size;
    }
    if (locked) {
        RADCB_resume_callback(gBinkCallbackHandler, player->queue);
    }
    // Charge the audio work to idle time and start the decode timer at the video pass
    now = RADTimerRead();
    if (player->decode_video && player->video) {
        u32 set;
        if (player->preserve_frame_buffer == 0) {
            memset(player->frameBuffer, 0, player->frameBufferSize);
        }
        if (player->memoryData == 0 && player->reader.doingRead == 0) {
            u32 n = player->maxFrameSize < player->reader.curBufSize ? player->maxFrameSize : player->reader.curBufSize;
            if (player->reader.curBufUsed < n * 3 / 4) {
                player->reader.idle(&player->reader);
            }
        }
        set = player->curSet - 1;
        player->videoResult =
            ExpandBink(player->video, (PtrInt)player->frameBuffer, (s32)player->blocksWide, (s32 *)data,
                       player->setIndex[set] & 1, (PtrInt)player->planeSizes, player->flags, player->videoFlags);
    }
    if (player->numTracks != 0) {
        checksound(player);
    }
    player->unkB4 = -1;
    player->decoded_frame_count++;
    inittimer(player);
    player->frameEnd = RADTimerRead();
    player->idleTime += now - player->frameStart;
    player->decodeTime += player->frameEnd - now;
    player->last_decoded_frame = player->curSet;
    player->prevSet = player->curSet;
    player->reader.working = 0;
    return 0;
}

// Accounts for time since the last frame end for BinkNextFrame and BinkPause,
// clearing the timestamp so the interval is counted once.
void timeframe(StreamPlayer *p, s32 now) {
    s32 lastEnd = p->frameEnd;
    if (lastEnd != 0) {
        s32 total = p->between_frame_time;
        p->between_frame_time = total + (now - lastEnd);
        p->frameEnd = 0;
    }
}

// Per-frame update of a stream player: catches up tracks whose dirty flag is set, refills buffers and steps the
// playback state.
void BinkNextFrame(StreamPlayer *player) {
    s32 resync = 0;
    u32 i;
    if (player != 0) {
        player->reader.working = 1;
        player->unk2F8 = 0;
        player->reader.working = 0;
        for (i = 0; i < player->numTracks; i++) {
            if (player->tracks[i].dirty != 0) {
                player->tracks[i].dirty = 0;
                if (player->curSet > 1U && player->curSet <= player->tracks[i].deadline) {
                    resync = 1;
                }
            }
        }
        if (resync) {
            player->resyncs++;
            RADCB_suspend_callback(gBinkCallbackHandler, player->queue);
            BinkSetSoundOnOff(player, 0);
            for (;;) {
                u32 lim = (player->reader.curBufSize * 29) >> 5;
                if (player->reader.curBufUsed >= lim || player->reader.idle(&player->reader) == 0) {
                    break;
                }
            }
            player->startTime = 0;
            player->unk328 = 0;
            player->pauseTime = 0;
            BinkSetSoundOnOff(player, 1);
            RADCB_resume_callback(gBinkCallbackHandler, player->queue);
        }
        player->reader.working = 1;
        if (player->numTracks != 0) {
            checksound(player);
        }
        timeframe(player, RADTimerRead());
        GotoFrame(player, player->curSet < player->numSets ? player->curSet + 1 : 1);
        player->reader.working = 0;
    }
}

// Destroys a stream player: closes its tracks, releases its file and buffers, and frees it.
// Destroys a stream player: closes its tracks, releases its file and buffers, and frees it.
void BinkClose(StreamPlayer *player) {
    u32 i;
    if (player != 0) {
        BinkPause(player, 1);
        switch (RADCB_unregister_2_callbacks(0, player->reader.callbacks, player->numTracks != 0 ? gBinkCallbackHandler : 0, player->queue, 1)) {
        case 2:
            gBinkCallbackHandler = 0;
            break;
        case 3:
            gBinkCallbackHandler = 0;
            break;
        }
        for (i = 0; i < player->numTracks; i++) {
            player->tracks[i].Close(&player->tracks[i]);
            close_audio_decoder(player->tracks[i].handle);
            if (player->tracks[i].ringStart != 0) {
                radfree(player->tracks[i].ringStart);
            }
        }
        if (player->memoryData != 0) {
            if (!(player->flags & 0x04000000)) {
                radfree(player->memoryData);
            }
        } else {
            player->reader.close(&player->reader);
            radfree(player->readBuffer);
        }
        if (player->extra != 0) {
            radfree(player->extra);
        }
        memset(player, 0, sizeof(StreamPlayer));
        radfree(player);
    }
}

// When frame_profile_start is set, clears it and takes now minus it as the duration: above slowest_frame_time, that
// becomes the slowest (the old slowest moves to slowest2); else above slowest2_frame_time, it replaces slowest2.
// Each records curSet as its frame.
void endframe(StreamPlayer *p, s32 now) {
    s32 start = p->frame_profile_start;
    if (start != 0) {
        u32 longest = p->slowest_frame_time;
        u32 duration = now - start;
        p->frame_profile_start = 0;
        if (duration > longest) {
            p->slowest2_frame_time = longest;
            p->slowest2_frame = p->slowest_frame;
            p->slowest_frame_time = duration;
            p->slowest_frame = p->curSet;
        } else if (duration > p->slowest2_frame_time) {
            p->slowest2_frame_time = duration;
            p->slowest2_frame = p->curSet;
        }
    }
}

// Pauses (paused != 0) or resumes a stream player and all its tracks; returns the new paused state.
s32 BinkPause(StreamPlayer *player, s32 paused) {
    s32 now;
    u32 i;
    s32 resumed = 0;
    if (player == 0) {
        return 0;
    }
    now = RADTimerRead();
    timeframe(player, now);
    endframe(player, now);
    if (paused == 0) {
        if (player->paused != 0) {
            resumed = 1;
        }
    } else if (player->paused == 0) {
        if (player->startTime != 0) {
            player->pauseTime = now - player->startTime;
        } else {
            player->pauseTime = 0;
        }
    }
    player->paused = paused;
    RADCB_suspend_callback(gBinkCallbackHandler, player->queue);
    for (i = 0; i < player->numTracks; i++) {
        player->tracks[i].SetPaused(&player->tracks[i], paused);
    }
    RADCB_resume_callback(gBinkCallbackHandler, player->queue);
    if (player->decoded_frame_count != 0 && player->numTracks != 0) {
        checksound(player);
    }
    if (resumed) {
        player->startTime = RADTimerRead() - player->pauseTime;
    }
    return player->paused;
}

// Stops (enabled == 0) or restarts every track; when a stop empties the tracks their rings are reset.
s32 BinkSetSoundOnOff(StreamPlayer *player, s32 enabled) {
    s32 any = 0;
    s32 locked;
    u32 i;
    u32 r;
    if (player != 0) {
        locked = 0;
        for (i = 0; i < player->numTracks; i++) {
            if (player->tracks[i].Run != 0) {
                if (!locked) {
                    locked = 1;
                    RADCB_suspend_callback(gBinkCallbackHandler, player->queue);
                }
                r = player->tracks[i].Run(&player->tracks[i], enabled ? 1 : 0);
                if (r != 0) {
                    any = 1;
                }
                if (r == 0 && player->running != 0) {
                    player->tracks[i].writePtr = player->tracks[i].ringStart;
                    player->tracks[i].readPtr = player->tracks[i].ringStart;
                    player->tracks[i].available = 0;
                    if (player->curSet != 1U || player->last_decoded_frame == player->curSet) {
                        dosilence(&player->tracks[i]);
                    }
                    player->running = 0;
                } else if (r != 0 && player->running == 0) {
                    player->running = 1;
                    player->startTime = 0;
                    player->unk328 = 0;
                    player->pauseTime = 0;
                }
            }
        }
        if (locked) {
            RADCB_resume_callback(gBinkCallbackHandler, player->queue);
        }
    }
    return any;
}

/* .sdata owned by this unit (0x80559938-0x80559948), in address order. */
s32 gBinkFrameRateNum = -1;
s32 gBinkReadBufferSize = -1;
s32 gBinkReaderStartArgOverride = -1;
s32 gBinkSoundTrackCount = 1;

/* .bss owned by this unit (0x8041D508-0x8041D628), in REVERSE address order: this C unit emits globals last-defined first. */
s32 gBinkSoundTrackIds[8];
u8 gBinkError[0x100];

/* .sbss owned by this unit (0x8055DEC0-0x8055DEE0), in REVERSE address order: this C unit emits globals last-defined first. */
s32 gBinkFrameRateDen;
s32 (*gBinkOpenReader)(BinkIO8011 *io, const char *name, u32 flags);
void *gBinkCallbackHandler;
s32 gBinkOpenCount;
PtrInt gBinkSoundTrackOpen;
PtrInt (*gBinkSoundSystemOpen)(PtrInt);
s64 gBinkTimerStart;
