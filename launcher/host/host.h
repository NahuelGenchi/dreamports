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
#include "audio.h"
#include "controls.h"
#include "gpu.h"
#include "module.h"
#include "setup_ui.h"
#include "theme.h"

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
  double sound_rate;
  int headless;
  int has_touch;
  int touch_x;
  int touch_y;
  int touch_w;
  int touch_h;
  const char *const *buttons;
  uint32_t button_count;
  const dp_console_controls *controls;
  uint32_t clear_rgba;
  dp_gpu_mode gpu_mode;
} dp_host_config;

/** Input and window state produced once per frame by dp_host_poll(). */
typedef struct dp_host_events {
  int quit;
  int escape_pressed;
  int report_pressed;
  int viewer_pressed;
  dp_input input;
  uint32_t ui_keys;
  dp_key_code captured_key;
  dp_pad_code captured_pad;
  int mouse_x;
  int mouse_y;
  int mouse_clicked;
  int mouse_wheel_y;
  int drag_hover;
  int drop_ready;
  int dialog_done;
  int dialog_tag;
  int dialog_canceled;
  int system_theme_changed;
  dp_system_theme system_theme;
  char text_input[16];
  int text_backspace;
} dp_host_events;

/**
 * Opens the window, pixel-art renderer, audio stream, and input devices.
 * Returns NULL on failure and writes a human-readable message to error_buf.
 */
dp_host *dp_host_open(const dp_host_config *config, char *error_buf, size_t error_size);

/**
 * Updates window title, resolution, scaling, touch bounds, button map, and
 * sound input rate on an already-open host cleanly. Returns 1 on success.
 */
int dp_host_reconfigure(dp_host *host, const dp_host_config *config, char *error_buf, size_t error_size);

/** Silences and drains buffered audio cleanly when returning to a menu. */
void dp_host_clear_audio(dp_host *host);

/** Drains window/input events and samples current keyboard, gamepad, and mouse state. */
void dp_host_poll(dp_host *host, dp_host_events *out);

/** Injects a synthetic key press/release state (for `--headless` testing). */
void dp_host_inject_key(dp_host *host, dp_key_code key, int down);

/** Injects a synthetic controller input press/release state (for `--headless` testing). */
void dp_host_inject_pad(dp_host *host, dp_pad_code pad, int down);

/** Uploads and presents one RGBA framebuffer (pixel-art nearest scaling). */
int dp_host_present(dp_host *host, const dp_frame *frame);

/** Renders one 3D `dp_gpu_frame` using the configured GPU backend (SDL3 GPU, GLES2, or software). */
int dp_host_render_3d(
  dp_host *host,
  const dp_gpu_frame *frame,
  uint32_t *out_rgba,
  int width,
  int height,
  char *err,
  size_t err_size
);

/** Returns the active 3D GPU backend name (or `"none"` before first 3D frame). */
const char *dp_host_gpu_backend_name(const dp_host *host);

/** Sets or clears a transient top-right RGBA overlay drawn on the window only (never mutating `frame->pixels`). */
int dp_host_set_overlay(dp_host *host, const dp_frame *overlay, int margin_x, int margin_y);

/** Returns the latest OS system theme reported by the host backend. */
dp_system_theme dp_host_system_theme(const dp_host *host);

/** Updates the background/letterbox clear color used by dp_host_present(). */
void dp_host_set_clear_color(dp_host *host, uint32_t rgba);

/** Queues `count` frames of planar float PCM stereo audio for the pull-based audio thread. */
int dp_host_push_audio(dp_host *host, const float *left, const float *right, int count);

/** Sets output playback volume cleanly in [0.0, 2.0]. */
void dp_host_set_volume(dp_host *host, float volume);

/** Enables or disables muted playback cleanly. */
void dp_host_set_muted(dp_host *host, int muted);

/** Reads a lock-free snapshot of audio buffer fill, dynamic rate adjustment, and counters. */
void dp_host_audio_stats(const dp_host *host, dp_audio_stats *out);

/** Returns the number of dropped files queued in the latest OS drag-and-drop batch. */
int dp_host_dropped_count(const dp_host *host);

/** Returns dropped file path `index`, or NULL if out of range. */
const char *dp_host_dropped_path(const dp_host *host, int index);

/** Clears all queued dropped file paths after handling them. */
void dp_host_clear_drops(dp_host *host);

/**
 * Opens an asynchronous native file-open dialog (suppressed cleanly in headless mode,
 * returning 0 immediately without opening an OS dialog). Returns 1 if launched.
 */
int dp_host_open_file_dialog(
  dp_host *host,
  const char *title,
  const char *extensions,
  int allow_many,
  int tag
);

/**
 * Opens an asynchronous native file-save dialog (suppressed cleanly in headless mode,
 * returning 0 immediately without opening an OS dialog). Returns 1 if launched.
 */
int dp_host_save_file_dialog(
  dp_host *host,
  const char *title,
  const char *default_name,
  const char *extensions,
  int tag
);

/** Returns how many files the latest completed file dialog returned. */
int dp_host_dialog_count(const dp_host *host);

/** Returns file dialog path `index`, or NULL if out of range. */
const char *dp_host_dialog_path(const dp_host *host, int index);

/** Clears completed file dialog results after handling them. */
void dp_host_clear_dialog(dp_host *host);

/** Opens `url` in the user's default browser (suppressed cleanly in headless mode,
 *  returning 0 immediately without opening a browser). Returns 1 if launched. */
int dp_host_open_url(dp_host *host, const char *url);

/** Enables or disables OS text-input events (used while typing into catalog search). */
void dp_host_set_text_input(dp_host *host, int enabled);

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
