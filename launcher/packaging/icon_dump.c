/*
 * Renders the Dreamports app icon as RGBA at any size: the web app's Home Screen tile (`tile()` in
 * src/lib/mark-icons.ts), the whole La Plata dolphin mark in the light theme's Leap in Deep colours on white,
 * its box 0.6 * 1.07 of the tile and centred. The mark is the site's own outlines and gradients, through
 * `dp_mark_morph` in launcher/mark.c. Pure C11, zero SDL3.
 *
 *   icon_dump <size> <out.rgba>                       a rounded tile, for a computer's or a phone's app list
 *   icon_dump <width> <height> <out.rgba> rounded|full
 *
 * A phone rounds the web app's square for it; a computer doesn't, so `rounded` draws iOS's corners itself, with
 * a margin of 4% at 32 pixels and up as a computer's own icons have. `full` fills the whole picture, for a
 * console that crops or frames the icon itself.
 *
 * SPDX-License-Identifier: MIT
 */

#include "mark.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The share of the tile the mark's drawing takes, and its box's margin of 3.5% each side (TILES and BOX). */
#define ICON_SHARE 0.6
#define ICON_BOX 1.07
/* iOS's corner, as a share of the tile's side. */
#define ICON_CORNER 0.2237
#define ICON_SUB 4

static int inside_rounded(double fx, double fy, double x0, double y0, double x1, double y1, double r) {
  if (fx < x0 || fx > x1 || fy < y0 || fy > y1) return 0;
  double cx = fx < x0 + r ? x0 + r : (fx > x1 - r ? x1 - r : fx);
  double cy = fy < y0 + r ? y0 + r : (fy > y1 - r ? y1 - r : fy);
  double dx = fx - cx;
  double dy = fy - cy;
  return dx * dx + dy * dy <= r * r;
}

/* White where the tile is, with its corners' edges softened by how much of each pixel they cover. */
static void draw_tile(uint32_t *px, int w, int h, double x0, double y0, double x1, double y1, double r) {
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      int hits = 0;
      for (int sy = 0; sy < ICON_SUB; sy++) {
        for (int sx = 0; sx < ICON_SUB; sx++) {
          double fx = (double)x + ((double)sx + 0.5) / ICON_SUB;
          double fy = (double)y + ((double)sy + 0.5) / ICON_SUB;
          hits += inside_rounded(fx, fy, x0, y0, x1, y1, r);
        }
      }
      uint32_t a = (uint32_t)((hits * 255 + (ICON_SUB * ICON_SUB) / 2) / (ICON_SUB * ICON_SUB));
      px[(size_t)y * (size_t)w + (size_t)x] = a ? ((a << 24) | 0x00FFFFFFu) : 0u;
    }
  }
}

int main(int argc, char **argv) {
  int w = 0;
  int h = 0;
  int rounded = 1;
  const char *out = NULL;
  if (argc == 3) {
    w = h = atoi(argv[1]);
    out = argv[2];
  } else if (argc == 5 && (strcmp(argv[4], "rounded") == 0 || strcmp(argv[4], "full") == 0)) {
    w = atoi(argv[1]);
    h = atoi(argv[2]);
    out = argv[3];
    rounded = strcmp(argv[4], "rounded") == 0;
  } else {
    fprintf(stderr, "Usage: %s <size> <out.rgba> | <width> <height> <out.rgba> rounded|full\n",
            argc > 0 ? argv[0] : "icon_dump");
    return 2;
  }
  if (w < 16 || w > 1024 || h < 16 || h > 1024) {
    fprintf(stderr, "Icon sides must be between 16 and 1024.\n");
    return 2;
  }

  size_t count = (size_t)w * (size_t)h;
  uint32_t *px = (uint32_t *)calloc(count, sizeof(uint32_t));
  uint8_t *bytes = (uint8_t *)malloc(count * 4u);
  dp_mark_morph *mark = dp_mark_morph_create(DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP, DP_THEME_MODE_LIGHT);
  if (!px || !bytes || !mark) {
    free(px);
    free(bytes);
    dp_mark_morph_destroy(mark);
    return 1;
  }

  int small = w < h ? w : h;
  double margin = rounded && small >= 32 ? (double)small * 0.04 : 0.0;
  double x0 = margin;
  double y0 = margin;
  double x1 = (double)w - margin;
  double y1 = (double)h - margin;
  double side = (x1 - x0) < (y1 - y0) ? (x1 - x0) : (y1 - y0);
  draw_tile(px, w, h, x0, y0, x1, y1, rounded ? side * ICON_CORNER : 0.0);

  int box = (int)lround(side * ICON_SHARE * ICON_BOX);
  int bx = (int)lround((x0 + x1 - (double)box) / 2.0);
  int by = (int)lround((y0 + y1 - (double)box) / 2.0);
  dp_mark_morph_draw(mark, px, w, h, bx, by, box);

  for (size_t i = 0; i < count; i++) {
    uint32_t v = px[i];
    bytes[i * 4u + 0u] = (uint8_t)(v & 0xFFu);
    bytes[i * 4u + 1u] = (uint8_t)((v >> 8) & 0xFFu);
    bytes[i * 4u + 2u] = (uint8_t)((v >> 16) & 0xFFu);
    bytes[i * 4u + 3u] = (uint8_t)((v >> 24) & 0xFFu);
  }

  FILE *f = fopen(out, "wb");
  int bad = !f;
  if (f) {
    size_t wrote = fwrite(bytes, 1u, count * 4u, f);
    bad = fclose(f) != 0 || wrote != count * 4u;
  }
  free(px);
  free(bytes);
  dp_mark_morph_destroy(mark);
  return bad ? 1 : 0;
}
