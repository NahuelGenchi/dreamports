/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_VITA_DISPLAY_H
#define DP_MOCK_VITA_DISPLAY_H
#include "dp_mock_handheld.h"
#define SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 0
#define SCE_DISPLAY_SETBUF_NEXTFRAME 1
typedef struct SceDisplayFrameBuf {
  uint32_t size;
  void *base;
  uint32_t pitch;
  uint32_t pixelformat;
  uint32_t width;
  uint32_t height;
} SceDisplayFrameBuf;
static inline int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *fb, int sync) {
  (void)sync;
  dp_mock_hh_capture_fb((const uint32_t *)fb->base, (int)fb->width, (int)fb->height, (int)fb->pitch);
  return 0;
}
static inline int sceDisplayWaitVblankStart(void) { return 0; }
#endif
