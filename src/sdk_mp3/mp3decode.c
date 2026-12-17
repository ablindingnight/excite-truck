/* Nintendo-supplied SDK MP3 decoder, unit 2 of 4: frame decoding, stream info, header parsing
 * (0x800BDF4C-0x800BF048). See mp3frame.c for the unit layout. */
#include "mp3dec.h"
#include "mp3decode_tables.inc"

static s16* gMp3Output;
static s32 lbl_8055DD8C;

/* Frame decode (fn_800BDF4C), TMCCMP3Decode (formerly MP3_DecodeFrame; API name from the game's
 * "mp3: TMCCMP3Decode returns ..." diagnostic at the verified caller, not a linker symbol): header, side info, main data, then per granule the scalefactors, Huffman
 * decode, dequantization, stereo processing, antialias, IMDCT and synthesis. Draft: 931 of 933; behaviour verified against the original in a PPC simulation
 * (200 random frames, heavy stages stubbed, bit readers from the original). */
s32 TMCCMP3Decode(MP3Decoder* d, s16* out, const u8* buf, u32 ctx, s32 unused, s32* frame_bytes, s32 mode) {
    u32 bits;
    s16 table_select[2][2][3];
    s8 gr;
    u8 ngr;
    s16 count1_table[2][2];
    s32 start;
    s16 sfc[2][2];
    s16 is_scale[2][2];
    s16 bitrate;
    s32 end;
    s16 scfsi[2][4];
    s32 frame_bits;
    s16 prot;
    s16 region0[2][2];
    s16 i;
    s32 n;
    s16 mdb;
    u32 flags[2][2];
    s16 id;
    s16 padding;
    s16 region1[2][2];
    s16 part2_3[2][2];
    s8 block_type[2][2];
    s16 sf_scale[2][2];
    s16 stereo;
    s16 subblock_gain[2][2][3];
    s8 window_switching[2][2];
    s8 mixed[2][2];
    s8 ch;
    u8* ring;
    const u8* p;
    u8 c;
    s16 global_gain[2][2];
    s16 big_values[2][2];
    s16 preflag[2][2];
    s16 bound[2];
    d->input_bytes = ctx;
    n = d->input_bitpos = 0;
    gMp3Output = out;
    if (((s16) MP3_FindSync(d->input_bytes, buf, &d->input_bitpos)) == 0) {
        return 8;
    }
    id = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
    if (((s16) MP3_GetBits(d->input_bytes, buf, 2, &d->input_bitpos)) != 1) {
        return 0xD;
    }
    start = d->input_bitpos - 15;
    if (start < 0) {
        start += d->input_bytes * 8;
    }
    if (id == 0) {
        d->lsf = 1;
        ngr = 1;
    } else {
        d->lsf = 0;
        ngr = 2;
    }
    prot = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
    bits = MP3_GetBits(d->input_bytes, buf, 16, &d->input_bitpos);
    bitrate = (bits >> 12) & 0xF;
    if (bitrate == 0) {
        return 0xE;
    }
    if (bitrate == 0xF) {
        return 0xE;
    }
    d->sr_index = (bits >> 10) & 3;
    if (d->sr_index == 3) {
        return 0xF;
    }
    padding = (bits >> 9) & 1;
    stereo = (bits >> 6) & 3;
    if (stereo == 3) {
        d->channels = 1;
    } else {
        d->channels = 2;
    }
    d->mode_ext = (bits >> 4) & 3;
    if (d->lsf == 0) {
        frame_bits = gMp3Mpeg1FrameBytes[d->sr_index][bitrate] * 8;
    } else {
        frame_bits = gMp3Mpeg2FrameBytes[d->sr_index][bitrate] * 8;
    }
    if (padding == 1) {
        frame_bits += 8;
    }
    *frame_bytes = frame_bits / 8;
    end = start + frame_bits;
    if (prot == 0) {
        MP3_GetBits(d->input_bytes, buf, 16, &d->input_bitpos);
    }
    mdb = MP3_GetBits(d->input_bytes, buf, 9 - d->lsf, &d->input_bitpos);
    if (stereo == 3) {
        MP3_GetBits(d->input_bytes, buf, 5 - (d->lsf * 4), &d->input_bitpos);
    } else {
        MP3_GetBits(d->input_bytes, buf, 3 - d->lsf, &d->input_bitpos);
    }
    if (d->lsf == 0) {
        for (ch = 0; ch < d->channels; ch++) {
            bits = MP3_GetBits(d->input_bytes, buf, 4, &d->input_bitpos);
            scfsi[ch][0] = (bits >> 3) & 1;
            scfsi[ch][1] = (bits >> 2) & 1;
            scfsi[ch][2] = (bits >> 1) & 1;
            scfsi[ch][3] = bits & 1;
        }

    }
    for (gr = 0; gr < ngr; gr++) {
        for (ch = 0; ch < d->channels; ch++) {
            part2_3[gr][ch] = MP3_GetBits(d->input_bytes, buf, 12, &d->input_bitpos);
            big_values[gr][ch] = MP3_GetBits(d->input_bytes, buf, 9, &d->input_bitpos);
            global_gain[gr][ch] = MP3_GetBits(d->input_bytes, buf, 8, &d->input_bitpos);
            if (d->lsf == 0) {
                sfc[gr][ch] = MP3_GetBits(d->input_bytes, buf, 4, &d->input_bitpos);
            } else {
                sfc[gr][ch] = MP3_GetBits(d->input_bytes, buf, 9, &d->input_bitpos);
            }
            window_switching[gr][ch] = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
            if (window_switching[gr][ch] == 1) {
                block_type[gr][ch] = MP3_GetBits(d->input_bytes, buf, 2, &d->input_bitpos);
                mixed[gr][ch] = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
                bits = MP3_GetBits(d->input_bytes, buf, 10, &d->input_bitpos);
                table_select[gr][ch][0] = (bits >> 5) & 0x1F;
                table_select[gr][ch][1] = bits & 0x1F;
                bits = MP3_GetBits(d->input_bytes, buf, 9, &d->input_bitpos);
                subblock_gain[gr][ch][0] = (bits >> 6) & 7;
                subblock_gain[gr][ch][1] = (bits >> 3) & 7;
                subblock_gain[gr][ch][2] = bits & 7;
                if (block_type[gr][ch] == 0) {
                    flags[gr][ch] = 1;
                } else
                    if (block_type[gr][ch] == 1) {
                    flags[gr][ch] = 2;
                } else
                    if (block_type[gr][ch] == 3) {
                    flags[gr][ch] = 4;
                } else
                    if (mixed[gr][ch] != 0) {
                    flags[gr][ch] = 8;
                } else {
                    flags[gr][ch] = 0x10;
                }
            } else {
                block_type[gr][ch] = 0;
                mixed[gr][ch] = 0;
                bits = MP3_GetBits(d->input_bytes, buf, 15, &d->input_bitpos);
                table_select[gr][ch][0] = (bits >> 10) & 0x1F;
                table_select[gr][ch][1] = (bits >> 5) & 0x1F;
                table_select[gr][ch][2] = bits & 0x1F;
                bits = MP3_GetBits(d->input_bytes, buf, 7, &d->input_bitpos);
                region0[gr][ch] = (bits >> 3) & 0xF;
                region1[gr][ch] = bits & 7;
                flags[gr][ch] = 1;
            }
            if (d->lsf == 0) {
                preflag[gr][ch] = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
            }
            sf_scale[gr][ch] = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
            count1_table[gr][ch] = MP3_GetBits(d->input_bytes, buf, 1, &d->input_bitpos);
        }

    }

    if (d->input_bitpos < n) {
        n = (end >> 3) - ((d->input_bitpos >> 3) + d->input_bytes);
    } else {
        n = (end >> 3) - (d->input_bitpos >> 3);
    }
    d->ring_write_bytepos = d->ring_write_bitpos >> 3;
    p = buf + (d->input_bitpos >> 3);
    while (n != 0) {
        c = *(p++);
        ring = d->ring;
        ring += d->ring_write_bytepos & 0x1FFF;
        *ring = c;
        d->ring_write_bytepos++;
        n--;
    }

    d->ring_write_bitpos = (d->ring_write_bytepos & 0x1FFF) << 3;
    if (d->lsf == 0) {
        d->part_end_bitpos = (d->ring_write_bitpos - (mdb * 8)) - (frame_bits - ((const s16 (*)[2]) gMp3Mpeg1FrameOverheadBits)[d->channels - 1][prot]);
    } else {
        d->part_end_bitpos = (d->ring_write_bitpos - (mdb * 8)) - (frame_bits - ((const s16 (*)[2]) gMp3Mpeg2FrameOverheadBits)[d->channels - 1][prot]);
    }
    d->count1_end = ((const s16 (*)[3]) gMp3Count1LineLimits)[d->lsf][d->sr_index];
    if ((d->part_end_bitpos < 0) && (d->main_bitpos == 0)) {
        n = -d->part_end_bitpos;
        n += 0x200000;
        n -= d->main_bitpos;
        if (n > 0x200000) {
            for (gr = 0; gr < ngr; gr++) {
                for (i = 0; i < 0x480; i++) {
                    *(gMp3Output++) = 0;
                }

            }

            return 0;
        }
    }
    for (gr = 0; gr < ngr; gr++) {
        for (ch = 0; ch < d->channels; ch++) {
            MP3_DecodeScalefactors(d, d->ring, flags[gr][ch], d->sf_long[gr][ch], d->sf_long[0][ch], d->sf_short[gr][ch], part2_3[gr][ch], sfc[gr][ch], scfsi[ch], gr, ch, &bound[gr], &region0[gr][ch], &region1[gr][ch], &preflag[gr][ch], &is_scale[gr][ch]);
            MP3_DecodeBigValues((HuffState *) d, d->ring, d->huff_out[gr][ch], big_values[gr][ch], flags[gr][ch], region0[gr][ch], region1[gr][ch], count1_table[gr][ch], ch, table_select[gr][ch], &bound[gr]);
        }

    }

    for (gr = 0; gr < ngr; gr++) {
        MP3_Dequantize(d, d->long_map, d->short_map, d->mixed_map, d->long_edges, d->short_edges, flags[gr], d->gr_out, d->huff_out[gr][0], global_gain[gr], subblock_gain[gr][0], sf_scale[gr], d->sf_long[gr][0], d->sf_short[gr][0], preflag[gr]);
        if (d->mode_ext & 2) {
            MP3_MidSideStereo(d->long_end, d->short_bands, flags[gr][0], d->gr_out);
        }
        if (d->mode_ext & 1) {
            MP3_IntensityStereo(d, d->long_map, d->long_edges, flags[gr][1], d->gr_out, d->sf_long[gr][0], d->sf_short[gr][0], is_scale[gr], bound[gr]);
        }
        if (flags[gr][0] & 0xF) {
            MP3_Antialias(d->band_count, d->long_end, d->channels, flags[gr][0], d->gr_out);
        }
        MP3_IMDCT(d, d->imdct_work, d->imdct_prev, d->imdct_out, flags[gr], d->gr_out);
        if (mode == 0) {
            MP3_SynthesizeGranule(d, d->synth_buf, d->imdct_out[0], gMp3Output, d->channels, mode);
            gMp3Output += d->channels * 0x240;
        } else {
            MP3_SynthesizeGranule(d, d->synth_buf, d->imdct_out[0], gMp3Output, d->channels, mode);
            gMp3Output += 0x240;
        }
    }

    return 0;
}

/* TMCCMP3GetInfo (fn_800BEDE0), formerly MP3_GetInfo: name from the Photo Channel counterpart ("TMCCMP3GetInfo()
 * failed."), not an ET symbol; ET's void signature and behaviour are kept. */
void TMCCMP3GetInfo(MP3Decoder* d, MP3Info* info) {
    s32 rate = 44100;

    info->mpeg1 = d->lsf == 0;
    if (d->sr_index == 0) {
        rate = 44100;
    } else if (d->sr_index == 1) {
        rate = 48000;
    } else if (d->sr_index == 2) {
        rate = 32000;
    }
    if (info->mpeg1 == 0) {
        rate /= 2;
    }
    info->sample_rate = rate;
    info->channels = d->channels;
    info->out_bytes = d->out_bytes;
    info->frame_bytes = d->frame_bytes;
}

/* Parse a frame header into the decoder (fn_800BEE64): MPEG version, sample rate, channels, frame and output
 * sizes. Matches. */
s32 MP3_ParseHeader(MP3Decoder* d, u8* buf) {
    s32 pos = 0;
    s16 id;
    u32 bits;
    s16 bitrate;
    s32 size;

    if ((s16)MP3_FindSync(0x400, buf, &pos) == 0) {
        return 8;
    }
    id = MP3_GetBits(d->input_bytes, buf, 1, &pos);
    if ((s16)MP3_GetBits(d->input_bytes, buf, 2, &pos) != 1) {
        return 0xD;
    }
    if (id == 0) {
        d->lsf = 1;
    } else {
        d->lsf = 0;
    }
    MP3_GetBits(d->input_bytes, buf, 1, &pos);
    bits = MP3_GetBits(d->input_bytes, buf, 16, &pos);
    bitrate = (bits >> 12) & 0xF;
    if (bitrate == 0) {
        return 0xE;
    }
    if (bitrate == 0xF) {
        return 0xE;
    }
    d->sr_index = (bits >> 10) & 3;
    if (d->sr_index == 3) {
        return 0xF;
    }
    if ((s16)((bits >> 6) & 3) == 3) {
        d->channels = 1;
    } else {
        d->channels = 2;
    }
    if (d->lsf == 0) {
        size = gMp3Mpeg1FrameBytes[d->sr_index][bitrate] * 8;
    } else {
        size = gMp3Mpeg2FrameBytes[d->sr_index][bitrate] * 8;
    }
    d->frame_bytes = (size + 8) / 8;
    if ((size + 8) & 7) {
        d->frame_bytes++;
    }
    if (d->lsf == 0) {
        d->out_bytes = d->channels * 0x900;
    } else {
        d->out_bytes = d->channels * 0x480;
    }
    return 0;
}
