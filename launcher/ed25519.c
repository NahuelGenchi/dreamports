/*
 * Portable pure-C11 FIPS 180-4 SHA-512 and RFC 8032 Ed25519 verification.
 * Uses 16-limb signed 64-bit GF(2^255 - 19) arithmetic (zero __int128,
 * zero external crypto libraries, zero SDL3 headers).
 *
 * SPDX-License-Identifier: MIT
 */

#include "ed25519.h"

#include <string.h>

/* --- FIPS 180-4 SHA-512 ---------------------------------------------------------------- */

static const uint64_t SHA512_IV[8] = {
  0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
  0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
  0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
  0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const uint64_t SHA512_K[80] = {
  0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
  0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
  0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
  0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
  0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
  0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
  0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
  0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
  0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
  0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
  0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
  0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
  0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
  0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
  0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
  0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
  0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
  0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
  0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
  0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
};

static uint64_t rotr64(uint64_t x, unsigned n) {
  return (x >> n) | (x << (64u - n));
}

static uint64_t read_be64(const uint8_t *p) {
  return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48) |
         ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) |
         ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) |
         ((uint64_t)p[6] << 8)  | (uint64_t)p[7];
}

static void write_be64(uint8_t *p, uint64_t v) {
  p[0] = (uint8_t)((v >> 56) & 0xFFu);
  p[1] = (uint8_t)((v >> 48) & 0xFFu);
  p[2] = (uint8_t)((v >> 40) & 0xFFu);
  p[3] = (uint8_t)((v >> 32) & 0xFFu);
  p[4] = (uint8_t)((v >> 24) & 0xFFu);
  p[5] = (uint8_t)((v >> 16) & 0xFFu);
  p[6] = (uint8_t)((v >> 8) & 0xFFu);
  p[7] = (uint8_t)(v & 0xFFu);
}

static void sha512_compress(dp_sha512_ctx *ctx, const uint8_t block[128]) {
  uint64_t w[80];
  for (int i = 0; i < 16; i++) w[i] = read_be64(block + (size_t)i * 8u);
  for (int i = 16; i < 80; i++) {
    uint64_t s0 = rotr64(w[i - 15], 1u) ^ rotr64(w[i - 15], 8u) ^ (w[i - 15] >> 7);
    uint64_t s1 = rotr64(w[i - 2], 19u) ^ rotr64(w[i - 2], 61u) ^ (w[i - 2] >> 6);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }

  uint64_t a = ctx->state[0], b = ctx->state[1], c = ctx->state[2], d = ctx->state[3];
  uint64_t e = ctx->state[4], f = ctx->state[5], g = ctx->state[6], h = ctx->state[7];
  for (int i = 0; i < 80; i++) {
    uint64_t S1 = rotr64(e, 14u) ^ rotr64(e, 18u) ^ rotr64(e, 41u);
    uint64_t ch = (e & f) ^ ((~e) & g);
    uint64_t temp1 = h + S1 + ch + SHA512_K[i] + w[i];
    uint64_t S0 = rotr64(a, 28u) ^ rotr64(a, 34u) ^ rotr64(a, 39u);
    uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint64_t temp2 = S0 + maj;
    h = g; g = f; f = e; e = d + temp1;
    d = c; c = b; b = a; a = temp1 + temp2;
  }
  ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
  ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

void dp_sha512_init(dp_sha512_ctx *ctx) {
  if (!ctx) return;
  memcpy(ctx->state, SHA512_IV, sizeof SHA512_IV);
  ctx->total_lo = 0u;
  ctx->total_hi = 0u;
  ctx->used = 0u;
}

void dp_sha512_update(dp_sha512_ctx *ctx, const void *data, size_t len) {
  if (!ctx || !data || len == 0u) return;
  const uint8_t *src = (const uint8_t *)data;
  uint64_t prev = ctx->total_lo;
  ctx->total_lo += (uint64_t)len;
  if (ctx->total_lo < prev) ctx->total_hi++;

  if (ctx->used > 0u) {
    size_t take = 128u - ctx->used;
    if (take > len) take = len;
    memcpy(ctx->buf + ctx->used, src, take);
    ctx->used += take;
    src += take;
    len -= take;
    if (ctx->used == 128u) {
      sha512_compress(ctx, ctx->buf);
      ctx->used = 0u;
    }
  }
  while (len >= 128u) {
    sha512_compress(ctx, src);
    src += 128u;
    len -= 128u;
  }
  if (len > 0u) {
    memcpy(ctx->buf, src, len);
    ctx->used = len;
  }
}

void dp_sha512_final(dp_sha512_ctx *ctx, uint8_t out[64]) {
  if (!ctx || !out) return;
  uint64_t bits_lo = ctx->total_lo << 3;
  uint64_t bits_hi = (ctx->total_hi << 3) | (ctx->total_lo >> 61);

  ctx->buf[ctx->used++] = 0x80u;
  if (ctx->used > 112u) {
    memset(ctx->buf + ctx->used, 0, 128u - ctx->used);
    sha512_compress(ctx, ctx->buf);
    ctx->used = 0u;
  }
  memset(ctx->buf + ctx->used, 0, 112u - ctx->used);
  write_be64(ctx->buf + 112u, bits_hi);
  write_be64(ctx->buf + 120u, bits_lo);
  sha512_compress(ctx, ctx->buf);

  for (int i = 0; i < 8; i++) write_be64(out + (size_t)i * 8u, ctx->state[i]);
  memset(ctx, 0, sizeof *ctx);
}

void dp_sha512(const void *data, size_t len, uint8_t out[64]) {
  dp_sha512_ctx ctx;
  dp_sha512_init(&ctx);
  if (data && len > 0u) dp_sha512_update(&ctx, data, len);
  dp_sha512_final(&ctx, out);
}

/* --- GF(2^255 - 19) 16-Limb Field Arithmetic ------------------------------------------- */

typedef int64_t gf[16];

static const gf GF_D  = {0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070, 0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203};
static const gf GF_D2 = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0, 0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406};
static const gf GF_I  = {0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43, 0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};
static const gf GF_BX = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c, 0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169};
static const gf GF_BY = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666};

static void fe_zero(gf o) {
  for (int i = 0; i < 16; i++) o[i] = 0;
}

static void fe_one(gf o) {
  fe_zero(o);
  o[0] = 1;
}

static void fe_copy(gf o, const gf a) {
  for (int i = 0; i < 16; i++) o[i] = a[i];
}

static void fe_car(gf o) {
  for (int i = 0; i < 16; i++) {
    o[i] += (1LL << 16);
    int64_t c = o[i] >> 16;
    o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
    o[i] -= c * (1LL << 16);
  }
}

static void fe_sel(gf p, gf q, int b) {
  int64_t c = ~(b - 1);
  for (int i = 0; i < 16; i++) {
    int64_t t = c & (p[i] ^ q[i]);
    p[i] ^= t;
    q[i] ^= t;
  }
}

static void fe_add(gf o, const gf a, const gf b) {
  for (int i = 0; i < 16; i++) o[i] = a[i] + b[i];
}

static void fe_sub(gf o, const gf a, const gf b) {
  for (int i = 0; i < 16; i++) o[i] = a[i] - b[i];
}

static void fe_mul(gf o, const gf a, const gf b) {
  int64_t t[31];
  for (int i = 0; i < 31; i++) t[i] = 0;
  for (int i = 0; i < 16; i++) {
    for (int j = 0; j < 16; j++) t[i + j] += a[i] * b[j];
  }
  for (int i = 0; i < 15; i++) t[i] += 38 * t[i + 16];
  for (int i = 0; i < 16; i++) o[i] = t[i];
  fe_car(o);
  fe_car(o);
}

static void fe_sq(gf o, const gf a) {
  fe_mul(o, a, a);
}

static void fe_pow2523(gf o, const gf a) {
  gf c;
  fe_copy(c, a);
  for (int i = 250; i >= 0; i--) {
    fe_sq(c, c);
    if (i != 1) fe_mul(c, c, a);
  }
  fe_copy(o, c);
}

static void fe_unpack(gf o, const uint8_t n[32]) {
  for (int i = 0; i < 16; i++) o[i] = (int64_t)n[2 * i] + ((int64_t)n[2 * i + 1] << 8);
  o[15] &= 0x7FFF;
}

static void fe_pack(uint8_t o[32], const gf n) {
  gf t, m;
  fe_copy(t, n);
  fe_car(t);
  fe_car(t);
  fe_car(t);
  for (int j = 0; j < 2; j++) {
    m[0] = t[0] - 0xFFED;
    for (int i = 1; i < 15; i++) {
      m[i] = t[i] - 0xFFFF - ((m[i - 1] >> 16) & 1);
      m[i - 1] &= 0xFFFF;
    }
    m[15] = t[15] - 0x7FFF - ((m[14] >> 16) & 1);
    int b = (int)((m[15] >> 16) & 1);
    m[14] &= 0xFFFF;
    fe_sel(t, m, 1 - b);
  }
  for (int i = 0; i < 16; i++) {
    o[2 * i] = (uint8_t)(t[i] & 0xFF);
    o[2 * i + 1] = (uint8_t)((t[i] >> 8) & 0xFF);
  }
}

static int fe_neq(const gf a, const gf b) {
  uint8_t c[32], d[32];
  fe_pack(c, a);
  fe_pack(d, b);
  uint8_t diff = 0u;
  for (int i = 0; i < 32; i++) diff |= (uint8_t)(c[i] ^ d[i]);
  return diff != 0u ? 1 : 0;
}

static int fe_is_zero(const gf a) {
  uint8_t c[32];
  fe_pack(c, a);
  uint8_t acc = 0u;
  for (int i = 0; i < 32; i++) acc |= c[i];
  return acc == 0u ? 1 : 0;
}

static uint8_t fe_par(const gf a) {
  uint8_t d[32];
  fe_pack(d, a);
  return (uint8_t)(d[0] & 1u);
}

/* Returns 1 if 255-bit LE encoded field element (clearing bit 255) is strictly < p. */
static int is_canonical_fe_bytes(const uint8_t s[32]) {
  uint8_t top = (uint8_t)(s[31] & 0x7Fu);
  if (top < 0x7Fu) return 1;
  for (int i = 30; i >= 1; i--) {
    if (s[i] < 0xFFu) return 1;
  }
  return s[0] < 0xEDu ? 1 : 0;
}

/* --- Twisted Edwards Group Operations (Extended Coordinates X,Y,Z,T) -------------------- */

typedef struct ge_p3 {
  gf x;
  gf y;
  gf z;
  gf t;
} ge_p3;

static void ge_identity(ge_p3 *p) {
  fe_zero(p->x);
  fe_one(p->y);
  fe_one(p->z);
  fe_zero(p->t);
}

static void ge_cswap(ge_p3 *p, ge_p3 *q, int b) {
  fe_sel(p->x, q->x, b);
  fe_sel(p->y, q->y, b);
  fe_sel(p->z, q->z, b);
  fe_sel(p->t, q->t, b);
}

/* p = q + r (RFC 8032 unified twisted Edwards extended addition, a = -1). */
static void ge_add(ge_p3 *p, const ge_p3 *q, const ge_p3 *r) {
  gf a, b, c, d, e, f, g, h, t;
  fe_sub(a, q->y, q->x);
  fe_sub(t, r->y, r->x);
  fe_mul(a, a, t);
  fe_add(b, q->x, q->y);
  fe_add(t, r->x, r->y);
  fe_mul(b, b, t);
  fe_mul(c, q->t, r->t);
  fe_mul(c, c, GF_D2);
  fe_mul(d, q->z, r->z);
  fe_add(d, d, d);
  fe_sub(e, b, a);
  fe_sub(f, d, c);
  fe_add(g, d, c);
  fe_add(h, b, a);
  fe_mul(p->x, e, f);
  fe_mul(p->y, g, h);
  fe_mul(p->z, f, g);
  fe_mul(p->t, e, h);
}

static void ge_dbl(ge_p3 *p, const ge_p3 *q) {
  ge_add(p, q, q);
}

static void ge_scalarmult(ge_p3 *out, const ge_p3 *base, const uint8_t scalar[32]) {
  ge_p3 r;
  ge_p3 cur = *base;
  ge_identity(&r);
  for (int i = 255; i >= 0; i--) {
    int bit = (scalar[i >> 3] >> (i & 7)) & 1;
    ge_p3 sum;
    ge_dbl(&r, &r);
    ge_add(&sum, &r, &cur);
    ge_cswap(&r, &sum, bit);
  }
  *out = r;
}

/* Decodes a canonical Ed25519 point enforcing y < p, sqrt check, and non-negative zero. */
static int ge_decode(ge_p3 *p, const uint8_t s[32]) {
  if (!is_canonical_fe_bytes(s)) return 0;
  gf num, den, den2, den4, den7, check, zero;
  fe_zero(zero);
  fe_one(p->z);
  fe_unpack(p->y, s);

  fe_sq(num, p->y);
  fe_mul(den, num, GF_D);
  fe_sub(num, num, p->z); /* num = y^2 - 1 */
  fe_add(den, den, p->z); /* den = d*y^2 + 1 */

  fe_sq(den2, den);
  fe_sq(den4, den2);
  fe_mul(den7, den4, den2);
  fe_mul(den7, den7, den); /* den^7 */

  fe_mul(p->x, num, den7);
  fe_pow2523(p->x, p->x);
  fe_mul(p->x, p->x, num);
  fe_mul(p->x, p->x, den2);
  fe_mul(p->x, p->x, den); /* num * den^3 * (num * den^7)^((p-5)/8) */

  fe_sq(check, p->x);
  fe_mul(check, check, den);
  if (fe_neq(check, num)) {
    fe_mul(p->x, p->x, GF_I);
    fe_sq(check, p->x);
    fe_mul(check, check, den);
    if (fe_neq(check, num)) return 0;
  }

  uint8_t sign = (uint8_t)(s[31] >> 7);
  /* RFC 8032 §5.1.3: x == 0 with negative sign bit MUST fail decoding */
  if (fe_is_zero(p->x) && sign) return 0;

  if (fe_par(p->x) != sign) fe_sub(p->x, zero, p->x);
  fe_mul(p->t, p->x, p->y);
  return 1;
}

static void ge_neg(ge_p3 *out, const ge_p3 *in) {
  gf zero;
  fe_zero(zero);
  fe_sub(out->x, zero, in->x);
  fe_copy(out->y, in->y);
  fe_copy(out->z, in->z);
  fe_sub(out->t, zero, in->t);
}

static int ge_equal(const ge_p3 *a, const ge_p3 *b) {
  gf lhs, rhs;
  fe_mul(lhs, a->x, b->z);
  fe_mul(rhs, b->x, a->z);
  if (fe_neq(lhs, rhs)) return 0;
  fe_mul(lhs, a->y, b->z);
  fe_mul(rhs, b->y, a->z);
  if (fe_neq(lhs, rhs)) return 0;
  return 1;
}

/* --- Scalar Reduction & Canonical Signature Verification ------------------------------- */

static const uint8_t ED25519_L_BYTES[32] = {
  0xedu, 0xd3u, 0xf5u, 0x5cu, 0x1au, 0x63u, 0x12u, 0x58u,
  0xd6u, 0x9cu, 0xf7u, 0xa2u, 0xdeu, 0xf9u, 0xdeu, 0x14u,
  0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
  0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x10u
};

static int scalar_lt_l(const uint8_t s[32]) {
  for (int i = 31; i >= 0; i--) {
    if (s[i] < ED25519_L_BYTES[i]) return 1;
    if (s[i] > ED25519_L_BYTES[i]) return 0;
  }
  return 0; /* s == L is non-canonical */
}

static void mod_l(uint8_t r[32], int64_t x[64]) {
  for (int i = 63; i >= 32; i--) {
    int64_t carry = 0;
    int k = i - 12;
    for (int j = i - 32; j < k; j++) {
      x[j] += carry - 16 * x[i] * (int64_t)ED25519_L_BYTES[j - (i - 32)];
      carry = (x[j] + 128) >> 8;
      x[j] -= carry * 256;
    }
    x[k] += carry;
    x[i] = 0;
  }
  int64_t carry = 0;
  for (int j = 0; j < 32; j++) {
    x[j] += carry - (x[31] >> 4) * (int64_t)ED25519_L_BYTES[j];
    carry = x[j] >> 8;
    x[j] &= 255;
  }
  for (int j = 0; j < 32; j++) x[j] -= carry * (int64_t)ED25519_L_BYTES[j];
  for (int i = 0; i < 32; i++) {
    x[i + 1] += x[i] >> 8;
    r[i] = (uint8_t)(x[i] & 255);
  }
}

static void reduce_hash_mod_l(uint8_t out[32], const uint8_t h[64]) {
  int64_t x[64];
  for (int i = 0; i < 64; i++) x[i] = (int64_t)h[i];
  mod_l(out, x);
}

int dp_ed25519_verify(
  const uint8_t sig[64],
  const void *msg,
  size_t msg_len,
  const uint8_t pubkey[32]
) {
  if (!sig || !pubkey || (!msg && msg_len > 0u)) return 0;

  /* 1. Strict canonical scalar check S < L */
  if (!scalar_lt_l(sig + 32)) return 0;

  /* 2. Decode R and A enforcing y < p and non-negative x==0 rule */
  ge_p3 R_pt, A_pt;
  if (!ge_decode(&R_pt, sig)) return 0;
  if (!ge_decode(&A_pt, pubkey)) return 0;

  /* 3. Reject small-order / torsion public keys: 8 * A != identity */
  ge_p3 co = A_pt, id;
  ge_dbl(&co, &co);
  ge_dbl(&co, &co);
  ge_dbl(&co, &co);
  ge_identity(&id);
  if (ge_equal(&co, &id)) return 0;

  /* 4. k = SHA-512(R_enc[32] || A_enc[32] || msg) mod L */
  dp_sha512_ctx ctx;
  dp_sha512_init(&ctx);
  dp_sha512_update(&ctx, sig, 32u);
  dp_sha512_update(&ctx, pubkey, 32u);
  if (msg_len > 0u) dp_sha512_update(&ctx, msg, msg_len);
  uint8_t h[64], k[32];
  dp_sha512_final(&ctx, h);
  reduce_hash_mod_l(k, h);

  /* 5. Verify [S]B - [k]A == R */
  ge_p3 B_pt, neg_A, sB, k_neg_A, lhs;
  fe_copy(B_pt.x, GF_BX);
  fe_copy(B_pt.y, GF_BY);
  fe_one(B_pt.z);
  fe_mul(B_pt.t, B_pt.x, B_pt.y);

  ge_neg(&neg_A, &A_pt);
  ge_scalarmult(&sB, &B_pt, sig + 32);
  ge_scalarmult(&k_neg_A, &neg_A, k);
  ge_add(&lhs, &sB, &k_neg_A);

  return ge_equal(&lhs, &R_pt);
}

int dp_ed25519_hex_to_bytes(const char *hex, uint8_t *out, size_t out_len) {
  if (!hex || !out) return 0;
  for (size_t i = 0u; i < out_len; i++) {
    int hi = -1, lo = -1;
    char c0 = hex[i * 2u], c1 = hex[i * 2u + 1u];
    if (!c0 || !c1) return 0;
    if (c0 >= '0' && c0 <= '9') hi = c0 - '0';
    else if (c0 >= 'a' && c0 <= 'f') hi = 10 + (c0 - 'a');
    else if (c0 >= 'A' && c0 <= 'F') hi = 10 + (c0 - 'A');
    if (c1 >= '0' && c1 <= '9') lo = c1 - '0';
    else if (c1 >= 'a' && c1 <= 'f') lo = 10 + (c1 - 'a');
    else if (c1 >= 'A' && c1 <= 'F') lo = 10 + (c1 - 'A');
    if (hi < 0 || lo < 0) return 0;
    out[i] = (uint8_t)((hi << 4) | lo);
  }
  return hex[out_len * 2u] == '\0' ? 1 : 0;
}

void dp_ed25519_bytes_to_hex(const uint8_t *in, size_t in_len, char *out) {
  static const char HEX[] = "0123456789abcdef";
  if (!out) return;
  for (size_t i = 0u; i < in_len; i++) {
    out[i * 2u] = HEX[(in[i] >> 4) & 0x0Fu];
    out[i * 2u + 1u] = HEX[in[i] & 0x0Fu];
  }
  out[in_len * 2u] = '\0';
}
