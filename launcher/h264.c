/*
 * Pure-C11 H.264 Constrained Baseline decoder (see h264.h). Section and table numbers are those of
 * ITU-T Rec. H.264: the CAVLC code tables are its Tables 9-5, 9-7, 9-8, 9-9 and 9-10, the deblocking
 * thresholds its Tables 8-16 and 8-17.
 *
 * SPDX-License-Identifier: MIT
 */

#include "h264.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SPS 32
#define MAX_PPS 256
#define MAX_REFS 16
#define MAX_PICS (MAX_REFS + 2)
#define MAX_MB_SIDE 256 /* 4096 samples */
#define MAX_MMCO 66
#define MAX_MODS 34

enum { MB_SKIP, MB_INTER, MB_I4, MB_I16, MB_PCM };

/* ---------------------------------------------------------------- tables */

/* Table 9-5, coeff_token: [table][4 * TotalCoeff + TrailingOnes], length then code. */
static const uint8_t CT_LEN[4][68] = {
  { 1, 0, 0, 0, 6, 2, 0, 0, 8, 6, 3, 0, 9, 8, 7, 5, 10, 9, 8, 6, 11, 10, 9, 7, 13, 11, 10, 8, 13, 13, 11, 9,
    13, 13, 13, 10, 14, 14, 13, 11, 14, 14, 14, 13, 15, 15, 14, 14, 15, 15, 15, 14, 16, 15, 15, 15, 16, 16, 16, 15,
    16, 16, 16, 16, 16, 16, 16, 16 },
  { 2, 0, 0, 0, 6, 2, 0, 0, 6, 5, 3, 0, 7, 6, 6, 4, 8, 6, 6, 4, 8, 7, 7, 5, 9, 8, 8, 6, 11, 9, 9, 6,
    11, 11, 11, 7, 12, 11, 11, 9, 12, 12, 12, 11, 12, 12, 12, 11, 13, 13, 13, 12, 13, 13, 13, 13, 13, 14, 13, 13,
    14, 14, 14, 13, 14, 14, 14, 14 },
  { 4, 0, 0, 0, 6, 4, 0, 0, 6, 5, 4, 0, 6, 5, 5, 4, 7, 5, 5, 4, 7, 5, 5, 4, 7, 6, 6, 4, 7, 6, 6, 4,
    8, 7, 7, 5, 8, 8, 7, 6, 9, 8, 8, 7, 9, 9, 8, 8, 9, 9, 9, 8, 10, 9, 9, 9, 10, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10 },
  { 6, 0, 0, 0, 6, 6, 0, 0, 6, 6, 6, 0, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6 },
};
static const uint8_t CT_CODE[4][68] = {
  { 1, 0, 0, 0, 5, 1, 0, 0, 7, 4, 1, 0, 7, 6, 5, 3, 7, 6, 5, 3, 7, 6, 5, 4, 15, 6, 5, 4, 11, 14, 5, 4,
    8, 10, 13, 4, 15, 14, 9, 4, 11, 10, 13, 12, 15, 14, 9, 12, 11, 10, 13, 8, 15, 1, 9, 12, 11, 14, 13, 8,
    7, 10, 9, 12, 4, 6, 5, 8 },
  { 3, 0, 0, 0, 11, 2, 0, 0, 7, 7, 3, 0, 7, 10, 9, 5, 7, 6, 5, 4, 4, 6, 5, 6, 7, 6, 5, 8, 15, 6, 5, 4,
    11, 14, 13, 4, 15, 10, 9, 4, 11, 14, 13, 12, 8, 10, 9, 8, 15, 14, 13, 12, 11, 10, 9, 12, 7, 11, 6, 8,
    9, 8, 10, 1, 7, 6, 5, 4 },
  { 15, 0, 0, 0, 15, 14, 0, 0, 11, 15, 13, 0, 8, 12, 14, 12, 15, 10, 11, 11, 11, 8, 9, 10, 9, 14, 13, 9, 8, 10, 9, 8,
    15, 14, 13, 13, 11, 14, 10, 12, 15, 10, 13, 12, 11, 14, 9, 12, 8, 10, 13, 8, 13, 7, 9, 12, 9, 12, 11, 10,
    5, 8, 7, 6, 1, 4, 3, 2 },
  { 3, 0, 0, 0, 0, 1, 0, 0, 4, 5, 6, 0, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
    28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55,
    56, 57, 58, 59, 60, 61, 62, 63 },
};
/* Table 9-5, chroma DC coeff_token (nC = -1) for 4:2:0. */
static const uint8_t CDC_LEN[20] = { 2, 0, 0, 0, 6, 1, 0, 0, 6, 6, 3, 0, 6, 7, 7, 6, 6, 8, 8, 7 };
static const uint8_t CDC_CODE[20] = { 1, 0, 0, 0, 7, 1, 0, 0, 4, 6, 1, 0, 3, 3, 2, 5, 2, 3, 2, 0 };

/* Tables 9-7 and 9-8, total_zeros for 4x4 blocks: [TotalCoeff - 1][total_zeros]. */
static const uint8_t TZ_LEN[15][16] = {
  { 1, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 9 }, { 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 6, 6, 6, 6 },
  { 4, 3, 3, 3, 4, 4, 3, 3, 4, 5, 5, 6, 5, 6 },       { 5, 3, 4, 4, 3, 3, 3, 4, 3, 4, 5, 5, 5 },
  { 4, 4, 4, 3, 3, 3, 3, 3, 4, 5, 4, 5 },             { 6, 5, 3, 3, 3, 3, 3, 3, 4, 3, 6 },
  { 6, 5, 3, 3, 3, 2, 3, 4, 3, 6 },                   { 6, 4, 5, 3, 2, 2, 3, 3, 6 },
  { 6, 6, 4, 2, 2, 3, 2, 5 },                         { 5, 5, 3, 2, 2, 2, 4 },
  { 4, 4, 3, 3, 1, 3 },                               { 4, 4, 2, 1, 3 },
  { 3, 3, 1, 2 },                                     { 2, 2, 1 },
  { 1, 1 },
};
static const uint8_t TZ_CODE[15][16] = {
  { 1, 3, 2, 3, 2, 3, 2, 3, 2, 3, 2, 3, 2, 3, 2, 1 }, { 7, 6, 5, 4, 3, 5, 4, 3, 2, 3, 2, 3, 2, 1, 0 },
  { 5, 7, 6, 5, 4, 3, 4, 3, 2, 3, 2, 1, 1, 0 },       { 3, 7, 5, 4, 6, 5, 4, 3, 3, 2, 2, 1, 0 },
  { 5, 4, 3, 7, 6, 5, 4, 3, 2, 1, 1, 0 },             { 1, 1, 7, 6, 5, 4, 3, 2, 1, 1, 0 },
  { 1, 1, 5, 4, 3, 3, 2, 1, 1, 0 },                   { 1, 1, 1, 3, 3, 2, 2, 1, 0 },
  { 1, 0, 1, 3, 2, 1, 1, 1 },                         { 1, 0, 1, 3, 2, 1, 1 },
  { 0, 1, 1, 2, 1, 3 },                               { 0, 1, 1, 1, 1 },
  { 0, 1, 1, 1 },                                     { 0, 1, 1 },
  { 0, 1 },
};
/* Table 9-9, total_zeros for 4:2:0 chroma DC: [TotalCoeff - 1][total_zeros]. */
static const uint8_t TZC_LEN[3][4] = { { 1, 2, 3, 3 }, { 1, 2, 2, 0 }, { 1, 1, 0, 0 } };
static const uint8_t TZC_CODE[3][4] = { { 1, 1, 1, 0 }, { 1, 1, 0, 0 }, { 1, 0, 0, 0 } };
/* Table 9-10, run_before: [min(zerosLeft, 7) - 1][run_before]. */
static const uint8_t RB_LEN[7][16] = {
  { 1, 1 }, { 1, 2, 2 }, { 2, 2, 2, 2 }, { 2, 2, 2, 3, 3 }, { 2, 2, 3, 3, 3, 3 }, { 2, 3, 3, 3, 3, 3, 3 },
  { 3, 3, 3, 3, 3, 3, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
};
static const uint8_t RB_CODE[7][16] = {
  { 1, 0 }, { 1, 1, 0 }, { 3, 2, 1, 0 }, { 3, 2, 1, 1, 0 }, { 3, 2, 3, 2, 1, 0 }, { 3, 0, 1, 3, 2, 5, 4 },
  { 7, 6, 5, 4, 3, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
};

/* Table 9-4, coded_block_pattern from its codeNum for 4:2:0: intra 4x4 and inter. */
static const uint8_t CBP_INTRA[48] = {
  47, 31, 15, 0, 23, 27, 29, 30, 7, 11, 13, 14, 39, 43, 45, 46, 16, 3, 5, 10, 12, 19, 21, 26,
  28, 35, 37, 42, 44, 1, 2, 4, 8, 17, 18, 20, 24, 6, 9, 22, 25, 32, 33, 34, 36, 40, 38, 41,
};
static const uint8_t CBP_INTER[48] = {
  0, 16, 1, 2, 4, 8, 32, 3, 5, 10, 12, 15, 47, 7, 11, 13, 14, 6, 9, 31, 35, 37, 42, 44,
  33, 34, 36, 40, 39, 43, 45, 46, 17, 18, 20, 24, 19, 21, 26, 28, 23, 27, 29, 30, 22, 25, 38, 41,
};

/* 8.5.6, the frame zig-zag scan: scan position to raster position in a 4x4 block. */
static const uint8_t ZIGZAG[16] = { 0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15 };

/* 8.5.9, normAdjust4x4 by qP % 6 and the position's class. */
static const uint8_t NORM[6][3] = { { 10, 16, 13 }, { 11, 18, 14 }, { 13, 20, 16 },
                                    { 14, 23, 18 }, { 16, 25, 20 }, { 18, 29, 23 } };
static const uint8_t POS_CLASS[16] = { 0, 2, 0, 2, 2, 1, 2, 1, 0, 2, 0, 2, 2, 1, 2, 1 };

/* Table 8-15, QPc from qPI. */
static const uint8_t CHROMA_QP[52] = {
  0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
  26, 27, 28, 29, 29, 30, 31, 32, 32, 33, 34, 34, 35, 35, 36, 36, 37, 37, 37, 38, 38, 38, 39, 39, 39, 39,
};

/* Tables 8-16 and 8-17. */
static const uint8_t ALPHA[52] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 5, 6, 7, 8, 9, 10, 12, 13,
  15, 17, 20, 22, 25, 28, 32, 36, 40, 45, 50, 56, 63, 71, 80, 90, 101, 113, 127, 144, 162, 182, 203, 226, 255, 255,
};
static const uint8_t BETA[52] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4,
  6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18,
};
static const uint8_t TC0[52][3] = {
  { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 },
  { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 },
  { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 },
  { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 2 }, { 1, 1, 2 }, { 1, 1, 2 }, { 1, 1, 2 }, { 1, 2, 3 },
  { 1, 2, 3 }, { 2, 2, 3 }, { 2, 2, 4 }, { 2, 3, 4 }, { 2, 3, 4 }, { 3, 3, 5 }, { 3, 4, 6 }, { 3, 4, 6 },
  { 4, 5, 7 }, { 4, 5, 8 }, { 4, 6, 9 }, { 5, 7, 10 }, { 6, 8, 11 }, { 6, 8, 13 }, { 7, 10, 14 }, { 8, 11, 16 },
  { 9, 12, 18 }, { 10, 13, 20 }, { 11, 15, 23 }, { 13, 17, 25 },
};

/* a 4x4 block's place in a macroblock, by its index in decoding order (6.4.3) */
static const uint8_t BLK_X[16] = { 0, 1, 0, 1, 2, 3, 2, 3, 0, 1, 0, 1, 2, 3, 2, 3 };
static const uint8_t BLK_Y[16] = { 0, 0, 1, 1, 0, 0, 1, 1, 2, 2, 3, 3, 2, 2, 3, 3 };

static int blk_of(int bx, int by) { return ((by >> 1) * 2 + (bx >> 1)) * 4 + (by & 1) * 2 + (bx & 1); }

static inline int clip3(int lo, int hi, int v) { return v < lo ? lo : (v > hi ? hi : v); }
static inline uint8_t clip1(int v) { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }
static inline int iabs(int v) { return v < 0 ? -v : v; }
static inline int median3(int a, int b, int c) {
  int mx = a > b ? a : b;
  int mn = a < b ? a : b;
  return c > mx ? mx : (c < mn ? mn : c);
}

/* ---------------------------------------------------------------- bits */

typedef struct br {
  const uint8_t *p;
  size_t size; /* bytes, with 8 zero bytes after them */
  size_t bits; /* bits of payload */
  size_t pos;
  int err;
} br;

static uint32_t br_peek(const br *b) {
  size_t at = b->pos >> 3;
  if (at + 5u > b->size) return 0u;
  uint64_t v = ((uint64_t)b->p[at] << 32) | ((uint64_t)b->p[at + 1] << 24) | ((uint64_t)b->p[at + 2] << 16) |
               ((uint64_t)b->p[at + 3] << 8) | (uint64_t)b->p[at + 4];
  return (uint32_t)(v >> (8u - (b->pos & 7u)));
}

static void br_skip(br *b, int n) {
  b->pos += (size_t)n;
  if (b->pos > b->bits) b->err = 1;
}

static uint32_t br_u(br *b, int n) {
  if (n <= 0) return 0u;
  uint32_t v = br_peek(b) >> (32 - n);
  br_skip(b, n);
  return v;
}

static int clz32(uint32_t v) {
#if defined(__GNUC__) || defined(__clang__)
  return v ? __builtin_clz(v) : 32;
#else
  int n = 0;
  if (!v) return 32;
  while (!(v & 0x80000000u)) {
    v <<= 1;
    n++;
  }
  return n;
#endif
}

static uint32_t br_ue(br *b) {
  int lz = clz32(br_peek(b));
  if (lz > 31) {
    b->err = 1;
    return 0u;
  }
  br_skip(b, lz + 1);
  return ((1u << lz) - 1u) + br_u(b, lz);
}

static int32_t br_se(br *b) {
  uint32_t k = br_ue(b);
  return (k & 1u) ? (int32_t)((k + 1u) / 2u) : -(int32_t)(k / 2u);
}

static int br_more_data(const br *b) { return b->pos < b->bits; }

/* ---------------------------------------------------------------- state */

typedef struct sps_t {
  int valid;
  int log2_max_frame_num;
  int poc_type;
  int log2_max_poc_lsb;
  int delta_pic_order_always_zero;
  int max_num_ref_frames;
  int mb_w, mb_h;
  int crop_l, crop_r, crop_t, crop_b;
  int full_range;
  int matrix;
} sps_t;

typedef struct pps_t {
  int valid;
  int sps_id;
  int bottom_field_pic_order;
  int num_ref_idx_default;
  int pic_init_qp;
  int chroma_qp_offset;
  int deblocking_control;
  int constrained_intra;
  int redundant_pic_cnt;
} pps_t;

typedef struct pic_t {
  uint8_t *buf;
  uint8_t *y, *u, *v;
  int frame_num;
  int frame_num_wrap;
  int ref; /* 0 unused, 1 short term, 2 long term */
  int long_idx;
  int busy;
} pic_t;

typedef struct mb_t {
  uint32_t slice;
  uint8_t type;
  uint8_t qp;
  int8_t cqp_off;
  uint8_t dbk_disable;
  int8_t dbk_alpha; /* FilterOffsetA */
  int8_t dbk_beta;
  uint8_t nz[16];     /* total coefficients of each luma 4x4 block, raster */
  uint8_t nzc[2][4];  /* and of each chroma 4x4 block */
  int8_t ipred[16];   /* Intra4x4PredMode, raster */
  int8_t ref[16];     /* refIdxL0, raster, -1 intra */
  int8_t refpic[16];  /* the picture referred to, -1 intra */
  int16_t mv[16][2];
} mb_t;

typedef struct mmco_t {
  int op, a, b;
} mmco_t;

typedef struct slice_t {
  const sps_t *sps;
  const pps_t *pps;
  int type; /* 0 P, 2 I */
  int first_mb;
  int frame_num;
  int idr;
  int nal_ref_idc;
  int num_ref_active;
  int qp;
  int disable_dbk, alpha_off, beta_off;
  int long_term_reference_flag;
  int adaptive;
  int mmco_n;
  mmco_t mmco[MAX_MMCO];
  int mod_n;
  int mod[MAX_MODS][2];
  int list[MAX_REFS + 1]; /* picture indexes */
} slice_t;

struct dp_h264 {
  sps_t sps[MAX_SPS];
  pps_t pps[MAX_PPS];
  const sps_t *act;
  int mb_w, mb_h;
  int pw, ph, cw, chh;
  int npics;
  pic_t pics[MAX_PICS];
  mb_t *mbs;
  int cur;          /* picture being decoded, -1 none */
  slice_t first;    /* the picture's first slice, for its marking */
  int have_idr;
  int max_long_idx; /* -1: no long-term frame indexes */
  uint32_t slice_id;
  /* the macroblock being decoded */
  int mx, my, addr;
  uint32_t cur_slice;
  int constrained;
  uint8_t *rbsp;
  size_t rbsp_cap;
  char err[112];
};

static int fail(dp_h264 *d, const char *why) {
  snprintf(d->err, sizeof d->err, "%s", why);
  return 0;
}

/* ---------------------------------------------------------------- parameter sets */

static void skip_scaling_list(br *b, int n) {
  int last = 8, next = 8;
  for (int j = 0; j < n; j++) {
    if (next) next = (last + br_se(b) + 256) % 256;
    last = next ? next : last;
  }
}

static int parse_sps(dp_h264 *d, br *b) {
  int profile = (int)br_u(b, 8);
  br_skip(b, 16); /* constraint flags, level */
  uint32_t id = br_ue(b);
  if (id >= MAX_SPS) return fail(d, "Bad sequence parameter set id.");
  sps_t s;
  memset(&s, 0, sizeof s);
  s.matrix = 2;
  if (profile == 100 || profile == 110 || profile == 122 || profile == 244 || profile == 44 || profile == 83 ||
      profile == 86 || profile == 118 || profile == 128 || profile == 138 || profile == 139 || profile == 134 ||
      profile == 135) {
    if (br_ue(b) != 1u) return fail(d, "Only 4:2:0 pictures are decoded.");
    if (br_ue(b) != 0u || br_ue(b) != 0u) return fail(d, "Only 8-bit pictures are decoded.");
    br_skip(b, 1);
    if (br_u(b, 1)) {
      for (int i = 0; i < 8; i++) {
        if (br_u(b, 1)) skip_scaling_list(b, i < 6 ? 16 : 64);
      }
      return fail(d, "Scaling matrices aren't decoded.");
    }
  }
  s.log2_max_frame_num = (int)br_ue(b) + 4;
  s.poc_type = (int)br_ue(b);
  if (s.poc_type == 0) {
    s.log2_max_poc_lsb = (int)br_ue(b) + 4;
  } else if (s.poc_type == 1) {
    s.delta_pic_order_always_zero = (int)br_u(b, 1);
    (void)br_se(b);
    (void)br_se(b);
    uint32_t n = br_ue(b);
    if (n > 255u) return fail(d, "Bad picture order cycle.");
    for (uint32_t i = 0; i < n; i++) (void)br_se(b);
  } else if (s.poc_type != 2) {
    return fail(d, "Bad picture order type.");
  }
  s.max_num_ref_frames = (int)br_ue(b);
  br_skip(b, 1); /* gaps_in_frame_num_value_allowed_flag */
  s.mb_w = (int)br_ue(b) + 1;
  s.mb_h = (int)br_ue(b) + 1;
  if (!br_u(b, 1)) return fail(d, "Interlaced pictures aren't decoded.");
  br_skip(b, 1); /* direct_8x8_inference_flag */
  if (br_u(b, 1)) {
    s.crop_l = 2 * (int)br_ue(b);
    s.crop_r = 2 * (int)br_ue(b);
    s.crop_t = 2 * (int)br_ue(b);
    s.crop_b = 2 * (int)br_ue(b);
  }
  if (br_u(b, 1)) { /* VUI: only the colour description is needed */
    if (br_u(b, 1)) {
      if (br_u(b, 8) == 255u) br_skip(b, 32);
    }
    if (br_u(b, 1)) br_skip(b, 1);
    if (br_u(b, 1)) {
      br_skip(b, 3);
      s.full_range = (int)br_u(b, 1);
      if (br_u(b, 1)) {
        br_skip(b, 16);
        s.matrix = (int)br_u(b, 8);
      }
    }
  }
  if (b->err) return fail(d, "Truncated sequence parameter set.");
  if (s.mb_w > MAX_MB_SIDE || s.mb_h > MAX_MB_SIDE) return fail(d, "The picture is too big.");
  if (s.max_num_ref_frames > MAX_REFS) return fail(d, "Too many reference frames.");
  if (s.crop_l + s.crop_r >= s.mb_w * 16 || s.crop_t + s.crop_b >= s.mb_h * 16) return fail(d, "Bad cropping.");
  s.valid = 1;
  d->sps[id] = s;
  return 1;
}

static int parse_pps(dp_h264 *d, br *b) {
  uint32_t id = br_ue(b);
  if (id >= MAX_PPS) return fail(d, "Bad picture parameter set id.");
  pps_t p;
  memset(&p, 0, sizeof p);
  uint32_t sps_id = br_ue(b);
  if (sps_id >= MAX_SPS) return fail(d, "Bad sequence parameter set id.");
  p.sps_id = (int)sps_id;
  if (br_u(b, 1)) return fail(d, "CABAC isn't decoded: only Constrained Baseline.");
  p.bottom_field_pic_order = (int)br_u(b, 1);
  if (br_ue(b) != 0u) return fail(d, "Slice groups aren't decoded.");
  p.num_ref_idx_default = (int)br_ue(b) + 1;
  (void)br_ue(b);
  if (br_u(b, 1)) return fail(d, "Weighted prediction isn't decoded.");
  br_skip(b, 2); /* weighted_bipred_idc */
  p.pic_init_qp = 26 + br_se(b);
  (void)br_se(b);
  p.chroma_qp_offset = br_se(b);
  p.deblocking_control = (int)br_u(b, 1);
  p.constrained_intra = (int)br_u(b, 1);
  p.redundant_pic_cnt = (int)br_u(b, 1);
  if (br_more_data(b)) {
    if (br_u(b, 1)) return fail(d, "8x8 transforms aren't decoded.");
    if (br_u(b, 1)) return fail(d, "Scaling matrices aren't decoded.");
    if (br_se(b) != p.chroma_qp_offset) return fail(d, "A second chroma offset isn't decoded.");
  }
  if (b->err) return fail(d, "Truncated picture parameter set.");
  if (p.redundant_pic_cnt) return fail(d, "Redundant pictures aren't decoded.");
  if (p.num_ref_idx_default > 32 || p.chroma_qp_offset < -12 || p.chroma_qp_offset > 12) {
    return fail(d, "Bad picture parameter set.");
  }
  p.valid = 1;
  d->pps[id] = p;
  return 1;
}

/* ---------------------------------------------------------------- pictures */

static void free_pics(dp_h264 *d) {
  for (int i = 0; i < MAX_PICS; i++) {
    free(d->pics[i].buf);
    memset(&d->pics[i], 0, sizeof d->pics[i]);
  }
  free(d->mbs);
  d->mbs = NULL;
  d->npics = 0;
  d->act = NULL;
  d->cur = -1;
}

static int activate(dp_h264 *d, const sps_t *s) {
  if (d->act && d->act->mb_w == s->mb_w && d->act->mb_h == s->mb_h &&
      d->act->max_num_ref_frames == s->max_num_ref_frames && d->npics) {
    d->act = s;
    return 1;
  }
  free_pics(d);
  d->mb_w = s->mb_w;
  d->mb_h = s->mb_h;
  d->pw = s->mb_w * 16;
  d->ph = s->mb_h * 16;
  d->cw = d->pw / 2;
  d->chh = d->ph / 2;
  size_t luma = (size_t)d->pw * (size_t)d->ph;
  size_t chroma = (size_t)d->cw * (size_t)d->chh;
  int n = s->max_num_ref_frames + 2;
  for (int i = 0; i < n; i++) {
    d->pics[i].buf = (uint8_t *)calloc(luma + 2u * chroma, 1u);
    if (!d->pics[i].buf) {
      free_pics(d);
      return fail(d, "Out of memory.");
    }
    d->pics[i].y = d->pics[i].buf;
    d->pics[i].u = d->pics[i].buf + luma;
    d->pics[i].v = d->pics[i].buf + luma + chroma;
  }
  d->mbs = (mb_t *)calloc((size_t)s->mb_w * (size_t)s->mb_h, sizeof(mb_t));
  if (!d->mbs) {
    free_pics(d);
    return fail(d, "Out of memory.");
  }
  d->npics = n;
  d->act = s;
  d->have_idr = 0;
  return 1;
}

/* ---------------------------------------------------------------- neighbours */

/* The macroblock covering luma (x, y) of the current one's, x and y from -1 to 16, if it can be used: in the
   picture, decoded and in the same slice. */
static mb_t *nb_mb(dp_h264 *d, int x, int y) {
  int mx = d->mx + (x < 0 ? -1 : (x >= 16 ? 1 : 0));
  int my = d->my + (y < 0 ? -1 : (y >= 16 ? 1 : 0));
  if (mx < 0 || mx >= d->mb_w || my < 0 || my >= d->mb_h) return NULL;
  int addr = my * d->mb_w + mx;
  if (addr > d->addr) return NULL;
  mb_t *m = &d->mbs[addr];
  return m->slice == d->cur_slice ? m : NULL;
}

static int is_intra(const mb_t *m) { return m->type == MB_I4 || m->type == MB_I16 || m->type == MB_PCM; }

/* a neighbour's samples for intra prediction (8.3.1.2): constrained intra prediction leaves out inter ones */
static int intra_ok(dp_h264 *d, int x, int y) {
  mb_t *m = nb_mb(d, x, y);
  return m && (!d->constrained || is_intra(m));
}

static int luma_nc(dp_h264 *d, int bx, int by) {
  int x = bx * 4, y = by * 4;
  mb_t *a = nb_mb(d, x - 1, y);
  mb_t *b = nb_mb(d, x, y - 1);
  int na = a ? a->nz[(by * 4) + ((bx + 3) & 3)] : 0;
  int nb = b ? b->nz[((by + 3) & 3) * 4 + bx] : 0;
  if (a && b) return (na + nb + 1) >> 1;
  return a ? na : (b ? nb : 0);
}

static int chroma_nc(dp_h264 *d, int c, int bx, int by) {
  mb_t *a = bx ? &d->mbs[d->addr] : nb_mb(d, -1, by * 8);
  mb_t *b = by ? &d->mbs[d->addr] : nb_mb(d, bx * 8, -1);
  int na = a ? a->nzc[c][by * 2 + (bx ^ 1)] : 0;
  int nb = b ? b->nzc[c][(by ^ 1) * 2 + bx] : 0;
  if (a && b) return (na + nb + 1) >> 1;
  return a ? na : (b ? nb : 0);
}

/* ---------------------------------------------------------------- residual (9.2) */

static int read_vlc(br *b, const uint8_t *len, const uint8_t *code, int n) {
  uint32_t v = br_peek(b);
  for (int k = 0; k < n; k++) {
    int l = len[k];
    if (l && (v >> (32 - l)) == code[k]) {
      br_skip(b, l);
      return k;
    }
  }
  b->err = 1;
  return -1;
}

/* Fills lev[offset ..] in scan order with a block's levels; returns TotalCoeff, or -1 on a broken stream. */
static int residual_block(br *b, int16_t *lev, int offset, int maxn, int nc) {
  int k = nc < 0 ? read_vlc(b, CDC_LEN, CDC_CODE, 20)
                 : read_vlc(b, CT_LEN[nc < 2 ? 0 : (nc < 4 ? 1 : (nc < 8 ? 2 : 3))],
                            CT_CODE[nc < 2 ? 0 : (nc < 4 ? 1 : (nc < 8 ? 2 : 3))], 68);
  if (k < 0) return -1;
  int tc = k >> 2, t1 = k & 3;
  if (tc == 0) return 0;
  if (tc > maxn) return -1;
  int level[16], run[16];
  int suffix_len = (tc > 10 && t1 < 3) ? 1 : 0;
  for (int i = 0; i < tc; i++) {
    if (i < t1) {
      level[i] = br_u(b, 1) ? -1 : 1;
      continue;
    }
    int prefix = clz32(br_peek(b));
    if (prefix > 25) return -1;
    br_skip(b, prefix + 1);
    int code = (prefix < 15 ? prefix : 15) << suffix_len;
    int size = (prefix == 14 && suffix_len == 0) ? 4 : (prefix >= 15 ? prefix - 3 : suffix_len);
    if (size > 0) code += (int)br_u(b, size);
    if (prefix >= 15 && suffix_len == 0) code += 15;
    if (prefix >= 16) code += (1 << (prefix - 3)) - 4096;
    if (i == t1 && t1 < 3) code += 2;
    level[i] = (code % 2 == 0) ? (code + 2) / 2 : -((code + 1) / 2);
    if (suffix_len == 0) suffix_len = 1;
    if (iabs(level[i]) > (3 << (suffix_len - 1)) && suffix_len < 6) suffix_len++;
  }
  int zeros = 0;
  if (tc < maxn) {
    zeros = maxn == 4 ? read_vlc(b, TZC_LEN[tc - 1], TZC_CODE[tc - 1], 4 - tc + 1)
                      : read_vlc(b, TZ_LEN[tc - 1], TZ_CODE[tc - 1], 16 - tc + 1);
    if (zeros < 0 || zeros + tc > maxn) return -1;
  }
  int left = zeros;
  for (int i = 0; i < tc - 1; i++) {
    if (left > 0) {
      int t = left < 7 ? left - 1 : 6;
      run[i] = read_vlc(b, RB_LEN[t], RB_CODE[t], t < 6 ? t + 2 : 15);
      if (run[i] < 0 || run[i] > left) return -1;
    } else {
      run[i] = 0;
    }
    left -= run[i];
  }
  run[tc - 1] = left;
  int pos = -1;
  for (int i = tc - 1; i >= 0; i--) {
    pos += run[i] + 1;
    if (pos >= maxn) return -1;
    lev[offset + pos] = (int16_t)level[i];
  }
  return b->err ? -1 : tc;
}

/* ---------------------------------------------------------------- transform (8.5) */

static void idct4_add(uint8_t *dst, int stride, const int32_t *d) {
  int32_t t[16];
  for (int i = 0; i < 4; i++) {
    const int32_t *r = d + i * 4;
    int32_t e0 = r[0] + r[2], e1 = r[0] - r[2], e2 = (r[1] >> 1) - r[3], e3 = r[1] + (r[3] >> 1);
    t[i * 4 + 0] = e0 + e3;
    t[i * 4 + 1] = e1 + e2;
    t[i * 4 + 2] = e1 - e2;
    t[i * 4 + 3] = e0 - e3;
  }
  for (int j = 0; j < 4; j++) {
    int32_t a = t[j], b = t[4 + j], c = t[8 + j], e = t[12 + j];
    int32_t g0 = a + c, g1 = a - c, g2 = (b >> 1) - e, g3 = b + (e >> 1);
    int32_t h[4] = { g0 + g3, g1 + g2, g1 - g2, g0 - g3 };
    for (int i = 0; i < 4; i++) dst[i * stride + j] = clip1(dst[i * stride + j] + ((h[i] + 32) >> 6));
  }
}

/* Scales a block's levels (raster) for qP; the DC is left as `dc` when `has_dc` is 0 (8.5.12.1). */
static void dequant(const int16_t *c, int qp, int32_t *d, int keep_dc, int32_t dc) {
  int m = qp % 6, sh = qp / 6;
  for (int i = 0; i < 16; i++) d[i] = ((int32_t)c[i] * NORM[m][POS_CLASS[i]]) * (1 << sh);
  if (keep_dc) d[0] = dc;
}

static int any_nonzero(const int16_t *c, int from) {
  for (int i = from; i < 16; i++) {
    if (c[i]) return 1;
  }
  return 0;
}

/* ---------------------------------------------------------------- intra prediction (8.3) */

static void pred4x4(dp_h264 *d, uint8_t *dst, int stride, int bx, int by, int mode) {
  int left = bx > 0 || intra_ok(d, -1, by * 4);
  int top = by > 0 || intra_ok(d, bx * 4, -1);
  int tl = (bx > 0 && by > 0) ? 1 : intra_ok(d, bx * 4 - 1, by * 4 - 1);
  int tr;
  if (by > 0) tr = bx < 3 && blk_of(bx + 1, by - 1) < blk_of(bx, by);
  else tr = intra_ok(d, bx * 4 + 4, -1);
  uint8_t T[9], L[4];
  T[0] = tl ? dst[-stride - 1] : 128;
  for (int x = 0; x < 4; x++) T[1 + x] = top ? dst[-stride + x] : 128;
  for (int x = 4; x < 8; x++) T[1 + x] = tr ? dst[-stride + x] : T[4];
  for (int y = 0; y < 4; y++) L[y] = left ? dst[y * stride - 1] : 128;
#define PT(x) ((int)T[(x) + 1])
#define PL(y) ((y) < 0 ? (int)T[0] : (int)L[(y)])
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      int v;
      switch (mode) {
        case 0: v = PT(x); break;
        case 1: v = PL(y); break;
        case 2:
          if (left && top) v = (PT(0) + PT(1) + PT(2) + PT(3) + PL(0) + PL(1) + PL(2) + PL(3) + 4) >> 3;
          else if (left) v = (PL(0) + PL(1) + PL(2) + PL(3) + 2) >> 2;
          else if (top) v = (PT(0) + PT(1) + PT(2) + PT(3) + 2) >> 2;
          else v = 128;
          break;
        case 3:
          v = (x == 3 && y == 3) ? (PT(6) + 3 * PT(7) + 2) >> 2 : (PT(x + y) + 2 * PT(x + y + 1) + PT(x + y + 2) + 2) >> 2;
          break;
        case 4:
          if (x > y) v = (PT(x - y - 2) + 2 * PT(x - y - 1) + PT(x - y) + 2) >> 2;
          else if (x < y) v = (PL(y - x - 2) + 2 * PL(y - x - 1) + PL(y - x) + 2) >> 2;
          else v = (PT(0) + 2 * PT(-1) + PL(0) + 2) >> 2;
          break;
        case 5: {
          int z = 2 * x - y;
          if (z >= 0 && (z & 1) == 0) v = (PT(x - (y >> 1) - 1) + PT(x - (y >> 1)) + 1) >> 1;
          else if (z >= 0) v = (PT(x - (y >> 1) - 2) + 2 * PT(x - (y >> 1) - 1) + PT(x - (y >> 1)) + 2) >> 2;
          else if (z == -1) v = (PL(0) + 2 * PL(-1) + PT(0) + 2) >> 2;
          else v = (PL(y - 1) + 2 * PL(y - 2) + PL(y - 3) + 2) >> 2;
          break;
        }
        case 6: {
          int z = 2 * y - x;
          if (z >= 0 && (z & 1) == 0) v = (PL(y - (x >> 1) - 1) + PL(y - (x >> 1)) + 1) >> 1;
          else if (z >= 0) v = (PL(y - (x >> 1) - 2) + 2 * PL(y - (x >> 1) - 1) + PL(y - (x >> 1)) + 2) >> 2;
          else if (z == -1) v = (PL(0) + 2 * PL(-1) + PT(0) + 2) >> 2;
          else v = (PT(x - 1) + 2 * PT(x - 2) + PT(x - 3) + 2) >> 2;
          break;
        }
        case 7:
          if ((y & 1) == 0) v = (PT(x + (y >> 1)) + PT(x + (y >> 1) + 1) + 1) >> 1;
          else v = (PT(x + (y >> 1)) + 2 * PT(x + (y >> 1) + 1) + PT(x + (y >> 1) + 2) + 2) >> 2;
          break;
        default: {
          int z = x + 2 * y;
          if (z > 5) v = PL(3);
          else if (z == 5) v = (PL(2) + 3 * PL(3) + 2) >> 2;
          else if ((z & 1) == 0) v = (PL(y + (x >> 1)) + PL(y + (x >> 1) + 1) + 1) >> 1;
          else v = (PL(y + (x >> 1)) + 2 * PL(y + (x >> 1) + 1) + PL(y + (x >> 1) + 2) + 2) >> 2;
          break;
        }
      }
      dst[y * stride + x] = (uint8_t)v;
    }
  }
#undef PT
#undef PL
}

/* 16x16 luma (n = 16) or 8x8 chroma (n = 8) prediction from the whole block's neighbours */
static void pred_block(dp_h264 *d, uint8_t *dst, int stride, int n, int mode, int chroma) {
  int left = intra_ok(d, -1, 0), top = intra_ok(d, 0, -1), tl = intra_ok(d, -1, -1);
  const uint8_t *T = dst - stride;
  if (!chroma) {
    /* 0 vertical, 1 horizontal, 2 DC, 3 plane */
    if (mode == 0) {
      for (int y = 0; y < 16; y++) memcpy(dst + y * stride, T, 16);
    } else if (mode == 1) {
      for (int y = 0; y < 16; y++) memset(dst + y * stride, dst[y * stride - 1], 16);
    } else if (mode == 2) {
      int s = 0, v;
      if (left && top) {
        for (int i = 0; i < 16; i++) s += T[i] + dst[i * stride - 1];
        v = (s + 16) >> 5;
      } else if (left) {
        for (int i = 0; i < 16; i++) s += dst[i * stride - 1];
        v = (s + 8) >> 4;
      } else if (top) {
        for (int i = 0; i < 16; i++) s += T[i];
        v = (s + 8) >> 4;
      } else {
        v = 128;
      }
      for (int y = 0; y < 16; y++) memset(dst + y * stride, v, 16);
    } else {
      int H = 0, V = 0;
      for (int i = 0; i < 8; i++) {
        H += (i + 1) * (T[8 + i] - (6 - i >= 0 ? T[6 - i] : dst[-stride - 1]));
        V += (i + 1) * (dst[(8 + i) * stride - 1] - (6 - i >= 0 ? dst[(6 - i) * stride - 1] : dst[-stride - 1]));
      }
      int a = 16 * (dst[15 * stride - 1] + T[15]);
      int b = (5 * H + 32) >> 6, c = (5 * V + 32) >> 6;
      for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) dst[y * stride + x] = clip1((a + b * (x - 7) + c * (y - 7) + 16) >> 5);
      }
    }
    (void)tl;
    return;
  }
  /* chroma: 0 DC, 1 horizontal, 2 vertical, 3 plane */
  if (mode == 0) {
    for (int by = 0; by < 2; by++) {
      for (int bx = 0; bx < 2; bx++) {
        int st = 0, sl = 0, v;
        for (int i = 0; i < 4; i++) {
          if (top) st += T[bx * 4 + i];
          if (left) sl += dst[(by * 4 + i) * stride - 1];
        }
        if (bx == by) {
          if (left && top) v = (st + sl + 4) >> 3;
          else if (left) v = (sl + 2) >> 2;
          else if (top) v = (st + 2) >> 2;
          else v = 128;
        } else if (bx == 1) {
          if (top) v = (st + 2) >> 2;
          else if (left) v = (sl + 2) >> 2;
          else v = 128;
        } else {
          if (left) v = (sl + 2) >> 2;
          else if (top) v = (st + 2) >> 2;
          else v = 128;
        }
        for (int y = 0; y < 4; y++) memset(dst + (by * 4 + y) * stride + bx * 4, v, 4);
      }
    }
  } else if (mode == 1) {
    for (int y = 0; y < 8; y++) memset(dst + y * stride, dst[y * stride - 1], 8);
  } else if (mode == 2) {
    for (int y = 0; y < 8; y++) memcpy(dst + y * stride, T, 8);
  } else {
    int H = 0, V = 0;
    for (int i = 0; i < 4; i++) {
      H += (i + 1) * (T[4 + i] - (2 - i >= 0 ? T[2 - i] : dst[-stride - 1]));
      V += (i + 1) * (dst[(4 + i) * stride - 1] - (2 - i >= 0 ? dst[(2 - i) * stride - 1] : dst[-stride - 1]));
    }
    int a = 16 * (dst[7 * stride - 1] + T[7]);
    int b = (34 * H + 32) >> 6, c = (34 * V + 32) >> 6;
    for (int y = 0; y < 8; y++) {
      for (int x = 0; x < 8; x++) dst[y * stride + x] = clip1((a + b * (x - 3) + c * (y - 3) + 16) >> 5);
    }
  }
  (void)n;
}

/* ---------------------------------------------------------------- inter prediction (8.4) */

/* A neighbouring partition's motion for prediction: 0 when it can't be used. `cur_blk` is the decoding index of
   the partition's first 4x4 block, as a block of the current macroblock decoded after it can't be used yet. */
static int nb_motion(dp_h264 *d, int x, int y, int cur_blk, int *ref, int mv[2]) {
  *ref = -1;
  mv[0] = mv[1] = 0;
  mb_t *m = nb_mb(d, x, y);
  if (!m) return 0;
  int bx = (x & 15) >> 2, by = (y & 15) >> 2;
  if (m == &d->mbs[d->addr] && blk_of(bx, by) >= cur_blk) return 0;
  if (is_intra(m)) return 1;
  *ref = m->ref[by * 4 + bx];
  mv[0] = m->mv[by * 4 + bx][0];
  mv[1] = m->mv[by * 4 + bx][1];
  return 1;
}

/* 8.4.1.3; shape 1 and 2 are the upper and lower of 16x8, 3 and 4 the left and right of 8x16 */
static void pred_mv(dp_h264 *d, int x, int y, int w, int ref, int shape, int mvp[2]) {
  int cur = blk_of(x >> 2, y >> 2);
  int ra, rb, rc, a[2], b[2], c[2];
  int av_a = nb_motion(d, x - 1, y, cur, &ra, a);
  int av_b = nb_motion(d, x, y - 1, cur, &rb, b);
  int av_c = nb_motion(d, x + w, y - 1, cur, &rc, c);
  if (!av_c) av_c = nb_motion(d, x - 1, y - 1, cur, &rc, c);
  if (shape == 1 && rb == ref) { mvp[0] = b[0]; mvp[1] = b[1]; return; }
  if (shape == 2 && ra == ref) { mvp[0] = a[0]; mvp[1] = a[1]; return; }
  if (shape == 3 && ra == ref) { mvp[0] = a[0]; mvp[1] = a[1]; return; }
  if (shape == 4 && rc == ref) { mvp[0] = c[0]; mvp[1] = c[1]; return; }
  if (!av_b && !av_c && av_a) {
    mvp[0] = a[0];
    mvp[1] = a[1];
    return;
  }
  int match = (ra == ref) + (rb == ref) + (rc == ref);
  if (match == 1) {
    const int *p = ra == ref ? a : (rb == ref ? b : c);
    mvp[0] = p[0];
    mvp[1] = p[1];
    return;
  }
  mvp[0] = median3(a[0], b[0], c[0]);
  mvp[1] = median3(a[1], b[1], c[1]);
}

static inline int px(const uint8_t *p, int stride, int w, int h, int x, int y) {
  x = x < 0 ? 0 : (x >= w ? w - 1 : x);
  y = y < 0 ? 0 : (y >= h ? h - 1 : y);
  return p[y * stride + x];
}

static void mc_luma(dp_h264 *d, const pic_t *ref, int bx, int by, int w, int h, const int mv[2], pic_t *cur) {
  int xi = bx + (mv[0] >> 2), yi = by + (mv[1] >> 2);
  int fx = mv[0] & 3, fy = mv[1] & 3;
  int S[21][21]; /* (x - 2, y - 2) onwards */
  for (int r = 0; r < h + 5; r++) {
    for (int c = 0; c < w + 5; c++) S[r][c] = px(ref->y, d->pw, d->pw, d->ph, xi - 2 + c, yi - 2 + r);
  }
#define TAP(a, b, c, dd, e, f) ((a) - 5 * (b) + 20 * (c) + 20 * (dd) - 5 * (e) + (f))
#define G(r, c) S[(r) + 2][(c) + 2]
#define B1(r, c) TAP(S[(r) + 2][(c)], S[(r) + 2][(c) + 1], S[(r) + 2][(c) + 2], S[(r) + 2][(c) + 3], S[(r) + 2][(c) + 4], S[(r) + 2][(c) + 5])
#define H1(r, c) TAP(S[(r)][(c) + 2], S[(r) + 1][(c) + 2], S[(r) + 2][(c) + 2], S[(r) + 3][(c) + 2], S[(r) + 4][(c) + 2], S[(r) + 5][(c) + 2])
  uint8_t *dst = cur->y + by * d->pw + bx;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      int v;
      int gq = G(r, c);
      if (fx == 0 && fy == 0) {
        v = gq;
      } else {
        int b = clip1((B1(r, c) + 16) >> 5);
        int hh = clip1((H1(r, c) + 16) >> 5);
        int need_j = (fx == 2 && fy != 0) || (fy == 2 && fx != 0);
        int j = 0;
        if (need_j) {
          int j1 = TAP(B1(r - 2, c), B1(r - 1, c), B1(r, c), B1(r + 1, c), B1(r + 2, c), B1(r + 3, c));
          j = clip1((j1 + 512) >> 10);
        }
        switch (fy * 4 + fx) {
          case 1: v = (gq + b + 1) >> 1; break;                            /* a */
          case 2: v = b; break;                                             /* b */
          case 3: v = (G(r, c + 1) + b + 1) >> 1; break;                    /* c */
          case 4: v = (gq + hh + 1) >> 1; break;                            /* d */
          case 5: v = (b + hh + 1) >> 1; break;                             /* e */
          case 6: v = (b + j + 1) >> 1; break;                              /* f */
          case 7: v = (b + clip1((H1(r, c + 1) + 16) >> 5) + 1) >> 1; break; /* g */
          case 8: v = hh; break;                                            /* h */
          case 9: v = (hh + j + 1) >> 1; break;                             /* i */
          case 10: v = j; break;                                            /* j */
          case 11: v = (j + clip1((H1(r, c + 1) + 16) >> 5) + 1) >> 1; break; /* k */
          case 12: v = (G(r + 1, c) + hh + 1) >> 1; break;                  /* n */
          case 13: v = (hh + clip1((B1(r + 1, c) + 16) >> 5) + 1) >> 1; break; /* p */
          case 14: v = (j + clip1((B1(r + 1, c) + 16) >> 5) + 1) >> 1; break;  /* q */
          default: v = (clip1((H1(r, c + 1) + 16) >> 5) + clip1((B1(r + 1, c) + 16) >> 5) + 1) >> 1; break; /* r */
        }
      }
      dst[r * d->pw + c] = (uint8_t)v;
    }
  }
#undef TAP
#undef G
#undef B1
#undef H1
}

static void mc_chroma(dp_h264 *d, const pic_t *ref, int bx, int by, int w, int h, const int mv[2], pic_t *cur) {
  int cx = bx / 2, cy = by / 2, cw = w / 2, ch = h / 2;
  int xi = cx + (mv[0] >> 3), yi = cy + (mv[1] >> 3);
  int fx = mv[0] & 7, fy = mv[1] & 7;
  for (int pl = 0; pl < 2; pl++) {
    const uint8_t *src = pl ? ref->v : ref->u;
    uint8_t *dst = (pl ? cur->v : cur->u) + cy * d->cw + cx;
    for (int r = 0; r < ch; r++) {
      for (int c = 0; c < cw; c++) {
        int A = px(src, d->cw, d->cw, d->chh, xi + c, yi + r);
        int B = px(src, d->cw, d->cw, d->chh, xi + c + 1, yi + r);
        int C = px(src, d->cw, d->cw, d->chh, xi + c, yi + r + 1);
        int D = px(src, d->cw, d->cw, d->chh, xi + c + 1, yi + r + 1);
        dst[r * d->cw + c] = (uint8_t)(((8 - fx) * (8 - fy) * A + fx * (8 - fy) * B + (8 - fx) * fy * C + fx * fy * D + 32) >> 6);
      }
    }
  }
}

/* sets a partition's motion on its 4x4 blocks and predicts its samples */
static int apply_partition(dp_h264 *d, slice_t *s, int x, int y, int w, int h, int ref, const int mv[2]) {
  if (ref < 0 || ref >= s->num_ref_active || s->list[ref] < 0) return fail(d, "A missing reference picture.");
  mb_t *m = &d->mbs[d->addr];
  for (int by = y >> 2; by < (y + h) >> 2; by++) {
    for (int bx = x >> 2; bx < (x + w) >> 2; bx++) {
      m->ref[by * 4 + bx] = (int8_t)ref;
      m->refpic[by * 4 + bx] = (int8_t)s->list[ref];
      m->mv[by * 4 + bx][0] = (int16_t)mv[0];
      m->mv[by * 4 + bx][1] = (int16_t)mv[1];
    }
  }
  const pic_t *rp = &d->pics[s->list[ref]];
  pic_t *cp = &d->pics[d->cur];
  mc_luma(d, rp, d->mx * 16 + x, d->my * 16 + y, w, h, mv, cp);
  mc_chroma(d, rp, d->mx * 16 + x, d->my * 16 + y, w, h, mv, cp);
  return 1;
}

/* ---------------------------------------------------------------- macroblocks (7.3.5) */

static void mb_clear(mb_t *m) {
  memset(m->nz, 0, sizeof m->nz);
  memset(m->nzc, 0, sizeof m->nzc);
  memset(m->ipred, 2, sizeof m->ipred);
  memset(m->ref, -1, sizeof m->ref);
  memset(m->refpic, -1, sizeof m->refpic);
  memset(m->mv, 0, sizeof m->mv);
}

static void mb_start(dp_h264 *d, slice_t *s, int addr) {
  d->addr = addr;
  d->mx = addr % d->mb_w;
  d->my = addr / d->mb_w;
  mb_t *m = &d->mbs[addr];
  m->slice = d->cur_slice;
  m->cqp_off = (int8_t)s->pps->chroma_qp_offset;
  m->dbk_disable = (uint8_t)s->disable_dbk;
  m->dbk_alpha = (int8_t)(s->alpha_off * 2);
  m->dbk_beta = (int8_t)(s->beta_off * 2);
  mb_clear(m);
}

static int decode_skip(dp_h264 *d, slice_t *s, int qp) {
  mb_t *m = &d->mbs[d->addr];
  m->type = MB_SKIP;
  m->qp = (uint8_t)qp;
  int ra, rb, a[2], b[2], mv[2] = { 0, 0 };
  int av_a = nb_motion(d, -1, 0, 0, &ra, a);
  int av_b = nb_motion(d, 0, -1, 0, &rb, b);
  if (av_a && av_b && !(ra == 0 && a[0] == 0 && a[1] == 0) && !(rb == 0 && b[0] == 0 && b[1] == 0)) {
    pred_mv(d, 0, 0, 16, 0, 0, mv);
  }
  return apply_partition(d, s, 0, 0, 16, 16, 0, mv);
}

static int read_te(br *b, int range) {
  if (range <= 0) return 0;
  if (range == 1) return !br_u(b, 1);
  return (int)br_ue(b);
}

static void add_chroma(dp_h264 *d, int cbp_chroma, int16_t cdc[2][4], int16_t cac[2][4][16], int qp_y, int off) {
  if (!cbp_chroma) return;
  int qpi = clip3(0, 51, qp_y + off);
  int qpc = CHROMA_QP[qpi];
  int m = qpc % 6, sh = qpc / 6;
  pic_t *p = &d->pics[d->cur];
  for (int c = 0; c < 2; c++) {
    int f[4];
    const int16_t *l = cdc[c];
    f[0] = l[0] + l[1] + l[2] + l[3];
    f[1] = l[0] - l[1] + l[2] - l[3];
    f[2] = l[0] + l[1] - l[2] - l[3];
    f[3] = l[0] - l[1] - l[2] + l[3];
    uint8_t *base = (c ? p->v : p->u) + d->my * 8 * d->cw + d->mx * 8;
    for (int k = 0; k < 4; k++) {
      int32_t dc = ((f[k] * (16 * NORM[m][0])) << sh) >> 5;
      int16_t raster[16];
      memset(raster, 0, sizeof raster);
      for (int i = 1; i < 16; i++) raster[ZIGZAG[i]] = cac[c][k][i];
      if (!dc && !any_nonzero(raster, 1)) continue;
      int32_t blk[16];
      dequant(raster, qpc, blk, 1, dc);
      idct4_add(base + (k >> 1) * 4 * d->cw + (k & 1) * 4, d->cw, blk);
    }
  }
}

static int decode_mb(dp_h264 *d, slice_t *s, br *b, int *qp) {
  mb_t *m = &d->mbs[d->addr];
  pic_t *p = &d->pics[d->cur];
  uint32_t t = br_ue(b);
  int intra_type;
  if (s->type == 0) {
    if (t < 5u) intra_type = -1;
    else intra_type = (int)t - 5;
  } else {
    intra_type = (int)t;
  }
  if (intra_type > 25) return fail(d, "Bad macroblock type.");

  uint8_t *ly = p->y + d->my * 16 * d->pw + d->mx * 16;
  if (intra_type == 25) { /* I_PCM */
    m->type = MB_PCM;
    m->qp = 0;
    b->pos = (b->pos + 7u) & ~(size_t)7u;
    for (int y = 0; y < 16; y++) {
      for (int x = 0; x < 16; x++) ly[y * d->pw + x] = (uint8_t)br_u(b, 8);
    }
    for (int c = 0; c < 2; c++) {
      uint8_t *cb = (c ? p->v : p->u) + d->my * 8 * d->cw + d->mx * 8;
      for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) cb[y * d->cw + x] = (uint8_t)br_u(b, 8);
      }
    }
    memset(m->nz, 16, sizeof m->nz);
    memset(m->nzc, 16, sizeof m->nzc);
    return b->err ? fail(d, "Truncated PCM macroblock.") : 1;
  }

  int cbp = 0, i16_mode = 0, chroma_mode = 0;
  int8_t modes[16]; /* by decoding index */
  if (intra_type == 0) {
    m->type = MB_I4;
    int pred_flag[16], rem[16];
    for (int i = 0; i < 16; i++) {
      pred_flag[i] = (int)br_u(b, 1);
      rem[i] = pred_flag[i] ? 0 : (int)br_u(b, 3);
    }
    for (int i = 0; i < 16; i++) {
      int bx = BLK_X[i], by = BLK_Y[i];
      mb_t *ma = bx ? m : nb_mb(d, -1, by * 4);
      mb_t *mb = by ? m : nb_mb(d, bx * 4, -1);
      int predm;
      if (!ma || !mb || (d->constrained && (!is_intra(ma) || !is_intra(mb)))) {
        predm = 2;
      } else {
        int a = ma->type == MB_I4 ? ma->ipred[by * 4 + ((bx + 3) & 3)] : 2;
        int bb = mb->type == MB_I4 ? mb->ipred[((by + 3) & 3) * 4 + bx] : 2;
        predm = a < bb ? a : bb;
      }
      int mode = pred_flag[i] ? predm : (rem[i] < predm ? rem[i] : rem[i] + 1);
      modes[i] = (int8_t)mode;
      m->ipred[by * 4 + bx] = (int8_t)mode;
    }
    chroma_mode = (int)br_ue(b);
  } else if (intra_type > 0) {
    m->type = MB_I16;
    i16_mode = (intra_type - 1) % 4;
    cbp = (((intra_type - 1) / 4) % 3) << 4;
    if (intra_type >= 13) cbp |= 15;
    chroma_mode = (int)br_ue(b);
  } else {
    m->type = MB_INTER;
    int range = s->num_ref_active - 1;
    int refs[4] = { 0, 0, 0, 0 };
    int mvd[16][2];
    if (t <= 2u) {
      int parts = t == 0u ? 1 : 2;
      for (int i = 0; i < parts; i++) refs[i] = read_te(b, range);
      for (int i = 0; i < parts; i++) {
        mvd[i][0] = br_se(b);
        mvd[i][1] = br_se(b);
      }
      for (int i = 0; i < parts; i++) {
        int x = t == 2u ? i * 8 : 0, y = t == 1u ? i * 8 : 0;
        int w = t == 2u ? 8 : 16, h = t == 1u ? 8 : 16;
        int shape = t == 1u ? 1 + i : (t == 2u ? 3 + i : 0);
        int mv[2];
        pred_mv(d, x, y, w, refs[i], shape, mv);
        mv[0] += mvd[i][0];
        mv[1] += mvd[i][1];
        if (!apply_partition(d, s, x, y, w, h, refs[i], mv)) return 0;
      }
    } else {
      int sub[4];
      for (int i = 0; i < 4; i++) {
        sub[i] = (int)br_ue(b);
        if (sub[i] > 3) return fail(d, "Bad sub-macroblock type.");
      }
      for (int i = 0; i < 4; i++) refs[i] = (t == 4u) ? 0 : read_te(b, range);
      int n = 0;
      for (int i = 0; i < 4; i++) {
        int parts = sub[i] == 0 ? 1 : (sub[i] == 3 ? 4 : 2);
        for (int k = 0; k < parts; k++) {
          mvd[n][0] = br_se(b);
          mvd[n][1] = br_se(b);
          n++;
        }
      }
      n = 0;
      for (int i = 0; i < 4; i++) {
        int ox = (i & 1) * 8, oy = (i >> 1) * 8;
        int parts = sub[i] == 0 ? 1 : (sub[i] == 3 ? 4 : 2);
        int w = (sub[i] == 0 || sub[i] == 1) ? 8 : 4;
        int h = (sub[i] == 0 || sub[i] == 2) ? 8 : 4;
        for (int k = 0; k < parts; k++) {
          int x = ox + (sub[i] == 2 || sub[i] == 3 ? (k & 1) * 4 : 0);
          int y = oy + (sub[i] == 1 ? k * 4 : (sub[i] == 3 ? (k >> 1) * 4 : 0));
          int mv[2];
          pred_mv(d, x, y, w, refs[i], 0, mv);
          mv[0] += mvd[n][0];
          mv[1] += mvd[n][1];
          n++;
          if (!apply_partition(d, s, x, y, w, h, refs[i], mv)) return 0;
        }
      }
    }
  }
  if (chroma_mode > 3) return fail(d, "Bad chroma prediction mode.");

  if (m->type != MB_I16) {
    uint32_t code = br_ue(b);
    if (code > 47u) return fail(d, "Bad coded block pattern.");
    cbp = m->type == MB_I4 ? CBP_INTRA[code] : CBP_INTER[code];
  }
  int cbp_luma = cbp & 15, cbp_chroma = cbp >> 4;
  if (cbp_luma || cbp_chroma || m->type == MB_I16) {
    int dq = br_se(b);
    if (dq < -26 || dq > 25) return fail(d, "Bad quantiser change.");
    *qp = (*qp + dq + 52) % 52;
  }
  m->qp = (uint8_t)*qp;

  /* residual (7.3.5.3), in scan order */
  int16_t lev[16][16], dcl[16], cdc[2][4], cac[2][4][16];
  memset(lev, 0, sizeof lev);
  memset(dcl, 0, sizeof dcl);
  memset(cdc, 0, sizeof cdc);
  memset(cac, 0, sizeof cac);
  if (m->type == MB_I16) {
    if (residual_block(b, dcl, 0, 16, luma_nc(d, 0, 0)) < 0) return fail(d, "Broken DC levels.");
  }
  for (int i8 = 0; i8 < 4; i8++) {
    for (int i4 = 0; i4 < 4; i4++) {
      int blk = i8 * 4 + i4, bx = BLK_X[blk], by = BLK_Y[blk];
      if (!(cbp_luma & (1 << i8))) {
        m->nz[by * 4 + bx] = 0;
        continue;
      }
      int tc = m->type == MB_I16 ? residual_block(b, lev[blk], 1, 15, luma_nc(d, bx, by))
                                 : residual_block(b, lev[blk], 0, 16, luma_nc(d, bx, by));
      if (tc < 0) return fail(d, "Broken luma levels.");
      m->nz[by * 4 + bx] = (uint8_t)tc;
    }
  }
  if (cbp_chroma) {
    for (int c = 0; c < 2; c++) {
      if (residual_block(b, cdc[c], 0, 4, -1) < 0) return fail(d, "Broken chroma DC levels.");
    }
  }
  if (cbp_chroma & 2) {
    for (int c = 0; c < 2; c++) {
      for (int k = 0; k < 4; k++) {
        int tc = residual_block(b, cac[c][k], 1, 15, chroma_nc(d, c, k & 1, k >> 1));
        if (tc < 0) return fail(d, "Broken chroma levels.");
        m->nzc[c][k] = (uint8_t)tc;
      }
    }
  }
  if (b->err) return fail(d, "Truncated macroblock.");

  /* reconstruction */
  int qpl = *qp;
  if (m->type == MB_I4) {
    for (int i = 0; i < 16; i++) {
      int bx = BLK_X[i], by = BLK_Y[i];
      uint8_t *dst = ly + by * 4 * d->pw + bx * 4;
      pred4x4(d, dst, d->pw, bx, by, modes[i]);
      if (m->nz[by * 4 + bx]) {
        int16_t raster[16];
        for (int k = 0; k < 16; k++) raster[ZIGZAG[k]] = lev[i][k];
        int32_t blk[16];
        dequant(raster, qpl, blk, 0, 0);
        idct4_add(dst, d->pw, blk);
      }
    }
  } else if (m->type == MB_I16) {
    pred_block(d, ly, d->pw, 16, i16_mode, 0);
    int c[16], tt[16], f[16];
    for (int k = 0; k < 16; k++) c[ZIGZAG[k]] = dcl[k];
    for (int j = 0; j < 4; j++) { /* columns: H * c */
      int a0 = c[j], a1 = c[4 + j], a2 = c[8 + j], a3 = c[12 + j];
      tt[j] = a0 + a1 + a2 + a3;
      tt[4 + j] = a0 + a1 - a2 - a3;
      tt[8 + j] = a0 - a1 - a2 + a3;
      tt[12 + j] = a0 - a1 + a2 - a3;
    }
    for (int i = 0; i < 4; i++) { /* rows: (H * c) * H */
      int a0 = tt[i * 4], a1 = tt[i * 4 + 1], a2 = tt[i * 4 + 2], a3 = tt[i * 4 + 3];
      f[i * 4] = a0 + a1 + a2 + a3;
      f[i * 4 + 1] = a0 + a1 - a2 - a3;
      f[i * 4 + 2] = a0 - a1 - a2 + a3;
      f[i * 4 + 3] = a0 - a1 + a2 - a3;
    }
    int ls = 16 * NORM[qpl % 6][0], q6 = qpl / 6;
    for (int k = 0; k < 16; k++) {
      int32_t v = f[k];
      int32_t dcy = qpl >= 36 ? (v * ls) * (1 << (q6 - 6)) : (v * ls + (1 << (5 - q6))) >> (6 - q6);
      int bx = k & 3, by = k >> 2;
      int16_t raster[16];
      memset(raster, 0, sizeof raster);
      for (int i = 1; i < 16; i++) raster[ZIGZAG[i]] = lev[blk_of(bx, by)][i];
      if (!dcy && !any_nonzero(raster, 1)) continue;
      int32_t blk[16];
      dequant(raster, qpl, blk, 1, dcy);
      idct4_add(ly + by * 4 * d->pw + bx * 4, d->pw, blk);
    }
  } else {
    for (int i = 0; i < 16; i++) {
      int bx = BLK_X[i], by = BLK_Y[i];
      if (!m->nz[by * 4 + bx]) continue;
      int16_t raster[16];
      for (int k = 0; k < 16; k++) raster[ZIGZAG[k]] = lev[i][k];
      int32_t blk[16];
      dequant(raster, qpl, blk, 0, 0);
      idct4_add(ly + by * 4 * d->pw + bx * 4, d->pw, blk);
    }
  }
  if (is_intra(m)) {
    for (int c = 0; c < 2; c++) {
      uint8_t *cb = (c ? p->v : p->u) + d->my * 8 * d->cw + d->mx * 8;
      pred_block(d, cb, d->cw, 8, chroma_mode, 1);
    }
  }
  add_chroma(d, cbp_chroma, cdc, cac, qpl, m->cqp_off);
  return 1;
}

/* ---------------------------------------------------------------- slices (7.3.3, 7.3.4) */

static int parse_slice_header(dp_h264 *d, br *b, int nal_type, int nal_ref_idc, slice_t *s) {
  memset(s, 0, sizeof *s);
  s->first_mb = (int)br_ue(b);
  uint32_t type = br_ue(b) % 5u;
  if (type == 1u) return fail(d, "B slices aren't decoded: only Constrained Baseline.");
  if (type == 3u || type == 4u) return fail(d, "SP and SI slices aren't decoded.");
  s->type = (int)type;
  uint32_t pps_id = br_ue(b);
  if (pps_id >= MAX_PPS || !d->pps[pps_id].valid) return fail(d, "A slice names a missing picture parameter set.");
  s->pps = &d->pps[pps_id];
  if (!d->sps[s->pps->sps_id].valid) return fail(d, "A slice names a missing sequence parameter set.");
  s->sps = &d->sps[s->pps->sps_id];
  s->idr = nal_type == 5;
  s->nal_ref_idc = nal_ref_idc;
  s->frame_num = (int)br_u(b, s->sps->log2_max_frame_num);
  if (s->idr) (void)br_ue(b);
  if (s->sps->poc_type == 0) {
    br_skip(b, s->sps->log2_max_poc_lsb);
    if (s->pps->bottom_field_pic_order) (void)br_se(b);
  } else if (s->sps->poc_type == 1 && !s->sps->delta_pic_order_always_zero) {
    (void)br_se(b);
    if (s->pps->bottom_field_pic_order) (void)br_se(b);
  }
  s->num_ref_active = s->pps->num_ref_idx_default;
  if (s->type == 0) {
    if (br_u(b, 1)) s->num_ref_active = (int)br_ue(b) + 1;
    if (s->num_ref_active > MAX_REFS) return fail(d, "Too many active references.");
    if (br_u(b, 1)) {
      for (;;) {
        uint32_t idc = br_ue(b);
        if (idc == 3u) break;
        if (idc > 2u || s->mod_n >= MAX_MODS || b->err) return fail(d, "Bad reference list change.");
        s->mod[s->mod_n][0] = (int)idc;
        s->mod[s->mod_n][1] = (int)br_ue(b);
        s->mod_n++;
      }
    }
  }
  if (nal_ref_idc) {
    if (s->idr) {
      br_skip(b, 1);
      s->long_term_reference_flag = (int)br_u(b, 1);
    } else {
      s->adaptive = (int)br_u(b, 1);
      if (s->adaptive) {
        for (;;) {
          uint32_t op = br_ue(b);
          if (op == 0u) break;
          if (op > 6u || s->mmco_n >= MAX_MMCO || b->err) return fail(d, "Bad reference marking.");
          mmco_t *mm = &s->mmco[s->mmco_n++];
          mm->op = (int)op;
          mm->a = (op == 1u || op == 2u || op == 3u || op == 4u || op == 6u) ? (int)br_ue(b) : 0;
          mm->b = op == 3u ? (int)br_ue(b) : 0;
        }
      }
    }
  }
  s->qp = s->pps->pic_init_qp + br_se(b);
  if (s->qp < 0 || s->qp > 51) return fail(d, "Bad slice quantiser.");
  if (s->pps->deblocking_control) {
    s->disable_dbk = (int)br_ue(b);
    if (s->disable_dbk > 2) return fail(d, "Bad deblocking setting.");
    if (s->disable_dbk != 1) {
      s->alpha_off = br_se(b);
      s->beta_off = br_se(b);
      if (s->alpha_off < -6 || s->alpha_off > 6 || s->beta_off < -6 || s->beta_off > 6) {
        return fail(d, "Bad deblocking offsets.");
      }
    }
  }
  return b->err ? fail(d, "Truncated slice header.") : 1;
}

static int build_ref_list(dp_h264 *d, slice_t *s) {
  int n = 0;
  int list[MAX_PICS + MAX_REFS + 2];
  /* 8.2.4.2.1: short term by PicNum falling, then long term by LongTermPicNum rising */
  for (int i = 0; i < d->npics; i++) {
    if (d->pics[i].ref != 1 || d->pics[i].busy) continue;
    int at = n++;
    while (at > 0 && d->pics[list[at - 1]].frame_num_wrap < d->pics[i].frame_num_wrap) {
      list[at] = list[at - 1];
      at--;
    }
    list[at] = i;
  }
  int short_n = n;
  for (int i = 0; i < d->npics; i++) {
    if (d->pics[i].ref != 2 || d->pics[i].busy) continue;
    int at = n++;
    while (at > short_n && d->pics[list[at - 1]].long_idx > d->pics[i].long_idx) {
      list[at] = list[at - 1];
      at--;
    }
    list[at] = i;
  }
  if (n == 0) return fail(d, "A P slice with no reference picture.");
  for (int i = n; i <= s->num_ref_active; i++) list[i] = list[n - 1];
  /* 8.2.4.3 */
  int max_frame_num = 1 << s->sps->log2_max_frame_num;
  int pred = s->frame_num, idx = 0;
  for (int k = 0; k < s->mod_n; k++) {
    int pic = -1, pnum = 0, is_long = s->mod[k][0] == 2;
    if (!is_long) {
      int diff = s->mod[k][1] + 1;
      int no_wrap = s->mod[k][0] == 0 ? pred - diff : pred + diff;
      if (no_wrap < 0) no_wrap += max_frame_num;
      else if (no_wrap >= max_frame_num) no_wrap -= max_frame_num;
      pred = no_wrap;
      pnum = no_wrap > s->frame_num ? no_wrap - max_frame_num : no_wrap;
      for (int i = 0; i < d->npics; i++) {
        if (d->pics[i].ref == 1 && !d->pics[i].busy && d->pics[i].frame_num_wrap == pnum) pic = i;
      }
    } else {
      pnum = s->mod[k][1];
      for (int i = 0; i < d->npics; i++) {
        if (d->pics[i].ref == 2 && d->pics[i].long_idx == pnum) pic = i;
      }
    }
    if (pic < 0 || idx >= s->num_ref_active) return fail(d, "A reference list change names a missing picture.");
    for (int c = s->num_ref_active; c > idx; c--) list[c] = list[c - 1];
    list[idx++] = pic;
    int nidx = idx;
    for (int c = idx; c <= s->num_ref_active; c++) {
      const pic_t *q = &d->pics[list[c]];
      int same = is_long ? (q->ref == 2 && q->long_idx == pnum) : (q->ref == 1 && q->frame_num_wrap == pnum);
      if (!same) list[nidx++] = list[c];
    }
  }
  for (int i = 0; i < s->num_ref_active; i++) s->list[i] = list[i];
  return 1;
}

static int start_picture(dp_h264 *d, const slice_t *s) {
  if (!activate(d, s->sps)) return 0;
  if (s->idr) {
    for (int i = 0; i < d->npics; i++) d->pics[i].ref = 0;
    d->have_idr = 1;
  }
  if (!d->have_idr) return fail(d, "The stream doesn't start with an IDR picture.");
  int max_frame_num = 1 << s->sps->log2_max_frame_num;
  int cur = -1;
  for (int i = 0; i < d->npics; i++) {
    pic_t *q = &d->pics[i];
    if (q->ref == 1) q->frame_num_wrap = q->frame_num > s->frame_num ? q->frame_num - max_frame_num : q->frame_num;
    if (cur < 0 && q->ref == 0) cur = i;
  }
  if (cur < 0) return fail(d, "No free picture: too many references.");
  d->cur = cur;
  d->pics[cur].busy = 1;
  d->pics[cur].frame_num = s->frame_num;
  d->first = *s;
  return 1;
}

static int decode_slice(dp_h264 *d, br *b, slice_t *s) {
  if (s->type == 0 && !build_ref_list(d, s)) return 0;
  d->cur_slice = ++d->slice_id;
  d->constrained = s->pps->constrained_intra;
  int total = d->mb_w * d->mb_h;
  int addr = s->first_mb, qp = s->qp;
  if (addr >= total) return fail(d, "A slice starts past the picture.");
  int more = 1;
  while (more) {
    if (s->type == 0) {
      uint32_t run = br_ue(b);
      if (b->err || run > (uint32_t)(total - addr)) return fail(d, "Bad skip run.");
      for (uint32_t i = 0; i < run; i++) {
        mb_start(d, s, addr);
        if (!decode_skip(d, s, qp)) return 0;
        addr++;
      }
      if (run > 0u) {
        more = br_more_data(b);
        if (!more) break;
      }
    }
    if (addr >= total) return fail(d, "A slice runs past the picture.");
    mb_start(d, s, addr);
    if (!decode_mb(d, s, b, &qp)) return 0;
    addr++;
    more = br_more_data(b);
    if (more && addr >= total) return fail(d, "A slice runs past the picture.");
  }
  return 1;
}

/* ---------------------------------------------------------------- deblocking (8.7) */

static void filter_edge(uint8_t *q, int step, int pitch, int lines, int bs, int qpav, int a_off, int b_off, int chroma) {
  int ia = clip3(0, 51, qpav + a_off), ib = clip3(0, 51, qpav + b_off);
  int alpha = ALPHA[ia], beta = BETA[ib];
  if (!alpha || !beta) return;
  for (int l = 0; l < lines; l++, q += pitch) {
    int p0 = q[-step], p1 = q[-2 * step], q0 = q[0], q1 = q[step];
    if (iabs(p0 - q0) >= alpha || iabs(p1 - p0) >= beta || iabs(q1 - q0) >= beta) continue;
    if (bs < 4) {
      int tc0 = TC0[ia][bs - 1];
      if (chroma) {
        int tc = tc0 + 1;
        int delta = clip3(-tc, tc, (((q0 - p0) * 4) + (p1 - q1) + 4) >> 3);
        q[-step] = clip1(p0 + delta);
        q[0] = clip1(q0 - delta);
      } else {
        int p2 = q[-3 * step], q2 = q[2 * step];
        int ap = iabs(p2 - p0), aq = iabs(q2 - q0);
        int tc = tc0 + (ap < beta) + (aq < beta);
        int delta = clip3(-tc, tc, (((q0 - p0) * 4) + (p1 - q1) + 4) >> 3);
        if (ap < beta) q[-2 * step] = (uint8_t)(p1 + clip3(-tc0, tc0, (p2 + ((p0 + q0 + 1) >> 1) - (p1 * 2)) >> 1));
        if (aq < beta) q[step] = (uint8_t)(q1 + clip3(-tc0, tc0, (q2 + ((p0 + q0 + 1) >> 1) - (q1 * 2)) >> 1));
        q[-step] = clip1(p0 + delta);
        q[0] = clip1(q0 - delta);
      }
    } else if (chroma) {
      q[-step] = (uint8_t)((2 * p1 + p0 + q1 + 2) >> 2);
      q[0] = (uint8_t)((2 * q1 + q0 + p1 + 2) >> 2);
    } else {
      int p2 = q[-3 * step], p3 = q[-4 * step], q2 = q[2 * step], q3 = q[3 * step];
      int ap = iabs(p2 - p0), aq = iabs(q2 - q0);
      int strong = iabs(p0 - q0) < ((alpha >> 2) + 2);
      if (ap < beta && strong) {
        q[-step] = (uint8_t)((p2 + 2 * p1 + 2 * p0 + 2 * q0 + q1 + 4) >> 3);
        q[-2 * step] = (uint8_t)((p2 + p1 + p0 + q0 + 2) >> 2);
        q[-3 * step] = (uint8_t)((2 * p3 + 3 * p2 + p1 + p0 + q0 + 4) >> 3);
      } else {
        q[-step] = (uint8_t)((2 * p1 + p0 + q1 + 2) >> 2);
      }
      if (aq < beta && strong) {
        q[0] = (uint8_t)((p1 + 2 * p0 + 2 * q0 + 2 * q1 + q2 + 4) >> 3);
        q[step] = (uint8_t)((p0 + q0 + q1 + q2 + 2) >> 2);
        q[2 * step] = (uint8_t)((2 * q3 + 3 * q2 + q1 + q0 + p0 + 4) >> 3);
      } else {
        q[0] = (uint8_t)((2 * q1 + q0 + p1 + 2) >> 2);
      }
    }
  }
}

/* boundary strength between block p of macroblock mp and block q of mq (raster indexes) */
static int strength(const mb_t *mp, int bp, const mb_t *mq, int bq, int mb_edge) {
  if (is_intra(mp) || is_intra(mq)) return mb_edge ? 4 : 3;
  if (mp->nz[bp] || mq->nz[bq]) return 2;
  if (mp->refpic[bp] != mq->refpic[bq]) return 1;
  if (iabs(mp->mv[bp][0] - mq->mv[bq][0]) >= 4 || iabs(mp->mv[bp][1] - mq->mv[bq][1]) >= 4) return 1;
  return 0;
}

static int chroma_qp_of(const mb_t *m) { return CHROMA_QP[clip3(0, 51, m->qp + m->cqp_off)]; }

static void deblock(dp_h264 *d) {
  pic_t *p = &d->pics[d->cur];
  for (int my = 0; my < d->mb_h; my++) {
    for (int mx = 0; mx < d->mb_w; mx++) {
      const mb_t *m = &d->mbs[my * d->mb_w + mx];
      if (m->dbk_disable == 1) continue;
      for (int dir = 0; dir < 2; dir++) { /* 0: vertical edges, 1: horizontal */
        const mb_t *nb = NULL;
        if (dir == 0 && mx > 0) nb = &d->mbs[my * d->mb_w + mx - 1];
        if (dir == 1 && my > 0) nb = &d->mbs[(my - 1) * d->mb_w + mx];
        int nb_ok = nb && !(m->dbk_disable == 2 && nb->slice != m->slice);
        int bs[4][4];
        for (int e = 0; e < 4; e++) {
          for (int k = 0; k < 4; k++) {
            int bq = dir == 0 ? k * 4 + e : e * 4 + k;
            if (e == 0) {
              if (!nb_ok) {
                bs[e][k] = 0;
                continue;
              }
              int bp = dir == 0 ? k * 4 + 3 : 12 + k;
              bs[e][k] = strength(nb, bp, m, bq, 1);
            } else {
              int bp = dir == 0 ? k * 4 + e - 1 : (e - 1) * 4 + k;
              bs[e][k] = strength(m, bp, m, bq, 0);
            }
          }
        }
        int step = dir == 0 ? 1 : d->pw, pitch = dir == 0 ? d->pw : 1;
        for (int e = 0; e < 4; e++) {
          const mb_t *mp = e == 0 ? nb : m;
          if (!mp) continue;
          int qpav = (mp->qp + m->qp + 1) >> 1;
          for (int k = 0; k < 4; k++) {
            if (!bs[e][k]) continue;
            int x = mx * 16 + (dir == 0 ? e * 4 : k * 4), y = my * 16 + (dir == 0 ? k * 4 : e * 4);
            filter_edge(p->y + y * d->pw + x, step, pitch, 4, bs[e][k], qpav, m->dbk_alpha, m->dbk_beta, 0);
          }
        }
        int cstep = dir == 0 ? 1 : d->cw, cpitch = dir == 0 ? d->cw : 1;
        for (int e = 0; e < 4; e += 2) {
          const mb_t *mp = e == 0 ? nb : m;
          if (!mp) continue;
          int qpav = (chroma_qp_of(mp) + chroma_qp_of(m) + 1) >> 1;
          for (int k = 0; k < 4; k++) {
            if (!bs[e][k]) continue;
            int x = mx * 8 + (dir == 0 ? e * 2 : k * 2), y = my * 8 + (dir == 0 ? k * 2 : e * 2);
            filter_edge(p->u + y * d->cw + x, cstep, cpitch, 2, bs[e][k], qpav, m->dbk_alpha, m->dbk_beta, 1);
            filter_edge(p->v + y * d->cw + x, cstep, cpitch, 2, bs[e][k], qpav, m->dbk_alpha, m->dbk_beta, 1);
          }
        }
      }
    }
  }
}

/* ---------------------------------------------------------------- reference marking (8.2.5) */

static void finish_picture(dp_h264 *d) {
  deblock(d);
  const slice_t *s = &d->first;
  pic_t *cur = &d->pics[d->cur];
  cur->busy = 0;
  cur->ref = 0;
  if (!s->nal_ref_idc) return;
  int max_frame_num = 1 << s->sps->log2_max_frame_num;
  (void)max_frame_num;
  if (s->idr) {
    if (s->long_term_reference_flag) {
      cur->ref = 2;
      cur->long_idx = 0;
      d->max_long_idx = 0;
    } else {
      cur->ref = 1;
      d->max_long_idx = -1;
    }
    return;
  }
  int marked_long = 0, mmco5 = 0;
  if (s->adaptive) {
    for (int k = 0; k < s->mmco_n; k++) {
      const mmco_t *mm = &s->mmco[k];
      int pnum = s->frame_num - (mm->a + 1);
      for (int i = 0; i < d->npics; i++) {
        pic_t *q = &d->pics[i];
        if (i == d->cur) continue;
        switch (mm->op) {
          case 1: if (q->ref == 1 && q->frame_num_wrap == pnum) q->ref = 0; break;
          case 2: if (q->ref == 2 && q->long_idx == mm->a) q->ref = 0; break;
          case 3: if (q->ref == 2 && q->long_idx == mm->b) q->ref = 0; break;
          case 4: if (q->ref == 2 && q->long_idx > mm->a - 1) q->ref = 0; break;
          case 5: q->ref = 0; break;
          case 6: if (q->ref == 2 && q->long_idx == mm->a) q->ref = 0; break;
          default: break;
        }
      }
      if (mm->op == 3) {
        for (int i = 0; i < d->npics; i++) {
          pic_t *q = &d->pics[i];
          if (i != d->cur && q->ref == 1 && q->frame_num_wrap == pnum) {
            q->ref = 2;
            q->long_idx = mm->b;
          }
        }
      } else if (mm->op == 4) {
        d->max_long_idx = mm->a - 1;
      } else if (mm->op == 5) {
        d->max_long_idx = -1;
        mmco5 = 1;
      } else if (mm->op == 6) {
        cur->ref = 2;
        cur->long_idx = mm->a;
        marked_long = 1;
      }
    }
  } else {
    int nshort = 0, nlong = 0, oldest = -1;
    for (int i = 0; i < d->npics; i++) {
      pic_t *q = &d->pics[i];
      if (i == d->cur) continue;
      if (q->ref == 1) {
        nshort++;
        if (oldest < 0 || q->frame_num_wrap < d->pics[oldest].frame_num_wrap) oldest = i;
      } else if (q->ref == 2) {
        nlong++;
      }
    }
    int max_refs = s->sps->max_num_ref_frames > 0 ? s->sps->max_num_ref_frames : 1;
    if (nshort + nlong >= max_refs && oldest >= 0) d->pics[oldest].ref = 0;
  }
  if (!marked_long) cur->ref = 1;
  if (mmco5) cur->frame_num = 0;
}

/* ---------------------------------------------------------------- NAL units */

static int to_rbsp(dp_h264 *d, const uint8_t *nal, size_t len, br *b) {
  if (len + 8u > d->rbsp_cap) {
    size_t cap = len + 64u;
    uint8_t *nb = (uint8_t *)realloc(d->rbsp, cap);
    if (!nb) return fail(d, "Out of memory.");
    d->rbsp = nb;
    d->rbsp_cap = cap;
  }
  size_t n = 0;
  int zeros = 0;
  for (size_t i = 0; i < len; i++) {
    uint8_t c = nal[i];
    if (zeros >= 2 && c == 3u) {
      zeros = 0;
      continue;
    }
    d->rbsp[n++] = c;
    zeros = c == 0u ? zeros + 1 : 0;
  }
  memset(d->rbsp + n, 0, 8u);
  /* the payload ends at the stop bit, the last one in the unit */
  while (n > 0u && d->rbsp[n - 1u] == 0u) n--;
  size_t bits = n * 8u;
  if (n > 0u) {
    uint8_t last = d->rbsp[n - 1u];
    int t = 0;
    while (!(last & (1u << t))) t++;
    bits -= (size_t)t + 1u;
  }
  b->p = d->rbsp;
  b->size = n + 8u;
  b->bits = bits;
  b->pos = 0;
  b->err = 0;
  return 1;
}

static int nal_unit(dp_h264 *d, const uint8_t *nal, size_t len, int *pic_open) {
  if (len < 1u) return 1;
  int ref_idc = (nal[0] >> 5) & 3, type = nal[0] & 31;
  if (type != 1 && type != 5 && type != 7 && type != 8) return 1;
  br b;
  if (!to_rbsp(d, nal + 1, len - 1u, &b)) return 0;
  if (type == 7) return parse_sps(d, &b);
  if (type == 8) return parse_pps(d, &b);
  slice_t s;
  if (!parse_slice_header(d, &b, type, ref_idc, &s)) return 0;
  if (!*pic_open) {
    if (!start_picture(d, &s)) return 0;
    *pic_open = 1;
  } else if (s.sps != d->act) {
    return fail(d, "A picture's slices name different sequences.");
  }
  return decode_slice(d, &b, &s);
}

/* ---------------------------------------------------------------- API */

dp_h264 *dp_h264_create(void) {
  dp_h264 *d = (dp_h264 *)calloc(1u, sizeof *d);
  if (!d) return NULL;
  d->cur = -1;
  d->max_long_idx = -1;
  return d;
}

void dp_h264_destroy(dp_h264 *d) {
  if (!d) return;
  free_pics(d);
  free(d->rbsp);
  free(d);
}

void dp_h264_reset(dp_h264 *d) {
  if (!d) return;
  for (int i = 0; i < d->npics; i++) {
    d->pics[i].ref = 0;
    d->pics[i].busy = 0;
  }
  d->have_idr = 0;
  d->max_long_idx = -1;
  d->cur = -1;
}

int dp_h264_decode_nal(dp_h264 *d, const uint8_t *nal, size_t len) {
  if (!d || !nal) return 0;
  int open = 0;
  int ok = nal_unit(d, nal, len, &open);
  if (open) {
    if (ok) finish_picture(d);
    else d->pics[d->cur].busy = 0;
  }
  return ok;
}

int dp_h264_decode_access_unit(dp_h264 *d, const uint8_t *data, size_t len, int nal_length_size, dp_h264_frame *out) {
  if (!d || !data || nal_length_size < 1 || nal_length_size > 4) return 0;
  d->err[0] = '\0';
  int open = 0, ok = 1;
  size_t at = 0;
  while (ok && at + (size_t)nal_length_size <= len) {
    size_t n = 0;
    for (int i = 0; i < nal_length_size; i++) n = (n << 8) | data[at + (size_t)i];
    at += (size_t)nal_length_size;
    if (n > len - at) {
      ok = fail(d, "A NAL unit runs past its sample.");
      break;
    }
    ok = nal_unit(d, data + at, n, &open);
    at += n;
  }
  if (!open) return 0;
  if (!ok) {
    d->pics[d->cur].busy = 0;
    return 0;
  }
  finish_picture(d);
  if (out) {
    const sps_t *s = d->act;
    const pic_t *p = &d->pics[d->cur];
    out->stride_y = d->pw;
    out->stride_c = d->cw;
    out->y = p->y + s->crop_t * d->pw + s->crop_l;
    out->u = p->u + (s->crop_t / 2) * d->cw + s->crop_l / 2;
    out->v = p->v + (s->crop_t / 2) * d->cw + s->crop_l / 2;
    out->width = d->pw - s->crop_l - s->crop_r;
    out->height = d->ph - s->crop_t - s->crop_b;
    out->full_range = s->full_range;
    out->matrix = s->matrix;
  }
  return 1;
}

const char *dp_h264_error(const dp_h264 *d) { return d && d->err[0] ? d->err : "No error."; }
