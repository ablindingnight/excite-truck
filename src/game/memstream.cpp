// Memory streams (0x8012F31C-0x8012F57C): a heap byte buffer plus a cursor that reads and writes words,
// blocks and in-place pointers. Names are guesses.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"


void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

class MemBuffer {
public:
    MemBuffer(s32 n) {
        size = n;
        data = new ("MemStream") u8[n];
    }
    ~MemBuffer(void) {
        delete[] data;
        size = 0;
    }

    u8* data;  // offset 0x0
    s32 size;  // offset 0x4
};

class MemStream {
public:
    MemStream(MemBuffer* buffer) {
        buf = buffer;
        pos = 0;
    }
    ~MemStream(void) {
        buf = 0;
        pos = 0x2BAD2BAD;
    }

    MemBuffer* buf;  // offset 0x0
    s32 pos;         // offset 0x4
};


extern "C" {

MemBuffer* CreateMemBuffer(s32 size) { return new ("MemStream") MemBuffer(size); }

void DeleteMemoryBuffer(MemBuffer* buffer) { delete buffer; }

MemStream* CreateMemStream(MemBuffer* buffer) { return new ("MemStreamPtr") MemStream(buffer); }

void DeleteMemStream(MemStream* stream) { delete stream; }

void ResetMemStreamPosition(MemStream* stream) { stream->pos = 0; }

void SetMemoryStreamPosition(MemStream* stream, s32 pos) { stream->pos = pos; }

s32 GetStreamPosition(MemStream* stream) { return stream->pos; }

void WriteValueToStream(MemStream* stream, u32 v) {
    memcpy(stream->buf->data + stream->pos, &v, sizeof(v));
    stream->pos += sizeof(v);
}

void MemStreamWrite(MemStream* stream, const void* src, s32 bytes) {
    memcpy(stream->buf->data + stream->pos, src, bytes);
    stream->pos += bytes;
}

void MemStreamReadU32(MemStream* stream, u32* out) {
    memcpy(out, stream->buf->data + stream->pos, sizeof(*out));
    stream->pos += sizeof(*out);
}

void MemStreamMap(MemStream* stream, void** out, s32 bytes) {
    *out = stream->buf->data + stream->pos;
    stream->pos += bytes;
}

}  // extern "C"
