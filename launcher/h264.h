/*
 * Pure-C11 H.264 decoder for the clips the site plays on its cards: the Constrained Baseline ones the capture tools
 * encode (`avc1.42E01F` in tools/capture/capture.js) and High profile ones as x264 makes them. It decodes progressive
 * 4:2:0 8-bit pictures of I, P and B slices, CAVLC or CABAC, with 8x8 transforms, scaling matrices, weighted
 * prediction and any number of reference frames, and gives them back in display order. Anything else (interlace,
 * monochrome, 4:2:2 or 4:4:4, more than 8 bits, SP and SI slices, slice groups) is refused, so a caller shows the
 * clip's still instead. Zero dependencies, nothing written to disk.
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

/** A decoded picture: its planes stay valid until the next picture is taken with dp_h264_next_frame(). */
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
 * Returns 1 when it was decoded, 0 when the stream was refused or is broken. The picture it held may only be due to
 * be shown after later ones are decoded: dp_h264_next_frame() gives the pictures in display order.
 */
int dp_h264_decode_access_unit(dp_h264 *d, const uint8_t *data, size_t len, int nal_length_size);

/** Takes the next picture in display order into `out`; returns 0 when none is due yet. */
int dp_h264_next_frame(dp_h264 *d, dp_h264_frame *out);

/** At the end of the stream: makes every picture still held back due to be shown. */
void dp_h264_flush(dp_h264 *d);

/** Why the last call failed, for a log line. */
const char *dp_h264_error(const dp_h264 *d);

#ifdef __cplusplus
}
#endif

#endif
