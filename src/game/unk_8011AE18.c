// Bink audio decoder and RAD audio/video callback handlers. File name unproven.
#include "game/bink_internal.h"
#include "game/ptrint.h"

/* .data tables owned by this unit (0x80329B50-0x80329DA8), in address order. */
// DUMP_DATA gBinkAudioRunLengths u8
u8 gBinkAudioRunLengths[16] = {
#include "dumpdata/gBinkAudioRunLengths.inc"
};
// DUMP_DATA gBinkCriticalBands u32
u32 gBinkCriticalBands[26] = {
#include "dumpdata/gBinkCriticalBands.inc"
};
// DUMP_DATA gBinkAudioBandScales f32
f32 gBinkAudioBandScales[96] = {
#include "dumpdata/gBinkAudioBandScales.inc"
};
// DUMP_DATA gBinkFxpScales f32
f32 gBinkFxpScales[24] = {
#include "dumpdata/gBinkFxpScales.inc"
};

f32 fxptof(s32 arg0) {
    u32 bits = (u32)arg0;
    s32 magnitude = (bits & ~0x10000000U) >> 5;
    f32 temp = (f32)magnitude * gBinkFxpScales[bits & 31U];
    if (bits & 0x10000000U) {
        temp = -temp;
    }
    return temp;
}

// Scales float samples by `gain` into clamped 16-bit PCM.
void quanttos16s(s16 *samples, f32 *input_samples, u32 sample_count, f32 scale) {
    register u32 lo = 0x7FFF8000;
    register s16 *out = samples - 1;
    register u32 hi = 0x80007FFF;
    u32 i;
    register u32 v;
    register u32 d;
    for (i = 0; i < sample_count; i++) {
        v = (s32)(*input_samples * scale);
        BINK_CLAMP16(v, d, lo, hi);
        input_samples++;
        *++out = v;
    }
}

// Interleaves two float channels (left at arg1, right after it) into clamped 16-bit stereo PCM.
void quanttos16chans2(s16 *samples, f32 *input_samples, u32 sample_count, f32 scale) {
    register u32 l;
    register f32 *right;
    register u32 d;
    register s16 *out = samples - 1;
    register u32 lo = 0x7FFF8000;
    register u32 hi = 0x80007FFF;
    register u32 r;
    u32 i;
    right = (f32 *)((sample_count << 2) + (UPtrInt)input_samples);
    for (i = 0; i < sample_count; i++) {
        l = (s32)(*input_samples * scale);
        r = (s32)(scale * *right);
        BINK_CLAMP16(l, d, lo, hi);
        BINK_CLAMP16(r, d, lo, hi);
        out[1] = l;
        right++;
        input_samples++;
        out += 2;
        *out = r;
    }
}

void read_rle_samples(f32 *arg0, s32 arg1, void *reader, f32 *arg3, PtrInt arg4) {
    u32 runEnd;
    s32 bandIndex;
    f32 *out;
    u32 *nextWord;
    u32 bits;
    u32 bitsLeft;
    u32 *bandEdge;
    f32 signedScale;
    f32 scale;
    f32 negativeScale;
    u32 *firstEdge;
    u32 *skippedEdge;
    f32 *nextScale;
    s32 bitsNeeded;
    int runSize;
    s32 highBits;
    s32 joinedBits;
    s32 temp_r5_3;
    s32 bandOffset;
    struct { f32 *b; f32 *a; } rd;  /* Struct unproven: the two float read cursors as fields of a small local */
    s32 sampleBits;
    s32 var_ctr;
    s32 runCode;
    s32 magnitude;
    s32 sampleWidth;
    u32 magnitudeMask;
    u32 sampleWord;
    u32 runWord;
    u32 widthWord;
    u32 flagBits;
    u32 var_r24_2;
    u32 sampleIndex;
    u32 signBits;

    negativeScale = scale = 0.0f;
    nextWord = ((BitReader8011 *)reader)->next;
    bits = ((BitReader8011 *)reader)->value;
    bitsLeft = ((BitReader8011 *)reader)->count;
    rd.a = arg3;
    firstEdge = (u32 *)arg4;
    bandIndex = 0;
    while (*firstEdge * 2 < 2) {
        scale = *rd.a;
        rd.a++;
        firstEdge++;
        bandIndex++;
        negativeScale = -scale;
    }

    out = (f32 *)((u8 *)arg0 + 8);
    sampleIndex = 2U;
    while (sampleIndex < (u32)arg1) {
        if (bitsLeft == 0) {
            flagBits = *nextWord;
            bitsLeft = 0x1F;
            nextWord++;
            bits = flagBits >> 1U;
        } else {
            flagBits = bits;
            bits = bits >> 1U;
            bitsLeft--;
        }
        if (flagBits & 1) {
            if (bitsLeft < 4U) {
                runWord = *nextWord;
                bitsNeeded = 4 - bitsLeft;
                nextWord++;
                highBits = runWord << bitsLeft;
                bitsLeft += 0x1C;
                joinedBits = bits | highBits;
                bits = runWord >> bitsNeeded;
                runCode = joinedBits & 0xF;
            } else {
                runCode = bits & 0xF;
                bits = bits >> 4U;
                bitsLeft -= 4;
            }
            runEnd = sampleIndex + (gBinkAudioRunLengths[runCode] * 8U);
        } else {
            runEnd = sampleIndex + 8U;
        }
        if (runEnd > (u32)arg1) runEnd = arg1;

        if (bitsLeft < 4U) {
            widthWord = *nextWord;
            bitsNeeded = 4 - bitsLeft;
            nextWord++;
            highBits = widthWord << bitsLeft;
            bitsLeft += 0x1C;
            joinedBits = bits | highBits;
            bits = widthWord >> bitsNeeded;
            sampleWidth = joinedBits & 0xF;
        } else {
            sampleWidth = bits & 0xF;
            bits = bits >> 4U;
            bitsLeft -= 4;
        }

        if (sampleWidth == 0) {
            runSize = runEnd - sampleIndex;
            memset(out, 0, runSize * 4);
            rd.b = arg3 + bandIndex;
            sampleIndex = runEnd;
            out += runSize;
            skippedEdge = (u32 *)arg4 + bandIndex;
            while (runEnd > (u32)(*skippedEdge * 2)) {
                scale = *rd.b;
                rd.b++;
                skippedEdge++;
                bandIndex++;
                negativeScale = -scale;
            }
        } else {
            bandOffset = bandIndex * 4;
            bandEdge = (u32 *)arg4 + bandIndex;
            nextScale = arg3 + bandIndex;
            magnitudeMask = -1U >> (0x20 - sampleWidth);
            runSize = runEnd - sampleIndex;
            while (sampleIndex < runEnd) {
                if (sampleIndex == (u32)(*bandEdge * 2)) {
                    scale = *nextScale;
                    bandEdge++;
                    nextScale++;
                    bandIndex++;
                    negativeScale = -scale;
                }
                if ((u32)bitsLeft < sampleWidth) {
                    sampleWord = *nextWord;
                    nextWord++;
                    sampleBits = bits | (sampleWord << bitsLeft);
                    bits = sampleWord >> (sampleWidth - bitsLeft);
                    magnitude = magnitudeMask & sampleBits;
                    bitsLeft = bitsLeft + 0x20 - sampleWidth;
                } else {
                    magnitude = bits & magnitudeMask;
                    bits = bits >> sampleWidth;
                    bitsLeft -= sampleWidth;
                }
                if (magnitude != 0) {
                    if (bitsLeft == 0) {
                        signBits = *nextWord;
                        bitsLeft = 0x1F;
                        nextWord++;
                        bits = signBits >> 1U;
                    } else {
                        signBits = bits;
                        bits = bits >> 1U;
                        bitsLeft--;
                    }
                    if (signBits & 1) signedScale = negativeScale;
                    else signedScale = scale;
                    *out = (f32)magnitude * signedScale;
                    out++;
                } else {
                    *out = 0.0f;
                    out++;
                }
                sampleIndex++;
            }
        }
    }
    ((BitReader8011 *)reader)->next = nextWord;
    ((BitReader8011 *)reader)->value = bits;
    ((BitReader8011 *)reader)->count = bitsLeft;
}

s32 Unquant(s32 size, f32 gain, u32 channels, s32 flags, PtrInt arg3, PtrInt arg4, PtrInt output, u32 *input, u32 bands, PtrInt arg8) {
    f32 buffer[4096];
    f32 factors[26];
    BitReader8011 bits;
    s32 mode;
    u32 i, j, index;
    f32 *p;
    f32 *q;
    mode = flags & 1;
    bits.start = input;
    bits.next = input;
    bits.count = 0;
    bits.value = 0;
    if (mode) {
        if (bits.count < 2) {
            bits.value = *bits.next >> (2 - bits.count);
            bits.count += 30;
            bits.next++;
        } else {
            bits.value >>= 2;
            bits.count -= 2;
        }
    }
    p = buffer;
    for (i = 0; i < channels; i++) {
        {
            u32 value;
            if (bits.count < 29) {
                u32 word = *bits.next;
                value = bits.value | (word << bits.count);
                bits.value = word >> (29 - bits.count);
                index = value & 0x1fffffff;
                bits.count += 3;
                bits.next++;
            } else {
                bits.count -= 29;
                value = bits.value;
                index = value & 0x1fffffff;
                bits.value >>= 29;
            }
        }
        p[0] = fxptof(index);
        {
            u32 value;
            if (bits.count < 29) {
                u32 word = *bits.next;
                value = bits.value | (word << bits.count);
                bits.value = word >> (29 - bits.count);
                index = value & 0x1fffffff;
                bits.count += 3;
                bits.next++;
            } else {
                bits.count -= 29;
                value = bits.value;
                index = value & 0x1fffffff;
                bits.value >>= 29;
            }
        }
        p[1] = fxptof(index);
        q = factors;
        for (j = 0; j < bands; j++) {
            {
                u32 value;
                u32 have = bits.count;
                if (have < 8) {
                    u32 word = *bits.next;
                    value = bits.value | (word << have);
                    bits.value = word >> (8 - have);
                    index = value & 0xff;
                    bits.count += 24;
                    bits.next++;
                } else {
                    bits.count -= 8;
                    value = bits.value;
                    index = value & 0xff;
                    bits.value >>= 8;
                }
            }
            if (index > 95) index = 95;
            *q++ = gBinkAudioBandScales[index];
        }
        read_rle_samples(p, size, &bits, factors, arg8);
        if (mode) ddct(size, 1, p, (int *)arg3, (f32 *)arg4);
        else rdft(size, -1, p, (int *)arg3, (f32 *)arg4);
        p += size;
    }
    if (channels == 1) quanttos16s((s16 *)output, buffer, size, gain);
    else quanttos16chans2((s16 *)output, buffer, size, gain);
    bits.count = 0;
    return ((u32)bits.next - (u32)bits.start) & 0x1fffffff;
}

// MSL's inline sqrtf: three Newton steps from the frsqrte estimate.
static inline f32 Sqrtf8011(f32 x) {
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        return (f32)(guess * x);
    }
    return x;
}

// Opens a Bink audio decoder for `channels` channels at `rate` Hz; returns 0 when out of memory.
BinkAudio8011 *BinkAudioDecompressOpen(u32 rate, u32 channels, u32 flags) {
    u32 *bands;
    s32 *quant;
    void *transform;
    s16 *previous;
    s16 *output;
    u32 numBands;
    u32 frameSize;
    u32 half;
    u32 frameBytes;
    u32 nyquist;
    s32 dct;
    u32 i;
    BinkAudio8011 *a;

    if (rate >= 44100) {
        frameSize = 2048;
    } else if (rate >= 22050) {
        frameSize = 1024;
    } else {
        frameSize = 512;
    }
    frameBytes = frameSize * channels * 2;
    dct = flags & 1;
    if (!dct) {
        rate *= channels;
        frameSize *= channels;
        channels = 1;
    }
    half = frameSize >> 1;
    nyquist = (rate + 1) >> 1;
    for (numBands = 0; numBands < 25; numBands++) {
        if (gBinkCriticalBands[numBands] >= nyquist) {
            break;
        }
    }
    pushmalloc((void **)&bands, (numBands + 1) * 4);
    pushmalloc((void **)&quant, ((s32)Sqrtf8011(half) + 2) * 4);
    if (dct) {
        pushmalloc(&transform, frameSize * 20 / 4);
    } else {
        pushmalloc(&transform, half * 4 - 1);
    }
    pushmalloc((void **)&previous, frameBytes / 2);
    pushmalloc((void **)&output, frameBytes);
    a = popmalloc(sizeof(BinkAudio8011));
    if (a == 0) {
        return 0;
    }
    memset(a, 0, sizeof(BinkAudio8011));
    a->bands = bands;
    a->quant = quant;
    a->transform = transform;
    a->previous = previous;
    a->output = output;
    a->flags = flags;
    a->channels = channels;
    a->numBands = numBands;
    a->frameSize = frameSize;
    a->frameBytes = frameBytes;
    a->overlapBytes = frameBytes / 16;
    a->scale = 2.0f / Sqrtf8011(frameSize);
    for (i = 0; i < numBands; i++) {
        a->bands[i] = half * gBinkCriticalBands[i] / nyquist;
        if (a->bands[i] == 0) {
            a->bands[i] = 1;
        }
    }
    a->bands[i] = half;
    a->quant[0] = 0;
    a->first = 1;
    return a;
}

// Decodes one Bink audio frame from `src`: returns the output samples (cross-faded with the previous frame's tail)
// and their size, saves the new tail, and sets *next past the frame's data.
void BinkAudioDecompress(BinkAudio8011 *decoder, s16 **out, u32 *outLen, u8 *src, u8 **next) {
    s32 used = Unquant(decoder->frameSize, decoder->scale, decoder->channels, decoder->flags, (PtrInt)decoder->quant, (PtrInt)decoder->transform,
                           (PtrInt)decoder->output, (u32 *)src, decoder->numBands, (PtrInt)decoder->bands);
    if (decoder->first) {
        decoder->first = 0;
    } else {
        u32 i;
        u32 count = decoder->overlapBytes >> 1;
        for (i = 0; i < count; i++) {
            decoder->output[i] = (i * decoder->output[i] + decoder->previous[i] * (count - i)) / count;
        }
    }
    memcpy(decoder->previous, (u8 *)decoder->output + (decoder->frameBytes - decoder->overlapBytes), decoder->overlapBytes);
    if (outLen) {
        *outLen = decoder->frameBytes - decoder->overlapBytes;
    }
    if (out) {
        *out = decoder->output;
    }
    if (next) {
        *next = src + used;
    }
}

void close_audio_decoder(PtrInt decoder) {
    radfree((void *)decoder);
}

// RAD's callback handler: a periodic alarm that ticks a list of registered requests (0x40 bytes). Names unproven.
typedef struct RadCbNode RadCbNode;
typedef s32 (*RadCbTick)(RadCbNode *n, s32 tick);
typedef void (*RadCbDone)(RadCbNode *n, s32 tick);
struct RadCbNode {
    RadCbNode *next;      // 0x00 the handler's list
    RadCbNode *doneNext;  // 0x04 the finished list (add_sorted)
    s32 result;           // 0x08 the tick's result; finished requests sort by it, highest first
    s32 state;            // 0x0C 1 = active, 2 = suspended
    volatile s32 suspends;         // 0x10 suspend count (shared with interrupt-time code)
    RadCbTick tick;       // 0x14
    RadCbDone done;       // 0x18
};
typedef struct RadCbHandler {
    s32 state;            // 0x00 0 = new, 1 = running, 2 = suspended
    volatile s32 holds;            // 0x04 suspend count (shared with the alarm handler)
    u8 alarm[0x28];       // 0x08 an OSAlarm of the SDK RAD was built against (0x28 bytes; this SDK's is 0x30)
    RadCbNode *list;      // 0x30
    s32 ticks;            // 0x34
    s32 count;            // 0x38 registered requests
    u32 rate;             // 0x3C ticks per second
} RadCbHandler;

// Unlink node from the handler's list. Returns 1 if it was there.
s32 remove_cb_from_list(RadCbHandler *owner, RadCbNode *node) {
    RadCbNode *p;
    if (owner == NULL) return 0;
    p = owner->list;
    if (p == node) {
        owner->list = p->next;
        return 1;
    }
    while (p->next != NULL) {
        if (p->next == node) {
            p->next = node->next;
            return 1;
        }
        p = p->next;
    }
    return 0;
}

void add_sorted(RadCbNode **head, RadCbNode *node) {
    u32 key;
    RadCbNode *cur = *head;
    if (cur == 0) {
        node->doneNext = 0;
        *head = node;
        return;
    }
    key = node->result;
    if (key >= (u32)cur->result) {
        node->doneNext = cur;
        *head = node;
        return;
    }
    while (cur->doneNext != 0) {
        RadCbNode *next = cur->doneNext;
        if (key >= (u32)next->result) {
            node->doneNext = next;
            cur->doneNext = node;
            return;
        }
        cur = next;
    }
    node->doneNext = 0;
    cur->doneNext = node;
}

// Ticks every active request of the queue; finished ones are collected and then told so.
void call_callbacks(RadCbHandler *handler) {
    RadCbNode *done;
    RadCbNode *n;
    handler->ticks += 1;
    if (handler->state == 1) {
        n = handler->list;
        done = 0;
        while (n != 0) {
            if (handler->state != 1) {
                return;
            }
            if (n->state == 1) {
                n->result = n->tick(n, handler->ticks);
                if (n->result != 0) {
                    add_sorted(&done, n);
                }
            }
            n = n->next;
        }
        for (n = done; n != 0; n = n->doneNext) {
            n->done(n, handler->ticks);
        }
    }
}

void RAD_callback_timer(OSAlarm *alarm) {
    RadCbHandler *h;
    s32 old;
    h = (RadCbHandler *)((u8 *)alarm - 8);  // the handler holding this alarm (RadCbHandler::alarm)
    if (h != 0 && h->list != 0) {
        old = OSEnableInterrupts();
        call_callbacks(h);
        OSRestoreInterrupts(old);
    }
}

// Creates a sound request queue for `count` entries (negative counts are taken as positive).
void *RADCB_allocate_handler(s32 count) {
    RadCbHandler *q = radmalloc(sizeof(RadCbHandler));
    if (q != NULL) {
        memset(q, 0, sizeof(RadCbHandler));
        q->state = 0;
        q->holds = 1;
        q->list = 0;
        q->ticks = 1;
        q->count = 0;
        if (count < 0) {
            count = -count;
        }
        q->rate = count;
    }
    return q;
}

// Queues request `arg1` (callbacks arg2/arg3) on `arg0` with interrupts disabled.
void RADCB_register_callback(void *handler, void *node, PtrInt tick_callback, PtrInt done_callback) {
    RadCbHandler *h = (RadCbHandler *)handler;
    RadCbNode *n = (RadCbNode *)node;
    s32 level = OSDisableInterrupts();
    n->state = 1;
    n->tick = (RadCbTick)tick_callback;
    n->done = (RadCbDone)done_callback;
    n->suspends = 0;
    n->next = h->list;
    h->list = n;
    h->count += 1;
    OSRestoreInterrupts(level);
}

s32 RADCB_unregister_callback(void *handler, void *callback_node, s32 flags) {
    s32 result = 0;
    RadCbHandler *owner = (RadCbHandler *)handler;
    RadCbNode *node = (RadCbNode *)callback_node;
    s32 level;
    if (handler != 0 && callback_node != 0 && node->done != 0 && node->tick != 0) {
        level = OSDisableInterrupts();
        if (remove_cb_from_list(owner, node) != 0) {
            owner->count -= 1;
            if ((flags & 1) && owner->list == 0) {
                RADCB_free_handler(owner);
                result = 1;
            }
        }
        OSRestoreInterrupts(level);
    }
    return result;
}

s32 RADCB_unregister_2_callbacks(void *arg0, void *arg1, void *arg2, void *arg3, s32 arg4) {
    s32 temp = RADCB_unregister_callback(arg2, arg3, arg4) << 1;
    s32 result = RADCB_unregister_callback(arg0, arg1, arg4);
    return result | temp;
}

u32 RADCB_try_to_suspend_handler(void *handler) {
    RadCbHandler *h = (RadCbHandler *)handler;
    s32 oldInterrupts;
    s32 value;
    if (h != NULL) {
        oldInterrupts = OSDisableInterrupts();
        if (h->state == 1)
            h->state = 2;
        value = h->holds;
        h->holds = value + 1;
        OSRestoreInterrupts(oldInterrupts);
        value = h->state;
        return (u32)((1 - value) | (value - 1)) >> 31;
    }
    return 1;
}

// Waits (yielding) until RADCB_try_to_suspend_handler reports the request finished.
void RADCB_suspend_handler(void *handler) {
    while (RADCB_try_to_suspend_handler(handler) == 0) {
        OSYieldThread();
    }
}

// Releases one hold on the queue; the last release starts its periodic tick (`rate` per second).
void RADCB_resume_handler(void *handler) {
    RadCbHandler *h = (RadCbHandler *)handler;
    s32 level;
    if (h != 0) {
        level = OSDisableInterrupts();
        // hold count, shared with the alarm handler
        h->holds -= 1;
        if (h->holds == 0) {
            if (h->state == 0) {
                OSSetPeriodicAlarm((OSAlarm *)h->alarm, OSGetTime(),
                                   (1000 / h->rate) * (*(u32 *)0x800000F8 / 4 / 1000),
                                   (OSAlarmHandler)RAD_callback_timer);
            }
            h->state = 1;
        }
        OSRestoreInterrupts(level);
    }
}

u32 RADCB_try_to_suspend_callback(void *handler, void *callback_node) {
    RadCbNode *n = (RadCbNode *)callback_node;
    if (handler != 0 && n != 0 &&
        n->done != 0 &&
        n->tick != 0) {
        s32 level = OSDisableInterrupts();
        if (n->state == 1)
            n->state = 2;
        n->suspends += 1;
        OSRestoreInterrupts(level);
        return n->state != 1;
    }
    return 1;
}

// Waits (yielding) until RADCB_try_to_suspend_callback reports the request finished.
void RADCB_suspend_callback(void *handler, void *callback_node) {
    RadCbNode *n = (RadCbNode *)callback_node;
    if (handler != 0 && n != 0 &&
        n->done != 0 &&
        n->tick != 0) {
        while (RADCB_try_to_suspend_callback(handler, callback_node) == 0) {
            OSYieldThread();
        }
    }
}

void RADCB_resume_callback(void *handler, void *callback_node) {
    RadCbNode *n = (RadCbNode *)callback_node;
    if (handler != 0 && n != 0 &&
        n->done != 0 &&
        n->tick != 0) {
        s32 level = OSDisableInterrupts();
        // pending-request count, shared with interrupt-time code
        n->suspends -= 1;
        if (n->suspends == 0)
            n->state = 1;
        OSRestoreInterrupts(level);
    }
}

void RADCB_free_handler(void *handler) {
    RadCbHandler *h = (RadCbHandler *)handler;
    if (h != 0) {
        RADCB_suspend_handler(h);
        OSCancelAlarm((OSAlarm *)h->alarm);
        radfree(h);
    }
}
