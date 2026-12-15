#include "lpf.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float rms_gain(float freq, float fs, float cutoff, unsigned settle, unsigned measure)
{
    LpfState st;
    lpf_init(&st, 1, (unsigned)fs, cutoff);
    double acc = 0.0;
    double acc_in = 0.0;
    for (unsigned i = 0; i < settle + measure; ++i)
    {
        float x = sinf(2.0f * (float)M_PI * freq * (float)i / fs);
        float y = lpf_tick(&st, 0, x);
        if (i >= settle)
        {
            acc += (double)y * (double)y;
            acc_in += (double)x * (double)x;
        }
    }
    float in_rms = sqrtf((float)(acc_in / measure));
    float out_rms = sqrtf((float)(acc / measure));
    return out_rms / in_rms;
}

static int expect_db(const char *name, float gain, float min_db, float max_db)
{
    float db = 20.0f * log10f(gain < 1e-8f ? 1e-8f : gain);
    int ok = db >= min_db && db <= max_db;
    printf("  %-12s  gain=%.4f  %6.2f dB  (expect %.1f .. %.1f)  %s\n",
           name, gain, db, min_db, max_db, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

int main(void)
{
    const float fs = 48000.0f;
    const float fc = 1000.0f;
    const unsigned settle = 4800;
    const unsigned measure = 4800;
    int fails = 0;

    printf("4th-order Butterworth LPF  fc=%.0f  fs=%.0f\n", fc, fs);
    fails += expect_db("100 Hz", rms_gain(100.0f, fs, fc, settle, measure), -0.5f, 0.2f);
    fails += expect_db("400 Hz", rms_gain(400.0f, fs, fc, settle, measure), -1.5f, 0.2f);
    fails += expect_db("1 kHz", rms_gain(1000.0f, fs, fc, settle, measure), -4.0f, -2.0f);
    fails += expect_db("2 kHz", rms_gain(2000.0f, fs, fc, settle, measure), -28.0f, -20.0f);
    fails += expect_db("4 kHz", rms_gain(4000.0f, fs, fc, settle, measure), -55.0f, -40.0f);

    if (fails)
    {
        fprintf(stderr, "%d check(s) failed\n", fails);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
