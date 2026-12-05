/*
 * Lock-free pull-based stereo audio ring buffer, linear resampler, and
 * bounded dynamic rate controller for the Dreamports native launcher.
 *
 * Threading model: single-producer (emulation thread calls dp_audio_push),
 * single-consumer (audio output thread calls dp_audio_pull). Volume, mute,
 * and telemetry functions are lock-free and safe from any thread.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_AUDIO_H
#define DREAMPORTS_LAUNCHER_AUDIO_H

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Snapshot of lock-free ring fill, rate adjustment, and drop/underrun counters. */
typedef struct dp_audio_stats {
  uint64_t queued_frames;
  uint64_t capacity_frames;
  uint64_t target_frames;
  uint64_t overrun_frames;
  uint64_t underruns;
  uint64_t overruns;
  double rate_adjust;
  double in_rate;
  double out_rate;
  float volume;
  int muted;
} dp_audio_stats;

/** Lock-free SPSC stereo float ring buffer with dynamic linear resampling. */
typedef struct dp_audio {
  double in_rate;
  double out_rate;
  uint64_t capacity;
  uint64_t mask;
  uint64_t target_frames;
  uint64_t overrun_frames;
  float *ring; /* capacity * 2 interleaved stereo floats */

  /* Monotonic frame counters: producer owns write_idx, consumer owns read_idx. */
  _Atomic uint64_t write_idx;
  _Atomic uint64_t read_idx;

  /* Lock-free gain, mute, and telemetry storage (floats/doubles stored via memcpy). */
  _Atomic uint32_t volume_bits;
  _Atomic int muted;
  _Atomic uint64_t underruns;
  _Atomic uint64_t overruns;
  _Atomic uint64_t rate_adjust_bits;

  /* Consumer-thread-only resampling, PI controller, and underrun fade state. */
  double phase;
  double smoothed_err;
  double integral;
  float last_l;
  float last_r;
  float fade_coeff;
  int has_played;
  int in_underrun;
  int recovery_pos;
  int recovery_len;
} dp_audio;

/** Initializes the ring buffer for input rate `in_rate` and device rate `out_rate`. Returns 1 on success, 0 on error. */
int dp_audio_init(dp_audio *audio, double in_rate, double out_rate);

/** Frees internal ring memory. Caller must ensure no producer or consumer thread is still active. */
void dp_audio_free(dp_audio *audio);

/** Clears buffered samples and resets resampler/controller state while keeping volume and mute settings. */
void dp_audio_reset(dp_audio *audio);

/** Producer-thread push of `frames` planar stereo floats. Returns 1 if all frames fit, 0 if truncated/invalid. */
int dp_audio_push(dp_audio *audio, const float *left, const float *right, int frames);

/** Consumer-thread pull of `out_frames` interleaved stereo floats. Always fills `out_frames`; returns frames written. */
int dp_audio_pull(dp_audio *audio, float *interleaved_out, int out_frames);

/** Sets output gain in [0.0, 2.0] cleanly from any thread. */
void dp_audio_set_volume(dp_audio *audio, float volume);

/** Enables or disables mute cleanly from any thread. */
void dp_audio_set_muted(dp_audio *audio, int muted);

/** Reads a lock-free telemetry snapshot from any thread. */
void dp_audio_get_stats(const dp_audio *audio, dp_audio_stats *out);

#ifdef __cplusplus
}
#endif

#endif
