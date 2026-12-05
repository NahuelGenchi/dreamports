/*
 * Lock-free pull-based stereo audio ring buffer, linear resampler, and
 * bounded dynamic rate controller for the Dreamports native launcher.
 *
 * SPDX-License-Identifier: MIT
 */

#include "audio.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define DP_AUDIO_TARGET_SECONDS 0.050
#define DP_AUDIO_OVERRUN_SECONDS 0.200
#define DP_AUDIO_MAX_SKEW 0.005

static uint32_t pack_f32(float v) {
  uint32_t bits = 0;
  memcpy(&bits, &v, sizeof(bits));
  return bits;
}

static float unpack_f32(uint32_t bits) {
  float v = 0.0f;
  memcpy(&v, &bits, sizeof(v));
  return v;
}

static uint64_t pack_f64(double v) {
  uint64_t bits = 0;
  memcpy(&bits, &v, sizeof(bits));
  return bits;
}

static double unpack_f64(uint64_t bits) {
  double v = 0.0;
  memcpy(&v, &bits, sizeof(v));
  return v;
}

static uint64_t next_pow2_u64(uint64_t v) {
  uint64_t p = 1;
  while (p < v && p < (UINT64_C(1) << 62)) p <<= 1;
  return p;
}

int dp_audio_init(dp_audio *audio, double in_rate, double out_rate) {
  if (!audio) return 0;
  memset(audio, 0, sizeof(*audio));

  if (!(in_rate > 0.0) || !isfinite(in_rate)) in_rate = 48000.0;
  if (!(out_rate > 0.0) || !isfinite(out_rate)) out_rate = in_rate;

  uint64_t target = (uint64_t)llround(in_rate * DP_AUDIO_TARGET_SECONDS);
  if (target < 128) target = 128;

  uint64_t overrun = (uint64_t)ceil(in_rate * DP_AUDIO_OVERRUN_SECONDS);
  if (overrun < target * 2u) overrun = target * 2u;

  uint64_t min_cap = overrun * 4u;
  uint64_t one_sec = (uint64_t)ceil(in_rate);
  if (one_sec > min_cap) min_cap = one_sec;
  if (min_cap < 4096u) min_cap = 4096u;

  uint64_t cap = next_pow2_u64(min_cap);
  float *ring = (float *)calloc((size_t)(cap * 2u), sizeof(float));
  if (!ring) return 0;

  audio->in_rate = in_rate;
  audio->out_rate = out_rate;
  audio->capacity = cap;
  audio->mask = cap - 1u;
  audio->target_frames = target;
  audio->overrun_frames = overrun;
  audio->ring = ring;

  audio->fade_coeff = expf(-1.0f / (0.005f * (float)out_rate));
  audio->recovery_len = (int)(0.002 * out_rate);
  if (audio->recovery_len < 32) audio->recovery_len = 32;
  if (audio->recovery_len > 256) audio->recovery_len = 256;

  atomic_init(&audio->write_idx, 0u);
  atomic_init(&audio->read_idx, 0u);
  atomic_init(&audio->volume_bits, pack_f32(1.0f));
  atomic_init(&audio->muted, 0);
  atomic_init(&audio->underruns, 0u);
  atomic_init(&audio->overruns, 0u);
  atomic_init(&audio->rate_adjust_bits, pack_f64(0.0));
  return 1;
}

void dp_audio_free(dp_audio *audio) {
  if (!audio) return;
  free(audio->ring);
  memset(audio, 0, sizeof(*audio));
}

void dp_audio_reset(dp_audio *audio) {
  if (!audio) return;
  atomic_store_explicit(&audio->write_idx, 0u, memory_order_relaxed);
  atomic_store_explicit(&audio->read_idx, 0u, memory_order_relaxed);
  atomic_store_explicit(&audio->underruns, 0u, memory_order_relaxed);
  atomic_store_explicit(&audio->overruns, 0u, memory_order_relaxed);
  atomic_store_explicit(&audio->rate_adjust_bits, pack_f64(0.0), memory_order_relaxed);
  audio->phase = 0.0;
  audio->smoothed_err = 0.0;
  audio->integral = 0.0;
  audio->last_l = 0.0f;
  audio->last_r = 0.0f;
  audio->has_played = 0;
  audio->in_underrun = 0;
  audio->recovery_pos = 0;
}

int dp_audio_push(dp_audio *audio, const float *left, const float *right, int frames) {
  if (!audio || !audio->ring || frames < 0) return 0;
  if (frames == 0) return 1;
  if (!left || !right) return 0;

  uint64_t r = atomic_load_explicit(&audio->read_idx, memory_order_acquire);
  uint64_t w = atomic_load_explicit(&audio->write_idx, memory_order_relaxed);
  uint64_t queued = w - r;
  uint64_t space = queued < audio->capacity ? audio->capacity - queued : 0u;
  uint64_t n = (uint64_t)frames;
  int full_fit = 1;

  if (n > space) {
    n = space;
    full_fit = 0;
    atomic_fetch_add_explicit(&audio->overruns, 1u, memory_order_relaxed);
  }

  for (uint64_t i = 0; i < n; i++) {
    uint64_t slot = ((w + i) & audio->mask) * 2u;
    audio->ring[slot] = left[i];
    audio->ring[slot + 1u] = right[i];
  }

  atomic_store_explicit(&audio->write_idx, w + n, memory_order_release);
  return full_fit;
}

int dp_audio_pull(dp_audio *audio, float *interleaved_out, int out_frames) {
  if (!audio || !audio->ring || !interleaved_out || out_frames < 0) return 0;
  if (out_frames == 0) return 0;

  uint64_t w = atomic_load_explicit(&audio->write_idx, memory_order_acquire);
  uint64_t r = atomic_load_explicit(&audio->read_idx, memory_order_relaxed);
  uint64_t avail = w - r;

  if (avail > audio->overrun_frames) {
    uint64_t drop = avail - audio->target_frames;
    r += drop;
    avail = audio->target_frames;
    audio->phase = 0.0;
    audio->smoothed_err = 0.0;
    audio->integral = 0.0;
    audio->in_underrun = 0;
    audio->recovery_pos = 0;
    atomic_fetch_add_explicit(&audio->overruns, 1u, memory_order_relaxed);
  }

  double rate_adjust = 0.0;
  if (avail > 0u) {
    double dt = (double)out_frames / audio->out_rate;
    if (dt > 0.1) dt = 0.1;

    double target = (double)audio->target_frames;
    double err = ((double)avail - target) / target;
    if (err > 1.0) err = 1.0;
    if (err < -1.0) err = -1.0;

    double alpha = dt / (0.25 + dt);
    audio->smoothed_err += alpha * (err - audio->smoothed_err);

    const double kp = 0.04;
    const double ki = 0.008;
    double prop = kp * audio->smoothed_err;
    double raw = prop + audio->integral;
    int sat_pos = (raw >= DP_AUDIO_MAX_SKEW && audio->smoothed_err > 0.0);
    int sat_neg = (raw <= -DP_AUDIO_MAX_SKEW && audio->smoothed_err < 0.0);
    if (!sat_pos && !sat_neg) {
      audio->integral += ki * audio->smoothed_err * dt;
      if (audio->integral > DP_AUDIO_MAX_SKEW) audio->integral = DP_AUDIO_MAX_SKEW;
      if (audio->integral < -DP_AUDIO_MAX_SKEW) audio->integral = -DP_AUDIO_MAX_SKEW;
    }

    rate_adjust = prop + audio->integral;
    if (rate_adjust > DP_AUDIO_MAX_SKEW) rate_adjust = DP_AUDIO_MAX_SKEW;
    if (rate_adjust < -DP_AUDIO_MAX_SKEW) rate_adjust = -DP_AUDIO_MAX_SKEW;
  } else {
    rate_adjust = audio->integral;
    if (rate_adjust > DP_AUDIO_MAX_SKEW) rate_adjust = DP_AUDIO_MAX_SKEW;
    if (rate_adjust < -DP_AUDIO_MAX_SKEW) rate_adjust = -DP_AUDIO_MAX_SKEW;
  }
  atomic_store_explicit(&audio->rate_adjust_bits, pack_f64(rate_adjust), memory_order_relaxed);

  double step = (audio->in_rate * (1.0 + rate_adjust)) / audio->out_rate;
  if (!(step > 0.0)) step = 1.0;

  int muted = atomic_load_explicit(&audio->muted, memory_order_relaxed);
  float gain = muted ? 0.0f : unpack_f32(atomic_load_explicit(&audio->volume_bits, memory_order_relaxed));

  for (int i = 0; i < out_frames; i++) {
    float l = 0.0f;
    float r_samp = 0.0f;

    if (avail > 0u) {
      if (audio->in_underrun) {
        audio->in_underrun = 0;
        if (audio->has_played) audio->recovery_pos = audio->recovery_len;
      }

      uint64_t idx0 = (r & audio->mask) * 2u;
      float s0_l = audio->ring[idx0];
      float s0_r = audio->ring[idx0 + 1u];

      if (avail >= 2u) {
        uint64_t idx1 = ((r + 1u) & audio->mask) * 2u;
        float s1_l = audio->ring[idx1];
        float s1_r = audio->ring[idx1 + 1u];
        float frac = (float)audio->phase;
        l = s0_l + (s1_l - s0_l) * frac;
        r_samp = s0_r + (s1_r - s0_r) * frac;
      } else {
        l = s0_l;
        r_samp = s0_r;
      }

      if (audio->recovery_pos > 0) {
        float ramp = (float)(audio->recovery_len - audio->recovery_pos + 1) / (float)audio->recovery_len;
        l *= ramp;
        r_samp *= ramp;
        audio->recovery_pos--;
      }

      audio->last_l = l;
      audio->last_r = r_samp;
      audio->has_played = 1;

      audio->phase += step;
      while (audio->phase >= 1.0 && avail > 0u) {
        audio->phase -= 1.0;
        r++;
        avail--;
      }
      if (avail == 0u) audio->phase = 0.0;
    } else {
      if (!audio->in_underrun) {
        audio->in_underrun = 1;
        atomic_fetch_add_explicit(&audio->underruns, 1u, memory_order_relaxed);
      }
      if (audio->has_played) {
        audio->last_l *= audio->fade_coeff;
        audio->last_r *= audio->fade_coeff;
        if (fabsf(audio->last_l) < 1e-6f) audio->last_l = 0.0f;
        if (fabsf(audio->last_r) < 1e-6f) audio->last_r = 0.0f;
        l = audio->last_l;
        r_samp = audio->last_r;
      } else {
        l = 0.0f;
        r_samp = 0.0f;
      }
    }

    interleaved_out[i * 2] = l * gain;
    interleaved_out[i * 2 + 1] = r_samp * gain;
  }

  atomic_store_explicit(&audio->read_idx, r, memory_order_release);
  return out_frames;
}

void dp_audio_set_volume(dp_audio *audio, float volume) {
  if (!audio) return;
  if (!(volume >= 0.0f) || !isfinite(volume)) volume = 0.0f;
  if (volume > 2.0f) volume = 2.0f;
  atomic_store_explicit(&audio->volume_bits, pack_f32(volume), memory_order_relaxed);
}

void dp_audio_set_muted(dp_audio *audio, int muted) {
  if (!audio) return;
  atomic_store_explicit(&audio->muted, muted ? 1 : 0, memory_order_relaxed);
}

void dp_audio_get_stats(const dp_audio *audio, dp_audio_stats *out) {
  if (!audio || !out) return;
  uint64_t w = atomic_load_explicit(&audio->write_idx, memory_order_acquire);
  uint64_t r = atomic_load_explicit(&audio->read_idx, memory_order_acquire);
  out->queued_frames = w >= r ? (w - r) : 0u;
  out->capacity_frames = audio->capacity;
  out->target_frames = audio->target_frames;
  out->overrun_frames = audio->overrun_frames;
  out->underruns = atomic_load_explicit(&audio->underruns, memory_order_relaxed);
  out->overruns = atomic_load_explicit(&audio->overruns, memory_order_relaxed);
  out->rate_adjust = unpack_f64(atomic_load_explicit(&audio->rate_adjust_bits, memory_order_relaxed));
  out->in_rate = audio->in_rate;
  out->out_rate = audio->out_rate;
  out->volume = unpack_f32(atomic_load_explicit(&audio->volume_bits, memory_order_relaxed));
  out->muted = atomic_load_explicit(&audio->muted, memory_order_relaxed);
}
