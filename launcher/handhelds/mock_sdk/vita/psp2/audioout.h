/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_VITA_AUDIOOUT_H
#define DP_MOCK_VITA_AUDIOOUT_H
#include "dp_mock_handheld.h"
#define SCE_AUDIO_OUT_PORT_TYPE_MAIN 0
#define SCE_AUDIO_OUT_MODE_STEREO 1
static int dp_mock_vita_grain = 768;
static inline int sceAudioOutOpenPort(int type, int len, int freq, int mode) {
  (void)type; (void)mode;
  dp_mock_vita_grain = len;
  dp_mock_hh_get()->audio_rate = freq;
  return 1;
}
static inline int sceAudioOutOutput(int port, const void *buf) {
  (void)port;
  if (buf) dp_mock_hh_push_audio((const int16_t *)buf, dp_mock_vita_grain);
  return 0;
}
static inline int sceAudioOutReleasePort(int port) { (void)port; return 0; }
#endif
