#pragma once

#define LPF_MAX_CH 8
#define LPF_STAGES 2

typedef struct {
    float b0, b1, b2, a1, a2;
    float x1, x2, y1, y2;
} LpfBiquad;

typedef struct {
    LpfBiquad bq[LPF_MAX_CH][LPF_STAGES];
    unsigned channels;
    unsigned rate;
    unsigned stages;
    float freq_hz;
    float q;
} LpfState;

/* Two cascaded notches: freq_hz and 2*freq_hz (EMI fundamental + harmonic). */
void lpf_init(LpfState *st, unsigned channels, unsigned rate, float freq_hz, float q);
void lpf_reset(LpfState *st);
float lpf_tick(LpfState *st, unsigned channel, float x);
void lpf_process(LpfState *st, float **channels, unsigned frames);
