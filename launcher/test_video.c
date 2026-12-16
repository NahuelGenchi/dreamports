/*
 * The cards' recordings decode exactly as ffmpeg decodes them: every frame of every Constrained Baseline recording in
 * public/media, Y then U then V, gives ffmpeg's CRC-32 (`ffmpeg -i <clip>.h264.mp4 -f rawvideo -pix_fmt yuv420p -`).
 * The High profile ones are refused, so their cards keep their stills, and playback loops.
 *
 * SPDX-License-Identifier: MIT
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "video.h"

static uint32_t crc_table[256];

static void crc_init(void) {
  for (uint32_t i = 0; i < 256u; i++) {
    uint32_t c = i;
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    crc_table[i] = c;
  }
}

static uint32_t crc_add(uint32_t crc, const uint8_t *p, size_t n) {
  crc = ~crc;
  for (size_t i = 0; i < n; i++) crc = crc_table[(crc ^ p[i]) & 0xFFu] ^ (crc >> 8);
  return ~crc;
}

static uint32_t crc_frame(uint32_t crc, const dp_h264_frame *f) {
  for (int y = 0; y < f->height; y++) crc = crc_add(crc, f->y + (size_t)y * (size_t)f->stride_y, (size_t)f->width);
  for (int y = 0; y < f->height / 2; y++) crc = crc_add(crc, f->u + (size_t)y * (size_t)f->stride_c, (size_t)f->width / 2u);
  for (int y = 0; y < f->height / 2; y++) crc = crc_add(crc, f->v + (size_t)y * (size_t)f->stride_c, (size_t)f->width / 2u);
  return crc;
}

typedef struct clip_case {
  const char *name;
  int width, height;
  uint32_t frames;
  uint32_t crc;
} clip_case;

static const clip_case CLIPS[] = {
  { "crash-bandicoot-purple-dreamport", 480, 320, 185u, 0xceecc2c2u },
  { "ghosts-n-goblins-dreamport", 512, 480, 324u, 0x3b587a71u },
  { "sonic-advance-2-dreamport", 480, 320, 225u, 0xda8c5062u },
  { "sonic-advance-3-dreamport", 480, 320, 262u, 0xb1d6c03fu },
  { "sonic-battle-dreamport", 480, 320, 311u, 0x497f5b9au },
  { "the-sims-dreamport", 640, 448, 255u, 0xbd5131afu },
};

/* made before the capture tools wrote Constrained Baseline */
static const char *const HIGH[] = { "sonic-advance-dreamport", "sonic-boost-mode", "sonic-rush-boost", "sonic-tricks", "sonic-widescreen" };

static int exists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  fclose(f);
  return 1;
}

int main(int argc, char **argv) {
  const char *media = argc > 1 ? argv[1] : "public/media";
  char path[4096], err[160];
  crc_init();
  int checked = 0;

  for (size_t i = 0; i < sizeof CLIPS / sizeof CLIPS[0]; i++) {
    const clip_case *c = &CLIPS[i];
    snprintf(path, sizeof path, "%s/%s.h264.mp4", media, c->name);
    if (!exists(path)) continue;
    dp_video *v = dp_video_open(path, err, sizeof err);
    if (!v) {
      fprintf(stderr, "%s: %s\n", c->name, err);
      return 1;
    }
    assert(dp_video_width(v) == c->width && dp_video_height(v) == c->height);
    assert(dp_video_frame_count(v) == c->frames);
    uint32_t crc = crc_frame(0u, dp_video_yuv(v));
    for (uint32_t k = 1; k < c->frames; k++) {
      assert(dp_video_seek(v, k, 1) == 1);
      assert(dp_video_current(v) == (int)k);
      crc = crc_frame(crc, dp_video_yuv(v));
    }
    if (crc != c->crc) {
      fprintf(stderr, "%s: frames CRC-32 %08x, ffmpeg's %08x\n", c->name, crc, c->crc);
      return 1;
    }

    /* it loops: past its last frame it starts over, and decodes its first frame as before */
    uint32_t first_crc = 0u;
    {
      dp_video *w = dp_video_open(path, NULL, 0u);
      assert(w);
      first_crc = crc_frame(0u, dp_video_yuv(w));
      dp_video_close(w);
    }
    assert(dp_video_frame_at(v, (uint64_t)dp_video_duration_ms(v)) == 0u);
    assert(dp_video_frame_at(v, (uint64_t)dp_video_duration_ms(v) * 3u + dp_video_frame_start_ms(v, 5u)) == 5u);
    assert(dp_video_seek(v, 0u, 1) == 1);
    assert(dp_video_current(v) == 0);
    assert(crc_frame(0u, dp_video_yuv(v)) == first_crc);

    /* a slow moment skips ahead a few frames at a time rather than stalling */
    assert(dp_video_seek(v, 40u, 4) == 1);
    assert(dp_video_current(v) == 4);

    /* as pixels: opaque, the picture's own size */
    uint32_t *px = (uint32_t *)malloc((size_t)c->width * (size_t)c->height * sizeof(uint32_t));
    assert(px);
    dp_video_to_rgba(v, px, c->width);
    for (int p = 0; p < c->width * c->height; p++) assert((px[p] >> 24) == 0xFFu);
    free(px);
    dp_video_close(v);
    checked++;
  }

  for (size_t i = 0; i < sizeof HIGH / sizeof HIGH[0]; i++) {
    snprintf(path, sizeof path, "%s/%s.h264.mp4", media, HIGH[i]);
    if (!exists(path)) continue;
    dp_video *v = dp_video_open(path, err, sizeof err);
    assert(!v);
    assert(strstr(err, "CABAC"));
  }

  /* not a recording at all */
  static const uint8_t junk[64] = { 0, 0, 0, 16, 'f', 't', 'y', 'p' };
  assert(!dp_video_open_memory(junk, sizeof junk, err, sizeof err));
  assert(!dp_video_open("no/such/file.h264.mp4", err, sizeof err));

  printf("video tests passed (%d recordings checked against ffmpeg)\n", checked);
  return 0;
}
