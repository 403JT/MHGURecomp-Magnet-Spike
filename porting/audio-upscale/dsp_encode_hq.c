/* High-quality Nintendo DSP-ADPCM encoder (100% standard format).
 * Improvements over baseline grok.c:
 *  1. 16-iteration converged k-means LPC coefficient clustering (vs 2 iterations).
 *  2. Exhaustive search over all 8 coefs x 13 scales (0..12) per 14-sample frame.
 *  3. Width-16 beam-search trellis quantization across each 14-sample frame
 *     (exploring n_ideal-1, n_ideal, n_ideal+1) to minimize IIR error propagation.
 *  4. Bit-exact match with Nintendo Switch / MHGURecomp adpcm_next() decoder.
 */
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <float.h>
#include <string.h>

#define MIN(a,b) (((a)<(b))?(a):(b))
#define MAX(a,b) (((a)>(b))?(a):(b))

typedef double tvec[3];

static inline void InnerProductMerge(tvec vecOut, const short pcmBuf[14]) {
    for (int i = 0; i <= 2; i++) {
        vecOut[i] = 0.0;
        for (int x = 0; x < 14; x++)
            vecOut[i] -= (double)pcmBuf[x - i] * (double)pcmBuf[x];
    }
}

static inline void OuterProductMerge(tvec mtxOut[3], const short pcmBuf[14]) {
    for (int x = 1; x <= 2; x++)
        for (int y = 1; y <= 2; y++) {
            mtxOut[x][y] = 0.0;
            for (int z = 0; z < 14; z++)
                mtxOut[x][y] += (double)pcmBuf[z - x] * (double)pcmBuf[z - y];
        }
}

static bool AnalyzeRanges(tvec mtx[3], int *vecIdxsOut) {
    double recips[3];
    for (int x = 1; x <= 2; x++) {
        double val = MAX(fabs(mtx[x][1]), fabs(mtx[x][2]));
        if (val < DBL_EPSILON) return true;
        recips[x] = 1.0 / val;
    }
    int maxIndex = 0;
    for (int i = 1; i <= 2; i++) {
        for (int x = 1; x < i; x++) {
            double tmp = mtx[x][i];
            for (int y = 1; y < x; y++) tmp -= mtx[x][y] * mtx[y][i];
            mtx[x][i] = tmp;
        }
        double val = 0.0;
        for (int x = i; x <= 2; x++) {
            double tmp = mtx[x][i];
            for (int y = 1; y < i; y++) tmp -= mtx[x][y] * mtx[y][i];
            mtx[x][i] = tmp;
            double scaled = fabs(tmp) * recips[x];
            if (scaled >= val) { val = scaled; maxIndex = x; }
        }
        if (maxIndex != i) {
            for (int y = 1; y <= 2; y++) {
                double tmp = mtx[maxIndex][y];
                mtx[maxIndex][y] = mtx[i][y];
                mtx[i][y] = tmp;
            }
            recips[maxIndex] = recips[i];
        }
        vecIdxsOut[i] = maxIndex;
        if (mtx[i][i] == 0.0) return true;
        if (i != 2) {
            double inv = 1.0 / mtx[i][i];
            for (int x = i + 1; x <= 2; x++) mtx[x][i] *= inv;
        }
    }
    double mn = 1.0e10, mx = 0.0;
    for (int i = 1; i <= 2; i++) {
        double tmp = fabs(mtx[i][i]);
        if (tmp < mn) mn = tmp;
        if (tmp > mx) mx = tmp;
    }
    return (mn / mx < 1.0e-10);
}

static void BidirectionalFilter(tvec mtx[3], const int *vecIdxs, tvec vecOut) {
    for (int i = 1, x = 0; i <= 2; i++) {
        int index = vecIdxs[i];
        double tmp = vecOut[index];
        vecOut[index] = vecOut[i];
        if (x != 0)
            for (int y = x; y <= i - 1; y++) tmp -= vecOut[y] * mtx[i][y];
        else if (tmp != 0.0)
            x = i;
        vecOut[i] = tmp;
    }
    for (int i = 2; i > 0; i--) {
        double tmp = vecOut[i];
        for (int y = i + 1; y <= 2; y++) tmp -= vecOut[y] * mtx[i][y];
        vecOut[i] = tmp / mtx[i][i];
    }
    vecOut[0] = 1.0;
}

static bool QuadraticMerge(tvec inOutVec) {
    double v2 = inOutVec[2];
    double tmp = 1.0 - (v2 * v2);
    if (tmp == 0.0) return true;
    double v0 = (inOutVec[0] - (v2 * v2)) / tmp;
    double v1 = (inOutVec[1] - (inOutVec[1] * v2)) / tmp;
    inOutVec[0] = v0;
    inOutVec[1] = v1;
    return fabs(v1) > 1.0;
}

static void FinishRecord(tvec in, tvec out) {
    for (int z = 1; z <= 2; z++) {
        if (in[z] >= 1.0) in[z] = 0.9999999999;
        else if (in[z] <= -1.0) in[z] = -0.9999999999;
    }
    out[0] = 1.0;
    out[1] = (in[2] * in[1]) + in[1];
    out[2] = in[2];
}

static void MatrixFilter(tvec src, tvec dst) {
    tvec mtx[3];
    mtx[2][0] = 1.0;
    for (int i = 1; i <= 2; i++) mtx[2][i] = -src[i];
    for (int i = 2; i > 0; i--) {
        double val = 1.0 - (mtx[i][i] * mtx[i][i]);
        for (int y = 1; y <= i; y++)
            mtx[i - 1][y] = ((mtx[i][i] * mtx[i][y]) + mtx[i][y]) / val;
    }
    dst[0] = 1.0;
    for (int i = 1; i <= 2; i++) {
        dst[i] = 0.0;
        for (int y = 1; y <= i; y++) dst[i] += mtx[i][y] * dst[i - y];
    }
}

static void MergeFinishRecord(tvec src, tvec dst) {
    tvec tmp;
    double val = src[0];
    dst[0] = 1.0;
    for (int i = 1; i <= 2; i++) {
        double v2 = 0.0;
        for (int y = 1; y < i; y++) v2 += dst[y] * src[i - y];
        dst[i] = (val > 0.0) ? -(v2 + src[i]) / val : 0.0;
        tmp[i] = dst[i];
        for (int y = 1; y < i; y++) dst[y] += dst[i] * dst[i - y];
        val *= 1.0 - (dst[i] * dst[i]);
    }
    FinishRecord(tmp, dst);
}

static double ContrastVectors(tvec s1, tvec s2) {
    double val = (s2[2] * s2[1] - s2[1]) / (1.0 - s2[2] * s2[2]);
    double val1 = s1[0] * s1[0] + s1[1] * s1[1] + s1[2] * s1[2];
    double val2 = s1[0] * s1[1] + s1[1] * s1[2];
    double val3 = s1[0] * s1[2];
    return val1 + (2.0 * val * val2) + (2.0 * (-s2[1] * val - s2[2]) * val3);
}

static void FilterRecordsHQ(tvec vecBest[8], int exp, tvec records[], const double *weights, int recordCount, int iters) {
    tvec bufferList[8];
    double weightSum[8];
    tvec buffer2;
    for (int x = 0; x < iters; x++) {
        for (int y = 0; y < exp; y++) {
            weightSum[y] = 0.0;
            for (int i = 0; i <= 2; i++) bufferList[y][i] = 0.0;
        }
        for (int z = 0; z < recordCount; z++) {
            int index = 0;
            double value = 1.0e30;
            for (int i = 0; i < exp; i++) {
                double tv = ContrastVectors(vecBest[i], records[z]);
                if (tv < value) { value = tv; index = i; }
            }
            double w = weights[z];
            weightSum[index] += w;
            MatrixFilter(records[z], buffer2);
            for (int i = 0; i <= 2; i++) bufferList[index][i] += buffer2[i] * w;
        }
        for (int i = 0; i < exp; i++)
            if (weightSum[i] > 0.0)
                for (int y = 0; y <= 2; y++) bufferList[i][y] /= weightSum[i];
        for (int i = 0; i < exp; i++)
            if (weightSum[i] > 0.0)
                MergeFinishRecord(bufferList[i], vecBest[i]);
    }
}

static void DSPCorrelateCoefsHQ(const int16_t *source, int samples, int16_t coefsOut[16]) {
    int numFrames = (samples + 13) / 14;
    short *blockBuffer = (short *)calloc(sizeof(short), 0x3800);
    short pcmHistBuffer[2][14];
    memset(pcmHistBuffer, 0, sizeof(pcmHistBuffer));

    tvec vec1, vec2, mtx[3], vecBest[8];
    int vecIdxs[3];
    tvec *records = (tvec *)calloc(sizeof(tvec), (size_t)numFrames * 2 + 16);
    double *weights = (double *)calloc(sizeof(double), (size_t)numFrames * 2 + 16);
    int recordCount = 0;

    const int16_t *src = source;
    for (int rem = samples; rem > 0;) {
        int frameSamples;
        if (rem > 0x3800) {
            frameSamples = 0x3800;
            rem -= 0x3800;
        } else {
            frameSamples = rem;
            for (int z = 0; z < 14 && z + frameSamples < 0x3800; z++)
                blockBuffer[frameSamples + z] = 0;
            rem = 0;
        }
        memcpy(blockBuffer, src, (size_t)frameSamples * sizeof(short));
        src += frameSamples;

        for (int i = 0; i < frameSamples;) {
            for (int z = 0; z < 14; z++) pcmHistBuffer[0][z] = pcmHistBuffer[1][z];
            for (int z = 0; z < 14; z++) pcmHistBuffer[1][z] = blockBuffer[i++];
            InnerProductMerge(vec1, pcmHistBuffer[1]);
            double e = fabs(vec1[0]);
            if (e > 10.0) {
                OuterProductMerge(mtx, pcmHistBuffer[1]);
                if (!AnalyzeRanges(mtx, vecIdxs)) {
                    BidirectionalFilter(mtx, vecIdxs, vec1);
                    if (!QuadraticMerge(vec1)) {
                        FinishRecord(vec1, records[recordCount]);
                        /* Mild sqrt-energy weighting emphasizes louder audible frames while
                           still giving quieter tails dedicated predictors. */
                        weights[recordCount] = sqrt(e);
                        recordCount++;
                    }
                }
            }
        }
    }

    if (!recordCount) {
        memset(coefsOut, 0, 16 * sizeof(int16_t));
        free(records); free(weights); free(blockBuffer);
        return;
    }

    vec1[0] = 1.0; vec1[1] = 0.0; vec1[2] = 0.0;
    double wtot = 0.0;
    for (int z = 0; z < recordCount; z++) {
        MatrixFilter(records[z], vecBest[0]);
        double w = weights[z];
        wtot += w;
        for (int y = 1; y <= 2; y++) vec1[y] += vecBest[0][y] * w;
    }
    for (int y = 1; y <= 2; y++) vec1[y] /= wtot;
    MergeFinishRecord(vec1, vecBest[0]);

    int exp = 1;
    for (int w = 0; w < 3; w++) {
        vec2[0] = 0.0; vec2[1] = -1.0; vec2[2] = 0.0;
        for (int i = 0; i < exp; i++)
            for (int y = 0; y <= 2; y++)
                vecBest[exp + i][y] = (0.01 * vec2[y]) + vecBest[i][y];
        exp <<= 1;
        FilterRecordsHQ(vecBest, exp, records, weights, recordCount, (w == 2) ? 16 : 6);
    }

    for (int z = 0; z < 8; z++) {
        double d1 = -vecBest[z][1] * 2048.0;
        coefsOut[z * 2] = (d1 > 32767.0) ? 32767 : (d1 < -32768.0) ? -32768 : (int16_t)llround(d1);
        double d2 = -vecBest[z][2] * 2048.0;
        coefsOut[z * 2 + 1] = (d2 > 32767.0) ? 32767 : (d2 < -32768.0) ? -32768 : (int16_t)llround(d2);
    }

    free(records);
    free(weights);
    free(blockBuffer);
}

static inline int16_t decode_sample(int nib, int scale, int c1, int c2, int h0, int h1) {
    int pred = c1 * h0 + c2 * h1;
    int v = ((nib * (2048 << scale)) + pred + 1024) >> 11;
    if (v > 32767) v = 32767;
    if (v < -32768) v = -32768;
    return (int16_t)v;
}

typedef struct {
    int16_t h0, h1;
    int64_t err;
    int8_t nibs[14];
} BeamState;

static double eval_greedy(const int16_t *target, int n, int16_t h0, int16_t h1,
                          int c1, int c2, int scale, int8_t out_nibs[14],
                          int16_t *end_h0, int16_t *end_h1) {
    double err = 0.0;
    int step = 1 << scale;
    for (int s = 0; s < n; s++) {
        int pred = c1 * h0 + c2 * h1;
        int resid = ((int)target[s] << 11) - pred;
        /* Nearest integer nibble */
        double nf = (double)resid / (double)(2048 << scale);
        int nib = (int)llround(nf);
        if (nib < -8) nib = -8;
        if (nib > 7) nib = 7;
        /* Check nib-1 and nib+1 locally in case clamping/rounding prefers neighbor */
        int16_t best_v = decode_sample(nib, scale, c1, c2, h0, h1);
        int best_nib = nib;
        int best_d = abs((int)target[s] - (int)best_v);
        if (nib > -8) {
            int16_t v = decode_sample(nib - 1, scale, c1, c2, h0, h1);
            int d = abs((int)target[s] - (int)v);
            if (d < best_d) { best_d = d; best_v = v; best_nib = nib - 1; }
        }
        if (nib < 7) {
            int16_t v = decode_sample(nib + 1, scale, c1, c2, h0, h1);
            int d = abs((int)target[s] - (int)v);
            if (d < best_d) { best_d = d; best_v = v; best_nib = nib + 1; }
        }
        out_nibs[s] = (int8_t)best_nib;
        err += (double)best_d * (double)best_d;
        h1 = h0;
        h0 = best_v;
    }
    (void)step;
    *end_h0 = h0;
    *end_h1 = h1;
    return err;
}

#define BEAM_W 16

static int64_t eval_beam(const int16_t *target, int n, int16_t init_h0, int16_t init_h1,
                         int c1, int c2, int scale, int8_t out_nibs[14],
                         int16_t *end_h0, int16_t *end_h1) {
    BeamState cur[BEAM_W];
    BeamState nxt[BEAM_W * 3];
    int cur_n = 1;
    cur[0].h0 = init_h0;
    cur[0].h1 = init_h1;
    cur[0].err = 0;

    for (int s = 0; s < n; s++) {
        int nxt_n = 0;
        int t = target[s];
        for (int b = 0; b < cur_n; b++) {
            int h0 = cur[b].h0;
            int h1 = cur[b].h1;
            int pred = c1 * h0 + c2 * h1;
            int resid = (t << 11) - pred;
            int nib0 = (int)llround((double)resid / (double)(2048 << scale));
            if (nib0 < -8) nib0 = -8;
            if (nib0 > 7) nib0 = 7;

            int cand[3];
            int nc = 0;
            cand[nc++] = nib0;
            if (nib0 > -8) cand[nc++] = nib0 - 1;
            if (nib0 < 7) cand[nc++] = nib0 + 1;

            for (int k = 0; k < nc; k++) {
                int nib = cand[k];
                int16_t v = decode_sample(nib, scale, c1, c2, h0, h1);
                int64_t diff = (int64_t)t - (int64_t)v;
                int64_t ne = cur[b].err + diff * diff;
                BeamState st = cur[b];
                st.h1 = (int16_t)h0;
                st.h0 = v;
                st.err = ne;
                st.nibs[s] = (int8_t)nib;
                nxt[nxt_n++] = st;
            }
        }
        /* Partial selection sort to keep top BEAM_W unique (h0, h1) states */
        cur_n = 0;
        for (int k = 0; k < nxt_n && cur_n < BEAM_W; k++) {
            int best = k;
            for (int j = k + 1; j < nxt_n; j++) {
                if (nxt[j].err < nxt[best].err) best = j;
            }
            if (best != k) {
                BeamState tmp = nxt[k]; nxt[k] = nxt[best]; nxt[best] = tmp;
            }
            /* Deduplicate identical (h0, h1) history states */
            bool dup = false;
            for (int m = 0; m < cur_n; m++) {
                if (cur[m].h0 == nxt[k].h0 && cur[m].h1 == nxt[k].h1) { dup = true; break; }
            }
            if (!dup) cur[cur_n++] = nxt[k];
        }
    }

    memcpy(out_nibs, cur[0].nibs, (size_t)n);
    for (int s = n; s < 14; s++) out_nibs[s] = 0;
    *end_h0 = cur[0].h0;
    *end_h1 = cur[0].h1;
    return cur[0].err;
}

typedef struct {
    int ci;
    int scale;
    double err;
} Cand;

__declspec(dllexport) int ms_dsp_encode_hq(const int16_t *pcm, int count,
                                           int16_t coefs[16], uint8_t *out) {
    if (!pcm || !coefs || !out || count < 1 || count > 48000 * 60) return -1;
    memset(coefs, 0, 32);
    int energetic = 0;
    for (int i = 0; i < count; i++) {
        if (pcm[i] > 16 || pcm[i] < -16) { energetic = 1; break; }
    }
    if (count >= 28 && energetic) DSPCorrelateCoefsHQ(pcm, count, coefs);

    int16_t h0 = 0, h1 = 0;
    for (int i = 0; i < count; i += 14) {
        int n = (count - i < 14) ? (count - i) : 14;
        Cand cands[104];
        int nc = 0;
        int8_t tmp_nibs[14];
        int16_t th0, th1;
        for (int ci = 0; ci < 8; ci++) {
            int c1 = coefs[ci * 2], c2 = coefs[ci * 2 + 1];
            for (int sc = 0; sc <= 12; sc++) {
                double e = eval_greedy(pcm + i, n, h0, h1, c1, c2, sc, tmp_nibs, &th0, &th1);
                cands[nc].ci = ci;
                cands[nc].scale = sc;
                cands[nc].err = e;
                nc++;
            }
        }
        /* Pick top 12 (ci, scale) candidates by greedy MSE, then refine with width-16 beam search */
        int top_k = 12;
        for (int k = 0; k < top_k; k++) {
            int best = k;
            for (int j = k + 1; j < nc; j++) {
                if (cands[j].err < cands[best].err) best = j;
            }
            if (best != k) { Cand t = cands[k]; cands[k] = cands[best]; cands[best] = t; }
        }

        int64_t best_err = INT64_MAX;
        int best_ci = 0, best_sc = 0;
        int8_t best_nibs[14] = {0};
        int16_t best_h0 = h0, best_h1 = h1;

        for (int k = 0; k < top_k; k++) {
            int ci = cands[k].ci;
            int sc = cands[k].scale;
            int c1 = coefs[ci * 2], c2 = coefs[ci * 2 + 1];
            int8_t nibs[14];
            int16_t eh0, eh1;
            int64_t e = eval_beam(pcm + i, n, h0, h1, c1, c2, sc, nibs, &eh0, &eh1);
            if (e < best_err) {
                best_err = e;
                best_ci = ci;
                best_sc = sc;
                memcpy(best_nibs, nibs, 14);
                best_h0 = eh0;
                best_h1 = eh1;
            }
        }

        h0 = best_h0;
        h1 = best_h1;

        uint8_t *dst = out + (i / 14) * 8;
        dst[0] = (uint8_t)((best_ci << 4) | (best_sc & 0xF));
        for (int y = 0; y < 7; y++) {
            dst[y + 1] = (uint8_t)(((best_nibs[y * 2] & 0xF) << 4) | (best_nibs[y * 2 + 1] & 0xF));
        }
    }
    return 0;
}
