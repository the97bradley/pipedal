#include "lpf.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* 4th-order Butterworth: two cascaded 2nd-order sections. */
static const float kButterQ[LPF_STAGES] = {0.541196100146f, 1.306562964876f};

static void biquad_reset(LpfBiquad *b)
{
    b->x1 = b->x2 = b->y1 = b->y2 = 0.0f;
}

static void biquad_set_lpf(LpfBiquad *b, float fs, float fc, float q)
{
    if (fc < 20.0f)
        fc = 20.0f;
    if (fc > fs * 0.45f)
        fc = fs * 0.45f;
    const float w0 = 2.0f * (float)M_PI * fc / fs;
    const float cosw = cosf(w0);
    const float sinw = sinf(w0);
    const float alpha = sinw / (2.0f * q);
    const float a0 = 1.0f + alpha;
    b->b0 = ((1.0f - cosw) * 0.5f) / a0;
    b->b1 = (1.0f - cosw) / a0;
    b->b2 = ((1.0f - cosw) * 0.5f) / a0;
    b->a1 = (-2.0f * cosw) / a0;
    b->a2 = (1.0f - alpha) / a0;
    biquad_reset(b);
}

void lpf_init(LpfState *st, unsigned channels, unsigned rate, float cutoff_hz)
{
    memset(st, 0, sizeof(*st));
    if (channels > LPF_MAX_CH)
        channels = LPF_MAX_CH;
    st->channels = channels;
    st->rate = rate;
    st->cutoff_hz = cutoff_hz;
    for (unsigned c = 0; c < channels; ++c)
    {
        for (int s = 0; s < LPF_STAGES; ++s)
            biquad_set_lpf(&st->bq[c][s], (float)rate, cutoff_hz, kButterQ[s]);
    }
}

float lpf_tick(LpfState *st, unsigned channel, float x)
{
    LpfBiquad *b = st->bq[channel];
    for (int s = 0; s < LPF_STAGES; ++s)
    {
        float y = b[s].b0 * x + b[s].b1 * b[s].x1 + b[s].b2 * b[s].x2 - b[s].a1 * b[s].y1 - b[s].a2 * b[s].y2;
        b[s].x2 = b[s].x1;
        b[s].x1 = x;
        b[s].y2 = b[s].y1;
        b[s].y1 = y;
        x = y;
    }
    return x;
}

void lpf_process(LpfState *st, float **channels, unsigned frames)
{
    for (unsigned c = 0; c < st->channels; ++c)
    {
        float *p = channels[c];
        for (unsigned i = 0; i < frames; ++i)
            p[i] = lpf_tick(st, c, p[i]);
    }
}
