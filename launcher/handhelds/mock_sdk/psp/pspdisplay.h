/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_PSP_DISPLAY_H
#define DP_MOCK_PSP_DISPLAY_H
#include "dp_mock_handheld.h"
#define PSP_DISPLAY_PIXEL_FORMAT_8888 3
#define PSP_DISPLAY_SETBUF_NEXTFRAME 1
static inline int sceDisplaySetMode(int mode, int w, int h) { (void)mode; (void)w; (void)h; return 0; }
static inline int sceDisplayWaitVblankStart(void) { return 0; }
static inline int sceDisplaySetFrameBuf(void *topaddr, int bufferwidth, int pixelformat, int sync) {
  (void)pixelformat; (void)sync;
  dp_mock_hh_capture_fb((const uint32_t *)topaddr, 480, 272, bufferwidth);
  return 0;
}
#endif
