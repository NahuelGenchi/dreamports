/*
 * CLI launcher that runs one Dreamport game shared library through launcher/host/.
 * Handles copy verification, remembered paths, optional-copy extras reporting,
 * and the pixel-font setup screen while keeping zero SDL3 headers here.
 *
 * SPDX-License-Identifier: MIT
 */

#include "copies.h"
#include "host/host.h"
#include "loader.h"
#include "profile.h"
#include "setup_ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_OPTIONALS 32
#define MAX_EXTRAS 64
#define MAX_POS_COPIES 16
#define MAX_DROPS 32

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
    "Usage: %s <module.so> [<copy>...] [--profile <dir>] [--save <path>]\n"
    "          [--start-point <words>] [--optional <slot>=<path>] [--extra <id>=0|1]\n"
    "          [--copies-store <path>] [--setup] [--remember | --no-remember]\n"
    "          [--forget-copies] [--drop <path>] [--ui-keys <seq>] [--dump-setup <path>]\n"
    "          [--scale <n>] [--integer-scale] [--volume <0..2>] [--mute]\n"
    "          [--headless] [--frames <n>] [--buttons <path>]\n"
    "          [--dump <path>] [--dump-sound <path>]\n",
    prog ? prog : "dreamports-launcher"
  );
}

static uint32_t parse_script_key(char c) {
  switch (c) {
    case 'U': case 'u': return DP_UI_UP;
    case 'D': case 'd': return DP_UI_DOWN;
    case 'L': case 'l': return DP_UI_LEFT;
    case 'R': case 'r': return DP_UI_RIGHT;
    case 'A': case 'a': return DP_UI_ACTIVATE;
    case 'S': case 's': return DP_UI_SECONDARY;
    case 'P': case 'p': return DP_UI_PLAY;
    case 'B': case 'b': return DP_UI_BACK;
    default: return 0u;
  }
}

static int run_setup_screen(
  dp_host *host,
  dp_copies_state *copies,
  const char *const *drop_paths,
  int drop_count,
  const char *ui_keys_script,
  const char *dump_frame_path,
  int *out_extras_dirty
) {
  dp_setup_ui *ui = (dp_setup_ui *)malloc(sizeof *ui);
  if (!ui) return -1;
  dp_setup_ui_init(ui, copies);

  char missing_note[256];
  dp_copies_disabled_extras_summary(copies, NULL, missing_note, sizeof missing_note);
  if (missing_note[0]) {
    char msg[256];
    snprintf(msg, sizeof msg, "Off without optional copy: %.220s", missing_note);
    dp_setup_ui_set_note(ui, msg, 0);
  }

  if (drop_paths && drop_count > 0) {
    char dnote[256];
    dp_copies_add_files(copies, drop_paths, drop_count, NULL, copies->remember, dnote, sizeof dnote);
    if (dnote[0]) dp_setup_ui_set_note(ui, dnote, !dp_copies_ready(copies));
    dp_setup_ui_init(ui, copies);
    if (dnote[0]) dp_setup_ui_set_note(ui, dnote, !dp_copies_ready(copies));
  }

  FILE *dump_file = dump_frame_path ? fopen(dump_frame_path, "wb") : NULL;
  size_t script_pos = 0;
  size_t script_len = ui_keys_script ? strlen(ui_keys_script) : 0u;
  int result = 0;

  for (;;) {
    dp_host_events ev;
    dp_host_poll(host, &ev);
    if (ev.quit) {
      result = 0;
      break;
    }

    if (ev.drop_ready) {
      int dc = dp_host_dropped_count(host);
      if (dc > 0) {
        const char **arr = (const char **)calloc((size_t)dc, sizeof(const char *));
        if (arr) {
          for (int i = 0; i < dc; i++) arr[i] = dp_host_dropped_path(host, i);
          char dnote[256];
          dp_copies_add_files(copies, arr, dc, NULL, copies->remember, dnote, sizeof dnote);
          if (dnote[0]) dp_setup_ui_set_note(ui, dnote, !dp_copies_ready(copies));
          free(arr);
        }
      }
      dp_host_clear_drops(host);
    }

    if (ev.dialog_done) {
      if (!ev.dialog_canceled) {
        int dc = dp_host_dialog_count(host);
        if (dc > 0) {
          const char **arr = (const char **)calloc((size_t)dc, sizeof(const char *));
          if (arr) {
            for (int i = 0; i < dc; i++) arr[i] = dp_host_dialog_path(host, i);
            const char *pref = (ev.dialog_tag >= 0 && (uint32_t)ev.dialog_tag < copies->slot_count)
              ? copies->slots[ev.dialog_tag].id
              : NULL;
            char dnote[256];
            dp_copies_add_files(copies, arr, dc, pref, copies->remember, dnote, sizeof dnote);
            if (dnote[0]) dp_setup_ui_set_note(ui, dnote, !dp_copies_ready(copies));
            free(arr);
          }
        }
      }
      dp_host_clear_dialog(host);
    }

    uint32_t keys = ev.ui_keys;
    if (script_len > 0u) {
      if (script_pos < script_len) keys |= parse_script_key(ui_keys_script[script_pos++]);
      else {
        result = 0;
        break;
      }
    }

    int pick_slot = -1;
    int act = dp_setup_ui_step_input(ui, copies, keys, ev.mouse_x, ev.mouse_y, ev.mouse_clicked, &pick_slot);

    dp_frame frame;
    dp_setup_ui_render(ui, copies, ev.drag_hover, &frame);
    if (!dp_host_present(host, &frame)) {
      result = -1;
      break;
    }
    if (dump_file) write_frame_pixels(dump_file, &frame);

    if (act == DP_SETUP_ACT_PLAY) {
      result = 1;
      break;
    }
    if (act == DP_SETUP_ACT_QUIT) {
      result = 0;
      break;
    }
    if (act == DP_SETUP_ACT_PICK_FILE && pick_slot >= 0 && (uint32_t)pick_slot < copies->slot_count) {
      const char *ext = copies->info ? copies->info->copies[pick_slot].extensions : NULL;
      int allow_many = copies->slot_count > 1u || copies->slots[pick_slot].kind == DP_COPY_DISC;
      dp_host_open_file_dialog(host, copies->slots[pick_slot].label, ext, allow_many, pick_slot);
    }

    if (!ui_keys_script) dp_host_delay_ns(16000000ULL);
  }

  if (dump_file) fclose(dump_file);
  if (out_extras_dirty) *out_extras_dirty = ui->extras_dirty;
  free(ui);
  return result;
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
  if (argv[1][0] == '-') {
    usage(argv[0]);
    return 2;
  }

  const char *module_path = argv[1];
  const char *pos_copies[MAX_POS_COPIES];
  int pos_copy_count = 0;
  const char *profile_arg = NULL;
  const char *save_path = NULL;
  const char *start_point = "";
  const char *copies_store_arg = NULL;
  const char *ui_keys_script = NULL;
  const char *dump_setup_path = NULL;
  const char *buttons_path = NULL;
  const char *dump_path = NULL;
  const char *dump_sound_path = NULL;
  int show_setup = 0;
  int remember_opt = 1;
  int forget_copies = 0;
  int window_scale = 0;
  int integer_scale = 0;
  float volume = 1.0f;
  int muted = 0;
  int scale_set = 0;
  int int_scale_set = 0;
  int volume_set = 0;
  int mute_set = 0;
  int headless = 0;
  long long max_frames = -1;

  kv_arg optionals[MAX_OPTIONALS];
  int optional_count = 0;
  kv_arg extras[MAX_EXTRAS];
  int extra_count = 0;
  const char *drop_paths[MAX_DROPS];
  int drop_count = 0;

  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--profile") == 0 && i + 1 < argc) {
      profile_arg = argv[++i];
    } else if (strcmp(argv[i], "--save") == 0 && i + 1 < argc) {
      save_path = argv[++i];
    } else if (strcmp(argv[i], "--start-point") == 0 && i + 1 < argc) {
      start_point = argv[++i];
    } else if (strcmp(argv[i], "--copies-store") == 0 && i + 1 < argc) {
      copies_store_arg = argv[++i];
    } else if (strcmp(argv[i], "--setup") == 0) {
      show_setup = 1;
    } else if (strcmp(argv[i], "--remember") == 0) {
      remember_opt = 1;
    } else if (strcmp(argv[i], "--no-remember") == 0) {
      remember_opt = 0;
    } else if (strcmp(argv[i], "--forget-copies") == 0) {
      forget_copies = 1;
    } else if (strcmp(argv[i], "--drop") == 0 && i + 1 < argc) {
      if (drop_count >= MAX_DROPS) {
        fprintf(stderr, "too many --drop arguments\n");
        return 2;
      }
      drop_paths[drop_count++] = argv[++i];
    } else if (strcmp(argv[i], "--ui-keys") == 0 && i + 1 < argc) {
      ui_keys_script = argv[++i];
    } else if (strcmp(argv[i], "--dump-setup") == 0 && i + 1 < argc) {
      dump_setup_path = argv[++i];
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
      scale_set = 1;
    } else if (strcmp(argv[i], "--integer-scale") == 0) {
      integer_scale = 1;
      int_scale_set = 1;
    } else if (strcmp(argv[i], "--volume") == 0 && i + 1 < argc) {
      char *end = NULL;
      volume = strtof(argv[++i], &end);
      if (!end || *end != '\0' || !isfinite(volume) || volume < 0.0f || volume > 2.0f) {
        fprintf(stderr, "invalid --volume value (expected 0.0 to 2.0)\n");
        return 2;
      }
      volume_set = 1;
    } else if (strcmp(argv[i], "--mute") == 0) {
      muted = 1;
      mute_set = 1;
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
    } else if (argv[i][0] != '-') {
      if (pos_copy_count >= MAX_POS_COPIES) {
        fprintf(stderr, "too many positional copy files\n");
        return 2;
      }
      pos_copies[pos_copy_count++] = argv[i];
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

  const char *env_profile = getenv("DREAMPORTS_PROFILE");
  int use_profile = (profile_arg && profile_arg[0]) || (env_profile && env_profile[0]) || (!headless);
  dp_profile profile;
  memset(&profile, 0, sizeof profile);
  if (use_profile) {
    char pdir[DP_PROFILE_PATH_MAX];
    if (!dp_profile_resolve_dir(profile_arg, pdir, sizeof pdir) ||
        !dp_profile_init(&profile, pdir, 1, err, sizeof err) ||
        !dp_profile_load_settings(&profile, err, sizeof err)) {
      fprintf(stderr, "%s\n", err[0] ? err : "failed to initialize profile");
      dp_loader_close(&mod);
      return 1;
    }
    char legacy_copies[DP_COPIES_PATH_MAX];
    if (dp_copies_store_default_path(legacy_copies, sizeof legacy_copies)) {
      (void)dp_profile_migrate_legacy_copies(&profile, legacy_copies, err, sizeof err);
    }
    FILE *schk = fopen(profile.settings_path, "rb");
    if (schk) {
      fclose(schk);
    } else {
      (void)dp_profile_save_settings(&profile, err, sizeof err);
    }
    if (!volume_set) volume = profile.settings.volume;
    if (!mute_set) muted = profile.settings.muted;
    if (!scale_set) window_scale = profile.settings.window_scale;
    if (!int_scale_set) integer_scale = profile.settings.integer_scale;
  }

  const char *store_path = NULL;
  if (copies_store_arg) {
    store_path = copies_store_arg;
  } else if (use_profile) {
    store_path = profile.copies_path;
  }

  dp_copies_state copies;
  dp_copies_init(&copies, info, store_path);
  copies.remember = remember_opt;

  if (forget_copies && store_path) {
    if (!dp_copies_forget_all(&copies, err, sizeof err)) {
      fprintf(stderr, "%s\n", err);
      dp_loader_close(&mod);
      return 1;
    }
  }
  if (!dp_copies_load_remembered(&copies, err, sizeof err)) {
    fprintf(stderr, "%s\n", err);
    dp_loader_close(&mod);
    return 1;
  }

  const char *main_slot = info->copy_count && info->copies[0].id ? info->copies[0].id : "main";
  for (int i = 0; i < optional_count; i++) {
    char note[256];
    int idx = dp_copies_find_slot(&copies, optionals[i].key);
    if (idx < 0) {
      fprintf(stderr, "Unknown copy slot: %s\n", optionals[i].key);
      dp_loader_close(&mod);
      return 1;
    }
    const char *opt_path = optionals[i].val;
    int added = dp_copies_add_files(&copies, &opt_path, 1, optionals[i].key, copies.remember && store_path != NULL, note, sizeof note);
    if (added == 0 && !show_setup) {
      fprintf(stderr, "%s\n", note[0] ? note : "failed to attach optional copy");
      dp_loader_close(&mod);
      return 1;
    }
  }

  if (pos_copy_count > 0) {
    char note[256];
    const char *pref = pos_copy_count == 1 ? main_slot : NULL;
    int added = dp_copies_add_files(&copies, pos_copies, pos_copy_count, pref, copies.remember && store_path != NULL, note, sizeof note);
    if (added == 0 && !show_setup) {
      fprintf(stderr, "%s\n", note[0] ? note : "failed to verify copy");
      dp_loader_close(&mod);
      return 1;
    }
  }

  if (use_profile) {
    dp_profile_apply_extras(&profile, &copies);
  }

  for (int i = 0; i < extra_count; i++) {
    int enabled = atoi(extras[i].val) != 0;
    if (!dp_copies_set_extra(&copies, extras[i].key, enabled, err, sizeof err)) {
      fprintf(stderr, "%s\n", err);
      dp_loader_close(&mod);
      return 1;
    }
  }

  int need_setup = show_setup || (!dp_copies_ready(&copies) && !headless);
  if (!need_setup && !dp_copies_ready(&copies)) {
    for (uint32_t i = 0; i < copies.slot_count; i++) {
      if (copies.slots[i].required && !copies.slots[i].ready) {
        if (copies.slots[i].status[0]) fprintf(stderr, "%s\n", copies.slots[i].status);
        else fprintf(stderr, "Missing required copy: %s\n", copies.slots[i].label);
      }
    }
    char disabled[256];
    dp_copies_disabled_extras_summary(&copies, NULL, disabled, sizeof disabled);
    if (disabled[0]) fprintf(stderr, "Extras off without optional copy: %s\n", disabled);
    dp_loader_close(&mod);
    return 1;
  }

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

  dp_host_config hcfg;
  memset(&hcfg, 0, sizeof hcfg);
  hcfg.title = info->title && info->title[0] ? info->title : "Dreamports";
  hcfg.screen_width = need_setup ? DP_SETUP_WIDTH : (info->screen_width > 0 ? info->screen_width : 240);
  hcfg.screen_height = need_setup ? DP_SETUP_HEIGHT : (info->screen_height > 0 ? info->screen_height : 160);
  hcfg.window_scale = need_setup ? 1 : window_scale;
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

  if (need_setup) {
    int extras_dirty = 0;
    int setup_res = run_setup_screen(host, &copies, drop_paths, drop_count, ui_keys_script, dump_setup_path, &extras_dirty);
    if (use_profile && extras_dirty) {
      dp_profile_capture_extras(&profile, &copies);
      (void)dp_profile_save_settings(&profile, err, sizeof err);
    }
    if (setup_res <= 0) {
      dp_host_close(host);
      dp_loader_close(&mod);
      return setup_res == 0 ? 0 : 1;
    }
  }

  char disabled_summary[256];
  dp_copies_disabled_extras_summary(&copies, NULL, disabled_summary, sizeof disabled_summary);
  if (disabled_summary[0]) {
    fprintf(stderr, "Extras off without optional copy: %s\n", disabled_summary);
  }

  const char *main_ready_path = copies.slot_count && copies.slots[0].path[0] ? copies.slots[0].path : NULL;
  char default_save[4096];
  if (!save_path) {
    if (use_profile) {
      if (!dp_profile_save_path(&profile, info->game_id, default_save, sizeof default_save)) {
        fprintf(stderr, "save path too long\n");
        dp_host_close(host);
        dp_loader_close(&mod);
        return 1;
      }
    } else {
      const char *save_base = dump_path ? dump_path : (main_ready_path ? main_ready_path : module_path);
      if (snprintf(default_save, sizeof default_save, "%s.sav", save_base) >= (int)sizeof default_save) {
        fprintf(stderr, "save path too long\n");
        dp_host_close(host);
        dp_loader_close(&mod);
        return 1;
      }
    }
    save_path = default_save;
  }

  dp_save_guard save_guard;
  dp_save_guard_init(&save_guard, save_path);
  if (!api->set_save_path(save_path)) {
    fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "bad save path");
    dp_host_close(host);
    dp_loader_close(&mod);
    return 1;
  }
  api->set_save_notify(dp_save_guard_on_write, &save_guard);

  if (!dp_copies_apply_to_module(&copies, api, err, sizeof err)) {
    fprintf(stderr, "%s\n", err);
    dp_host_close(host);
    dp_loader_close(&mod);
    return 1;
  }

  if (!dp_save_guard_check_external(&save_guard, err, sizeof err)) {
    fprintf(stderr, "%s\n", err);
    dp_host_close(host);
    dp_loader_close(&mod);
    return 1;
  }
  api->set_start_point(start_point);
  if (!api->start() || api->stopped()) {
    fprintf(stderr, "%s\n", api->last_error() ? api->last_error() : "game start failed");
    dp_host_close(host);
    dp_loader_close(&mod);
    return 1;
  }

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

    if (!dp_save_guard_check_external(&save_guard, err, sizeof err)) {
      fprintf(stderr, "%s\n", err);
      exit_code = 1;
      break;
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
