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
#include "touch_ui.h"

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
  int display_scale;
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
  dp_touch_mode touch_mode;
  int touch_opacity;
  int touch_controls_active;
  int headless_win_w;
  int headless_win_h;
  int native_ui;
} dp_host_config;

/** Input and window state produced once per frame by dp_host_poll(). */
typedef struct dp_host_events {
  int quit;
  int escape_pressed;
  int menu_pressed;
  int sheet_toggle;
  int background_requested;
  int report_pressed;
  int viewer_pressed;
  dp_input input;
  int extra_boost_held;
  uint32_t ui_keys;
  dp_key_code captured_key;
  dp_pad_code captured_pad;
  int mouse_x;
  int mouse_y;
  int mouse_down;
  int mouse_clicked;
  int mouse_wheel_y;
  int pad_scroll_y;
  int drag_hover;
  int drop_ready;
  int dialog_done;
  int dialog_tag;
  int dialog_canceled;
  int system_theme_changed;
  dp_system_theme system_theme;
  char text_input[16];
  int text_backspace;
  int touch_controls_visible;
  dp_touch_layout touch_layout;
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

/** Presents the last framebuffer again, as when only what lies over it has changed. */
int dp_host_present_again(dp_host *host);

/**
 * Sets or clears a cover: an RGBA picture with alpha, stretched over the whole window and drawn over the game
 * and its bars from the next present on, as a launch transition's night is (never mutating `frame->pixels`).
 */
int dp_host_set_cover(dp_host *host, const dp_frame *cover);

/**
 * Draws the last framebuffer again with all that lies over it and hands back what the window then shows, as
 * RGBA the caller frees, for tests: a hidden window is read as well as a shown one. Returns 1 on success.
 */
int dp_host_snapshot(dp_host *host, uint32_t **out_pixels, int *out_w, int *out_h);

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

/** Returns 1 if a controller is currently connected to the host, 0 otherwise. */
int dp_host_gamepad_connected(const dp_host *host);

/** Returns the active input hint mode (keys, controller, or touch), matching the site's data-input. */
dp_ui_input_mode dp_host_input_mode(const dp_host *host);

/** Overrides the host's active input hint mode (used by `--input-mode` for headless testing). */
void dp_host_set_input_mode(dp_host *host, dp_ui_input_mode mode);

/** Returns the current host window pixel dimensions (`out_w`, `out_h`). */
void dp_host_window_size(const dp_host *host, int *out_w, int *out_h);

/** Enables (`1`) or disables (`0`) native 1:1 window-resolution UI presentation. */
void dp_host_set_native_ui(dp_host *host, int enabled);

/** Updates the active pixel display scale mode (`dp_display_scale`) on the host cleanly. */
void dp_host_set_display_scale(dp_host *host, int display_scale);

/** Returns the active pixel display scale mode (`dp_display_scale`) on the host. */
int dp_host_display_scale(const dp_host *host);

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
 * Opens an asynchronous native folder-picker dialog (suppressed cleanly in headless mode,
 * returning 0 immediately without opening an OS dialog). Returns 1 if launched.
 */
int dp_host_open_folder_dialog(dp_host *host, int tag);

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

/** Copies UTF-8 `text` to the OS clipboard (no-op returning 1 in headless mode). Returns 1 on success. */
int dp_host_set_clipboard_text(dp_host *host, const char *text);

/** Enables or disables OS text-input events (used while typing into catalog search). */
void dp_host_set_text_input(dp_host *host, int enabled);

/** Enables or disables renderer VSync on non-headless windows. */
void dp_host_set_vsync(dp_host *host, int enabled);

/** Monotonic clock in nanoseconds. */
uint64_t dp_host_now_ns(void);

/** Sleeps `ns` nanoseconds for interactive frame pacing. */
void dp_host_delay_ns(uint64_t ns);

/**
 * Computes elapsed menu frame time in milliseconds (clamped to `[1, 100]` ms,
 * or fixed `16` ms when headless) and sleeps only if VSync did not already pace
 * the frame toward 60 FPS.
 */
void dp_host_pace_ui_frame(dp_host *host, uint64_t *io_last_frame_ns, uint32_t *out_dt_ms);

/** Releases audio, renderer, window, gamepad, and backend resources cleanly. */
void dp_host_close(dp_host *host);

/** Initializes platform-specific bridges (such as Android JNI HTTPS) before opening a window. */
void dp_host_init_platform(void);

/** Updates live on-screen touch button opacity cleanly (clamped 20..100). */
void dp_host_set_touch_opacity(dp_host *host, int opacity_pct);

/** Copies the current computed touch overlay layout into `out`. Returns 1 when valid. */
int dp_host_touch_layout(const dp_host *host, dp_touch_layout *out);

/** Injects a synthetic touch pointer event (`0.0f..1.0f` window coordinates) for `--headless` testing. */
void dp_host_inject_touch(
  dp_host *host,
  int64_t finger_id,
  dp_touch_event_kind kind,
  float norm_x,
  float norm_y
);

/** Queues a one-frame menu key press named as a DOM key (`"Enter"`, `"ArrowRight"`, `"r"`, ...) for scripted testing. */
void dp_host_inject_ui_key_name(dp_host *host, const char *key_name);

/** Queues a one-frame menu controller button press (`DP_PAD_*`) for scripted testing. */
void dp_host_inject_ui_pad(dp_host *host, dp_pad_code pad);

/** Queues a one-frame primary mouse click at viewport coordinates `(x, y)` for scripted testing. */
void dp_host_inject_mouse_click(dp_host *host, int x, int y);

/** Queues UTF-8 text characters for search or text fields on the next poll frame. */
void dp_host_inject_text(dp_host *host, const char *utf8);

/** Returns the platform default profile directory (`<app-files>/profile` on Android, NULL elsewhere). */
const char *dp_host_default_profile_dir(void);

/** Returns Android's extracted `nativeLibraryDir` when running on Android, or NULL elsewhere. */
const char *dp_host_android_native_lib_dir(void);

typedef void (*dp_host_lifecycle_fn)(void *userdata);

/** Registers an optional callback invoked when the OS requests backgrounding or termination cleanly. */
void dp_host_set_lifecycle_hook(dp_host *host, dp_host_lifecycle_fn fn, void *userdata);

#ifdef __cplusplus
}
#endif

#endif
