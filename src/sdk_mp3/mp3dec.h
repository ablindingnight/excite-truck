/* Shared declarations for the SDK MP3 (Layer III) decoder units (mp3frame.c, mp3dequant.c, mp3layer3.c). */
#ifndef MP3DEC_H
#define MP3DEC_H

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned int u32;
typedef int s32;
typedef long long s64;

typedef struct HuffTable {
    u16** nodes;
} HuffTable;

typedef struct MP3Info {
    s32 mpeg_version; /* 0x0 */
    s32 sample_rate;  /* 0x4 */
    s32 channel_count; /* 0x8 */
    s32 frame_size;   /* 0xC */
    s32 pcm_size;     /* 0x10 */
} MP3Info;

/* Per-channel granule buffer (0x2400 bytes); the frame decoder passes decoder + 0xAB0. */
typedef struct MP3ChannelBuf {
    s32 sxr[3][576];          /* 0x0: dequantized short-block windows */
    s32 xr[576];              /* 0x1B00: dequantized spectrum */
} MP3ChannelBuf;

typedef struct MP3Decoder {
    s8 channels;              /* 0x0 */
    u8 pad1[3];
    s32 lsf;                  /* 0x4: MPEG-2 low sampling frequency */
    s32 input_bitpos;         /* 0x8 */
    s32 main_bitpos;          /* 0xC */
    s32 part_end_bitpos;      /* 0x10: main data start (bits) */
    s32 ring_write_bitpos;    /* 0x14 */
    s32 ring_write_bytepos;   /* 0x18 */
    s16 sr_index;             /* 0x1C */
    s16 mode_ext;             /* 0x1E: bit 1 = M/S stereo */
    s16 sf_long[2][2][21];    /* 0x20: long-block scalefactors [gr][ch] */
    s16 sf_short[2][2][12][3]; /* 0xC8: short-block scalefactors [gr][ch][band][win] */
    u8 pad1E8[0x278 - 0x1E8];
    u32 input_bytes;          /* 0x278 */
    s16 synth_pos;            /* 0x27C: synthesis window position */
    u8 pad27E[0x288 - 0x27E];
    s16 count1_end;           /* 0x288 */
    u8 long_map[576];         /* 0x28A */
    u8 short_map[576];        /* 0x4CA */
    u8 mixed_map[576];        /* 0x70A */
    s16 long_edges[21];       /* 0x94A */
    s16 short_edges[36];      /* 0x974 */
    s32 long_end;             /* 0x9BC: lines covered by the long-block bands */
    s32 short_bands;          /* 0x9C0: short-block bands per window */
    s32 short_end;            /* 0x9C4: lines covered by the short-block bands */
    s32 band_count;           /* 0x9C8 */
    s32 tables_ready[7];      /* 0x9CC: [0] mixed map built, [1] long map built, [2] short map built, [3] band tables copied */
    s32 is_init;              /* 0x9E8: MPEG-2 intensity table built */
    u8 is_sw[12];             /* 0x9EC: intensity stereo short-band line limits */
    u8 is_mlim[8];            /* 0x9F8: mixed-block long-band line limits */
    u8 is_mb[8];              /* 0xA00: mixed-block long-band bounds */
    u8 padA08[0xA2A - 0xA08];
    s16 is_lb[22];            /* 0xA2A: 0 + the 21 long band edges */
    s16 is_sb[12];            /* 0xA56: short band edges */
    s16 is_table[33];         /* 0xA6E: MPEG-2 intensity ratios (low halves of the Q20 table) */
    MP3ChannelBuf gr_out[2];  /* 0xAB0 */
    s32 synth_buf[0x800];     /* 0x52B0 */
    s32 imdct_work[2][32][36]; /* 0x72B0 */
    s32 imdct_prev[2][32][18]; /* 0x96B0 */
    s32 imdct_out[36][32];    /* 0xA8B0 */
    s16 huff_out[2][2][600];  /* 0xBAB0: Huffman-decoded lines [gr][ch] */
    u8 ring[0x2000];          /* 0xCD70: main data ring buffer */
    s32 frame_bytes;          /* 0xED70 */
    s32 out_bytes;            /* 0xED74 */
} MP3Decoder;

typedef struct BitStream {
    u8 pad0[0xC];
    u32 pos;   /* 0xC */
    u32 end;   /* 0x10 */
} BitStream;

typedef struct HuffState {
    u8 pad0[0x4];
    s32 lsf;      /* 0x4 */
    u8 pad8[0x4];
    u32 pos;      /* 0xC */
    u32 end;      /* 0x10 */
    u8 pad14[0x8];
    s16 sr_index; /* 0x1C */
    u8 pad1E[0x288 - 0x1E];
    s16 count1_end; /* 0x288 */
} HuffState;

#define NULL 0
#ifndef MP3_STATIC
#define MP3_STATIC static
void MP3_Dequantize(MP3Decoder* d, u8* long_map, u8* short_map, u8* mixed_map, s16* long_edges, s16* short_edges,
                    u32* block_flags, MP3ChannelBuf* out, s16* in, s16* global_gain, s16* subblock_gain,
                    s16* sf_scale, s16* sf_long, s16 (*sf_short)[3], s16* preflag);

void MP3_MidSideStereo(s32 count0, s32 count1, u32 flags, MP3ChannelBuf* g);

#endif

void MP3_IntensityStereo(MP3Decoder* d, u8* long_map, s16* long_edges, u32 flags, MP3ChannelBuf* out, s16* sf_long,
                         s16 (*sf_short)[3], s16* is_scale, s16 bound);
void MP3_IntensityStereoPair(MP3Decoder* d, s32 ch, s32 sf, s32* r, s32* l);
void MP3_Antialias(s32 sblim, s32 start, s8 channels, s32 mixed, MP3ChannelBuf* g);
s32 MP3_FindSync(u32 ctx, const u8* buf, s32* pos);
u32 MP3_GetBits(u32 unused, const u8* buf, s16 n, s32* pos);
u32 MP3_GetBitsRing(u8* buf, s32 n, u32* pos);
void MP3_DecodeScalefactors(MP3Decoder* d, u8* ring, u32 flags, s16* sf_long, s16* sf_long0, s16 (*sf_short)[3], s16 part2_3,
                 s16 sfc, s16* scfsi, s8 gr, s8 ch, s16* bound, s16* region0, s16* region1, s16* preflag,
                 s16* is_scale);
/* TMCCMP3Decode: formerly MP3_DecodeFrame. Name from the diagnostic string "mp3: TMCCMP3Decode returns ..."
 * at its verified caller (strongly supported API name, not an original linker symbol). */
s32 TMCCMP3Decode(MP3Decoder* d, s16* out, const u8* buf, u32 input_bytes, s32 unused, s32* frame_bytes, s32 mode);
/* TMCCMP3GetInfo: formerly MP3_GetInfo. Name from the directly identified Wii Photo Channel counterpart
 * (its caller prints "TMCCMP3GetInfo() failed."); not an original Excite Truck symbol. ET's version keeps
 * its own void signature (Photo's returns a status). */
void TMCCMP3GetInfo(MP3Decoder* d, MP3Info* info);
s32 MP3_ParseHeader(MP3Decoder* d, u8* buf);
void MP3_Fill(u32* p, u32 value, u32 size);
/* TMCCMP3Init: formerly MP3_Create. Name from the diagnostic string "mp3: TMCCMP3Init fails" at its
 * verified caller (strongly supported API name, not an original linker symbol). */
MP3Decoder* TMCCMP3Init(u8* header, u32 input_bytes, s32 heap, s32 size);
void MP3_Delete(u32 p);
void MP3_ArenaInit(s32 base, s32 size);
void* MP3_ArenaAlloc(u32 size);
void MP3_ArenaSet(u32 p);
u32 MP3_HuffLookup(s32 bits, s32 n, HuffTable* t);
u32 MP3_PeekBitsRing(u8* buf, u32 n, u32* pos);
void MP3_DecodeQuads(BitStream* bs, s32 end, u8* buf, s16* out, s32 i, s32 track, s16* zero_start);
void MP3_DecodeQuadsB(BitStream* bs, s32 end, u8* buf, s16* out, s32 i, s32 track, s16* zero_start);
s32 MP3_DecodeBigValues(HuffState* d, u8* buf, s16* out, s32 big_values, u32 block_flags, s32 region0,
                        s32 region1, s16 count1_table, s32 track, s16* table_select, s16* zero_start);
void MP3_Reorder32(u32* dst, u32* src, s32 mode);
void MP3_IMDCT(MP3Decoder* d, s32 (*work)[32][36], s32 (*prev)[32][18], s32 (*outbuf)[32], u32* block_flags,
               MP3ChannelBuf* out);
void MP3_IMDCTLong(s32* in, s32* out);
void MP3_IMDCTLongButterflies(s32* in, s32* out);
void MP3_IMDCTLongCombine(s32* a, s32* b, s32* out);
void MP3_IMDCT9Core(s32* in, s32* out);
void MP3_IMDCTShortDotProducts(s32* coeff, s32* input, s32* output);
void MP3_OverlapAddEven(s32* dst, s32* a, s32* b);
void MP3_OverlapAddOdd(s32* dst, s32* a, s32* b);
void MP3_SynthesizeGranule(MP3Decoder* d, s32* buf, s32* vb, s16* out, s8 channels, s32 mode);
s32 MP3_SynthesisDCT32(s32* in, s32* out);
void MP3_WindowMixedLongSubbands(s32* a, s32* b);
void MP3_OverlapLongEven(s32* cur, s32* prev, s32* out1, s32* out2);
void MP3_OverlapLongOdd(s32* cur, s32* prev, s32* out1, s32* out2);
void MP3_OverlapStopEven(s32* cur, s32* prev, s32* out1, s32* out2);
void MP3_OverlapStopOdd(s32* cur, s32* prev, s32* out1, s32* out2);
void MP3_SaveLongOverlap(s32* in, s32* out1, s32* out2);
void MP3_SaveStartOverlap(s32* cur, s32* out1, s32* out2);
void MP3_DCTButterflies8(s32* dst, s32* src, s32* c);
void MP3_SynthesizeSamples0And16(s32* v, const s32* w, s32 pos, u8* out, s32 mask, s32 mode);
void MP3_SynthesizeMirroredSamples(s32* v, const s32* w, s32 pos, u8* out, s32 mode);
void MP3_WindowShortBlocks(s32* out, s32* in1, s32* in2, s32* in3);
void MP3_Synthesize32(s32* ring, u8* pcm, s32 win, s32 mode);
void MP3_DCTButterflies16(s32* dst, s32* src, s32* c);
void MP3_DCTButterflies4(s32* dst, s32* src, s32* c);
void MP3_DCTButterflies2(s32* dst, s32* src, s32* c);
void MP3_DCTButterflies1(s32* dst, s32* src, s32* c);

void MP3_Dequantize(MP3Decoder* d, u8* long_map, u8* short_map, u8* mixed_map, s16* long_edges, s16* short_edges,
                    u32* block_flags, MP3ChannelBuf* out, s16* in, s16* global_gain, s16* subblock_gain,
                    s16* sf_scale, s16* sf_long, s16 (*sf_short)[3], s16* preflag);

void MP3_MidSideStereo(s32 count0, s32 count1, u32 flags, MP3ChannelBuf* g);

#endif
