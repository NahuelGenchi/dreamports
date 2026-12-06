/*
 * Desktop mock SDK state implementation for testing launcher/host/{vita,psp,3ds}.c.
 *
 * SPDX-License-Identifier: MIT
 */

#include "dp_mock_handheld.h"
#include <stdlib.h>
#include <string.h>

static dp_mock_hh_state g_mock_hh;

dp_mock_hh_state *dp_mock_hh_get(void) {
  return &g_mock_hh;
}

void dp_mock_hh_reset(int max_frames) {
  free(g_mock_hh.last_fb_rgba);
  free(g_mock_hh.audio_samples);
  memset(&g_mock_hh, 0, sizeof g_mock_hh);
  g_mock_hh.max_frames = max_frames;
}

void dp_mock_hh_capture_fb(const uint32_t *src, int w, int h, int pitch) {
  if (!src || h <= 0 || pitch <= 0) return;
  size_t count = (size_t)pitch * (size_t)h;
  if (count > g_mock_hh.last_fb_cap) {
    uint32_t *nb = (uint32_t *)realloc(g_mock_hh.last_fb_rgba, count * sizeof(uint32_t));
    if (!nb) return;
    g_mock_hh.last_fb_rgba = nb;
    g_mock_hh.last_fb_cap = count;
  }
  memcpy(g_mock_hh.last_fb_rgba, src, count * sizeof(uint32_t));
  g_mock_hh.last_fb_w = w;
  g_mock_hh.last_fb_h = h;
  g_mock_hh.last_fb_pitch = pitch;
  g_mock_hh.frames_rendered++;
}

void dp_mock_hh_push_audio(const int16_t *stereo, int frames) {
  if (!stereo || frames <= 0) return;
  size_t need = g_mock_hh.audio_frames + (size_t)frames;
  if (need > g_mock_hh.audio_cap) {
    size_t ncap = need * 2u;
    if (ncap < 4096u) ncap = 4096u;
    int16_t *nb = (int16_t *)realloc(g_mock_hh.audio_samples, ncap * 2u * sizeof(int16_t));
    if (!nb) return;
    g_mock_hh.audio_samples = nb;
    g_mock_hh.audio_cap = ncap;
  }
  memcpy(g_mock_hh.audio_samples + g_mock_hh.audio_frames * 2u, stereo, (size_t)frames * 2u * sizeof(int16_t));
  g_mock_hh.audio_frames = need;
}
