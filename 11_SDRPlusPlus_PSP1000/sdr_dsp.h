#ifndef SDR_DSP_H
#define SDR_DSP_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

typedef enum { DEMOD_WFM=0, DEMOD_NFM, DEMOD_AM, DEMOD_USB, DEMOD_LSB, DEMOD_CW, DEMOD_COUNT } DemodMode;
static const char *DEMOD_NAMES[DEMOD_COUNT] = { "WFM (UKW)", "NFM (Funk)", "AM (Flug/MW)", "USB (SSB)", "LSB (SSB)", "CW (Morse)" };
static const int DEMOD_BW_HZ[DEMOD_COUNT] = { 180000, 12500, 10000, 2800, 2800, 600 };

#define FFT_SIZE 256

typedef struct {
    float cos_tbl[FFT_SIZE/2] __attribute__((aligned(16)));
    float sin_tbl[FFT_SIZE/2] __attribute__((aligned(16)));
    float win[FFT_SIZE] __attribute__((aligned(16)));
    float prev_i, prev_q, dc_i, dc_q, agc_gain, deemph_state, bfo_phase;
    float lp1, lp2, notch_z1, notch_z2;
} SdrDspState;

static inline void vfpu_mul4(float *dst, const float *a, const float *b) {
    __asm__ volatile (
        "lv.q   C000, 0(%1)\n"
        "lv.q   C010, 0(%2)\n"
        "vmul.q C020, C000, C010\n"
        "sv.q   C020, 0(%0)\n"
        : : "r"(dst), "r"(a), "r"(b) : "memory"
    );
}

static inline void vfpu_mag2_4(float *dst, const float *re, const float *im) {
    __asm__ volatile (
        "lv.q   C000, 0(%1)\n"
        "lv.q   C010, 0(%2)\n"
        "vmul.q C000, C000, C000\n"
        "vmul.q C010, C010, C010\n"
        "vadd.q C020, C000, C010\n"
        "sv.q   C020, 0(%0)\n"
        : : "r"(dst), "r"(re), "r"(im) : "memory"
    );
}

static void sdr_dsp_init(SdrDspState *st) {
    memset(st, 0, sizeof(*st));
    st->agc_gain = 1.0f;
    for (int i = 0; i < FFT_SIZE/2; ++i) {
        float a = -2.0f * M_PI * (float)i / (float)FFT_SIZE;
        st->cos_tbl[i] = cosf(a);
        st->sin_tbl[i] = sinf(a);
    }
    for (int i = 0; i < FFT_SIZE; ++i) {
        float a = 2.0f * M_PI * (float)i / (float)(FFT_SIZE - 1);
        st->win[i] = 0.35875f - 0.48829f*cosf(a) + 0.14128f*cosf(2.0f*a) - 0.01168f*cosf(3.0f*a);
    }
}

static void sdr_fft256(SdrDspState *st, float *re, float *im) {
    int j = 0;
    for (int i = 0; i < FFT_SIZE; ++i) {
        if (i < j) { float tr=re[i]; re[i]=re[j]; re[j]=tr; float ti=im[i]; im[i]=im[j]; im[j]=ti; }
        int m = FFT_SIZE >> 1; while (m >= 1 && j >= m) { j -= m; m >>= 1; } j += m;
    }
    for (int s = 1; s <= 8; ++s) {
        int m = 1 << s, half = m >> 1, step = FFT_SIZE / m;
        for (int k = 0; k < FFT_SIZE; k += m) {
            for (int n = 0; n < half; ++n) {
                int idx = n * step, i1 = k + n, i2 = i1 + half;
                float wr = st->cos_tbl[idx], wi = st->sin_tbl[idx];
                float tr = wr*re[i2] - wi*im[i2], ti = wr*im[i2] + wi*re[i2];
                re[i2] = re[i1] - tr; im[i2] = im[i1] - ti; re[i1] += tr; im[i1] += ti;
            }
        }
    }
}

static int sdr_demodulate_u8(SdrDspState *st, const uint8_t *iq, int num_pairs, DemodMode mode, int squelch_db, float *spec_db_out, int16_t *pcm_out) {
    float re[FFT_SIZE] __attribute__((aligned(16)));
    float im[FFT_SIZE] __attribute__((aligned(16)));
    float mag2[FFT_SIZE] __attribute__((aligned(16)));
    int fft_n = (num_pairs < FFT_SIZE) ? num_pairs : FFT_SIZE;

    for (int i = 0; i < fft_n; ++i) {
        re[i] = ((float)iq[i*2] - 127.5f) * (1.0f / 128.0f);
        im[i] = ((float)iq[i*2+1] - 127.5f) * (1.0f / 128.0f);
    }
    for (int i = fft_n; i < FFT_SIZE; ++i) { re[i] = 0.0f; im[i] = 0.0f; }

    for (int i = 0; i < FFT_SIZE; i += 4) {
        vfpu_mul4(&re[i], &re[i], &st->win[i]);
        vfpu_mul4(&im[i], &im[i], &st->win[i]);
    }
    sdr_fft256(st, re, im);
    for (int i = 0; i < FFT_SIZE; i += 4) vfpu_mag2_4(&mag2[i], &re[i], &im[i]);

    float peak_db = -120.0f;
    for (int b = 0; b < FFT_SIZE; ++b) {
        int sb = (b + FFT_SIZE/2) & (FFT_SIZE - 1);
        float db = 10.0f * log10f(mag2[sb] + 1e-12f) - 24.0f;
        if (db < -110.0f) db = -110.0f; if (db > 0.0f) db = 0.0f;
        spec_db_out[b] = db;
        if (db > peak_db) peak_db = db;
    }

    int muted = (peak_db < (float)squelch_db);
    /* Zweistufiger IIR-Tiefpass-Koeffizient (WFM breit, Sprachmodi schmal & rauscharm) */
    float alpha = (mode == DEMOD_WFM) ? 0.62f : ((mode == DEMOD_CW) ? 0.22f : 0.36f);

    for (int i = 0; i < num_pairs; ++i) {
        float fi = ((float)iq[i*2] - 127.5f) * (1.0f / 128.0f);
        float fq = ((float)iq[i*2+1] - 127.5f) * (1.0f / 128.0f);
        st->dc_i = 0.995f*st->dc_i + 0.005f*fi;
        st->dc_q = 0.995f*st->dc_q + 0.005f*fq;
        fi -= st->dc_i; fq -= st->dc_q;
        float smp = 0.0f;
        if (!muted) {
            if (mode == DEMOD_WFM || mode == DEMOD_NFM) {
                float dot = fi*st->prev_i + fq*st->prev_q, crs = fq*st->prev_i - fi*st->prev_q;
                smp = atan2f(crs, dot + 1e-9f) * (mode == DEMOD_WFM ? 0.35f : 0.68f);
                st->deemph_state = st->deemph_state*0.75f + smp*0.25f;
                smp = st->deemph_state;
            } else if (mode == DEMOD_AM) {
                float env = sqrtf(fi*fi + fq*fq);
                st->agc_gain = st->agc_gain*0.99f + (0.35f / (env + 0.02f))*0.01f;
                smp = (env * st->agc_gain) - 0.35f;
            } else {
                float bf = (mode == DEMOD_CW) ? 700.0f : 1200.0f;
                st->bfo_phase += 2.0f * M_PI * bf / 22050.0f;
                if (st->bfo_phase > 2.0f * M_PI) st->bfo_phase -= 2.0f * M_PI;
                smp = (fi*cosf(st->bfo_phase) + (mode == DEMOD_LSB ? -1.0f : 1.0f)*fq*sinf(st->bfo_phase)) * 1.8f;
            }
        }
        st->prev_i = fi; st->prev_q = fq;

        /* 2-poliger IIR-Audio-Rauschfilter */
        st->lp1 += alpha * (smp - st->lp1);
        st->lp2 += alpha * (st->lp1 - st->lp2);
        float n_in = st->lp2;
        float out_s = n_in - 1.85f * st->notch_z1 + 0.92f * st->notch_z2;
        st->notch_z2 = st->notch_z1; st->notch_z1 = n_in * 0.5f;

        if (out_s > 0.95f) out_s = 0.95f;
        if (out_s < -0.95f) out_s = -0.95f;
        pcm_out[i] = (int16_t)(out_s * 30000.0f);
    }
    return (int)peak_db;
}
#endif
