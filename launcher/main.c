/*
 * CLI launcher that runs one Dreamport game shared library through launcher/host/.
 * Keeps zero SDL3 headers here; all platform/window/audio/input details live in host/.
 *
 * SPDX-License-Identifier: MIT
 */

#include "host/host.h"
#include "loader.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_OPTIONALS 32
#define MAX_EXTRAS 64

typedef struct kv_arg {
  char key[128];
  char val[4096];
} kv_arg;

typedef struct button_line {
  uint32_t buttons;
  int32_t touch_x;
  int32_t touch_y;
  int touch_down;
} button_line;

static int parse_kv(const char *arg, kv_arg *out) {
  const char *eq = strchr(arg, '=');
  if (!eq || eq == arg) return 0;
  size_t klen = (size_t)(eq - arg);
  size_t vlen = strlen(eq + 1);
  if (klen >= sizeof out->key || vlen >= sizeof out->val) return 0;
  memcpy(out->key, arg, klen);
  out->key[klen] = '\0';
  memcpy(out->val, eq + 1, vlen + 1);
  return 1;
}

static void put32(FILE *out, uint32_t v) {
  uint8_t b[4] = {
    (uint8_t)(v & 0xFFu),
    (uint8_t)((v >> 8) & 0xFFu),
    (uint8_t)((v >> 16) & 0xFFu),
    (uint8_t)(v >> 24),
  };
  fwrite(b, 1, 4, out);
}

static void write_frame_pixels(FILE *out, const dp_frame *frame) {
  put32(out, (uint32_t)frame->width);
  put32(out, (uint32_t)frame->height);
  int stride = frame->stride_pixels > 0 ? frame->stride_pixels : frame->width;
  for (int y = 0; y < frame->height; y++) {
    const uint32_t *row = frame->pixels + (size_t)y * (size_t)stride;
    for (int x = 0; x < frame->width; x++) put32(out, row[x]);
  }
}

static long long floor_of(double v) {
  long long n = (long long)v;
  return (double)n > v ? n - 1 : n;
}

static void write_sound_samples(FILE *out, const float *left, const float *right, int count) {
  for (int i = 0; i < count; i++) {
    int l = (int)floor_of((double)left[i] * 512.0 + 0.5);
    int r = (int)floor_of((double)right[i] * 512.0 + 0.5);
    uint8_t b[4] = {
      (uint8_t)(l & 0xFF), (uint8_t)((l >> 8) & 0xFF),
      (uint8_t)(r & 0xFF), (uint8_t)((r >> 8) & 0xFF),
    };
    fwrite(b, 1, 4, out);
  }
}

static int read_button_line(FILE *f, button_line *out) {
  char line[256];
  while (fgets(line, sizeof line, f)) {
    unsigned long held = 0;
    int x = 0, y = 0;
    int n = sscanf(line, "%lu %d %d", &held, &x, &y);
    if (n < 1) continue;
    out->buttons = (uint32_t)held;
    out->touch_x = (int32_t)x;
    out->touch_y = (int32_t)y;
    out->touch_down = n == 3 ? 1 : 0;
    return 1;
  }
  return 0;
}

static void usage(const char *prog) {
  fprintf(
    stderr,
    "Usage: %s <module.so> <copy> [--save <path>] [--start-point <words>]\n"
    "          [--optional <slot>=<path>] [--extra <id>=0|1] [--scale <n>]\n"
    "          [--integer-scale] [--volume <0..2>] [--mute] [--headless]\n"
    "          [--frames <n>] [--buttons <path>] [--dump <path>] [--dump-sound <path>]\n",
    prog ? prog : "dreamports-launcher"
  );
}

int main(int argc, char **argv) {
  if (argc < 2) {
    usage(argc > 0 ? argv[0] : NULL);
    return 2;
  }
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
      usage(argv[0]);
      return 0;
    }
  }
  if (argc < 3 || argv[1][0] == '-' || argv[2][0] == '-') {
    usage(argv[0]);
    return 2;
  }

  const char *module_path = argv[1];
  const char *copy_path = argv[2];
  const char *save_path = NULL;
  const char *start_point = "";
  const char *buttons_path = NULL;
  const char *dump_path = NULL;
  const char *dump_sound_path = NULL;
  int window_scale = 0;
  int integer_scale = 0;
  float volume = 1.0f;
  int muted = 0;
  int headless = 0;
  long long max_frames = -1;

  kv_arg optionals[MAX_OPTIONALS];
  int optional_count = 0;
  kv_arg extras[MAX_EXTRAS];
  int extra_count = 0;

  for (int i = 3; i < argc; i++) {
    if (strcmp(argv[i], "--save") == 0 && i + 1 < argc) {
      save_path = argv[++i];
    } else if (strcmp(argv[i], "--start-point") == 0 && i + 1 < argc) {
      start_point = argv[++i];
    } else if (strcmp(argv[i], "--optional") == 0 && i + 1 < argc) {
      if (optional_count >= MAX_OPTIONALS || !parse_kv(argv[++i], &optionals[optional_count])) {
        fprintf(stderr, "invalid --optional argument\n");
        return 2;
      }
      optional_count++;
    } else if (strcmp(argv[i], "--extra") == 0 && i + 1 < argc) {
      if (extra_count >= MAX_EXTRAS || !parse_kv(argv[++i], &extras[extra_count])) {
        fprintf(stderr, "invalid --extra argument\n");
        return 2;
      }
      extra_count++;
    } else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
      window_scale = atoi(argv[++i]);
      if (window_scale <= 0 || window_scale > 16) {
        fprintf(stderr, "invalid --scale value\n");
        return 2;
      }
    } else if (strcmp(argv[i], "--integer-scale") == 0) {
      integer_scale = 1;
    } else if (strcmp(argv[i], "--volume") == 0 && i + 1 < argc) {
      char *end = NULL;
      volume = strtof(argv[++i], &end);
      if (!end || *end != '\0' || !isfinite(volume) || volume < 0.0f || volume > 2.0f) {
        fprintf(stderr, "invalid --volume value (expected 0.0 to 2.0)\n");
        return 2;
      }
    } else if (strcmp(argv[i], "--mute") == 0) {
      muted = 1;
    } else if (strcmp(argv[i], "--headless") == 0) {
      headless = 1;
    } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
      max_frames = atoll(argv[++i]);
      if (max_frames < 0) {
        fprintf(stderr, "invalid --frames count\n");
        return 2;
      }
    } else if (strcmp(argv[i], "--buttons") == 0 && i + 1 < argc) {
      buttons_path = argv[++i];
    } else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
      dump_path = argv[++i];
    } else if (strcmp(argv[i], "--dump-sound") == 0 && i + 1 < argc) {
      dump_sound_path = argv[++i];
    } else {
      fprintf(stderr, "unknown or incomplete option: %s\n", argv[i]);
      usage(argv[0]);
      return 2;
    }
  }

  dp_loaded_module mod;
  char err[512];
  if (!dp_loader_open(module_path, &mod, err, sizeof err)) {
    fprintf(stderr, "%s\n", err);
    return 1;
  }
  const dp_module_api *api = mod.api;
  const dp_module_info *info = api->info();

  char default_save[4096];
  if (!save_path) {
    const char *save_base = dump_path ? dump_path : copy_path;
    if (snprintf(default_save, sizeof default_save, "%s.sav", save_base) >= (int)sizeof default_save) {
      fprintf(stderr, "save path too long\n");
      dp_loader_close(&mod);
      return 1;
    }
    save_path = default_save;
  }
  if (!api->set_save_path(save_path)) {
    fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "bad save path");
    dp_loader_close(&mod);
    return 1;
  }

  const char *main_slot = info->copy_count && info->copies[0].id ? info->copies[0].id : "main";
  if (!api->attach_copy(main_slot, copy_path)) {
    fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "failed to attach copy");
    dp_loader_close(&mod);
    return 1;
  }
  for (int i = 0; i < optional_count; i++) {
    if (!api->attach_copy(optionals[i].key, optionals[i].val)) {
      fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "failed to attach optional copy");
      dp_loader_close(&mod);
      return 1;
    }
  }
  for (int i = 0; i < extra_count; i++) {
    int enabled = atoi(extras[i].val) != 0;
    if (!api->extra_set(extras[i].key, enabled)) {
      fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "failed to toggle extra");
      dp_loader_close(&mod);
      return 1;
    }
  }

  api->set_start_point(start_point);

  int is_gba = info->console_id && strcmp(info->console_id, "gba") == 0;
  double effective_sound_rate = info->sound_rate;
  if (is_gba) {
    if (dump_sound_path) {
      api->sound_set_rate(65536, 1);
      effective_sound_rate = 65536.0;
    } else {
      api->sound_set_rate(48000, 0);
      effective_sound_rate = 48000.0;
    }
  }

  if (!api->start() || api->stopped()) {
    fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "game start failed");
    dp_loader_close(&mod);
    return 1;
  }

  dp_host_config hcfg;
  memset(&hcfg, 0, sizeof hcfg);
  hcfg.title = info->title && info->title[0] ? info->title : "Dreamports";
  hcfg.screen_width = info->screen_width > 0 ? info->screen_width : 240;
  hcfg.screen_height = info->screen_height > 0 ? info->screen_height : 160;
  hcfg.window_scale = window_scale;
  hcfg.integer_scale = integer_scale;
  hcfg.sound_rate = effective_sound_rate > 0.0 ? effective_sound_rate : 48000.0;
  hcfg.headless = headless;
  hcfg.has_touch = info->has_touch;
  if (info->console_id && strcmp(info->console_id, "nds") == 0) {
    hcfg.touch_x = 0;
    hcfg.touch_y = 192;
    hcfg.touch_w = 256;
    hcfg.touch_h = 192;
  }
  hcfg.buttons = info->buttons;
  hcfg.button_count = info->button_count;

  dp_host *host = dp_host_open(&hcfg, err, sizeof err);
  if (!host) {
    fprintf(stderr, "%s\n", err);
    dp_loader_close(&mod);
    return 1;
  }
  dp_host_set_volume(host, volume);
  dp_host_set_muted(host, muted);

  FILE *buttons_file = buttons_path ? fopen(buttons_path, "r") : NULL;
  FILE *dump_file = dump_path ? fopen(dump_path, "wb") : NULL;
  FILE *sound_file = dump_sound_path ? fopen(dump_sound_path, "wb") : NULL;
  if ((buttons_path && !buttons_file) || (dump_path && !dump_file) || (dump_sound_path && !sound_file)) {
    fprintf(stderr, "can't open launcher I/O file\n");
    if (buttons_file) fclose(buttons_file);
    if (dump_file) fclose(dump_file);
    if (sound_file) fclose(sound_file);
    dp_host_close(host);
    dp_loader_close(&mod);
    return 1;
  }

  button_line cur_btn, nxt_btn;
  int has_btn = buttons_file ? read_button_line(buttons_file, &cur_btn) : 0;

  const double samples_per_frame = effective_sound_rate * ((double)info->frame_ticks / (double)info->frame_clock);
  const uint64_t frame_ns = (info->frame_ticks && info->frame_clock)
    ? (uint64_t)((double)info->frame_ticks * 1000000000.0 / (double)info->frame_clock)
    : 16666667ULL;

  float *left = NULL;
  float *right = NULL;
  int sample_room = 0;
  long long frame_no = 0;
  int exit_code = 0;
  uint64_t next_frame_at = dp_host_now_ns();

  while (max_frames < 0 || frame_no < max_frames) {
    if (buttons_file && !has_btn) break;

    dp_host_events ev;
    dp_host_poll(host, &ev);
    if (ev.quit) break;

    dp_input step_in = ev.input;
    if (buttons_file) {
      has_btn = read_button_line(buttons_file, &nxt_btn);
      step_in.buttons = cur_btn.buttons;
      step_in.next_buttons = has_btn ? nxt_btn.buttons : 0u;
      step_in.has_next_buttons = has_btn ? 1 : 0;
      if (cur_btn.touch_down) {
        step_in.touch_x = cur_btn.touch_x;
        step_in.touch_y = cur_btn.touch_y;
        step_in.touch_down = 1;
      }
      cur_btn = nxt_btn;
    }

    if (!api->step(&step_in) || api->stopped()) {
      fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "game step failed");
      exit_code = 1;
      break;
    }

    dp_frame frame;
    if (!api->draw(&frame) || api->stopped()) {
      fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "game draw failed");
      exit_code = 1;
      break;
    }
    if (!dp_host_present(host, &frame)) {
      fprintf(stderr, "host present failed\n");
      exit_code = 1;
      break;
    }
    if (dump_file) write_frame_pixels(dump_file, &frame);

    int count = (int)(floor_of((double)(frame_no + 1) * samples_per_frame) - floor_of((double)frame_no * samples_per_frame));
    if (count > sample_room) {
      free(left);
      free(right);
      sample_room = count > 0 ? count : 1;
      left = (float *)calloc((size_t)sample_room, sizeof(float));
      right = (float *)calloc((size_t)sample_room, sizeof(float));
      if (!left || !right) {
        exit_code = 1;
        break;
      }
    }
    if (!api->sound_render(left, right, count) || api->stopped()) {
      fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "game sound failed");
      exit_code = 1;
      break;
    }
    if (!dp_host_push_audio(host, left, right, count)) {
      fprintf(stderr, "host audio output failed\n");
      exit_code = 1;
      break;
    }
    if (sound_file) write_sound_samples(sound_file, left, right, count);

    frame_no++;
    if (!headless) {
      next_frame_at += frame_ns;
      uint64_t now = dp_host_now_ns();
      if (next_frame_at > now) {
        dp_host_delay_ns(next_frame_at - now);
      } else if (now - next_frame_at > frame_ns * 4ULL) {
        next_frame_at = now;
      }
    }
  }

  free(left);
  free(right);
  if (buttons_file) fclose(buttons_file);
  if (dump_file) fclose(dump_file);
  if (sound_file) fclose(sound_file);

  if (exit_code == 0 && api->last_error()) {
    fprintf(stderr, "%s\n", api->last_error());
    exit_code = 1;
  }
  if (exit_code == 0 && (headless || max_frames >= 0)) {
    printf("frames=%lld saves=%u failed=%u\n", frame_no, (unsigned)api->saves_written(), (unsigned)api->saves_failed());
  }

  dp_host_close(host);
  dp_loader_close(&mod);
  return exit_code;
}
