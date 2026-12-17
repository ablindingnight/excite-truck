/* Nintendo-supplied SDK MP3 (Layer III) decoder, 0x800BC538-0x800C6204 in REXE01 (the same tables ship in
 * the Wii Photo Channel). Library/module and file names unknown. It is three translation units: MWCC addresses
 * pooled tables from the start of each unit's .rodata, and the original does so from 0x802F34E8 (dequantizer)
 * and 0x802F3D60 (Huffman decoder), which puts unit boundaries at text 0x800BF048 and 0x800C0440.
 * Build: cflags_rvl_tp, GC/3.0a3, plus -use_lmw_stmw on -inline noauto (every function saves with stmw;
 * WENCGetEncodeData right after the decoder does not, so it is a separate object). */
/* Unit 2 of 3: dequantization (0x800BF048-0x800C0440). */
#include "mp3dec.h"
#include "mp3dequant_tables.inc"

/* Helper name unproven: quadratic approximation of |x|^(4/3) from a 4-coefficient table row. */
static inline s32 Pow43(s32 x, const s32* c) {
    s32 xx = x * x;
    s32 q = (s32)(((s64)xx * c[0]) >> 20) + (s32)(((s64)c[1] * x) >> 20);
    q += c[2];
    q >>= 4;
    q += c[3];
    return q;
}

/* Dequantization of one granule for every channel (fn_800BF048). On first use, copies the scalefactor-band edges for
 * the stream's MPEG version and sample rate into the decoder; then per channel picks the long, short or mixed
 * path from the block flags, builds the line-to-band map on first use, and dequantizes each line:
 * |x| < 256 via the pow43 table, larger via the 32-segment quadratic table, scaled by the scalefactor exponent.
 * Behaviour verified identical to the original in a PPC simulation (76 random granules, including the original's
 * quirks in the mixed short part: no absolute value, and a second shift). Matching.
 * What decides the colouring here (colwhy.py): one shared set of locals for the four loops (the first range of a
 * variable keeps the named local, later ranges
 * become objects numbered by the variable's first appearance), so the gain index shares the sample variable m and
 * the edge-copy loops count with p; Pow43 gets the table row expression directly and adds c[3] last. The short
 * loops keep the reduced exponent in a second variable (e2) and the gain product in its own local (gv). The two
 * hoisted table-row pointers of the mixed part are emitted in the order of the mixed long loop (v, then e) but
 * numbered in the order of the mixed short loop, which names the exponent table first (b) and adds it last. */
void MP3_Dequantize(MP3Decoder* d, u8* long_map, u8* short_map, u8* mixed_map, s16* long_edges, s16* short_edges,
                    u32* block_flags, MP3ChannelBuf* out, s16* in, s16* global_gain, s16* subblock_gain,
                    s16* sf_scale, s16* sf_long, s16 (*sf_short)[3], s16* preflag) {
    s16 idx;
    s16 sg;
    u32 e0;
    s32 k;
    u32 flags;
    const s16* lt;
    u16 e;
    u16 e2;
    s32 t;
    s16 row;
    s32 cnt[3];
    s16 x;
    s32 b;
    s32 i;
    s16 m;
    s32 p;
    s32 gv;
    s32 ch;
    const s16* st;
    s16 v;
    s32 w;
    s16 g;
    s32 r;

    if (d->tables_ready[3] == 0) {
        d->tables_ready[3] = 1;
        if (d->lsf == 0 && d->sr_index == 0) {
            d->band_count = 0x18;
            lt = gMp3LongBandEdges44100;
            st = gMp3ShortBandEdges44100;
        } else if (d->lsf == 0 && d->sr_index == 1) {
            d->band_count = 0x16;
            lt = gMp3LongBandEdges48000;
            st = gMp3ShortBandEdges48000;
        } else if (d->lsf == 0 && d->sr_index == 2) {
            d->band_count = 0x1F;
            lt = gMp3LongBandEdges32000;
            st = gMp3ShortBandEdges32000;
        } else if (d->lsf == 1 && d->sr_index == 0) {
            d->band_count = 0x1D;
            lt = gMp3LongBandEdges22050And16000;
            st = gMp3ShortBandEdges22050;
        } else if (d->lsf == 1 && d->sr_index == 1) {
            d->band_count = 0x1E;
            lt = gMp3LongBandEdges24000;
            st = gMp3ShortBandEdges24000;
        } else {
            d->band_count = 0x1D;
            lt = gMp3LongBandEdges22050And16000;
            st = gMp3ShortBandEdges16000;
        }
        for (p = 0; p < 21; p++) {
            long_edges[p] = lt[p];
        }
        for (p = 0; p < 36; p++) {
            short_edges[p] = st[p];
        }
        d->long_end = long_edges[20];
        d->short_end = short_edges[35];
        d->short_bands = short_edges[35] / 3;
    }

    for (ch = 0; ch < d->channels; ch++) {
        row = *sf_scale;
        if (d->mode_ext & 2) {
            m = *global_gain - 2;
        } else {
            m = *global_gain;
        }
        if (m < 0) {
            m = 0;
        }
        e0 = gMp3GainExponents[m];
        flags = *block_flags;
        g = gMp3GainRemainderMultipliers[m & 3];

        if (flags & 7) {
            /* long blocks */
            if (d->tables_ready[1] == 0) {
                d->tables_ready[1] = 1;
                for (i = 0; i < d->long_end; i++) {
                    for (b = 0; b < 21; b++) {
                        if (i < long_edges[b]) {
                            break;
                        }
                    }
                    long_map[i] = b;
                }
            }
            if (e0 > 0x33) {
                for (i = 0; i < d->long_end; i++) {
                    out->xr[i] = 0;
                }
            } else {
                for (i = 0; i < d->long_end; i++) {
                    m = in[i];
                    x = m;
                    if (m == 0) {
                        out->xr[i] = 0;
                        continue;
                    }
                    p = gMp3Pretab[long_map[i]];
                    idx = p * *preflag + sf_long[long_map[i]];
                    e = gMp3ScalefactorExponents[row][idx];
                    v = gMp3ScalefactorMultipliers[row][idx];
                    if (m < 0) {
                        x = -m;
                    }
                    if (x > 0x1FFF) {
                        x = 0x1FFF;
                    }
                    e = e0 + e;
                    if ((x & 0x1F00) == 0) {
                        r = gMp3SmallPow43[x];
                        if (v == 1) {
                            t = (s32)(((s64)r * g) >> 20);
                            if (e > 20) {
                                t >>= e - 20;
                            } else {
                                t <<= 20 - e;
                            }
                        } else {
                            p = (g * v) >> 4;
                            if (e > 20) {
                                t = (s32)(((s64)p * r) >> 24);
                                e -= 8;
                                if (e < 20) {
                                    t <<= 20 - e;
                                } else {
                                    t >>= e - 20;
                                }
                            } else {
                                t = (s32)(((s64)p * r) >> 20);
                                e -= 4;
                                if (e < 20) {
                                    t <<= 20 - e;
                                } else {
                                    t >>= e - 20;
                                }
                            }
                        }
                    } else {
                        r = Pow43(x, gMp3LargePow43Coefficients[x >> 8]);
                        if (v == 1) {
                            t = r * g;
                            if (e > 20) {
                                t >>= e - 20;
                            } else {
                                t <<= 20 - e;
                            }
                        } else {
                            p = g * v;
                            e -= 8;
                            t = (s32)(((s64)p * r) >> 8);
                            if (e < 20) {
                                t <<= 20 - e;
                            } else {
                                t >>= e - 20;
                            }
                        }
                    }
                    if (m < 0) {
                        out->xr[i] = -t;
                    } else {
                        out->xr[i] = t;
                    }
                }
                for (; i < 576; i++) {
                    out->xr[i] = 0;
                }
            }
        } else if (flags & 0x10) {
            /* short blocks */
            cnt[0] = -1;
            cnt[1] = -1;
            cnt[2] = -1;
            if (d->tables_ready[2] == 0) {
                d->tables_ready[2] = 1;
                for (i = 0; i < d->short_end; i++) {
                    for (b = 0; b < 36; b++) {
                        if (i < short_edges[b]) {
                            break;
                        }
                    }
                    short_map[i] = (b / 3) * 16 + b % 3;
                }
            }
            for (i = 0; i < d->short_end; i++) {
                m = in[i];
                x = m;
                if (m > 0x1FFF) {
                    x = 0x1FFF;
                }
                w = short_map[i] & 0xF;
                k = ++cnt[w];
                if (e0 > 0x33 || x == 0) {
                    out->sxr[w][k] = 0;
                    continue;
                }
                b = short_map[i] >> 4;
                idx = sf_short[b][w];
                p = (s16)(subblock_gain[w] * 2);
                e = gMp3ScalefactorExponents[row][idx];
                v = gMp3ScalefactorMultipliers[row][idx];
                if (x < 0) {
                    x = -x;
                }
                p += e0;
                e = e + p;
                if (x > 0x1FFF) {
                    x = 0x1FFF;
                }
                if ((x & 0x1F00) == 0) {
                    r = gMp3SmallPow43[x];
                    if (v == 1) {
                        t = (s32)(((s64)r * g) >> 20);
                        if (e > 20) {
                            t >>= e - 20;
                        } else {
                            t <<= 20 - e;
                        }
                    } else {
                        gv = (g * v) >> 4;
                        if (e > 20) {
                            t = (s32)(((s64)gv * r) >> 24);
                            e2 = e - 8;
                            if (e2 < 20) {
                                t <<= 20 - e2;
                            } else {
                                t >>= e2 - 20;
                            }
                        } else {
                            t = (s32)(((s64)gv * r) >> 20);
                            e2 = e - 4;
                            if (e2 < 20) {
                                t <<= 20 - e2;
                            } else {
                                t >>= e2 - 20;
                            }
                        }
                    }
                } else {
                    r = Pow43(x, gMp3LargePow43Coefficients[x >> 8]);
                    if (v == 1) {
                        t = r * g;
                        if (e > 20) {
                            t >>= e - 20;
                        } else {
                            t <<= 20 - e;
                        }
                    } else {
                        p = g * v;
                        e2 = e - 8;
                        t = (s32)(((s64)p * r) >> 8);
                        if (e2 < 20) {
                            t <<= 20 - e2;
                        } else {
                            t >>= e2 - 20;
                        }
                    }
                }
                if (m < 0) {
                    out->sxr[w][k] = -t;
                } else {
                    out->sxr[w][k] = t;
                }
            }
            for (i /= 3; i < 192; i++) {
                out->sxr[0][i] = 0;
                out->sxr[1][i] = 0;
                out->sxr[2][i] = 0;
            }
        } else {
            /* mixed blocks: 36 long-block lines, then short-block lines */
            cnt[0] = 11;
            cnt[1] = 11;
            cnt[2] = 11;
            if (d->tables_ready[0] == 0) {
                d->tables_ready[0] = 1;
                for (i = 0; i < 36; i++) {
                    for (b = 0; b < 21; b++) {
                        if (i < long_edges[b]) {
                            break;
                        }
                    }
                    mixed_map[i] = b;
                }
                for (i = 36; i < d->short_end; i++) {
                    for (b = 0; b < 36; b++) {
                        if (i < short_edges[b]) {
                            break;
                        }
                    }
                    mixed_map[i] = (b / 3) * 16 + b % 3;
                }
            }
            for (i = 0; i < 36; i++) {
                m = in[i];
                x = m;
                if (e0 > 0x33 || m == 0) {
                    out->xr[i] = 0;
                    continue;
                }
                p = gMp3Pretab[mixed_map[i]];
                idx = p * *preflag + sf_long[mixed_map[i]];
                v = gMp3ScalefactorMultipliers[row][idx];
                e = gMp3ScalefactorExponents[row][idx];
                if (m < 0) {
                    x = -m;
                }
                if (x > 0x1FFF) {
                    x = 0x1FFF;
                }
                e = e0 + e;
                if (e > 0x33) {
                    out->xr[i] = 0;
                    continue;
                }
                if (x > 0x1FFF) {
                    x = 0x1FFF;
                }
                if ((x & 0x1F00) == 0) {
                    r = gMp3SmallPow43[x];
                    if (v == 1) {
                        t = (s32)(((s64)r * g) >> 20);
                        if (e > 20) {
                            t >>= e - 20;
                        } else {
                            t <<= 20 - e;
                        }
                    } else {
                        p = (g * v) >> 4;
                        if (e > 20) {
                            t = (s32)(((s64)p * r) >> 24);
                            e -= 8;
                            if (e < 20) {
                                t <<= 20 - e;
                            } else {
                                t >>= e - 20;
                            }
                        } else {
                            t = (s32)(((s64)p * r) >> 20);
                            e -= 4;
                            if (e < 20) {
                                t <<= 20 - e;
                            } else {
                                t >>= e - 20;
                            }
                        }
                    }
                } else {
                    r = Pow43(x, gMp3LargePow43Coefficients[x >> 8]);
                    if (v == 1) {
                        t = r * g;
                        if (e > 20) {
                            t >>= e - 20;
                        } else {
                            t <<= 20 - e;
                        }
                    } else {
                        p = g * v;
                        e -= 8;
                        t = (s32)(((s64)p * r) >> 8);
                        if (e < 20) {
                            t <<= 20 - e;
                        } else {
                            t >>= e - 20;
                        }
                    }
                }
                if (m < 0) {
                    out->xr[i] = -t;
                } else {
                    out->xr[i] = t;
                }
            }
            for (i = 36; i < d->short_end; i++) {
                m = in[i];
                x = m;
                w = mixed_map[i] & 0xF;
                k = ++cnt[w];
                if (e0 > 0x33 || m == 0) {
                    out->sxr[w][k] = 0;
                    continue;
                }
                sg = subblock_gain[w] * 2;
                idx = sf_short[short_map[i] >> 4][w];
                b = gMp3ScalefactorExponents[row][idx];
                v = gMp3ScalefactorMultipliers[row][idx];
                p = sg + e0;
                e = p + b;
                if (e > 0x33) {
                    out->sxr[w][k] = 0;
                    continue;
                }
                /* NB: no absolute value in this part of the original */
                if (m > 0x1FFF) {
                    x = 0x1FFF;
                }
                if ((x & 0x1F00) == 0) {
                    r = gMp3SmallPow43[x];
                    if (v == 1) {
                        t = (s32)(((s64)r * g) >> 20);
                        if (e > 20) {
                            t >>= e - 20;
                        } else {
                            t <<= 20 - e;
                        }
                    } else {
                        gv = (g * v) >> 4;
                        if (e > 20) {
                            e2 = e - 8;
                            t = (s32)(((s64)gv * r) >> 24);
                            if (e2 < 20) {
                                t <<= 20 - e2;
                            } else {
                                t >>= e2 - 20;
                            }
                        } else {
                            t = (s32)(((s64)gv * r) >> 20);
                            e2 = e - 4;
                            if (e2 < 20) {
                                t <<= 20 - e2;
                            } else {
                                t >>= e2 - 20;
                            }
                            t <<= 20 - e2; /* NB: the original shifts a second time here */
                        }
                    }
                } else {
                    r = Pow43(x, gMp3LargePow43Coefficients[x >> 8]);
                    if (v == 1) {
                        t = r * g;
                        if (e > 20) {
                            t >>= e - 20;
                        } else {
                            t <<= 20 - e;
                        }
                    } else {
                        p = g * v;
                        e2 = e - 8;
                        t = (s32)(((s64)p * r) >> 8);
                        if (e2 < 20) {
                            t <<= 20 - e2;
                        } else {
                            t >>= e2 - 20;
                        }
                    }
                }
                if (m < 0) {
                    out->sxr[w][k] = -t;
                } else {
                    out->sxr[w][k] = t;
                }
            }
            for (i /= 3; i < 192; i++) {
                out->sxr[0][i] = 0;
                out->sxr[1][i] = 0;
                out->sxr[2][i] = 0;
            }
        }
        block_flags++;
        out++;
        sf_scale++;
        global_gain++;
        in += 600;
        sf_long += 21;
        preflag++;
        sf_short += 12;
        subblock_gain += 3;
    }
}
