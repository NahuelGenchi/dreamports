/*
 * Renders the Dreamports La Plata dolphin mark as a rounded-square RGBA app
 * icon at any square resolution using launcher/mark.c. Pure C11, zero SDL3.
 *
 * SPDX-License-Identifier: MIT
 */

#include "mark.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

static uint32_t blend_pixel(uint32_t dst, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  uint32_t dr = dst & 0xFFu;
  uint32_t dg = (dst >> 8) & 0xFFu;
  uint32_t db = (dst >> 16) & 0xFFu;
  uint32_t ia = 255u - (uint32_t)a;
  uint8_t rr = (uint8_t)(((uint32_t)r * a + dr * ia + 127u) / 255u);
  uint8_t gg = (uint8_t)(((uint32_t)g * a + dg * ia + 127u) / 255u);
  uint8_t bb = (uint8_t)(((uint32_t)b * a + db * ia + 127u) / 255u);
  return pack_rgba(rr, gg, bb, 255u);
}

static void draw_rounded_tile(uint32_t *px, int size) {
  double margin = size >= 32 ? (double)size * 0.04 : 0.0;
  double r = (double)size * 0.22;
  double cx0 = margin + r;
  double cy0 = margin + r;
  double cx1 = (double)size - margin - r;
  double cy1 = (double)size - margin - r;
  double border = size >= 48 ? (double)size * 0.035 : 1.0;

  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      double fx = (double)x + 0.5;
      double fy = (double)y + 0.5;
      double dx = fx < cx0 ? (cx0 - fx) : (fx > cx1 ? (fx - cx1) : 0.0);
      double dy = fy < cy0 ? (cy0 - fy) : (fy > cy1 ? (fy - cy1) : 0.0);
      double dist_corner = dx * dx + dy * dy;
      if (fx >= cx0 && fx <= cx1 && fy >= margin && fy <= (double)size - margin) {
        dist_corner = 0.0;
      } else if (fy >= cy0 && fy <= cy1 && fx >= margin && fx <= (double)size - margin) {
        dist_corner = 0.0;
      }
      double max_r2 = r * r;
      if (fx < margin || fx > (double)size - margin || fy < margin || fy > (double)size - margin || dist_corner > max_r2) {
        px[y * size + x] = 0u;
        continue;
      }

      /* Deep Dreamports twilight gradient (#050a24 to #0b1947). */
      double ty = (double)y / (double)(size > 1 ? size - 1 : 1);
      uint8_t br = (uint8_t)(5.0 + ty * 6.0);
      uint8_t bg = (uint8_t)(10.0 + ty * 15.0);
      uint8_t bb = (uint8_t)(36.0 + ty * 35.0);
      uint32_t col = pack_rgba(br, bg, bb, 255u);

      double inner_r = r - border;
      int on_edge = (fx < margin + border || fx > (double)size - margin - border ||
                     fy < margin + border || fy > (double)size - margin - border ||
                     (inner_r > 0.0 && dist_corner > inner_r * inner_r));
      if (on_edge) {
        col = blend_pixel(col, 0x62u, 0xB4u, 0xFFu, 150u);
      }
      px[y * size + x] = col;
    }
  }
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "Usage: %s <size> <out.rgba>\n", argc > 0 ? argv[0] : "icon_dump");
    return 2;
  }
  int size = atoi(argv[1]);
  if (size < 16 || size > 1024) {
    fprintf(stderr, "Icon size must be between 16 and 1024.\n");
    return 2;
  }

  size_t count = (size_t)size * (size_t)size;
  uint32_t *px = (uint32_t *)calloc(count, sizeof(uint32_t));
  uint8_t *bytes = (uint8_t *)malloc(count * 4u);
  if (!px || !bytes) {
    free(px);
    free(bytes);
    return 1;
  }

  draw_rounded_tile(px, size);
  int pad = size >= 32 ? (size * 10) / 100 : 1;
  int mark_sz = size - pad * 2;
  dp_mark_draw(
    px, size, size, pad, pad, mark_sz,
    DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP, DP_THEME_MODE_DARK, size < 48 ? 1 : 0
  );

  for (size_t i = 0; i < count; i++) {
    uint32_t v = px[i];
    bytes[i * 4u + 0u] = (uint8_t)(v & 0xFFu);
    bytes[i * 4u + 1u] = (uint8_t)((v >> 8) & 0xFFu);
    bytes[i * 4u + 2u] = (uint8_t)((v >> 16) & 0xFFu);
    bytes[i * 4u + 3u] = (uint8_t)((v >> 24) & 0xFFu);
  }

  FILE *f = fopen(argv[2], "wb");
  if (!f) {
    free(px);
    free(bytes);
    return 1;
  }
  size_t wrote = fwrite(bytes, 1u, count * 4u, f);
  int bad = fclose(f) != 0 || wrote != count * 4u;
  free(px);
  free(bytes);
  return bad ? 1 : 0;
}
