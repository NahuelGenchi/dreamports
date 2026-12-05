/*
 * Platform host interface between the Dreamports launcher core and system
 * backends (window, video presentation, audio output, and player input).
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_HOST_H
#define DREAMPORTS_LAUNCHER_HOST_H

#include <stddef.h>
#include <stdint.h>
#include "module.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct dp_host dp_host;

/** Startup configuration handed to dp_host_open(). */
typedef struct dp_host_config {
  const char *title;
  int screen_width;
  int screen_height;
  int window_scale;
  int integer_scale;
  int sound_rate;
  int headless;
  int has_touch;
  int touch_x;
  int touch_y;
  int touch_w;
  int touch_h;
  const char *const *buttons;
  uint32_t button_count;
} dp_host_config;

/** Input and window state produced once per frame by dp_host_poll(). */
typedef struct dp_host_events {
  int quit;
  dp_input input;
} dp_host_events;

/**
 * Opens the window, pixel-art renderer, audio stream, and input devices.
 * Returns NULL on failure and writes a human-readable message to error_buf.
 */
dp_host *dp_host_open(const dp_host_config *config, char *error_buf, size_t error_size);

/** Drains window/input events and samples current keyboard, gamepad, and mouse state. */
void dp_host_poll(dp_host *host, dp_host_events *out);

/** Uploads and presents one RGBA framebuffer (pixel-art nearest scaling). */
int dp_host_present(dp_host *host, const dp_frame *frame);

/** Queues `count` frames of planar float PCM stereo audio onto the output stream. */
int dp_host_push_audio(dp_host *host, const float *left, const float *right, int count);

/** Monotonic clock in nanoseconds. */
uint64_t dp_host_now_ns(void);

/** Sleeps `ns` nanoseconds for interactive frame pacing. */
void dp_host_delay_ns(uint64_t ns);

/** Releases audio, renderer, window, gamepad, and backend resources cleanly. */
void dp_host_close(dp_host *host);

#ifdef __cplusplus
}
#endif

#endif
