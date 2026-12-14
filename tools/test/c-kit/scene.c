// For the C kit's test (c-kit.mjs): draws made-up scenes with the C kit's video (kit/gba/c/video.c), for the test
// to compare with what the JavaScript kit's draws of the same scenes. A scene is what the video hardware holds, the
// writes its H-blanks make, and whether a picture is put behind it:
//   44 halfwords of registers, written in order with gba_write, 512 colours, 512 halfwords of OAM, 0x18000 bytes of
//   VRAM, a count of writes, and each write as { line, what (0 a register, 1 a colour), where, value } in 6 bytes
// then, from the next multiple of 4 bytes, a word that says whether 240 × 160 words of a picture behind it follow.

#include "gba.h"

#define IO_BYTES 0x58

static const uint8_t *writes;
static uint32_t n_writes;
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }
static int32_t les32(const uint8_t *p) { return (int32_t)le32(p); }

static const uint8_t *true_writes;
static uint32_t n_true_writes;

typedef struct { int active, l0, ls, r0, rs; } WinShape;
static WinShape win_shapes[2];
static int test_win_left(int y, void *ctx) { const WinShape *s = (const WinShape *)ctx; return s->l0 + s->ls * y; }
static int test_win_right(int y, void *ctx) { const WinShape *s = (const WinShape *)ctx; return s->r0 + s->rs * y; }

static void hblank(int y) {
  int colours = 0;
  for (uint32_t i = 0; i < n_writes; i++) {
    const uint8_t *w = writes + i * 6;
    if (w[0] != y) continue;
    if (w[1] == 0) gba_write(le16(w + 2), le16(w + 4));
    else { gba_pal[le16(w + 2) & 511] = le16(w + 4); colours = 1; }
  }
  for (uint32_t i = 0; i < n_true_writes; i++) {
    const uint8_t *tw = true_writes + i * 12;
    if (le16(tw) != y) continue;
    gba_write_true(le16(tw + 2), le16(tw + 8), les32(tw + 4));
  }
  if (colours) gba_update_colors();
}

// whether the scene is drawn a line at a time, as a game on the console's clock draws it, with each line's writes made
// after it by the game rather than by an H-blank
static int by_lines;

/** Draws the scene at `scene` into `out`, and returns how many bytes it took. */
uint32_t draw_scene(const uint8_t *scene, uint32_t *out) {
  const uint8_t *p = scene;
  for (int i = 0; i < IO_BYTES; i += 2) gba_write((unsigned)i, le16(p + i));
  p += IO_BYTES;
  for (int i = 0; i < 512; i++) gba_pal[i] = le16(p + i * 2);
  p += 1024;
  for (int i = 0; i < 512; i++) gba_oam[i] = le16(p + i * 2);
  p += 1024;
  for (int i = 0; i < 0x18000; i++) gba_vram[i] = p[i];
  p += 0x18000;
  n_writes = (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24);
  writes = p + 4;
  p += 4 + n_writes * 6;
  p = scene + ((p - scene + 3) & ~3);
  int has_underlay = p[0];
  p += 4;
  gba_underlay = has_underlay ? (const uint32_t *)p : 0;
  if (has_underlay) p += SCREEN_W * SCREEN_H * 4;
  if (by_lines) {
    gba_on_hblank(0);
    for (int y = 0; y < SCREEN_H; y++) {
      gba_draw_lines_to(y, out);
      hblank(y);
    }
  } else {
    gba_on_hblank(hblank);
  }
  gba_draw_frame(out);
  return (uint32_t)(p - scene);
}

// where a wide scene's original screen is put, when the test says (GbaWideView.placed): otherwise its middle
static int place_on, place_x, place_y;

/** Draws the wide scene at `scene` into `out`, and returns how many bytes it took. */
uint32_t draw_wide_scene(const uint8_t *scene, uint32_t *out, int *out_w, int *out_h) {
  const uint8_t *p = scene;
  GbaWideView wide;
  __builtin_memset(&wide, 0, sizeof wide);
  wide.w = les32(p);
  wide.h = les32(p + 4);
  wide.placed = place_on;
  wide.sx = place_x;
  wide.sy = place_y;
  p += 8;
  const uint8_t *io_true_init = p;
  p += GBA_IO_HALFWORDS * 4;
  for (int i = 0; i < 4; i++) {
    wide.layers[i].x.once = les32(p);
    wide.layers[i].x.has_box = les32(p + 4);
    wide.layers[i].x.box_from = les32(p + 8);
    wide.layers[i].x.box_to = les32(p + 12);
    wide.layers[i].x.edge = les32(p + 16);
    wide.layers[i].y.once = les32(p + 20);
    wide.layers[i].y.has_box = les32(p + 24);
    wide.layers[i].y.box_from = les32(p + 28);
    wide.layers[i].y.box_to = les32(p + 32);
    wide.layers[i].y.edge = les32(p + 36);
    p += 40;
  }
  for (int i = 0; i < 2; i++) {
    win_shapes[i].active = les32(p);
    win_shapes[i].l0 = les32(p + 4);
    win_shapes[i].ls = les32(p + 8);
    win_shapes[i].r0 = les32(p + 12);
    win_shapes[i].rs = les32(p + 16);
    p += 20;
    if (win_shapes[i].active) {
      wide.win_left[i] = test_win_left;
      wide.win_right[i] = test_win_right;
      wide.win_ctx[i] = &win_shapes[i];
    }
  }
  static GbaWideSprite wide_sprites[128];
  uint32_t n_ws = le32(p);
  p += 4;
  if (n_ws > 128) n_ws = 128;
  for (uint32_t i = 0; i < n_ws; i++) {
    wide_sprites[i].a = le16(p);
    wide_sprites[i].b = le16(p + 2);
    wide_sprites[i].c = le16(p + 4);
    wide_sprites[i].true_x = les32(p + 8);
    wide_sprites[i].true_y = les32(p + 12);
    p += 16;
  }
  wide.sprites = wide_sprites;
  wide.sprite_count = (int)n_ws;
  n_true_writes = le32(p);
  p += 4;
  true_writes = p;
  p += n_true_writes * 12;

  for (int i = 0; i < IO_BYTES; i += 2) {
    int32_t tv = les32(io_true_init + (i >> 1) * 4);
    if (tv != GBA_NO_TRUE_SCROLL) gba_write_true((unsigned)i, le16(p + i), tv);
    else gba_write((unsigned)i, le16(p + i));
  }
  p += IO_BYTES;
  for (int i = 0; i < 512; i++) gba_pal[i] = le16(p + i * 2);
  p += 1024;
  for (int i = 0; i < 512; i++) gba_oam[i] = le16(p + i * 2);
  p += 1024;
  for (int i = 0; i < 0x18000; i++) gba_vram[i] = p[i];
  p += 0x18000;
  n_writes = le32(p);
  writes = p + 4;
  p += 4 + n_writes * 6;
  p = scene + ((p - scene + 3) & ~3);
  int has_underlay = p[0];
  p += 4;
  gba_underlay = has_underlay ? (const uint32_t *)p : 0;
  if (has_underlay) p += SCREEN_W * SCREEN_H * 4;
  gba_set_wide(&wide);
  if (by_lines) {
    gba_on_hblank(0);
    for (int y = 0; y < SCREEN_H; y++) {
      gba_draw_lines_to(y, out);
      hblank(y);
    }
    gba_draw_frame(out);
  } else {
    gba_on_hblank(hblank);
    gba_draw_frame_wide(out, &wide);
  }
  gba_set_wide(0);
  n_true_writes = 0;
  if (out_w) *out_w = wide.w;
  if (out_h) *out_h = wide.h;
  return (uint32_t)(p - scene);
}

#ifdef __wasm__
static uint8_t input[8 << 20];
static uint32_t output[GBA_MAX_W * GBA_MAX_H];
__attribute__((export_name("input"))) uint8_t *scene_input(void) { return input; }
__attribute__((export_name("draw"))) uint32_t *scene_draw(void) { by_lines = 0; n_true_writes = 0; draw_scene(input, output); return output; }
__attribute__((export_name("drawLines"))) uint32_t *scene_draw_lines(void) { by_lines = 1; n_true_writes = 0; draw_scene(input, output); return output; }
__attribute__((export_name("drawWide"))) uint32_t *scene_draw_wide(void) { by_lines = 0; draw_wide_scene(input, output, 0, 0); return output; }
__attribute__((export_name("drawWideLines"))) uint32_t *scene_draw_wide_lines(void) { by_lines = 1; draw_wide_scene(input, output, 0, 0); return output; }
// the kit's video needs none of these, but its header names them
void game_start(void) {}
void game_step(uint16_t keys) { (void)keys; }
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// scene [--wide [--at <x> <y>]] <scenes> <frames.out>: every scene in <scenes>, one after another, each frame after
// the last; --at puts the original screen's corner there in each wide view, not in its middle
int main(int argc, char **argv) {
  int wide_mode = 0, argi = 1;
  if (argc >= 2 && strcmp(argv[1], "--wide") == 0) { wide_mode = 1; argi = 2; }
  if (wide_mode && argc >= 5 && strcmp(argv[2], "--at") == 0) {
    place_on = 1; place_x = atoi(argv[3]); place_y = atoi(argv[4]); argi = 5;
  }
  if (argc - argi != 2) return 2;
  FILE *f = fopen(argv[argi], "rb"), *out = fopen(argv[argi + 1], "wb");
  if (!f || !out) return 1;
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t *all = malloc((size_t)size);
  if (!all || fread(all, 1, (size_t)size, f) != (size_t)size) return 1;
  static uint32_t frame[GBA_MAX_W * GBA_MAX_H];
  static uint8_t words[GBA_MAX_W * GBA_MAX_H * 4];
  for (long at = 0; at < size;) {
    int fw = SCREEN_W, fh = SCREEN_H;
    at += wide_mode ? draw_wide_scene(all + at, frame, &fw, &fh) : draw_scene(all + at, frame);
    size_t count = (size_t)fw * (size_t)fh;
    for (size_t i = 0; i < count; i++) {
      words[i * 4] = frame[i] & 0xFF; words[i * 4 + 1] = frame[i] >> 8 & 0xFF;
      words[i * 4 + 2] = frame[i] >> 16 & 0xFF; words[i * 4 + 3] = frame[i] >> 24;
    }
    fwrite(words, 1, count * 4, out);
  }
  fclose(out);
  return 0;
}
#endif
