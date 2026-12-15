#include "lpf.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void biquad_reset(LpfBiquad *b)
{
    b->x1 = b->x2 = b->y1 = b->y2 = 0.0f;
}

/* RBJ constant-Q notch (band-stop). Deep cut at fc, unity elsewhere. */
static void biquad_set_notch(LpfBiquad *b, float fs, float fc, float q)
{
    if (fc < 20.0f)
        fc = 20.0f;
    if (fc > fs * 0.45f)
        fc = fs * 0.45f;
    if (q < 0.5f)
        q = 0.5f;
    if (q > 30.0f)
        q = 30.0f;
    const float w0 = 2.0f * (float)M_PI * fc / fs;
    const float cosw = cosf(w0);
    const float sinw = sinf(w0);
    const float alpha = sinw / (2.0f * q);
    const float a0 = 1.0f + alpha;
    b->b0 = 1.0f / a0;
    b->b1 = (-2.0f * cosw) / a0;
    b->b2 = 1.0f / a0;
    b->a1 = (-2.0f * cosw) / a0;
    b->a2 = (1.0f - alpha) / a0;
    biquad_reset(b);
}

void lpf_reset(LpfState *st)
{
    for (unsigned c = 0; c < st->channels; ++c)
        for (unsigned s = 0; s < st->stages; ++s)
            biquad_reset(&st->bq[c][s]);
}

void lpf_init(LpfState *st, unsigned channels, unsigned rate, float freq_hz, float q)
{
    memset(st, 0, sizeof(*st));
    if (channels > LPF_MAX_CH)
        channels = LPF_MAX_CH;
    if (freq_hz <= 0.0f)
        freq_hz = 2000.0f;
    if (q <= 0.0f)
        q = 5.0f;
    st->channels = channels;
    st->rate = rate;
    st->freq_hz = freq_hz;
    st->q = q;

    float freqs[LPF_STAGES];
    freqs[0] = freq_hz;
    freqs[1] = freq_hz * 2.0f;
    unsigned stages = 1;
    if (freqs[1] < (float)rate * 0.45f)
        stages = 2;
    st->stages = stages;

    for (unsigned c = 0; c < channels; ++c)
    {
        for (unsigned s = 0; s < stages; ++s)
            biquad_set_notch(&st->bq[c][s], (float)rate, freqs[s], q);
    }
}

float lpf_tick(LpfState *st, unsigned channel, float x)
{
    LpfBiquad *b = st->bq[channel];
    for (unsigned s = 0; s < st->stages; ++s)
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
