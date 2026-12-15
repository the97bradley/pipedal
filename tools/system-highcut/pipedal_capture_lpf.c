/*
 * LD_PRELOAD capture notch for PiPedal.
 *
 * Interposes snd_pcm_readi() and applies narrow notches at freq and 2*freq
 * (the EMI whistle / high-B band). Independent of pedalboard presets.
 *
 * PIPEDAL_NOTCH_HZ  center Hz (default 2000). 0 disables.
 * PIPEDAL_NOTCH_Q   width (default 5). Higher = narrower.
 * PIPEDAL_EQ_FLAG   bypass file (default /run/pipedal-eq/flag).
 *                   Write "off" to bypass without restarting pipedald.
 */
#define _GNU_SOURCE
#include "lpf.h"

#include <alsa/asoundlib.h>
#include <dlfcn.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static snd_pcm_sframes_t (*real_readi)(snd_pcm_t *, void *, snd_pcm_uframes_t) = NULL;
static pthread_mutex_t init_lock = PTHREAD_MUTEX_INITIALIZER;
static float g_notch_hz = 2000.0f;
static float g_notch_q = 5.0f;
static int g_disabled = 0;
static int g_bypass = 0;
static const char *g_flag_path = "/run/pipedal-eq/flag";
static unsigned g_flag_checks = 0;

static LpfState g_lpf;
static unsigned g_ch = 0;
static snd_pcm_format_t g_fmt = SND_PCM_FORMAT_UNKNOWN;
static snd_pcm_t *g_pcm = NULL;
static int g_ready = 0;

static void rebuild(snd_pcm_t *pcm)
{
    snd_pcm_hw_params_t *hp;
    snd_pcm_hw_params_alloca(&hp);
    if (snd_pcm_hw_params_current(pcm, hp) < 0)
        return;

    snd_pcm_format_t fmt = SND_PCM_FORMAT_UNKNOWN;
    unsigned ch = 0, rate = 0;
    int dir = 0;
    snd_pcm_hw_params_get_format(hp, &fmt);
    snd_pcm_hw_params_get_channels(hp, &ch);
    snd_pcm_hw_params_get_rate(hp, &rate, &dir);

    if (ch == 0 || ch > LPF_MAX_CH || rate < 8000)
        return;

    g_pcm = pcm;
    g_fmt = fmt;
    g_ch = ch;
    lpf_init(&g_lpf, ch, rate, g_notch_hz, g_notch_q);
    g_ready = 1;
    fprintf(stderr, "pipedal-system-eq: %u ch, %u Hz, format %s, notch %.0f + %.0f Hz Q=%.1f\n",
            ch, rate, snd_pcm_format_name(fmt), g_notch_hz, g_notch_hz * 2.0f, g_notch_q);
}

static void ensure_init(void)
{
    if (real_readi)
        return;
    pthread_mutex_lock(&init_lock);
    if (!real_readi)
    {
        real_readi = (snd_pcm_sframes_t(*)(snd_pcm_t *, void *, snd_pcm_uframes_t))dlsym(RTLD_NEXT, "snd_pcm_readi");
        const char *env = getenv("PIPEDAL_NOTCH_HZ");
        if (env && env[0])
        {
            char *end = NULL;
            float hz = strtof(env, &end);
            if (end != env)
                g_notch_hz = hz;
        }
        env = getenv("PIPEDAL_NOTCH_Q");
        if (env && env[0])
        {
            char *end = NULL;
            float q = strtof(env, &end);
            if (end != env)
                g_notch_q = q;
        }
        env = getenv("PIPEDAL_EQ_FLAG");
        if (env && env[0])
            g_flag_path = env;
        if (g_notch_hz <= 0.0f)
            g_disabled = 1;
        fprintf(stderr, "pipedal-system-eq: notch-bypass-v2  %.0f + %.0f Hz Q=%.1f flag=%s%s\n",
                g_notch_hz, g_notch_hz * 2.0f, g_notch_q, g_flag_path, g_disabled ? " [disabled]" : "");
    }
    pthread_mutex_unlock(&init_lock);
}

static void filter_buffer(void *buffer, snd_pcm_sframes_t n)
{
    const unsigned ch = g_ch;
    if (n <= 0 || ch == 0)
        return;

    switch (g_fmt)
    {
    case SND_PCM_FORMAT_FLOAT_LE:
    {
        float *p = (float *)buffer;
        for (snd_pcm_sframes_t i = 0; i < n; ++i)
            for (unsigned c = 0; c < ch; ++c)
            {
                *p = lpf_tick(&g_lpf, c, *p);
                ++p;
            }
        break;
    }
    case SND_PCM_FORMAT_S32_LE:
    {
        int32_t *p = (int32_t *)buffer;
        const float scale = 1.0f / 2147483648.0f;
        for (snd_pcm_sframes_t i = 0; i < n; ++i)
            for (unsigned c = 0; c < ch; ++c)
            {
                float y = lpf_tick(&g_lpf, c, (float)(*p) * scale);
                if (y > 0.999969f)
                    y = 0.999969f;
                if (y < -1.0f)
                    y = -1.0f;
                *p = (int32_t)lrintf(y * 2147483647.0f);
                ++p;
            }
        break;
    }
    case SND_PCM_FORMAT_S24_LE:
    {
        int32_t *p = (int32_t *)buffer;
        const float scale = 1.0f / 8388608.0f;
        for (snd_pcm_sframes_t i = 0; i < n; ++i)
            for (unsigned c = 0; c < ch; ++c)
            {
                int32_t v = *p;
                if (v & 0x800000)
                    v |= ~0xFFFFFF;
                float y = lpf_tick(&g_lpf, c, (float)v * scale);
                if (y > 0.999969f)
                    y = 0.999969f;
                if (y < -1.0f)
                    y = -1.0f;
                *p = ((int32_t)lrintf(y * 8388607.0f)) & 0xFFFFFF;
                ++p;
            }
        break;
    }
    case SND_PCM_FORMAT_S24_3LE:
    {
        uint8_t *p = (uint8_t *)buffer;
        const float scale = 1.0f / 8388608.0f;
        for (snd_pcm_sframes_t i = 0; i < n; ++i)
            for (unsigned c = 0; c < ch; ++c)
            {
                int32_t v = p[0] | (p[1] << 8) | (p[2] << 16);
                if (v & 0x800000)
                    v |= ~0xFFFFFF;
                float y = lpf_tick(&g_lpf, c, (float)v * scale);
                if (y > 0.999969f)
                    y = 0.999969f;
                if (y < -1.0f)
                    y = -1.0f;
                int32_t o = (int32_t)lrintf(y * 8388607.0f);
                p[0] = (uint8_t)o;
                p[1] = (uint8_t)(o >> 8);
                p[2] = (uint8_t)(o >> 16);
                p += 3;
            }
        break;
    }
    case SND_PCM_FORMAT_S16_LE:
    {
        int16_t *p = (int16_t *)buffer;
        const float scale = 1.0f / 32768.0f;
        for (snd_pcm_sframes_t i = 0; i < n; ++i)
            for (unsigned c = 0; c < ch; ++c)
            {
                float y = lpf_tick(&g_lpf, c, (float)(*p) * scale);
                if (y > 0.999969f)
                    y = 0.999969f;
                if (y < -1.0f)
                    y = -1.0f;
                *p = (int16_t)lrintf(y * 32767.0f);
                ++p;
            }
        break;
    }
    default:
        break;
    }
}

static int parse_bypass_word(const char *buf)
{
    if (buf[0] == '0' || buf[0] == 'n' || buf[0] == 'N')
        return 1;
    if (strncmp(buf, "off", 3) == 0 || strncmp(buf, "OFF", 3) == 0)
        return 1;
    if (strncmp(buf, "bypass", 6) == 0)
        return 1;
    return 0;
}

static int flag_says_bypass(void)
{
    char buf[16];
    FILE *f = fopen(g_flag_path, "r");
    if (!f)
        return 0;
    if (!fgets(buf, sizeof(buf), f))
    {
        fclose(f);
        return 0;
    }
    fclose(f);
    return parse_bypass_word(buf);
}

static void poll_bypass(void)
{
    if ((++g_flag_checks & 15) != 0)
        return;
    int bypass = flag_says_bypass();
    if (bypass && !g_bypass)
    {
        g_bypass = 1;
        fprintf(stderr, "pipedal-system-eq: BYPASS (filter off)\n");
    }
    else if (!bypass && g_bypass)
    {
        lpf_reset(&g_lpf);
        g_bypass = 0;
        fprintf(stderr, "pipedal-system-eq: ACTIVE (notch on)\n");
    }
}

snd_pcm_sframes_t snd_pcm_readi(snd_pcm_t *pcm, void *buffer, snd_pcm_uframes_t size)
{
    ensure_init();
    snd_pcm_sframes_t n = real_readi(pcm, buffer, size);
    if (g_disabled || n <= 0)
        return n;
    poll_bypass();
    if (g_bypass)
        return n;
    if (pcm != g_pcm || !g_ready)
        rebuild(pcm);
    if (g_ready)
        filter_buffer(buffer, n);
    return n;
}
