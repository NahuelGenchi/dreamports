/*
 * Pure-C11 in-memory PNG decoder and real capture clip loader for the
 * Dreamports native launcher. Zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "media.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DP_MEDIA_MAX_RAW_BYTES (64u * 1024u * 1024u)

static void set_err(char *buf, size_t sz, const char *msg) {
  if (!buf || !sz) return;
  snprintf(buf, sz, "%s", msg ? msg : "");
}

static uint32_t rd32be(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint16_t rd16le(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rgba_pack(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *buf, size_t len) {
  uint32_t c = crc ^ 0xFFFFFFFFu;
  for (size_t i = 0u; i < len; i++) {
    c ^= buf[i];
    for (int k = 0; k < 8; k++) {
      c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    }
  }
  return c ^ 0xFFFFFFFFu;
}

static uint32_t adler32_compute(const uint8_t *buf, size_t len) {
  uint32_t a = 1u;
  uint32_t b = 0u;
  for (size_t i = 0u; i < len; i++) {
    a += buf[i];
    if (a >= 65521u) a -= 65521u;
    b += a;
    if (b >= 65521u) b -= 65521u;
  }
  return (b << 16) | a;
}

/* --- Bounded Pure-C11 RFC 1951 Inflate ---------------------------------------------------- */

typedef struct inf_br {
  const uint8_t *data;
  size_t size;
  size_t byte_pos;
  uint32_t bit_buf;
  int bit_cnt;
} inf_br;

static int br_fill(inf_br *br, int n) {
  while (br->bit_cnt < n) {
    if (br->byte_pos >= br->size) return 0;
    br->bit_buf |= (uint32_t)br->data[br->byte_pos++] << br->bit_cnt;
    br->bit_cnt += 8;
  }
  return 1;
}

static int br_read(inf_br *br, int n, uint32_t *out) {
  if (n == 0) {
    *out = 0u;
    return 1;
  }
  if (!br_fill(br, n)) return 0;
  *out = br->bit_buf & ((1u << n) - 1u);
  br->bit_buf >>= n;
  br->bit_cnt -= n;
  return 1;
}

static void br_align_byte(inf_br *br) {
  int drop = br->bit_cnt & 7;
  if (drop > 0) {
    br->bit_buf >>= drop;
    br->bit_cnt -= drop;
  }
}

typedef struct inf_huff {
  uint16_t counts[16];
  uint16_t symbols[320];
  uint16_t num_syms;
} inf_huff;

static int huff_build(inf_huff *h, const uint8_t *lengths, int count) {
  if (count <= 0 || count > 320) return 0;
  memset(h, 0, sizeof *h);
  for (int i = 0; i < count; i++) {
    if (lengths[i] > 15u) return 0;
    h->counts[lengths[i]]++;
  }
  if (h->counts[0] == (uint16_t)count) return 1;

  int left = 1;
  for (int len = 1; len <= 15; len++) {
    left <<= 1;
    left -= h->counts[len];
    if (left < 0) return 0;
  }

  uint16_t offs[16];
  offs[0] = 0u;
  offs[1] = 0u;
  for (int len = 1; len < 15; len++) {
    offs[len + 1] = (uint16_t)(offs[len] + h->counts[len]);
  }
  h->num_syms = (uint16_t)count;
  for (int sym = 0; sym < count; sym++) {
    uint8_t l = lengths[sym];
    if (l != 0u) h->symbols[offs[l]++] = (uint16_t)sym;
  }
  return 1;
}

static int huff_decode(inf_br *br, const inf_huff *h, uint16_t *out_sym) {
  int code = 0;
  int first = 0;
  int index = 0;
  for (int len = 1; len <= 15; len++) {
    uint32_t bit = 0u;
    if (!br_read(br, 1, &bit)) return 0;
    code |= (int)bit;
    int count = (int)h->counts[len];
    if (code - count < first) {
      int pos = index + (code - first);
      if (pos < 0 || pos >= 320) return 0;
      *out_sym = h->symbols[pos];
      return 1;
    }
    index += count;
    first += count;
    first <<= 1;
    code <<= 1;
  }
  return 0;
}

static int inflate_zlib(
  const uint8_t *src,
  size_t src_len,
  uint8_t *dst,
  size_t expected_len
) {
  static const uint16_t LEN_BASE[29] = {
    3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258
  };
  static const uint8_t LEN_EXTRA[29] = {
    0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0
  };
  static const uint16_t DIST_BASE[30] = {
    1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,
    1025,1537,2049,3073,4097,6145,8193,12289,16385,24577
  };
  static const uint8_t DIST_EXTRA[30] = {
    0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13
  };
  static const uint8_t CL_ORDER[19] = {
    16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15
  };

  if (!src || src_len < 6u || !dst) return 0;
  uint8_t cmf = src[0];
  uint8_t flg = src[1];
  if ((cmf & 0x0Fu) != 8u) return 0;
  if ((cmf >> 4) > 7u) return 0;
  if ((((uint16_t)cmf << 8) | flg) % 31u != 0u) return 0;
  if ((flg & 0x20u) != 0u) return 0;

  inf_huff *lit_h = (inf_huff *)calloc(1u, sizeof *lit_h);
  inf_huff *dist_h = (inf_huff *)calloc(1u, sizeof *dist_h);
  inf_huff *cl_h = (inf_huff *)calloc(1u, sizeof *cl_h);
  uint8_t *lens = (uint8_t *)calloc(320u, 1u);
  if (!lit_h || !dist_h || !cl_h || !lens) {
    free(lens); free(cl_h); free(dist_h); free(lit_h);
    return 0;
  }

  inf_br br;
  br.data = src + 2u;
  br.size = src_len - 6u; /* reserve 4-byte Adler-32 trailer */
  br.byte_pos = 0u;
  br.bit_buf = 0u;
  br.bit_cnt = 0;

  size_t out_pos = 0u;
  int ok = 1;
  uint32_t bfinal = 0u;

  do {
    uint32_t btype = 0u;
    if (!br_read(&br, 1, &bfinal) || !br_read(&br, 2, &btype)) {
      ok = 0;
      break;
    }

    if (btype == 0u) {
      br_align_byte(&br);
      if (br.byte_pos + 4u > br.size) {
        ok = 0;
        break;
      }
      uint16_t len = rd16le(br.data + br.byte_pos);
      uint16_t nlen = rd16le(br.data + br.byte_pos + 2u);
      br.byte_pos += 4u;
      if ((uint16_t)(len ^ 0xFFFFu) != nlen ||
          br.byte_pos + (size_t)len > br.size ||
          out_pos + (size_t)len > expected_len) {
        ok = 0;
        break;
      }
      if (len > 0u) {
        memcpy(dst + out_pos, br.data + br.byte_pos, len);
        out_pos += len;
        br.byte_pos += len;
      }
    } else if (btype == 1u || btype == 2u) {
      if (btype == 1u) {
        int idx = 0;
        while (idx < 144) lens[idx++] = 8u;
        while (idx < 256) lens[idx++] = 9u;
        while (idx < 280) lens[idx++] = 7u;
        while (idx < 288) lens[idx++] = 8u;
        if (!huff_build(lit_h, lens, 288)) { ok = 0; break; }
        for (int i = 0; i < 32; i++) lens[i] = 5u;
        if (!huff_build(dist_h, lens, 32)) { ok = 0; break; }
      } else {
        uint32_t hlit = 0u, hdist = 0u, hclen = 0u;
        if (!br_read(&br, 5, &hlit) || !br_read(&br, 5, &hdist) || !br_read(&br, 4, &hclen)) {
          ok = 0;
          break;
        }
        int nlit = (int)hlit + 257;
        int ndist = (int)hdist + 1;
        int ncl = (int)hclen + 4;
        if (nlit > 286 || ndist > 30 || ncl > 19) {
          ok = 0;
          break;
        }
        uint8_t cl_lens[19];
        memset(cl_lens, 0, sizeof cl_lens);
        for (int i = 0; i < ncl; i++) {
          uint32_t v = 0u;
          if (!br_read(&br, 3, &v)) { ok = 0; break; }
          cl_lens[CL_ORDER[i]] = (uint8_t)v;
        }
        if (!ok || !huff_build(cl_h, cl_lens, 19)) { ok = 0; break; }

        int total = nlit + ndist;
        memset(lens, 0, (size_t)total);
        int i = 0;
        while (i < total) {
          uint16_t sym = 0u;
          if (!huff_decode(&br, cl_h, &sym)) { ok = 0; break; }
          if (sym < 16u) {
            lens[i++] = (uint8_t)sym;
          } else {
            uint32_t rep = 0u;
            uint8_t val = 0u;
            if (sym == 16u) {
              if (i == 0 || !br_read(&br, 2, &rep)) { ok = 0; break; }
              rep += 3u;
              val = lens[i - 1];
            } else if (sym == 17u) {
              if (!br_read(&br, 3, &rep)) { ok = 0; break; }
              rep += 3u;
            } else if (sym == 18u) {
              if (!br_read(&br, 7, &rep)) { ok = 0; break; }
              rep += 11u;
            } else {
              ok = 0;
              break;
            }
            if (i + (int)rep > total) { ok = 0; break; }
            while (rep--) lens[i++] = val;
          }
        }
        if (!ok || !huff_build(lit_h, lens, nlit) || !huff_build(dist_h, lens + nlit, ndist)) {
          ok = 0;
          break;
        }
      }

      for (;;) {
        uint16_t sym = 0u;
        if (!huff_decode(&br, lit_h, &sym)) { ok = 0; break; }
        if (sym < 256u) {
          if (out_pos >= expected_len) { ok = 0; break; }
          dst[out_pos++] = (uint8_t)sym;
        } else if (sym == 256u) {
          break;
        } else {
          int lidx = (int)sym - 257;
          if (lidx < 0 || lidx >= 29) { ok = 0; break; }
          uint32_t lextra = 0u;
          if (!br_read(&br, LEN_EXTRA[lidx], &lextra)) { ok = 0; break; }
          uint32_t len = (uint32_t)LEN_BASE[lidx] + lextra;

          uint16_t dsym = 0u;
          if (!huff_decode(&br, dist_h, &dsym) || dsym >= 30u) { ok = 0; break; }
          uint32_t dextra = 0u;
          if (!br_read(&br, DIST_EXTRA[dsym], &dextra)) { ok = 0; break; }
          uint32_t dist = (uint32_t)DIST_BASE[dsym] + dextra;
          if (dist == 0u || (size_t)dist > out_pos || out_pos + (size_t)len > expected_len) {
            ok = 0;
            break;
          }
          for (uint32_t k = 0u; k < len; k++) {
            dst[out_pos] = dst[out_pos - dist];
            out_pos++;
          }
        }
      }
    } else {
      ok = 0;
      break;
    }
  } while (ok && !bfinal);

  if (ok && out_pos != expected_len) ok = 0;
  if (ok) {
    uint32_t expect_adler = rd32be(src + src_len - 4u);
    uint32_t actual_adler = adler32_compute(dst, expected_len);
    if (expect_adler != actual_adler) ok = 0;
  }

  free(lens);
  free(cl_h);
  free(dist_h);
  free(lit_h);
  return ok;
}

static uint8_t paeth_predictor(int a, int b, int c) {
  int p = a + b - c;
  int pa = p > a ? p - a : a - p;
  int pb = p > b ? p - b : b - p;
  int pc = p > c ? p - c : c - p;
  if (pa <= pb && pa <= pc) return (uint8_t)a;
  if (pb <= pc) return (uint8_t)b;
  return (uint8_t)c;
}

int dp_media_decode_png(
  const uint8_t *data,
  size_t size,
  dp_media_frame *out,
  char *err,
  size_t err_size
) {
  static const uint8_t SIG[8] = { 0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au };
  if (out) memset(out, 0, sizeof *out);
  if (!data || !out || size < 33u || size > DP_MEDIA_MAX_PNG_BYTES) {
    set_err(err, err_size, "Invalid or oversized PNG input.");
    return 0;
  }
  if (memcmp(data, SIG, 8u) != 0) {
    set_err(err, err_size, "Not a valid PNG signature.");
    return 0;
  }

  uint32_t width = 0u, height = 0u;
  uint8_t bit_depth = 0u, color_type = 0u, interlace = 0u;
  int have_ihdr = 0, have_iend = 0;
  uint8_t palette[256][4];
  for (int i = 0; i < 256; i++) {
    palette[i][0] = 0u; palette[i][1] = 0u; palette[i][2] = 0u; palette[i][3] = 255u;
  }
  uint32_t pal_count = 0u;

  int has_trns_key = 0;
  uint8_t trns_r = 0u, trns_g = 0u, trns_b = 0u;

  uint8_t *idat = NULL;
  size_t idat_len = 0u;
  size_t idat_cap = 0u;

  size_t pos = 8u;
  while (pos + 12u <= size) {
    uint32_t clen = rd32be(data + pos);
    const uint8_t *ctype = data + pos + 4u;
    if ((size_t)clen > size - pos - 12u) {
      free(idat);
      set_err(err, err_size, "Truncated PNG chunk.");
      return 0;
    }
    const uint8_t *cdata = data + pos + 8u;
    uint32_t expect_crc = rd32be(cdata + clen);
    uint32_t actual_crc = crc32_update(0u, ctype, 4u + (size_t)clen);
    if (expect_crc != actual_crc) {
      free(idat);
      set_err(err, err_size, "Corrupt PNG chunk CRC.");
      return 0;
    }
    pos += 12u + (size_t)clen;

    if (memcmp(ctype, "IHDR", 4u) == 0) {
      if (have_ihdr || clen != 13u) {
        free(idat);
        set_err(err, err_size, "Invalid PNG IHDR chunk.");
        return 0;
      }
      width = rd32be(cdata);
      height = rd32be(cdata + 4u);
      bit_depth = cdata[8];
      color_type = cdata[9];
      uint8_t comp = cdata[10];
      uint8_t filt = cdata[11];
      interlace = cdata[12];
      if (width == 0u || height == 0u || width > DP_MEDIA_MAX_DIM || height > DP_MEDIA_MAX_DIM ||
          bit_depth != 8u || comp != 0u || filt != 0u || interlace != 0u ||
          (color_type != 0u && color_type != 2u && color_type != 3u && color_type != 4u && color_type != 6u)) {
        free(idat);
        set_err(err, err_size, "Unsupported PNG format.");
        return 0;
      }
      have_ihdr = 1;
    } else if (memcmp(ctype, "PLTE", 4u) == 0) {
      if (!have_ihdr || clen == 0u || (clen % 3u) != 0u || (clen / 3u) > 256u) {
        free(idat);
        set_err(err, err_size, "Invalid PNG PLTE chunk.");
        return 0;
      }
      pal_count = clen / 3u;
      for (uint32_t i = 0u; i < pal_count; i++) {
        palette[i][0] = cdata[i * 3u + 0u];
        palette[i][1] = cdata[i * 3u + 1u];
        palette[i][2] = cdata[i * 3u + 2u];
        palette[i][3] = 255u;
      }
    } else if (memcmp(ctype, "tRNS", 4u) == 0) {
      if (color_type == 3u) {
        for (uint32_t i = 0u; i < clen && i < 256u; i++) palette[i][3] = cdata[i];
      } else if (color_type == 0u && clen == 2u) {
        has_trns_key = 1;
        trns_r = cdata[1];
      } else if (color_type == 2u && clen == 6u) {
        has_trns_key = 1;
        trns_r = cdata[1];
        trns_g = cdata[3];
        trns_b = cdata[5];
      }
    } else if (memcmp(ctype, "IDAT", 4u) == 0) {
      if (!have_ihdr) {
        free(idat);
        set_err(err, err_size, "PNG IDAT before IHDR.");
        return 0;
      }
      if (clen > 0u) {
        if (idat_len > DP_MEDIA_MAX_PNG_BYTES - (size_t)clen) {
          free(idat);
          set_err(err, err_size, "Oversized PNG IDAT stream.");
          return 0;
        }
        if (idat_len + (size_t)clen > idat_cap) {
          size_t ncap = idat_cap ? idat_cap * 2u : 16384u;
          while (ncap < idat_len + (size_t)clen) ncap *= 2u;
          uint8_t *grown = (uint8_t *)realloc(idat, ncap);
          if (!grown) {
            free(idat);
            set_err(err, err_size, "Out of memory decoding PNG.");
            return 0;
          }
          idat = grown;
          idat_cap = ncap;
        }
        memcpy(idat + idat_len, cdata, clen);
        idat_len += (size_t)clen;
      }
    } else if (memcmp(ctype, "IEND", 4u) == 0) {
      have_iend = 1;
      break;
    }
  }

  if (!have_ihdr || !have_iend || !idat || idat_len < 6u ||
      (color_type == 3u && pal_count == 0u)) {
    free(idat);
    set_err(err, err_size, "Incomplete PNG structure.");
    return 0;
  }

  uint32_t bpp = (color_type == 0u || color_type == 3u) ? 1u
    : (color_type == 4u ? 2u : (color_type == 2u ? 3u : 4u));
  uint64_t row_bytes64 = (uint64_t)width * (uint64_t)bpp;
  uint64_t raw_bytes64 = (row_bytes64 + 1u) * (uint64_t)height;
  uint64_t px_bytes64 = (uint64_t)width * (uint64_t)height * 4u;
  if (raw_bytes64 > DP_MEDIA_MAX_RAW_BYTES || px_bytes64 > DP_MEDIA_MAX_RAW_BYTES) {
    free(idat);
    set_err(err, err_size, "PNG pixel buffer exceeds limits.");
    return 0;
  }

  uint8_t *raw = (uint8_t *)malloc((size_t)raw_bytes64);
  uint32_t *pixels = (uint32_t *)malloc((size_t)px_bytes64);
  if (!raw || !pixels) {
    free(pixels);
    free(raw);
    free(idat);
    set_err(err, err_size, "Out of memory unpacking PNG.");
    return 0;
  }

  if (!inflate_zlib(idat, idat_len, raw, (size_t)raw_bytes64)) {
    free(pixels);
    free(raw);
    free(idat);
    set_err(err, err_size, "Corrupt PNG zlib data.");
    return 0;
  }
  free(idat);

  size_t stride = (size_t)row_bytes64;
  uint8_t *prev = (uint8_t *)calloc(stride, 1u);
  if (!prev) {
    free(pixels);
    free(raw);
    set_err(err, err_size, "Out of memory filtering PNG.");
    return 0;
  }

  for (uint32_t y = 0u; y < height; y++) {
    uint8_t *row_in = raw + (size_t)y * (stride + 1u);
    uint8_t ftype = row_in[0];
    uint8_t *cur = row_in + 1u;
    if (ftype > 4u) {
      free(prev);
      free(pixels);
      free(raw);
      set_err(err, err_size, "Invalid PNG scanline filter.");
      return 0;
    }
    for (size_t x = 0u; x < stride; x++) {
      uint8_t a = (x >= (size_t)bpp) ? cur[x - bpp] : 0u;
      uint8_t b = prev[x];
      uint8_t c = (x >= (size_t)bpp) ? prev[x - bpp] : 0u;
      if (ftype == 1u) cur[x] = (uint8_t)(cur[x] + a);
      else if (ftype == 2u) cur[x] = (uint8_t)(cur[x] + b);
      else if (ftype == 3u) cur[x] = (uint8_t)(cur[x] + (uint8_t)(((unsigned)a + (unsigned)b) >> 1));
      else if (ftype == 4u) cur[x] = (uint8_t)(cur[x] + paeth_predictor((int)a, (int)b, (int)c));
    }
    memcpy(prev, cur, stride);

    uint32_t *dst_row = pixels + (size_t)y * (size_t)width;
    for (uint32_t x = 0u; x < width; x++) {
      const uint8_t *p = cur + (size_t)x * (size_t)bpp;
      if (color_type == 0u) {
        uint8_t g = p[0];
        uint8_t al = (has_trns_key && g == trns_r) ? 0u : 255u;
        dst_row[x] = rgba_pack(g, g, g, al);
      } else if (color_type == 2u) {
        uint8_t al = (has_trns_key && p[0] == trns_r && p[1] == trns_g && p[2] == trns_b) ? 0u : 255u;
        dst_row[x] = rgba_pack(p[0], p[1], p[2], al);
      } else if (color_type == 3u) {
        uint8_t idx = p[0];
        if ((uint32_t)idx >= pal_count) dst_row[x] = rgba_pack(0u, 0u, 0u, 255u);
        else dst_row[x] = rgba_pack(palette[idx][0], palette[idx][1], palette[idx][2], palette[idx][3]);
      } else if (color_type == 4u) {
        dst_row[x] = rgba_pack(p[0], p[0], p[0], p[1]);
      } else {
        dst_row[x] = rgba_pack(p[0], p[1], p[2], p[3]);
      }
    }
  }

  free(prev);
  free(raw);
  out->pixels = pixels;
  out->width = (int)width;
  out->height = (int)height;
  return 1;
}

int dp_media_load_png_file(
  const char *path,
  dp_media_frame *out,
  char *err,
  size_t err_size
) {
  if (out) memset(out, 0, sizeof *out);
  if (!path || !path[0]) {
    set_err(err, err_size, "Missing PNG path.");
    return 0;
  }
  FILE *f = fopen(path, "rb");
  if (!f) {
    set_err(err, err_size, "Can't open PNG file.");
    return 0;
  }
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    set_err(err, err_size, "Can't seek PNG file.");
    return 0;
  }
  long sz = ftell(f);
  if (sz <= 0 || (unsigned long)sz > DP_MEDIA_MAX_PNG_BYTES || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    set_err(err, err_size, "Invalid or oversized PNG file.");
    return 0;
  }
  uint8_t *buf = (uint8_t *)malloc((size_t)sz);
  if (!buf) {
    fclose(f);
    set_err(err, err_size, "Out of memory reading PNG.");
    return 0;
  }
  size_t got = fread(buf, 1u, (size_t)sz, f);
  fclose(f);
  if (got != (size_t)sz) {
    free(buf);
    set_err(err, err_size, "Failed reading PNG file.");
    return 0;
  }
  int ok = dp_media_decode_png(buf, (size_t)sz, out, err, err_size);
  free(buf);
  return ok;
}

int dp_media_downscale_fit(
  const dp_media_frame *src,
  int max_w,
  int max_h,
  dp_media_frame *dst
) {
  if (!dst) return 0;
  memset(dst, 0, sizeof *dst);
  if (!src || !src->pixels || src->width <= 0 || src->height <= 0 || max_w <= 0 || max_h <= 0) return 0;

  int dw = src->width;
  int dh = src->height;
  if (dw > max_w || dh > max_h) {
    double sx = (double)max_w / (double)dw;
    double sy = (double)max_h / (double)dh;
    double s = sx < sy ? sx : sy;
    dw = (int)((double)dw * s + 0.5);
    dh = (int)((double)dh * s + 0.5);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
  }

  uint32_t *px = (uint32_t *)malloc((size_t)dw * (size_t)dh * sizeof(uint32_t));
  if (!px) return 0;

  if (dw == src->width && dh == src->height) {
    memcpy(px, src->pixels, (size_t)dw * (size_t)dh * sizeof(uint32_t));
  } else {
    for (int y = 0; y < dh; y++) {
      int y0 = (int)(((int64_t)y * src->height) / dh);
      int y1 = (int)(((int64_t)(y + 1) * src->height) / dh);
      if (y1 <= y0) y1 = y0 + 1;
      if (y1 > src->height) y1 = src->height;
      for (int x = 0; x < dw; x++) {
        int x0 = (int)(((int64_t)x * src->width) / dw);
        int x1 = (int)(((int64_t)(x + 1) * src->width) / dw);
        if (x1 <= x0) x1 = x0 + 1;
        if (x1 > src->width) x1 = src->width;
        uint64_t sr = 0u, sg = 0u, sb = 0u, sa = 0u, cnt = 0u;
        for (int yy = y0; yy < y1; yy++) {
          const uint32_t *srow = src->pixels + (size_t)yy * (size_t)src->width;
          for (int xx = x0; xx < x1; xx++) {
            uint32_t c = srow[xx];
            sr += c & 0xFFu;
            sg += (c >> 8) & 0xFFu;
            sb += (c >> 16) & 0xFFu;
            sa += (c >> 24) & 0xFFu;
            cnt++;
          }
        }
        px[y * dw + x] = rgba_pack((uint8_t)(sr / cnt), (uint8_t)(sg / cnt),
                                   (uint8_t)(sb / cnt), (uint8_t)(sa / cnt));
      }
    }
  }

  dst->pixels = px;
  dst->width = dw;
  dst->height = dh;
  return 1;
}

static int is_safe_game_id(const char *s) {
  if (!s || !s[0] || strcmp(s, ".") == 0 || strcmp(s, "..") == 0) return 0;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    if (*p == '/' || *p == '\\' || (*p == '.' && p[1] == '.')) return 0;
  }
  return 1;
}

static void dir_of_path(const char *path, char *out, size_t out_sz) {
  if (!out || out_sz == 0u) return;
  out[0] = '\0';
  if (!path || !path[0]) return;
  const char *sep = NULL;
  for (const char *p = path; *p; p++) {
    if (*p == '/' || *p == '\\') sep = p;
  }
  if (!sep) return;
  size_t len = (size_t)(sep - path);
  if (len >= out_sz) len = out_sz - 1u;
  if (len > 0u) memcpy(out, path, len);
  out[len] = '\0';
}

static int try_append_frame(dp_media_clip *out, const dp_media_frame *raw) {
  if (!out || !raw || out->frame_count >= DP_MEDIA_MAX_CLIP_FRAMES) return 0;
  dp_media_frame scaled;
  if (!dp_media_downscale_fit(raw, DP_MEDIA_PREVIEW_MAX_W, DP_MEDIA_PREVIEW_MAX_H, &scaled)) return 0;
  out->frames[out->frame_count++] = scaled;
  return 1;
}

static void try_slice_strip(dp_media_clip *out, const dp_media_frame *strip) {
  if (!strip || !strip->pixels || strip->width <= 0 || strip->height <= 0) return;
  int fw = 0, fh = 0, count = 0, horiz = 1;
  if (strip->width >= strip->height * 2) {
    int cands[3] = { (strip->height * 3) / 2, (strip->height * 4) / 3, strip->height };
    for (int k = 0; k < 3; k++) {
      if (cands[k] > 0 && (strip->width % cands[k]) == 0) {
        int n = strip->width / cands[k];
        if (n >= 2 && n <= (int)DP_MEDIA_MAX_CLIP_FRAMES) {
          fw = cands[k];
          fh = strip->height;
          count = n;
          break;
        }
      }
    }
  } else if (strip->height >= strip->width * 2) {
    int cands[3] = { (strip->width * 2) / 3, (strip->width * 3) / 4, strip->width };
    for (int k = 0; k < 3; k++) {
      if (cands[k] > 0 && (strip->height % cands[k]) == 0) {
        int n = strip->height / cands[k];
        if (n >= 2 && n <= (int)DP_MEDIA_MAX_CLIP_FRAMES) {
          fw = strip->width;
          fh = cands[k];
          count = n;
          horiz = 0;
          break;
        }
      }
    }
  }

  if (count < 2) {
    (void)try_append_frame(out, strip);
    return;
  }

  for (int f = 0; f < count; f++) {
    uint32_t *sub = (uint32_t *)malloc((size_t)fw * (size_t)fh * sizeof(uint32_t));
    if (!sub) break;
    for (int y = 0; y < fh; y++) {
      int sx = horiz ? (f * fw) : 0;
      int sy = horiz ? y : (f * fh + y);
      memcpy(sub + (size_t)y * (size_t)fw, strip->pixels + (size_t)sy * (size_t)strip->width + (size_t)sx,
             (size_t)fw * sizeof(uint32_t));
    }
    dp_media_frame frm = { sub, fw, fh };
    (void)try_append_frame(out, &frm);
    free(sub);
  }
}

int dp_media_load_clip(
  const char *game_id,
  const char *module_path,
  const char *entries_dir,
  const char *media_dir,
  dp_media_clip *out
) {
  if (!out) return 0;
  memset(out, 0, sizeof *out);
  out->frame_delay_ms = 110u;
  if (!is_safe_game_id(game_id)) return 0;

  char mod_dir[2048];
  dir_of_path(module_path, mod_dir, sizeof mod_dir);

  char path[4096];
  if (mod_dir[0]) {
    /* 1. Numbered clip frames: <mod_dir>/<game_id>-clip/000.png..031.png */
    for (int idx = 0; idx < (int)DP_MEDIA_MAX_CLIP_FRAMES; idx++) {
      snprintf(path, sizeof path, "%s/%s-clip/%03d.png", mod_dir, game_id, idx);
      dp_media_frame raw;
      if (!dp_media_load_png_file(path, &raw, NULL, 0u)) break;
      (void)try_append_frame(out, &raw);
      dp_media_frame_free(&raw);
    }
    if (out->frame_count > 0u) return 1;

    /* 2. Capture strip: <mod_dir>/<game_id>-clip.png */
    snprintf(path, sizeof path, "%s/%s-clip.png", mod_dir, game_id);
    dp_media_frame strip;
    if (dp_media_load_png_file(path, &strip, NULL, 0u)) {
      try_slice_strip(out, &strip);
      dp_media_frame_free(&strip);
      if (out->frame_count > 0u) return 1;
    }

    /* 3. Co-located real capture still: <mod_dir>/<game_id>.png */
    snprintf(path, sizeof path, "%s/%s.png", mod_dir, game_id);
    if (dp_media_load_png_file(path, &strip, NULL, 0u)) {
      (void)try_append_frame(out, &strip);
      dp_media_frame_free(&strip);
      if (out->frame_count > 0u) return 1;
    }
  }

  /* 4. Public media share capture still (explicit --media-dir, next to entries, or repo root). */
  const char *cand_dirs[4];
  int n_cands = 0;
  char ent_parent[2048];
  char ent_media[2100];
  if (media_dir && media_dir[0]) cand_dirs[n_cands++] = media_dir;
  if (entries_dir && entries_dir[0]) {
    dir_of_path(entries_dir, ent_parent, sizeof ent_parent);
    if (ent_parent[0]) {
      snprintf(ent_media, sizeof ent_media, "%s/public/media", ent_parent);
      cand_dirs[n_cands++] = ent_media;
    }
  }
  cand_dirs[n_cands++] = "public/media";

  for (int i = 0; i < n_cands; i++) {
    dp_media_frame still;
    snprintf(path, sizeof path, "%s/%s-dreamport-share.png", cand_dirs[i], game_id);
    if (dp_media_load_png_file(path, &still, NULL, 0u)) {
      (void)try_append_frame(out, &still);
      dp_media_frame_free(&still);
      if (out->frame_count > 0u) return 1;
    }
    snprintf(path, sizeof path, "%s/%s.png", cand_dirs[i], game_id);
    if (dp_media_load_png_file(path, &still, NULL, 0u)) {
      (void)try_append_frame(out, &still);
      dp_media_frame_free(&still);
      if (out->frame_count > 0u) return 1;
    }
  }
  return 0;
}

void dp_media_blit_scaled(
  uint32_t *dst,
  int dst_w,
  int dst_h,
  int dx,
  int dy,
  int dw,
  int dh,
  const dp_media_frame *src,
  int corner_radius
) {
  if (!dst || !src || !src->pixels || src->width <= 0 || src->height <= 0 || dw <= 0 || dh <= 0) return;
  int x0 = dx < 0 ? 0 : dx;
  int y0 = dy < 0 ? 0 : dy;
  int x1 = dx + dw > dst_w ? dst_w : dx + dw;
  int y1 = dy + dh > dst_h ? dst_h : dy + dh;

  for (int y = y0; y < y1; y++) {
    int ry = y - dy;
    int sy = (ry * src->height) / dh;
    if (sy >= src->height) sy = src->height - 1;
    const uint32_t *srow = src->pixels + (size_t)sy * (size_t)src->width;
    uint32_t *drow = dst + (size_t)y * (size_t)dst_w;

    for (int x = x0; x < x1; x++) {
      int rx = x - dx;
      if (corner_radius > 0) {
        int cx = rx < corner_radius ? (corner_radius - 1 - rx)
          : (rx >= dw - corner_radius ? (rx - (dw - corner_radius)) : -1);
        int cy = ry < corner_radius ? (corner_radius - 1 - ry)
          : (ry >= dh - corner_radius ? (ry - (dh - corner_radius)) : -1);
        if (cx >= 0 && cy >= 0 && cx * cx + cy * cy > corner_radius * corner_radius) continue;
      }
      int sx = (rx * src->width) / dw;
      if (sx >= src->width) sx = src->width - 1;
      uint32_t sp = srow[sx];
      uint32_t a = sp >> 24;
      if (a == 0u) continue;
      if (a == 255u) {
        drow[x] = sp;
      } else {
        uint32_t dp = drow[x];
        uint32_t inv = 255u - a;
        uint32_t rr = (((sp & 0xFFu) * a) + ((dp & 0xFFu) * inv)) / 255u;
        uint32_t gg = ((((sp >> 8) & 0xFFu) * a) + (((dp >> 8) & 0xFFu) * inv)) / 255u;
        uint32_t bb = ((((sp >> 16) & 0xFFu) * a) + (((dp >> 16) & 0xFFu) * inv)) / 255u;
        drow[x] = rgba_pack((uint8_t)rr, (uint8_t)gg, (uint8_t)bb, 255u);
      }
    }
  }
}

void dp_media_frame_free(dp_media_frame *frame) {
  if (!frame) return;
  free(frame->pixels);
  frame->pixels = NULL;
  frame->width = 0;
  frame->height = 0;
}

void dp_media_clip_free(dp_media_clip *clip) {
  if (!clip) return;
  for (uint32_t i = 0u; i < DP_MEDIA_MAX_CLIP_FRAMES; i++) {
    dp_media_frame_free(&clip->frames[i]);
  }
  clip->frame_count = 0u;
}
