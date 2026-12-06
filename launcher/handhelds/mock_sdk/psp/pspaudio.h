/* SPDX-License-Identifier: MIT */
#ifndef DP_MOCK_PSP_AUDIO_H
#define DP_MOCK_PSP_AUDIO_H
#include "dp_mock_handheld.h"
#define PSP_AUDIO_NEXT_CHANNEL (-1)
#define PSP_AUDIO_FORMAT_STEREO 0x00
#define PSP_AUDIO_VOLUME_MAX 0x8000
static int dp_mock_psp_samples = 768;
static inline int sceAudioChReserve(int channel, int samplecount, int format) {
  (void)channel; (void)format;
  dp_mock_psp_samples = samplecount;
  dp_mock_hh_get()->audio_rate = 44100;
  return 0;
}
static inline int sceAudioOutputPannedBlocking(int channel, int leftvol, int rightvol, void *buf) {
  (void)channel; (void)leftvol; (void)rightvol;
  if (buf) dp_mock_hh_push_audio((const int16_t *)buf, dp_mock_psp_samples);
  return 0;
}
static inline int sceAudioChRelease(int channel) { (void)channel; return 0; }
#endif
