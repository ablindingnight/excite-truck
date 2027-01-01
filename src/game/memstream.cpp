// Passes the race's object descriptions from world setup to physics in a shared 64 KiB buffer.
// For each object the game first writes a four-byte number telling physics where to put the drawing data.
// Next come the object's type, the message length and any setup details. The game writes -1 after the
// last object. The reader stops at any negative number in place of a drawing location.
// A separate reader starts from the beginning three times to create trucks first, then all other objects
// except mesh obstacles, and finally the mesh obstacles. It reads each length, backs up to the start of the
// description and takes the whole message directly from the buffer without copying it.
// The reader and writer each track their own byte position. Neither checks the buffer limit.
// Setup discards the reader after the third pass. Physics shutdown frees the writer and then the buffer.
// Talks to: physics, phystask, world, animobj.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/memstream.h"
#include "game/moduletag.h"



class MemBuffer {
public:
    // Records the buffer size and allocates that many bytes.
    MemBuffer(s32 n) {
        size = n;
        data = new ("MemStream") u8[n];
    }
    // Deletes the byte array and resets the recorded buffer size to zero.
    ~MemBuffer(void) {
        delete[] data;
        size = 0;
    }

    u8* data;  // offset 0x0
    // Never read: the stream functions do no bounds check.
    s32 size;  // offset 0x4
};

class MemStream {
public:
    // Attaches the stream to the supplied memory buffer at byte position zero.
    MemStream(MemBuffer* buffer) {
        buf = buffer;
        pos = 0;
    }
    // Clears the buffer pointer and sets the position to 0x2BAD2BAD without freeing the buffer.
    ~MemStream(void) {
        buf = 0;
        pos = 0x2BAD2BAD;
    }

    MemBuffer* buf;  // offset 0x0
    s32 pos;         // offset 0x4
};


// Creates a buffer with its own byte array. Physics requests 64 KiB.
MemBuffer* CreateMemBuffer(s32 size) { return new ("MemStream") MemBuffer(size); }

// Deletes the buffer and frees its byte array.
void DeleteMemoryBuffer(MemBuffer* buffer) { delete buffer; }

// Creates a stream at byte offset zero over the supplied buffer without taking ownership of it.
MemStream* CreateMemStream(MemBuffer* buffer) { return new ("MemStreamPtr") MemStream(buffer); }

// Deletes the stream and leaves the backing buffer intact.
void DeleteMemStream(MemStream* stream) { delete stream; }

// Rewinds without erasing bytes at physics writer setup and before each of the three reader passes.
void ResetMemStreamPosition(MemStream* stream) { stream->pos = 0; }

// Sets the byte offset unchecked. The physics reader backs up after probing a body header.
void SetMemoryStreamPosition(MemStream* stream, s32 pos) { stream->pos = pos; }

// Returns the current byte offset without advancing the stream.
s32 GetStreamPosition(MemStream* stream) { return stream->pos; }

// Copies one signed 32-bit value to the current buffer position and advances by its size.
void WriteValueToStream(MemStream* stream, s32 v) {
    memcpy(stream->buf->data + stream->pos, &v, sizeof(v));
    stream->pos += sizeof(v);
}

// Copies the requested bytes into the stream buffer and advances the position by that count.
void MemStreamWrite(MemStream* stream, const void* src, s32 bytes) {
    memcpy(stream->buf->data + stream->pos, src, bytes);
    stream->pos += bytes;
}

// Reads a signed 32-bit value into the output and advances the stream past it.
void MemStreamReadS32(MemStream* stream, s32* out) {
    memcpy(out, stream->buf->data + stream->pos, sizeof(*out));
    stream->pos += sizeof(*out);
}

// Returns the address of the current byte and advances by the requested number of bytes without copying.
void MemStreamMap(MemStream* stream, void** out, s32 bytes) {
    *out = stream->buf->data + stream->pos;
    stream->pos += bytes;
}
