/*
 * Draws what launcher/label_scenes.c draws, for tools/test/launcher-label-scenes.test.mjs to hold
 * against the site's own code, byte for byte. It reads a list of cases, one a line, and writes each
 * one's bytes to a file, one after another:
 *
 *   scene <width> <kind> <seed>                  the scene's pixels
 *   invite <words> <seed>                        the invitation's pixels
 *   row <width> <height> <row>                   that row of a screen, as the wall shows it
 *   soften <width> <height> <seed> <seams...>    made-up pixels, some of them clear, softened
 *   layout <width> <height> <labels>             the rows of a screen, as 32-bit numbers
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "label_scenes.h"

static int write_number(FILE *out, int32_t v) {
  uint8_t b[4] = { (uint8_t)(v & 255), (uint8_t)((v >> 8) & 255), (uint8_t)((v >> 16) & 255), (uint8_t)((v >> 24) & 255) };
  return fwrite(b, 1, 4, out) == 4;
}

/* the made-up pixels of `soften`, the same numbers the test makes */
static uint32_t next(uint32_t *s) {
  uint32_t x = *s;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *s = x;
  return x;
}

static int one(char *line, FILE *out) {
  char what[16];
  int used = 0;
  if (sscanf(line, "%15s%n", what, &used) != 1) return 1;
  line += used;
  if (!strcmp(what, "scene")) {
    int width, kind, ok;
    unsigned long seed;
    uint8_t *px;
    if (sscanf(line, "%d %d %lu", &width, &kind, &seed) != 3 || width <= 0) return 0;
    px = (uint8_t *)malloc((size_t)width * DP_LABEL_SCENE_H * 4);
    ok = px && dp_label_scene(px, width, kind, (uint32_t)seed) && fwrite(px, 4, (size_t)width * DP_LABEL_SCENE_H, out) == (size_t)width * DP_LABEL_SCENE_H;
    free(px);
    return ok;
  }
  if (!strcmp(what, "invite")) {
    int words, ok;
    unsigned long seed;
    size_t size = (size_t)DP_LABEL_PLACE * DP_LABEL_SCENE_H;
    uint8_t *px;
    if (sscanf(line, "%d %lu", &words, &seed) != 2) return 0;
    px = (uint8_t *)malloc(size * 4);
    ok = px && dp_label_invite(px, words, (uint32_t)seed) && fwrite(px, 4, size, out) == size;
    free(px);
    return ok;
  }
  if (!strcmp(what, "row")) {
    int width, height, r, ok = 0;
    dp_label_rows *rows;
    if (sscanf(line, "%d %d %d", &width, &height, &r) != 3) return 0;
    rows = dp_label_layout(width, height, 0, DP_LABEL_SCENE_H);
    if (rows && r >= 0 && r < rows->count) {
      size_t size = (size_t)rows->rows[r].half * DP_LABEL_SCENE_H;
      uint8_t *px = (uint8_t *)malloc(size * 4);
      ok = px && dp_label_row_picture(&rows->rows[r], r, px) && fwrite(px, 4, size, out) == size;
      free(px);
    }
    dp_label_layout_free(rows);
    return ok;
  }
  if (!strcmp(what, "soften")) {
    int width, height, ok, count = 0, seams[32];
    unsigned long seed;
    uint32_t s;
    size_t size;
    uint8_t *in, *px;
    if (sscanf(line, "%d %d %lu%n", &width, &height, &seed, &used) != 3 || width <= 0 || height <= 0) return 0;
    line += used;
    while (count < 32 && sscanf(line, "%d%n", &seams[count], &used) == 1) {
      line += used;
      count++;
    }
    size = (size_t)width * (size_t)height;
    in = (uint8_t *)malloc(size * 4);
    px = (uint8_t *)malloc(size * 4);
    if (!in || !px) {
      free(in);
      free(px);
      return 0;
    }
    s = (uint32_t)seed;
    for (size_t i = 0; i < size; i++) {
      uint32_t v = next(&s);
      uint32_t kind = next(&s) % 8;
      in[i * 4] = (uint8_t)(v & 255);
      in[i * 4 + 1] = (uint8_t)((v >> 8) & 255);
      in[i * 4 + 2] = (uint8_t)((v >> 16) & 255);
      /* mostly solid, some clear, some in between */
      in[i * 4 + 3] = kind == 0 ? 0 : kind == 1 ? (uint8_t)(v >> 24) : 255;
    }
    ok = dp_label_steady(px, in, width, height, seams, count) && fwrite(px, 4, size, out) == size;
    free(in);
    free(px);
    return ok;
  }
  if (!strcmp(what, "layout")) {
    int width, height, labels, ok = 1;
    dp_label_rows *rows;
    if (sscanf(line, "%d %d %d", &width, &height, &labels) != 3) return 0;
    rows = dp_label_layout(width, height, labels, DP_LABEL_SCENE_H);
    if (!rows) return 0;
    ok = ok && write_number(out, rows->count);
    for (int r = 0; r < rows->count; r++) {
      const dp_label_row *row = &rows->rows[r];
      ok = ok && write_number(out, row->place_count);
      for (int k = 0; k < row->place_count; k++) ok = ok && write_number(out, row->places[k]);
      ok = ok && write_number(out, row->half);
      ok = ok && write_number(out, row->label_count);
      for (int k = 0; k < row->label_count; k++) ok = ok && write_number(out, row->labels[k].index) && write_number(out, row->labels[k].place);
      ok = ok && write_number(out, row->invite_place);
      ok = ok && write_number(out, row->invite_place < 0 ? -1 : row->invite_words);
      for (int k = 0; k < row->place_count; k++)
        ok = ok && write_number(out, (int32_t)dp_label_seed_of(r, k)) && write_number(out, dp_label_kind_of(r, k));
    }
    dp_label_layout_free(rows);
    return ok;
  }
  return 0;
}

int main(int argc, char **argv) {
  FILE *in, *out;
  char line[512];
  int n = 0;
  if (argc != 3) {
    fprintf(stderr, "usage: test_label_scenes <cases> <out>\n");
    return 2;
  }
  in = fopen(argv[1], "r");
  out = fopen(argv[2], "wb");
  if (!in || !out) {
    fprintf(stderr, "cannot open the cases or the file to write\n");
    return 2;
  }
  while (fgets(line, sizeof(line), in)) {
    n++;
    if (!one(line, out)) {
      fprintf(stderr, "case %d failed: %s", n, line);
      return 1;
    }
  }
  fclose(in);
  if (fclose(out)) return 1;
  return 0;
}
