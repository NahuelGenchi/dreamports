/*
 * Pure-C11 H.264 decoder for the clips the site plays on its cards, which the capture tools encode as Constrained
 * Baseline (`avc1.42E01F` in tools/capture/capture.js): progressive 4:2:0 8-bit pictures of I and P slices coded with
 * CAVLC, any number of reference frames, short and long term. Anything else (CABAC, B slices, interlace, 8x8
 * transforms, weighted prediction, slice groups) is refused, so a caller shows the clip's still instead.
 * Zero dependencies, nothing written to disk.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_H264_H
#define DREAMPORTS_LAUNCHER_H264_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct dp_h264 dp_h264;

/** A decoded picture: its planes stay valid until the next call that decodes. */
typedef struct dp_h264_frame {
  const uint8_t *y;
  const uint8_t *u;
  const uint8_t *v;
  int stride_y;
  int stride_c;
  int width;      /* after the stream's cropping */
  int height;
  int full_range; /* video_full_range_flag: 0 is 16..235 */
  int matrix;     /* matrix_coefficients: 1 BT.709, 5 or 6 BT.601, 2 unspecified */
} dp_h264_frame;

dp_h264 *dp_h264_create(void);
void dp_h264_destroy(dp_h264 *d);

/** Forgets every picture, as before the first one: the next must start with an IDR picture. */
void dp_h264_reset(dp_h264 *d);

/**
 * Decodes one NAL unit given without a start code or length (as `avcC` holds its parameter sets).
 * Returns 1 when it was understood or skipped, 0 when the stream is one this decoder refuses or is broken.
 */
int dp_h264_decode_nal(dp_h264 *d, const uint8_t *nal, size_t len);

/**
 * Decodes one access unit of length-prefixed NAL units (an MP4 sample), `nal_length_size` bytes each.
 * Returns 1 and fills `out` when a picture was decoded, 0 when none was or the stream was refused.
 */
int dp_h264_decode_access_unit(dp_h264 *d, const uint8_t *data, size_t len, int nal_length_size, dp_h264_frame *out);

/** Why the last call failed, for a log line. */
const char *dp_h264_error(const dp_h264 *d);

#ifdef __cplusplus
}
#endif

#endif
