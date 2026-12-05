/*
 * SDL3 host backend for the Dreamports native launcher (Linux first).
 * Only this file includes <SDL3/SDL.h>; all SDL3 types and calls stay here.
 *
 * SPDX-License-Identifier: MIT
 */

#include "host.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MAPPED_BUTTONS 32u
#define STICK_DEADZONE 16384
#define TRIGGER_THRESHOLD 8192

typedef struct button_map {
  SDL_Scancode key;
  SDL_GamepadButton pad;
  SDL_GamepadAxis axis;
  int axis_sign;
} button_map;

struct dp_host {
  SDL_Window *window;
  SDL_Renderer *renderer;
  SDL_Texture *texture;
  SDL_AudioStream *audio;
  SDL_Gamepad *gamepad;
  SDL_JoystickID gamepad_id;

  int tex_width;
  int tex_height;
  int integer_scale;
  int headless;
  double sound_rate;
  double output_rate;

  int has_touch;
  int touch_x;
  int touch_y;
  int touch_w;
  int touch_h;

  uint32_t button_count;
  int has_stick_buttons;
  button_map buttons[MAX_MAPPED_BUTTONS];

  dp_audio audio_ring;
  int audio_ready;
};

static void SDLCALL sdl3_audio_callback(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount) {
  (void)total_amount;
  dp_host *host = (dp_host *)userdata;
  if (!host || !host->audio_ready || additional_amount <= 0) return;

  const int frame_bytes = 2 * (int)sizeof(float);
  int remaining = (additional_amount + frame_bytes - 1) / frame_bytes;
  float chunk[512 * 2];
  while (remaining > 0) {
    int want = remaining > 512 ? 512 : remaining;
    dp_audio_pull(&host->audio_ring, chunk, want);
    SDL_PutAudioStreamData(stream, chunk, want * frame_bytes);
    remaining -= want;
  }
}

static const SDL_Scancode FACE_KEYS[] = {
  SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_A, SDL_SCANCODE_S,
  SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_Q, SDL_SCANCODE_W,
  SDL_SCANCODE_E, SDL_SCANCODE_R,
};

static const SDL_GamepadButton FACE_PADS[] = {
  SDL_GAMEPAD_BUTTON_SOUTH,
  SDL_GAMEPAD_BUTTON_EAST,
  SDL_GAMEPAD_BUTTON_WEST,
  SDL_GAMEPAD_BUTTON_NORTH,
};

static void set_err(char *buf, size_t size, const char *prefix, const char *detail) {
  if (!buf || !size) return;
  if (detail && detail[0]) snprintf(buf, size, "%s: %s", prefix, detail);
  else snprintf(buf, size, "%s", prefix);
}

static void init_button_map(dp_host *host, const char *const *names, uint32_t count) {
  uint32_t n = count > MAX_MAPPED_BUTTONS ? MAX_MAPPED_BUTTONS : count;
  host->button_count = n;
  host->has_stick_buttons = 0;

  size_t face_key = 0;
  size_t face_pad = 0;
  size_t num_face_keys = sizeof FACE_KEYS / sizeof FACE_KEYS[0];
  size_t num_face_pads = sizeof FACE_PADS / sizeof FACE_PADS[0];

  for (uint32_t i = 0; i < n; i++) {
    button_map *m = &host->buttons[i];
    m->key = SDL_SCANCODE_UNKNOWN;
    m->pad = SDL_GAMEPAD_BUTTON_INVALID;
    m->axis = SDL_GAMEPAD_AXIS_INVALID;
    m->axis_sign = 0;

    const char *name = names && names[i] ? names[i] : "";
    if (strncmp(name, "STICK_", 6) == 0) host->has_stick_buttons = 1;

    if (strcmp(name, "UP") == 0) {
      m->key = SDL_SCANCODE_UP;
      m->pad = SDL_GAMEPAD_BUTTON_DPAD_UP;
    } else if (strcmp(name, "DOWN") == 0) {
      m->key = SDL_SCANCODE_DOWN;
      m->pad = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
    } else if (strcmp(name, "LEFT") == 0) {
      m->key = SDL_SCANCODE_LEFT;
      m->pad = SDL_GAMEPAD_BUTTON_DPAD_LEFT;
    } else if (strcmp(name, "RIGHT") == 0) {
      m->key = SDL_SCANCODE_RIGHT;
      m->pad = SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
    } else if (strcmp(name, "STICK_LEFT") == 0) {
      m->key = SDL_SCANCODE_LEFT;
      m->axis = SDL_GAMEPAD_AXIS_LEFTX;
      m->axis_sign = -1;
    } else if (strcmp(name, "STICK_RIGHT") == 0) {
      m->key = SDL_SCANCODE_RIGHT;
      m->axis = SDL_GAMEPAD_AXIS_LEFTX;
      m->axis_sign = 1;
    } else if (strcmp(name, "STICK_UP") == 0) {
      m->key = SDL_SCANCODE_UP;
      m->axis = SDL_GAMEPAD_AXIS_LEFTY;
      m->axis_sign = -1;
    } else if (strcmp(name, "STICK_DOWN") == 0) {
      m->key = SDL_SCANCODE_DOWN;
      m->axis = SDL_GAMEPAD_AXIS_LEFTY;
      m->axis_sign = 1;
    } else if (strcmp(name, "C_UP") == 0) {
      m->key = SDL_SCANCODE_I;
      m->axis = SDL_GAMEPAD_AXIS_RIGHTY;
      m->axis_sign = -1;
    } else if (strcmp(name, "C_DOWN") == 0) {
      m->key = SDL_SCANCODE_K;
      m->axis = SDL_GAMEPAD_AXIS_RIGHTY;
      m->axis_sign = 1;
    } else if (strcmp(name, "C_LEFT") == 0) {
      m->key = SDL_SCANCODE_J;
      m->axis = SDL_GAMEPAD_AXIS_RIGHTX;
      m->axis_sign = -1;
    } else if (strcmp(name, "C_RIGHT") == 0) {
      m->key = SDL_SCANCODE_L;
      m->axis = SDL_GAMEPAD_AXIS_RIGHTX;
      m->axis_sign = 1;
    } else if (strcmp(name, "START") == 0) {
      m->key = SDL_SCANCODE_RETURN;
      m->pad = SDL_GAMEPAD_BUTTON_START;
    } else if (strcmp(name, "SELECT") == 0 || strcmp(name, "MODE") == 0) {
      m->key = SDL_SCANCODE_BACKSPACE;
      m->pad = SDL_GAMEPAD_BUTTON_BACK;
    } else if (strcmp(name, "L") == 0 || strcmp(name, "L1") == 0) {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      m->pad = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
    } else if (strcmp(name, "R") == 0 || strcmp(name, "R1") == 0) {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      m->pad = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    } else if (strcmp(name, "L2") == 0 || strcmp(name, "L_ANALOG") == 0) {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      m->axis = SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
      m->axis_sign = 1;
    } else if (strcmp(name, "R2") == 0 || strcmp(name, "R_ANALOG") == 0) {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      m->axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
      m->axis_sign = 1;
    } else if (strcmp(name, "L3") == 0) {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      m->pad = SDL_GAMEPAD_BUTTON_LEFT_STICK;
    } else if (strcmp(name, "R3") == 0) {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      m->pad = SDL_GAMEPAD_BUTTON_RIGHT_STICK;
    } else {
      if (face_key < num_face_keys) m->key = FACE_KEYS[face_key++];
      if (face_pad < num_face_pads) m->pad = FACE_PADS[face_pad++];
    }
  }
}

static void open_first_gamepad(dp_host *host) {
  if (host->gamepad) return;
  int count = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&count);
  if (!ids) return;
  for (int i = 0; i < count; i++) {
    SDL_Gamepad *pad = SDL_OpenGamepad(ids[i]);
    if (pad) {
      host->gamepad = pad;
      host->gamepad_id = ids[i];
      break;
    }
  }
  SDL_free(ids);
}

static int apply_presentation(dp_host *host, int w, int h) {
  if (w <= 0 || h <= 0) return 0;
  if (host->texture) {
    SDL_DestroyTexture(host->texture);
    host->texture = NULL;
  }
  host->texture = SDL_CreateTexture(host->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
  if (!host->texture) return 0;
  SDL_SetTextureScaleMode(host->texture, SDL_SCALEMODE_NEAREST);
  host->tex_width = w;
  host->tex_height = h;
  SDL_RendererLogicalPresentation mode = host->integer_scale
    ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
    : SDL_LOGICAL_PRESENTATION_LETTERBOX;
  return SDL_SetRenderLogicalPresentation(host->renderer, w, h, mode);
}

static int choose_scale(int w, int h, int requested) {
  if (requested > 0) return requested;
  int scale = 1;
  while (scale < 4 && w * (scale + 1) <= 1280 && h * (scale + 1) <= 800) scale++;
  return scale;
}

dp_host *dp_host_open(const dp_host_config *config, char *error_buf, size_t error_size) {
  if (!config || config->screen_width <= 0 || config->screen_height <= 0) {
    set_err(error_buf, error_size, "invalid screen dimensions", NULL);
    return NULL;
  }
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
    set_err(error_buf, error_size, "SDL_Init failed", SDL_GetError());
    return NULL;
  }

  dp_host *host = (dp_host *)calloc(1, sizeof *host);
  if (!host) {
    set_err(error_buf, error_size, "out of memory", NULL);
    SDL_Quit();
    return NULL;
  }

  host->integer_scale = config->integer_scale ? 1 : 0;
  host->headless = config->headless ? 1 : 0;
  host->sound_rate = config->sound_rate > 0.0 ? config->sound_rate : 48000.0;
  host->has_touch = config->has_touch ? 1 : 0;
  host->touch_x = config->touch_x;
  host->touch_y = config->touch_y;
  host->touch_w = config->touch_w > 0 ? config->touch_w : config->screen_width;
  host->touch_h = config->touch_h > 0 ? config->touch_h : config->screen_height;
  init_button_map(host, config->buttons, config->button_count);

  int scale = choose_scale(config->screen_width, config->screen_height, config->window_scale);
  SDL_WindowFlags win_flags = host->headless ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE;
  const char *title = config->title && config->title[0] ? config->title : "Dreamports";
  if (!SDL_CreateWindowAndRenderer(
    title,
    config->screen_width * scale,
    config->screen_height * scale,
    win_flags,
    &host->window,
    &host->renderer
  )) {
    set_err(error_buf, error_size, "SDL_CreateWindowAndRenderer failed", SDL_GetError());
    dp_host_close(host);
    return NULL;
  }

  if (!host->headless) SDL_SetRenderVSync(host->renderer, 1);

  if (!apply_presentation(host, config->screen_width, config->screen_height)) {
    set_err(error_buf, error_size, "failed to create SDL3 framebuffer texture", SDL_GetError());
    dp_host_close(host);
    return NULL;
  }

  SDL_AudioSpec hw_spec;
  SDL_zero(hw_spec);
  int dev_rate = 48000;
  if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &hw_spec, NULL) && hw_spec.freq > 0) {
    dev_rate = hw_spec.freq;
  }
  host->output_rate = (double)dev_rate;
  if (!dp_audio_init(&host->audio_ring, host->sound_rate, host->output_rate)) {
    set_err(error_buf, error_size, "dp_audio_init failed", NULL);
    dp_host_close(host);
    return NULL;
  }
  host->audio_ready = 1;

  SDL_AudioSpec spec;
  spec.format = SDL_AUDIO_F32;
  spec.channels = 2;
  spec.freq = dev_rate;
  host->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, sdl3_audio_callback, host);
  if (!host->audio) {
    set_err(error_buf, error_size, "SDL_OpenAudioDeviceStream failed", SDL_GetError());
    dp_host_close(host);
    return NULL;
  }
  SDL_ResumeAudioStreamDevice(host->audio);

  open_first_gamepad(host);
  return host;
}

void dp_host_poll(dp_host *host, dp_host_events *out) {
  if (!out) return;
  memset(out, 0, sizeof *out);
  if (!host) return;

  SDL_Event ev;
  while (SDL_PollEvent(&ev)) {
    if (ev.type == SDL_EVENT_QUIT) {
      out->quit = 1;
    } else if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
      if (ev.key.key == SDLK_ESCAPE) {
        out->quit = 1;
      } else if (ev.key.key == SDLK_F11) {
        host->integer_scale = !host->integer_scale;
        SDL_RendererLogicalPresentation mode = host->integer_scale
          ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
          : SDL_LOGICAL_PRESENTATION_LETTERBOX;
        SDL_SetRenderLogicalPresentation(host->renderer, host->tex_width, host->tex_height, mode);
      }
    } else if (ev.type == SDL_EVENT_GAMEPAD_ADDED) {
      if (!host->gamepad) {
        host->gamepad = SDL_OpenGamepad(ev.gdevice.which);
        if (host->gamepad) host->gamepad_id = ev.gdevice.which;
      }
    } else if (ev.type == SDL_EVENT_GAMEPAD_REMOVED) {
      if (host->gamepad && ev.gdevice.which == host->gamepad_id) {
        SDL_CloseGamepad(host->gamepad);
        host->gamepad = NULL;
        host->gamepad_id = 0;
        open_first_gamepad(host);
      }
    }
  }

  int numkeys = 0;
  const bool *keys = SDL_GetKeyboardState(&numkeys);

  int16_t lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0;
  if (host->gamepad) {
    lx = (int16_t)SDL_GetGamepadAxis(host->gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    ly = (int16_t)SDL_GetGamepadAxis(host->gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    rx = (int16_t)SDL_GetGamepadAxis(host->gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
    ry = (int16_t)SDL_GetGamepadAxis(host->gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
    lt = (int16_t)SDL_GetGamepadAxis(host->gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    rt = (int16_t)SDL_GetGamepadAxis(host->gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    out->input.left_x = lx;
    out->input.left_y = ly;
    out->input.right_x = rx;
    out->input.right_y = ry;
    out->input.trigger_l = lt > 0 ? (uint8_t)(lt >> 7) : 0u;
    out->input.trigger_r = rt > 0 ? (uint8_t)(rt >> 7) : 0u;
  }

  uint32_t mask = 0;
  for (uint32_t i = 0; i < host->button_count; i++) {
    const button_map *m = &host->buttons[i];
    int down = 0;
    if (keys && m->key != SDL_SCANCODE_UNKNOWN && (int)m->key < numkeys && keys[m->key]) down = 1;
    if (!down && host->gamepad && m->pad != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(host->gamepad, m->pad)) down = 1;
    if (!down && host->gamepad && m->axis != SDL_GAMEPAD_AXIS_INVALID) {
      Sint16 v = SDL_GetGamepadAxis(host->gamepad, m->axis);
      int thresh = (m->axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || m->axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
        ? TRIGGER_THRESHOLD
        : STICK_DEADZONE;
      if (m->axis_sign < 0 && v < -thresh) down = 1;
      else if (m->axis_sign > 0 && v > thresh) down = 1;
    }
    if (!down && host->gamepad && !host->has_stick_buttons &&
        (m->key == SDL_SCANCODE_LEFT || m->key == SDL_SCANCODE_RIGHT ||
         m->key == SDL_SCANCODE_UP || m->key == SDL_SCANCODE_DOWN)) {
      if (m->key == SDL_SCANCODE_LEFT && lx < -STICK_DEADZONE) down = 1;
      else if (m->key == SDL_SCANCODE_RIGHT && lx > STICK_DEADZONE) down = 1;
      else if (m->key == SDL_SCANCODE_UP && ly < -STICK_DEADZONE) down = 1;
      else if (m->key == SDL_SCANCODE_DOWN && ly > STICK_DEADZONE) down = 1;
    }
    if (down) mask |= (1u << i);
  }
  out->input.buttons = mask;

  if (host->has_touch && host->renderer) {
    float wx = 0.0f, wy = 0.0f;
    SDL_MouseButtonFlags mb = SDL_GetMouseState(&wx, &wy);
    if (mb & SDL_BUTTON_LMASK) {
      float gx = 0.0f, gy = 0.0f;
      if (SDL_RenderCoordinatesFromWindow(host->renderer, wx, wy, &gx, &gy)) {
        int ix = (int)gx;
        int iy = (int)gy;
        if (ix >= host->touch_x && ix < host->touch_x + host->touch_w &&
            iy >= host->touch_y && iy < host->touch_y + host->touch_h) {
          out->input.touch_x = ix - host->touch_x;
          out->input.touch_y = iy - host->touch_y;
          out->input.touch_down = 1;
        }
      }
    }
  }
}

int dp_host_present(dp_host *host, const dp_frame *frame) {
  if (!host || !frame || !frame->pixels || frame->width <= 0 || frame->height <= 0) return 0;
  if (frame->width != host->tex_width || frame->height != host->tex_height) {
    if (!apply_presentation(host, frame->width, frame->height)) return 0;
  }
  int stride = frame->stride_pixels > 0 ? frame->stride_pixels : frame->width;
  if (!SDL_UpdateTexture(host->texture, NULL, frame->pixels, stride * (int)sizeof(uint32_t))) return 0;
  SDL_SetRenderDrawColor(host->renderer, 0, 0, 0, 255);
  SDL_RenderClear(host->renderer);
  SDL_RenderTexture(host->renderer, host->texture, NULL, NULL);
  SDL_RenderPresent(host->renderer);
  return 1;
}

int dp_host_push_audio(dp_host *host, const float *left, const float *right, int count) {
  if (!host || !host->audio_ready || count < 0) return 0;
  if (count == 0) return 1;
  if (!left || !right) return 0;
  /* Non-blocking SPSC push counts overflow in telemetry rather than failing unthrottled runs. */
  (void)dp_audio_push(&host->audio_ring, left, right, count);
  return 1;
}

void dp_host_set_volume(dp_host *host, float volume) {
  if (!host || !host->audio_ready) return;
  dp_audio_set_volume(&host->audio_ring, volume);
}

void dp_host_set_muted(dp_host *host, int muted) {
  if (!host || !host->audio_ready) return;
  dp_audio_set_muted(&host->audio_ring, muted);
}

void dp_host_audio_stats(const dp_host *host, dp_audio_stats *out) {
  if (!out) return;
  if (!host || !host->audio_ready) {
    memset(out, 0, sizeof(*out));
    return;
  }
  dp_audio_get_stats(&host->audio_ring, out);
}

uint64_t dp_host_now_ns(void) { return SDL_GetTicksNS(); }
void dp_host_delay_ns(uint64_t ns) { SDL_DelayPrecise(ns); }

void dp_host_close(dp_host *host) {
  if (host) {
    if (host->gamepad) SDL_CloseGamepad(host->gamepad);
    if (host->audio) SDL_DestroyAudioStream(host->audio);
    if (host->audio_ready) dp_audio_free(&host->audio_ring);
    if (host->texture) SDL_DestroyTexture(host->texture);
    if (host->renderer) SDL_DestroyRenderer(host->renderer);
    if (host->window) SDL_DestroyWindow(host->window);
    free(host);
  }
  SDL_Quit();
}
