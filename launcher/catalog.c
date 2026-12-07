/*
 * Game catalog discovery and entry.md frontmatter parser for the Dreamports
 * native launcher. Zero SDL3 dependencies; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#endif

#include "catalog.h"
#include "loader.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#define DP_ENTRY_MAX_FILE_BYTES (256u * 1024u)

static void copy_str(char *dst, size_t dst_size, const char *src) {
  if (!dst || dst_size == 0u) return;
  if (!src) {
    dst[0] = '\0';
    return;
  }
  size_t len = strlen(src);
  if (len >= dst_size) len = dst_size - 1u;
  if (len > 0u) memcpy(dst, src, len);
  dst[len] = '\0';
}

static void append_text_bounded(char *dst, size_t dst_size, const char *src) {
  if (!dst || dst_size == 0u || !src || !src[0]) return;
  size_t cur = strlen(dst);
  if (cur + 1u >= dst_size) return;
  size_t add = strlen(src);
  if (cur + add >= dst_size) add = dst_size - 1u - cur;
  if (add > 0u) {
    memcpy(dst + cur, src, add);
    dst[cur + add] = '\0';
  }
}

static int ci_cmp(const char *a, const char *b) {
  const unsigned char *pa = (const unsigned char *)(a ? a : "");
  const unsigned char *pb = (const unsigned char *)(b ? b : "");
  while (*pa && *pb) {
    int ca = tolower(*pa);
    int cb = tolower(*pb);
    if (ca != cb) return ca < cb ? -1 : 1;
    pa++;
    pb++;
  }
  if (*pa == *pb) return 0;
  return *pa ? 1 : -1;
}

static int ci_eq(const char *a, const char *b) {
  return ci_cmp(a, b) == 0;
}

static void slugify_ascii(const char *in, char *out, size_t out_size) {
  if (!out || out_size == 0u) return;
  out[0] = '\0';
  if (!in) return;
  size_t pos = 0u;
  int last_dash = 1;
  for (const unsigned char *p = (const unsigned char *)in; *p && pos + 1u < out_size; p++) {
    if (isalnum(*p)) {
      out[pos++] = (char)tolower(*p);
      last_dash = 0;
    } else if (!last_dash) {
      out[pos++] = '-';
      last_dash = 1;
    }
  }
  if (pos > 0u && out[pos - 1u] == '-') pos--;
  out[pos] = '\0';
}

static int parse_hex_nibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
  if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
  return -1;
}

static int parse_glow_hex(const char *s, uint32_t *out_rgba) {
  if (!s || !out_rgba) return 0;
  if (s[0] == '#') s++;
  size_t len = strlen(s);
  if (len == 3u) {
    int r = parse_hex_nibble(s[0]);
    int g = parse_hex_nibble(s[1]);
    int b = parse_hex_nibble(s[2]);
    if (r < 0 || g < 0 || b < 0) return 0;
    r = (r << 4) | r;
    g = (g << 4) | g;
    b = (b << 4) | b;
    *out_rgba = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
    return 1;
  }
  if (len == 6u) {
    int n[6];
    for (int i = 0; i < 6; i++) {
      n[i] = parse_hex_nibble(s[i]);
      if (n[i] < 0) return 0;
    }
    uint32_t r = (uint32_t)((n[0] << 4) | n[1]);
    uint32_t g = (uint32_t)((n[2] << 4) | n[3]);
    uint32_t b = (uint32_t)((n[4] << 4) | n[5]);
    *out_rgba = 0xFF000000u | (b << 16) | (g << 8) | r;
    return 1;
  }
  return 0;
}

/* `controls: [keyboard, controller, touch]` as DP_CONTROLS_* bits: each word anywhere in the list counts once. */
static uint32_t parse_controls(const char *s) {
  uint32_t bits = 0u;
  if (!s) return 0u;
  char word[32];
  size_t n = 0u;
  for (const char *p = s;; p++) {
    char c = *p;
    int letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    if (letter && n + 1u < sizeof word) {
      word[n++] = (char)(c | 0x20);
      continue;
    }
    if (n > 0u) {
      word[n] = '\0';
      if (strcmp(word, "keyboard") == 0) bits |= DP_CONTROLS_KEYBOARD;
      else if (strcmp(word, "controller") == 0) bits |= DP_CONTROLS_CONTROLLER;
      else if (strcmp(word, "touch") == 0) bits |= DP_CONTROLS_TOUCH;
      n = 0u;
    }
    if (!c) break;
  }
  return bits;
}

static int is_regular_file(const char *path) {
  if (!path || !path[0]) return 0;
#ifdef _WIN32
  DWORD attr = GetFileAttributesA(path);
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
  struct stat st;
  if (stat(path, &st) != 0) return 0;
  return S_ISREG(st.st_mode) ? 1 : 0;
#endif
}

static const char *native_lib_ext(void) {
#if defined(_WIN32)
  return ".dll";
#elif defined(__APPLE__)
  return ".dylib";
#else
  return ".so";
#endif
}

static int has_native_lib_ext(const char *name) {
  if (!name || !name[0] || name[0] == '.') return 0;
  if (strstr(name, ".tmp") != NULL) return 0;
  const char *ext = native_lib_ext();
  size_t nlen = strlen(name);
  size_t elen = strlen(ext);
  if (nlen <= elen) return 0;
  return ci_eq(name + (nlen - elen), ext);
}

static int is_delim_line(const char *line, size_t len, const char *delim3) {
  size_t s = 0u;
  while (s < len && (line[s] == ' ' || line[s] == '\t')) s++;
  size_t e = len;
  while (e > s && (line[e - 1u] == ' ' || line[e - 1u] == '\t')) e--;
  return (e - s) == 3u && memcmp(line + s, delim3, 3u) == 0;
}

typedef struct yaml_line {
  size_t indent;
  const char *text;
  size_t len;
} yaml_line;

static void parse_scalar_value(const char *raw, size_t raw_len, char *out, size_t out_size, int *out_block_mode) {
  if (out_block_mode) *out_block_mode = 0;
  if (!out || out_size == 0u) return;
  out[0] = '\0';

  size_t s = 0u;
  while (s < raw_len && (raw[s] == ' ' || raw[s] == '\t')) s++;
  size_t e = raw_len;
  while (e > s && (raw[e - 1u] == ' ' || raw[e - 1u] == '\t')) e--;
  if (s >= e) return;

  char q = raw[s];
  if (q == '"' || q == '\'') {
    size_t pos = 0u;
    size_t i = s + 1u;
    while (i < e && pos + 1u < out_size) {
      if (q == '\'') {
        if (raw[i] == '\'') {
          if (i + 1u < e && raw[i + 1u] == '\'') {
            out[pos++] = '\'';
            i += 2u;
            continue;
          }
          break;
        }
        out[pos++] = raw[i++];
      } else {
        if (raw[i] == '"') break;
        if (raw[i] == '\\' && i + 1u < e) {
          char esc = raw[i + 1u];
          if (esc == 'n' || esc == 'r') out[pos++] = ' ';
          else if (esc == 't') out[pos++] = ' ';
          else if (esc == '"' || esc == '\\' || esc == '/') out[pos++] = esc;
          else out[pos++] = esc;
          i += 2u;
          continue;
        }
        out[pos++] = raw[i++];
      }
    }
    out[pos] = '\0';
    return;
  }

  if (q == '>' || q == '|') {
    int ok = 1;
    for (size_t k = s + 1u; k < e; k++) {
      if (raw[k] == '#') break;
      if (raw[k] != '-' && raw[k] != '+' && raw[k] != ' ' && raw[k] != '\t' && !isdigit((unsigned char)raw[k])) {
        ok = 0;
        break;
      }
    }
    if (ok && out_block_mode) {
      *out_block_mode = (q == '|') ? 2 : 1;
      return;
    }
  }

  if (raw[s] == '#' && (s + 1u == e || raw[s + 1u] == ' ' || raw[s + 1u] == '\t')) return;

  /* Strip unquoted YAML inline comments preceded by whitespace, preserving '#hex'. */
  size_t end = e;
  for (size_t i = s + 1u; i < e; i++) {
    if (raw[i] == '#' && (raw[i - 1u] == ' ' || raw[i - 1u] == '\t')) {
      end = i;
      break;
    }
  }
  while (end > s && (raw[end - 1u] == ' ' || raw[end - 1u] == '\t')) end--;
  size_t copy_len = end - s;
  if (copy_len >= out_size) copy_len = out_size - 1u;
  if (copy_len > 0u) memcpy(out, raw + s, copy_len);
  out[copy_len] = '\0';
}

static size_t collect_block_scalar(
  const yaml_line *lines,
  size_t line_count,
  size_t idx,
  size_t parent_indent,
  char *out,
  size_t out_size
) {
  if (!out || out_size == 0u) return idx;
  out[0] = '\0';
  size_t i = idx;
  size_t content_indent = 0u;
  while (i < line_count) {
    const yaml_line *ln = &lines[i];
    if (ln->len == 0u) {
      if (out[0]) append_text_bounded(out, out_size, " ");
      i++;
      continue;
    }
    if (ln->indent <= parent_indent) break;
    if (content_indent == 0u) content_indent = ln->indent;
    size_t skip = ln->indent >= content_indent ? content_indent : ln->indent;
    const char *p = ln->text + skip;
    size_t plen = ln->len - skip;
    while (plen > 0u && (*p == ' ' || *p == '\t')) {
      p++;
      plen--;
    }
    while (plen > 0u && (p[plen - 1u] == ' ' || p[plen - 1u] == '\t')) plen--;
    if (plen > 0u) {
      if (out[0]) append_text_bounded(out, out_size, " ");
      char seg[512];
      size_t slen = plen < sizeof seg - 1u ? plen : sizeof seg - 1u;
      memcpy(seg, p, slen);
      seg[slen] = '\0';
      append_text_bounded(out, out_size, seg);
    }
    i++;
  }
  return i;
}

static int split_kv(const char *s, size_t len, char *key, size_t key_size, const char **val, size_t *val_len) {
  size_t colon = 0u;
  int found = 0;
  for (size_t i = 0u; i < len; i++) {
    if (s[i] == ':' && (i + 1u == len || s[i + 1u] == ' ' || s[i + 1u] == '\t')) {
      colon = i;
      found = 1;
      break;
    }
  }
  if (!found || colon == 0u) return 0;
  size_t kend = colon;
  while (kend > 0u && (s[kend - 1u] == ' ' || s[kend - 1u] == '\t')) kend--;
  size_t kstart = 0u;
  while (kstart < kend && (s[kstart] == ' ' || s[kstart] == '\t')) kstart++;
  if (kend <= kstart) return 0;
  size_t klen = kend - kstart;
  if (klen >= key_size) klen = key_size - 1u;
  memcpy(key, s + kstart, klen);
  key[klen] = '\0';
  *val = s + colon + 1u;
  *val_len = len - (colon + 1u);
  return 1;
}

int dp_entry_parse_text(const char *text, size_t len, dp_entry_meta *out) {
  if (!out) return 0;
  memset(out, 0, sizeof *out);
  if (!text || len == 0u) return 0;

  /* Strip optional UTF-8 BOM. */
  if (len >= 3u && (unsigned char)text[0] == 0xEFu &&
      (unsigned char)text[1] == 0xBBu && (unsigned char)text[2] == 0xBFu) {
    text += 3u;
    len -= 3u;
  }

  size_t line_cap = 256u;
  yaml_line *lines = (yaml_line *)calloc(line_cap, sizeof(yaml_line));
  if (!lines) return 0;

  size_t pos = 0u;
  /* Find opening `---` line cleanly. */
  int found_open = 0;
  while (pos < len) {
    size_t lstart = pos;
    while (pos < len && text[pos] != '\n' && text[pos] != '\r') pos++;
    size_t llen = pos - lstart;
    if (pos < len && text[pos] == '\r') pos++;
    if (pos < len && text[pos] == '\n') pos++;

    size_t t = 0u;
    while (t < llen && (text[lstart + t] == ' ' || text[lstart + t] == '\t')) t++;
    if (t == llen) continue;
    if (is_delim_line(text + lstart, llen, "---")) {
      found_open = 1;
    }
    break;
  }

  if (!found_open) {
    free(lines);
    return 0;
  }

  size_t nlines = 0u;
  int found_close = 0;
  while (pos < len) {
    size_t lstart = pos;
    while (pos < len && text[pos] != '\n' && text[pos] != '\r') pos++;
    size_t llen = pos - lstart;
    if (pos < len && text[pos] == '\r') pos++;
    if (pos < len && text[pos] == '\n') pos++;

    if (is_delim_line(text + lstart, llen, "---") || is_delim_line(text + lstart, llen, "...")) {
      found_close = 1;
      break;
    }

    size_t indent = 0u;
    while (indent < llen && (text[lstart + indent] == ' ' || text[lstart + indent] == '\t')) indent++;
    if (nlines == line_cap) {
      size_t new_cap = line_cap * 2u;
      if (new_cap > 8192u) break;
      yaml_line *grown = (yaml_line *)realloc(lines, new_cap * sizeof(yaml_line));
      if (!grown) break;
      lines = grown;
      line_cap = new_cap;
    }
    lines[nlines].indent = indent;
    lines[nlines].text = text + lstart;
    lines[nlines].len = (indent == llen) ? 0u : llen;
    nlines++;
  }

  if (!found_close) {
    free(lines);
    return 0;
  }

  out->has_frontmatter = 1;

  enum { SEC_TOP = 0, SEC_OWN_COPY = 1, SEC_EXTRAS = 2, SEC_IGNORE = 3 } section = SEC_TOP;
  size_t section_indent = 0u;
  size_t extra_item_indent = 0u;
  size_t extra_field_indent = 0u;
  int have_extra_field_indent = 0;
  int cur_extra = -1;

  size_t i = 0u;
  while (i < nlines) {
    const yaml_line *ln = &lines[i];
    if (ln->len == 0u) {
      i++;
      continue;
    }
    const char *content = ln->text + ln->indent;
    size_t clen = ln->len - ln->indent;
    if (content[0] == '#') {
      i++;
      continue;
    }

    if (ln->indent == 0u && content[0] != '-') {
      section = SEC_TOP;
      cur_extra = -1;
      char key[64];
      const char *val = NULL;
      size_t vlen = 0u;
      if (!split_kv(content, clen, key, sizeof key, &val, &vlen)) {
        i++;
        continue;
      }

      char parsed[512];
      int block_mode = 0;
      parse_scalar_value(val, vlen, parsed, sizeof parsed, &block_mode);
      if (block_mode != 0) {
        i = collect_block_scalar(lines, nlines, i + 1u, 0u, parsed, sizeof parsed);
      } else {
        i++;
      }

      if (strcmp(key, "title") == 0) copy_str(out->title, sizeof out->title, parsed);
      else if (strcmp(key, "platform") == 0) copy_str(out->platform, sizeof out->platform, parsed);
      else if (strcmp(key, "year") == 0) copy_str(out->year, sizeof out->year, parsed);
      else if (strcmp(key, "developer") == 0) copy_str(out->developer, sizeof out->developer, parsed);
      else if (strcmp(key, "publisher") == 0) copy_str(out->publisher, sizeof out->publisher, parsed);
      else if (strcmp(key, "summary") == 0) copy_str(out->summary, sizeof out->summary, parsed);
      else if (strcmp(key, "needs") == 0) copy_str(out->needs, sizeof out->needs, parsed);
      else if (strcmp(key, "controls") == 0) out->controls = parse_controls(parsed);
      else if (strcmp(key, "glow") == 0) {
        if (parse_glow_hex(parsed, &out->glow_rgba)) out->has_glow = 1;
      } else if (strcmp(key, "early") == 0) {
        if (ci_eq(parsed, "true") || strcmp(parsed, "1") == 0 || ci_eq(parsed, "yes")) out->is_early = 1;
      } else if (strcmp(key, "released") == 0) {
        if (ci_eq(parsed, "false") || strcmp(parsed, "0") == 0 || ci_eq(parsed, "no")) out->is_early = 1;
      } else if (strcmp(key, "screen") == 0) {
        /* a real capture for its card, which gives it its place in Make (isBeingMade) */
        out->has_screen = 1;
      } else if (strcmp(key, "ownCopy") == 0 && !parsed[0]) {
        section = SEC_OWN_COPY;
        section_indent = 0u;
      } else if (strcmp(key, "extras") == 0 && !parsed[0]) {
        section = SEC_EXTRAS;
        section_indent = 0u;
        extra_item_indent = 0u;
        have_extra_field_indent = 0;
        cur_extra = -1;
      } else if (!parsed[0]) {
        section = SEC_IGNORE;
        section_indent = 0u;
      }
      continue;
    }

    if (section == SEC_OWN_COPY) {
      if (section_indent == 0u) section_indent = ln->indent;
      if (ln->indent == section_indent && content[0] != '-') {
        char key[64];
        const char *val = NULL;
        size_t vlen = 0u;
        if (split_kv(content, clen, key, sizeof key, &val, &vlen)) {
          char parsed[256];
          int block_mode = 0;
          parse_scalar_value(val, vlen, parsed, sizeof parsed, &block_mode);
          if (block_mode != 0) i = collect_block_scalar(lines, nlines, i + 1u, ln->indent, parsed, sizeof parsed);
          else i++;
          if (strcmp(key, "confirm") == 0 && parsed[0]) {
            copy_str(out->own_copy_confirm, sizeof out->own_copy_confirm, parsed);
          }
          continue;
        }
      }
      i++;
      continue;
    }

    if (section == SEC_EXTRAS) {
      if (content[0] == '-' && (clen == 1u || content[1] == ' ' || content[1] == '\t')) {
        if (extra_item_indent == 0u || ln->indent <= extra_item_indent) {
          extra_item_indent = ln->indent;
          have_extra_field_indent = 0;
          if (out->extra_count < DP_ENTRY_MAX_EXTRAS) {
            cur_extra = (int)out->extra_count++;
            memset(&out->extras[cur_extra], 0, sizeof out->extras[cur_extra]);
          } else {
            cur_extra = -1;
          }
          const char *rest = content + 1u;
          size_t rlen = clen - 1u;
          while (rlen > 0u && (*rest == ' ' || *rest == '\t')) {
            extra_field_indent = (size_t)(rest - ln->text) + 1u;
            rest++;
            rlen--;
          }
          have_extra_field_indent = (rlen > 0u) ? 1 : 0;
          char key[64];
          const char *val = NULL;
          size_t vlen = 0u;
          if (cur_extra >= 0 && split_kv(rest, rlen, key, sizeof key, &val, &vlen)) {
            char parsed[512];
            int block_mode = 0;
            parse_scalar_value(val, vlen, parsed, sizeof parsed, &block_mode);
            if (block_mode != 0) {
              i = collect_block_scalar(lines, nlines, i + 1u, extra_field_indent, parsed, sizeof parsed);
            } else {
              i++;
            }
            if (strcmp(key, "name") == 0) copy_str(out->extras[cur_extra].name, sizeof out->extras[cur_extra].name, parsed);
            else if (strcmp(key, "text") == 0) copy_str(out->extras[cur_extra].text, sizeof out->extras[cur_extra].text, parsed);
            else if (strcmp(key, "needs") == 0) copy_str(out->extras[cur_extra].needs, sizeof out->extras[cur_extra].needs, parsed);
            else if (strcmp(key, "icon") == 0) copy_str(out->extras[cur_extra].icon, sizeof out->extras[cur_extra].icon, parsed);
            continue;
          }
        }
        i++;
        continue;
      }

      if (cur_extra >= 0 && (!have_extra_field_indent || ln->indent == extra_field_indent)) {
        if (!have_extra_field_indent && ln->indent > extra_item_indent) {
          extra_field_indent = ln->indent;
          have_extra_field_indent = 1;
        }
        char key[64];
        const char *val = NULL;
        size_t vlen = 0u;
        if (split_kv(content, clen, key, sizeof key, &val, &vlen)) {
          char parsed[512];
          int block_mode = 0;
          parse_scalar_value(val, vlen, parsed, sizeof parsed, &block_mode);
          if (block_mode != 0) {
            i = collect_block_scalar(lines, nlines, i + 1u, ln->indent, parsed, sizeof parsed);
          } else {
            i++;
          }
          if (strcmp(key, "name") == 0) copy_str(out->extras[cur_extra].name, sizeof out->extras[cur_extra].name, parsed);
          else if (strcmp(key, "text") == 0) copy_str(out->extras[cur_extra].text, sizeof out->extras[cur_extra].text, parsed);
          else if (strcmp(key, "needs") == 0) copy_str(out->extras[cur_extra].needs, sizeof out->extras[cur_extra].needs, parsed);
          else if (strcmp(key, "icon") == 0) copy_str(out->extras[cur_extra].icon, sizeof out->extras[cur_extra].icon, parsed);
          continue;
        }
      }
      i++;
      continue;
    }

    (void)section_indent;
    i++;
  }

  free(lines);
  return 1;
}

int dp_entry_load_file(const char *path, dp_entry_meta *out) {
  if (!out) return 0;
  memset(out, 0, sizeof *out);
  if (!is_regular_file(path)) return 0;

  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return 0;
  }
  long raw_sz = ftell(f);
  if (raw_sz <= 0) {
    fclose(f);
    return 0;
  }
  size_t read_sz = (size_t)raw_sz;
  if (read_sz > DP_ENTRY_MAX_FILE_BYTES) read_sz = DP_ENTRY_MAX_FILE_BYTES;
  rewind(f);

  char *buf = (char *)malloc(read_sz + 1u);
  if (!buf) {
    fclose(f);
    return 0;
  }
  size_t got = fread(buf, 1u, read_sz, f);
  fclose(f);
  buf[got] = '\0';

  int ok = dp_entry_parse_text(buf, got, out);
  free(buf);
  return ok;
}

/* ------------------------------------------------------------------------------------------------------------------
 * A game's proof, read from its own files: how much of its code is ported and whether anything is left to do, as the
 * site works them out (proofOf, hasCode and leftToDo in src/lib/entries.mjs), with no site asked. Only what the row
 * needs is read: the code map's functions and their sizes, the functions a port map names and its stops, and what
 * progress.json says was played.
 * ------------------------------------------------------------------------------------------------------------------ */

#define DP_PROOF_MAX_FILE_BYTES (16u * 1024u * 1024u)
#define DP_PROOF_ADDRESS 64u

typedef struct proof_function {
  char address[DP_PROOF_ADDRESS];
  double size;
  unsigned char named;
  unsigned char stopped;
} proof_function;

typedef struct proof_functions {
  proof_function *list;
  size_t count;
  size_t capacity;
} proof_functions;

/* a whole file with a 0 after it, or NULL */
static char *proof_file(const char *path, size_t *out_len) {
  if (out_len) *out_len = 0u;
  if (!is_regular_file(path)) return NULL;
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return NULL;
  }
  long size = ftell(f);
  if (size <= 0 || (unsigned long)size > DP_PROOF_MAX_FILE_BYTES) {
    fclose(f);
    return NULL;
  }
  rewind(f);
  char *text = (char *)malloc((size_t)size + 1u);
  if (!text) {
    fclose(f);
    return NULL;
  }
  size_t got = fread(text, 1u, (size_t)size, f);
  fclose(f);
  text[got] = '\0';
  if (out_len) *out_len = got;
  return text;
}

static const char *pj_ws(const char *p, const char *end) {
  while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
  return p;
}

/* A string, kept in `out` when there is room for it. An address has nothing to escape, so what follows a backslash is
 * kept as it is written. */
static int pj_string(const char **pp, const char *end, char *out, size_t cap) {
  const char *p = *pp;
  if (p >= end || *p != '"') return 0;
  p++;
  size_t n = 0u;
  while (p < end && *p != '"') {
    if (*p == '\\' && p + 1 < end) p++;
    if (out && n + 1u < cap) out[n++] = *p;
    p++;
  }
  if (p >= end) return 0;
  if (out && cap > 0u) out[n] = '\0';
  *pp = p + 1;
  return 1;
}

/* steps over any value */
static int pj_skip(const char **pp, const char *end) {
  const char *p = pj_ws(*pp, end);
  if (p >= end) return 0;
  if (*p == '"') {
    if (!pj_string(&p, end, NULL, 0u)) return 0;
  } else if (*p == '{' || *p == '[') {
    int depth = 0;
    while (p < end) {
      if (*p == '"') {
        if (!pj_string(&p, end, NULL, 0u)) return 0;
        continue;
      }
      if (*p == '{' || *p == '[') depth++;
      if (*p == '}' || *p == ']') depth--;
      p++;
      if (depth == 0) break;
    }
    if (depth != 0) return 0;
  } else {
    while (p < end && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
  }
  *pp = p;
  return 1;
}

/* where the value of `key` starts in the object that starts at `p`, or NULL */
static const char *pj_member(const char *p, const char *end, const char *key) {
  if (!p) return NULL;
  p = pj_ws(p, end);
  if (p >= end || *p != '{') return NULL;
  p++;
  for (;;) {
    char name[64];
    p = pj_ws(p, end);
    if (p >= end || *p == '}') return NULL;
    if (!pj_string(&p, end, name, sizeof name)) return NULL;
    p = pj_ws(p, end);
    if (p >= end || *p != ':') return NULL;
    p = pj_ws(p + 1, end);
    if (strcmp(name, key) == 0) return p;
    if (!pj_skip(&p, end)) return NULL;
    p = pj_ws(p, end);
    if (p < end && *p == ',') p++;
  }
}

/* a number where `p` is, or `none` */
static double pj_number(const char *p, const char *end, double none) {
  if (!p) return none;
  p = pj_ws(p, end);
  if (p >= end || !(*p == '-' || (*p >= '0' && *p <= '9'))) return none;
  return strtod(p, NULL);
}

typedef void (*pj_row)(void *with, const char *first, double second);

/* Each row of a list of rows, such as ["08000210", 232]: its first value when that is a string, or "" when it is
 * anything else, and its second when that is a number, or 0. Returns how many rows there were. */
static size_t pj_rows(const char *p, const char *end, pj_row each, void *with) {
  size_t rows = 0u;
  if (!p) return 0u;
  p = pj_ws(p, end);
  if (p >= end || *p != '[') return 0u;
  p++;
  for (;;) {
    p = pj_ws(p, end);
    if (p >= end || *p == ']') return rows;
    if (*p == ',') {
      p++;
      continue;
    }
    if (*p != '[') {
      if (!pj_skip(&p, end)) return rows;
      rows++;
      if (each) each(with, "", 0.0);
      continue;
    }
    char first[DP_PROOF_ADDRESS];
    double second = 0.0;
    int at = 0;
    first[0] = '\0';
    p++;
    for (;;) {
      p = pj_ws(p, end);
      if (p >= end) return rows;
      if (*p == ']') {
        p++;
        break;
      }
      if (*p == ',') {
        p++;
        continue;
      }
      if (at == 0 && *p == '"') {
        if (!pj_string(&p, end, first, sizeof first)) return rows;
      } else {
        if (at == 1) second = pj_number(p, end, 0.0);
        if (!pj_skip(&p, end)) return rows;
      }
      at++;
    }
    rows++;
    if (each) each(with, first, second);
  }
}

static void proof_add_function(void *with, const char *address, double size) {
  proof_functions *fns = (proof_functions *)with;
  if (!address[0]) return;
  if (fns->count == fns->capacity) {
    size_t grown = fns->capacity ? fns->capacity * 2u : 1024u;
    proof_function *list = (proof_function *)realloc(fns->list, grown * sizeof *list);
    if (!list) return;
    fns->list = list;
    fns->capacity = grown;
  }
  proof_function *fn = &fns->list[fns->count++];
  memset(fn, 0, sizeof *fn);
  copy_str(fn->address, sizeof fn->address, address);
  fn->size = size;
}

static int proof_by_address(const void *a, const void *b) {
  return strcmp(((const proof_function *)a)->address, ((const proof_function *)b)->address);
}

static proof_function *proof_find(proof_functions *fns, const char *address) {
  proof_function key;
  if (!fns->count || !address[0]) return NULL;
  copy_str(key.address, sizeof key.address, address);
  return (proof_function *)bsearch(&key, fns->list, fns->count, sizeof key, proof_by_address);
}

static void proof_name(void *with, const char *address, double unused) {
  proof_function *fn = proof_find((proof_functions *)with, address);
  (void)unused;
  if (fn) fn->named = 1;
}

static void proof_stop(void *with, const char *address, double unused) {
  proof_function *fn = proof_find((proof_functions *)with, address);
  (void)unused;
  if (fn) fn->stopped = 1;
}

/* Code ported in one version, in hundredths of a percent: the size of the functions its port map names, but those with
 * a stop in them, over the size of every function of the code map (measure and portedFunctions). */
static int proof_ported(proof_functions *fns, const char *port_map_path, size_t *out_stops, size_t *out_unnamed) {
  size_t len = 0u, stops = 0u, unnamed = 0u;
  for (size_t i = 0u; i < fns->count; i++) fns->list[i].named = fns->list[i].stopped = 0;
  char *text = proof_file(port_map_path, &len);
  if (text) {
    (void)pj_rows(pj_member(text, text + len, "functions"), text + len, proof_name, fns);
    stops = pj_rows(pj_member(text, text + len, "stops"), text + len, proof_stop, fns);
    free(text);
  }
  double total = 0.0, ported = 0.0;
  for (size_t i = 0u; i < fns->count; i++) {
    const proof_function *fn = &fns->list[i];
    total += fn->size;
    if (fn->named && !fn->stopped) ported += fn->size;
    if (!fn->named) unnamed++;
  }
  if (out_stops) *out_stops = stops;
  if (out_unnamed) *out_unnamed = unnamed;
  /* share() rounds as JavaScript's Math.round does */
  return total > 0.0 ? (int)(ported / total * 10000.0 + 0.5) : 0;
}

/* Gameplay proven as progress.json has it where the tools see the original's instructions run: the lower of its code
 * played and its content read, or -1 where it is measured by parts, which this does not read. */
static double proof_gameplay(const char *progress_path) {
  size_t len = 0u;
  char *text = proof_file(progress_path, &len);
  if (!text) return -1.0;
  const char *end = text + len;
  double played = pj_number(pj_member(pj_member(text, end, "played"), end, "percent"), end, -1.0);
  double content = pj_number(pj_member(pj_member(text, end, "content"), end, "percent"), end, -1.0);
  free(text);
  if (played < 0.0) return -1.0;
  return (content >= 0.0 && content < played) ? content : played;
}

static int proof_path(char *out, const char *game_dir, const char *file) {
  return snprintf(out, DP_CATALOG_PATH_MAX, "%s/%s", game_dir, file) < (int)DP_CATALOG_PATH_MAX;
}

int dp_proof_read(const char *game_dir, dp_proof *out) {
  if (!out) return 0;
  memset(out, 0, sizeof *out);
  if (!game_dir || !game_dir[0]) return 0;

  char *path = (char *)malloc(DP_CATALOG_PATH_MAX);
  if (!path) return 0;
  /* without the copy it is measured on, a game has no proof */
  if (!proof_path(path, game_dir, "proof/original.json") || !is_regular_file(path)) {
    free(path);
    return 0;
  }
  out->found = 1;

  /* the versions with numbers of their own: the game's, in JavaScript, and its C one (languagesOf) */
  int js = (proof_path(path, game_dir, "proof/progress.json") && is_regular_file(path)) ||
           (proof_path(path, game_dir, "proof/port-map.json") && is_regular_file(path));
  int c = (proof_path(path, game_dir, "c/proof/progress.json") && is_regular_file(path)) ||
          (proof_path(path, game_dir, "c/proof/port-map.json") && is_regular_file(path));
  /* a player plays C first, and a game's main version is its JavaScript one when it has one */
  const char *played = (c || !js) ? "c/proof/" : "proof/";
  const char *main_version = js ? "proof/" : "c/proof/";

  proof_functions fns;
  memset(&fns, 0, sizeof fns);
  size_t len = 0u;
  char *map = proof_path(path, game_dir, "proof/code-map.json") ? proof_file(path, &len) : NULL;
  if (map) {
    (void)pj_rows(pj_member(map, map + len, "functions"), map + len, proof_add_function, &fns);
    free(map);
    if (fns.count > 1u) qsort(fns.list, fns.count, sizeof *fns.list, proof_by_address);
  }

  char file[32];
  size_t stops = 0u, unnamed = 0u;
  snprintf(file, sizeof file, "%sport-map.json", played);
  if (proof_path(path, game_dir, file)) out->ported = proof_ported(&fns, path, NULL, NULL);
  snprintf(file, sizeof file, "%sport-map.json", main_version);
  int main_ported = proof_path(path, game_dir, file) ? proof_ported(&fns, path, &stops, &unnamed) : 0;
  snprintf(file, sizeof file, "%sprogress.json", main_version);
  double gameplay = proof_path(path, game_dir, file) ? proof_gameplay(path) : -1.0;
  /* A proof this cannot read all of, such as one measured by parts, or with saves that differ, is never taken as done. */
  out->done = map && main_ported == 10000 && stops == 0u && unnamed == 0u && gameplay == 100.0;

  free(fns.list);
  free(path);
  return 1;
}

static int valid_game_id(const char *game_id) {
  if (!game_id || !game_id[0]) return 0;
  if (strstr(game_id, "..") != NULL) return 0;
  if (strchr(game_id, '/') != NULL || strchr(game_id, '\\') != NULL) return 0;
  return 1;
}

static void dir_of_path(const char *path, char *out, size_t out_size) {
  if (!out || out_size == 0u) return;
  out[0] = '\0';
  if (!path) return;
  const char *s1 = strrchr(path, '/');
  const char *s2 = strrchr(path, '\\');
  const char *sep = (!s1 || (s2 && s2 > s1)) ? s2 : s1;
  if (!sep) return;
  size_t len = (size_t)(sep - path);
  if (len == 0u) len = 1u;
  if (len >= out_size) len = out_size - 1u;
  memcpy(out, path, len);
  out[len] = '\0';
}

int dp_catalog_find_entry(
  const char *game_id,
  const char *module_path,
  const char *entries_dir,
  char *out_path,
  size_t out_size
) {
  if (out_path && out_size > 0u) out_path[0] = '\0';
  if (!valid_game_id(game_id) || !out_path || out_size == 0u) return 0;

  char mod_dir[DP_CATALOG_PATH_MAX];
  dir_of_path(module_path, mod_dir, sizeof mod_dir);

  char cand[DP_CATALOG_PATH_MAX];
  if (mod_dir[0]) {
    if (snprintf(cand, sizeof cand, "%s/%s.entry.md", mod_dir, game_id) < (int)sizeof cand && is_regular_file(cand)) {
      copy_str(out_path, out_size, cand);
      return 1;
    }
  }
  if (entries_dir && entries_dir[0]) {
    if (snprintf(cand, sizeof cand, "%s/%s/entry.md", entries_dir, game_id) < (int)sizeof cand && is_regular_file(cand)) {
      copy_str(out_path, out_size, cand);
      return 1;
    }
    if (snprintf(cand, sizeof cand, "%s/%s.entry.md", entries_dir, game_id) < (int)sizeof cand && is_regular_file(cand)) {
      copy_str(out_path, out_size, cand);
      return 1;
    }
  }
  if (snprintf(cand, sizeof cand, "games/%s/entry.md", game_id) < (int)sizeof cand && is_regular_file(cand)) {
    copy_str(out_path, out_size, cand);
    return 1;
  }
  return 0;
}

void dp_catalog_init(dp_catalog *cat) {
  if (!cat) return;
  memset(cat, 0, sizeof *cat);
}

void dp_catalog_free(dp_catalog *cat) {
  if (!cat) return;
  if (cat->games) {
    for (uint32_t i = 0u; i < cat->count; i++) {
      dp_media_clip_free(&cat->games[i].preview);
      free(cat->games[i].achievements);
      free(cat->games[i].module_achievements);
    }
    free(cat->games);
  }
  if (cat->warnings) {
    for (uint32_t i = 0u; i < cat->warning_count; i++) free(cat->warnings[i]);
    free(cat->warnings);
  }
  memset(cat, 0, sizeof *cat);
}

void dp_catalog_set_media_dir(dp_catalog *cat, const char *media_dir) {
  if (!cat) return;
  copy_str(cat->media_dir, sizeof cat->media_dir, media_dir ? media_dir : "");
}

static void add_warning(dp_catalog *cat, const char *msg) {
  if (!cat || !msg || !msg[0]) return;
  if (cat->warning_count == cat->warning_capacity) {
    uint32_t new_cap = cat->warning_capacity ? cat->warning_capacity * 2u : 16u;
    char **grown = (char **)realloc(cat->warnings, (size_t)new_cap * sizeof(char *));
    if (!grown) return;
    cat->warnings = grown;
    cat->warning_capacity = new_cap;
  }
  size_t len = strlen(msg);
  char *cp = (char *)malloc(len + 1u);
  if (!cp) return;
  memcpy(cp, msg, len + 1u);
  cat->warnings[cat->warning_count++] = cp;
}

static dp_catalog_game *append_game(dp_catalog *cat) {
  if (!cat) return NULL;
  if (cat->count == cat->capacity) {
    uint32_t new_cap = cat->capacity ? cat->capacity * 2u : 16u;
    dp_catalog_game *grown = (dp_catalog_game *)realloc(cat->games, (size_t)new_cap * sizeof(dp_catalog_game));
    if (!grown) return NULL;
    cat->games = grown;
    cat->capacity = new_cap;
  }
  dp_catalog_game *g = &cat->games[cat->count++];
  memset(g, 0, sizeof *g);
  return g;
}

static int has_game_id(const dp_catalog *cat, const char *game_id) {
  if (!cat || !game_id || !game_id[0]) return 0;
  for (uint32_t i = 0u; i < cat->count; i++) {
    if (strcmp(cat->games[i].game_id, game_id) == 0) return 1;
  }
  return 0;
}

static const dp_entry_extra *find_matching_entry_extra(const dp_entry_meta *entry, const dp_extra_desc *ex) {
  if (!entry || !entry->has_frontmatter || !ex) return NULL;
  for (uint32_t i = 0u; i < entry->extra_count; i++) {
    const dp_entry_extra *ee = &entry->extras[i];
    if (ex->name && ex->name[0] && ci_eq(ee->name, ex->name)) return ee;
    char slug[128];
    slugify_ascii(ee->name, slug, sizeof slug);
    if (ex->id && ex->id[0] && slug[0] && ci_eq(slug, ex->id)) return ee;
  }
  return NULL;
}

void dp_catalog_sync_game_from_copies(
  dp_catalog_game *game,
  const dp_copies_state *copies,
  const dp_profile *profile
) {
  if (!game || !copies) return;
  game->copies_ready = dp_copies_ready(copies);

  game->missing_copies[0] = '\0';
  for (uint32_t i = 0u; i < copies->slot_count; i++) {
    const dp_copy_slot_state *s = &copies->slots[i];
    if (s->required && !s->ready) {
      if (game->missing_copies[0]) append_text_bounded(game->missing_copies, sizeof game->missing_copies, ", ");
      append_text_bounded(game->missing_copies, sizeof game->missing_copies, s->label);
    }
  }

  dp_copies_disabled_extras_summary(copies, NULL, game->disabled_extras, sizeof game->disabled_extras);

  uint32_t lim = game->extra_count < copies->extra_count ? game->extra_count : copies->extra_count;
  for (uint32_t i = 0u; i < lim; i++) {
    dp_catalog_extra *ce = &game->extras[i];
    ce->available = dp_copies_extra_available(copies, i);
    int enabled = copies->extra_enabled[i] ? 1 : 0;
    if (profile) {
      int stored = 0;
      if (dp_profile_get_extra(&profile->settings, game->game_id, ce->id, &stored)) {
        enabled = stored ? 1 : 0;
      }
    }
    ce->enabled = ce->available ? enabled : 0;
    if (!ce->needs_copy_label[0] && ce->needs_copy[0]) {
      int sidx = dp_copies_find_slot(copies, ce->needs_copy);
      copy_str(
        ce->needs_copy_label,
        sizeof ce->needs_copy_label,
        sidx >= 0 ? copies->slots[sidx].label : ce->needs_copy
      );
    }
  }
}

int dp_catalog_toggle_extra(
  dp_catalog_game *game,
  uint32_t extra_index,
  dp_profile *profile,
  char *err,
  size_t err_size
) {
  if (err && err_size > 0u) err[0] = '\0';
  if (!game || extra_index >= game->extra_count) {
    if (err && err_size > 0u) copy_str(err, err_size, "Unknown game extra.");
    return 0;
  }
  dp_catalog_extra *ce = &game->extras[extra_index];
  if (!ce->available) {
    if (err && err_size > 0u) {
      if (ce->needs_copy_label[0]) {
        snprintf(err, err_size, "%s needs %s.", ce->name, ce->needs_copy_label);
      } else {
        snprintf(err, err_size, "%s is locked until its optional copy is attached.", ce->name);
      }
    }
    return 0;
  }

  ce->enabled = !ce->enabled;
  if (profile) {
    if (!dp_profile_set_extra(&profile->settings, game->game_id, ce->id, ce->enabled) ||
        !dp_profile_save_settings(profile, err, err_size)) {
      return 0;
    }
  }
  return 1;
}

/* Under this much of its code ported, in hundredths of a percent, a Dreamport is early (PORTED_ENOUGH, #2038). */
#define DP_PORTED_ENOUGH 5000

/* What a game's proof says of it, where its entry is in the game's own folder, games/<game>/entry.md: early until
 * half its code is ported in the version a player plays first, and being made, with a place in Make, from its first
 * real capture until nothing is left to do. A game with no proof to read, as one whose entry came beside its built
 * file, is early only if its entry says so, and is not in Make. */
static void apply_proof(dp_catalog_game *g, const dp_entry_meta *entry, const char *entry_path) {
  g->ported = -1;
  if (!entry_path) return;
  size_t len = strlen(entry_path);
  if (len < 9u || (strcmp(entry_path + len - 9u, "/entry.md") != 0 && strcmp(entry_path + len - 9u, "\\entry.md") != 0)) return;
  char *dir = (char *)malloc(len + 1u);
  if (!dir) return;
  memcpy(dir, entry_path, len - 9u);
  dir[len - 9u] = '\0';
  dp_proof proof;
  if (dp_proof_read(dir, &proof)) {
    g->ported = proof.ported;
    g->is_early = proof.ported < DP_PORTED_ENOUGH;
    g->is_making = entry->has_screen && !proof.done;
  }
  free(dir);
}

static void inspect_module_file(
  dp_catalog *cat,
  const char *mod_path,
  const char *entries_dir,
  const dp_profile *profile,
  const char *copies_store_path
) {
  dp_loaded_module mod;
  char err[512];
  if (!dp_loader_open(mod_path, &mod, err, sizeof err)) {
    add_warning(cat, err);
    return;
  }

  const dp_module_info *info = mod.api->info ? mod.api->info() : NULL;
  if (!info || !info->game_id || !info->game_id[0]) {
    char *w = (char *)malloc(DP_CATALOG_PATH_MAX + 64u);
    if (w) {
      snprintf(w, DP_CATALOG_PATH_MAX + 64u, "Skipping module with missing game_id: %s", mod_path);
      add_warning(cat, w);
      free(w);
    }
    dp_loader_close(&mod);
    return;
  }

  if (has_game_id(cat, info->game_id)) {
    dp_loader_close(&mod);
    return;
  }

  dp_entry_meta *entry = (dp_entry_meta *)calloc(1u, sizeof *entry);
  char *epath = (char *)calloc(1u, DP_CATALOG_PATH_MAX);
  dp_copies_state *copies = (dp_copies_state *)calloc(1u, sizeof *copies);
  if (!entry || !epath || !copies) {
    free(copies);
    free(epath);
    free(entry);
    dp_loader_close(&mod);
    return;
  }
  int found_entry = dp_catalog_find_entry(info->game_id, mod_path, entries_dir, epath, DP_CATALOG_PATH_MAX);
  if (found_entry) {
    (void)dp_entry_load_file(epath, entry);
  }

  const char *store = (copies_store_path && copies_store_path[0])
    ? copies_store_path
    : ((profile && profile->copies_path[0]) ? profile->copies_path : NULL);
  dp_copies_init(copies, info, store);
  (void)dp_copies_load_remembered(copies, err, sizeof err);
  if (profile) dp_profile_apply_extras(profile, copies);

  dp_catalog_game *g = append_game(cat);
  if (!g) {
    free(copies);
    free(epath);
    free(entry);
    dp_loader_close(&mod);
    return;
  }

  copy_str(g->game_id, sizeof g->game_id, info->game_id);
  copy_str(g->console_id, sizeof g->console_id, info->console_id);
  copy_str(g->module_path, sizeof g->module_path, mod_path);
  if (found_entry && entry->has_frontmatter) {
    g->has_entry = 1;
    g->is_early = entry->is_early ? 1 : 0;
    copy_str(g->entry_path, sizeof g->entry_path, epath);
  }
  apply_proof(g, entry, found_entry ? epath : NULL);
  (void)dp_media_load_clip(
    g->game_id, mod_path, entries_dir, cat->media_dir[0] ? cat->media_dir : NULL, &g->preview
  );

  copy_str(g->title, sizeof g->title,
           (entry->title[0]) ? entry->title : (info->title && info->title[0] ? info->title : info->game_id));
  copy_str(g->platform, sizeof g->platform,
           (entry->platform[0]) ? entry->platform : (info->console_name && info->console_name[0] ? info->console_name : info->console_id));
  copy_str(g->year, sizeof g->year, entry->year);
  copy_str(g->developer, sizeof g->developer, entry->developer);
  copy_str(g->publisher, sizeof g->publisher, entry->publisher);
  copy_str(g->summary, sizeof g->summary, entry->summary);
  if (entry->needs[0]) {
    copy_str(g->needs, sizeof g->needs, entry->needs);
  } else if (info->copy_count > 0u && info->copies && info->copies[0].label) {
    copy_str(g->needs, sizeof g->needs, info->copies[0].label);
  }
  g->controls = entry->controls;
  if (entry->own_copy_confirm[0]) {
    copy_str(g->own_copy_confirm, sizeof g->own_copy_confirm, entry->own_copy_confirm);
  } else {
    snprintf(g->own_copy_confirm, sizeof g->own_copy_confirm, "I own this game");
  }
  if (entry->has_glow) {
    g->glow_rgba = entry->glow_rgba;
    g->has_glow = 1;
  }

  g->screen_width = info->screen_width;
  g->screen_height = info->screen_height;
  g->copy_count = info->copy_count;

  /* Strictly expose ONLY the extras declared by the C module ABI (never JS-only extras). */
  uint32_t ecount = info->extra_count;
  if (ecount > DP_CATALOG_MAX_EXTRAS) ecount = DP_CATALOG_MAX_EXTRAS;
  g->extra_count = info->extras ? ecount : 0u;
  for (uint32_t i = 0u; i < g->extra_count; i++) {
    const dp_extra_desc *ex = &info->extras[i];
    dp_catalog_extra *ce = &g->extras[i];
    copy_str(ce->id, sizeof ce->id, ex->id);
    copy_str(ce->name, sizeof ce->name, (ex->name && ex->name[0]) ? ex->name : ex->id);
    const dp_entry_extra *match = find_matching_entry_extra(entry, ex);
    if (ex->description && ex->description[0]) {
      copy_str(ce->description, sizeof ce->description, ex->description);
    } else if (match && match->text[0]) {
      copy_str(ce->description, sizeof ce->description, match->text);
    }
    if (match) {
      copy_str(ce->needs, sizeof ce->needs, match->needs);
      copy_str(ce->icon, sizeof ce->icon, match->icon);
    }
    copy_str(ce->needs_copy, sizeof ce->needs_copy, ex->needs_copy);
    ce->default_on = ex->default_on ? 1 : 0;
  }
  free(epath);
  free(entry);

  uint32_t acount = info->achievements ? info->achievement_count : 0u;
  if (acount > DP_ACHIEVEMENTS_MAX_PER_GAME) acount = DP_ACHIEVEMENTS_MAX_PER_GAME;
  if (acount > 0u) {
    g->achievements = (dp_catalog_achievement *)calloc(acount, sizeof *g->achievements);
    g->module_achievements = (dp_achievement_desc *)calloc(acount, sizeof *g->module_achievements);
    if (g->achievements && g->module_achievements) {
      g->achievement_count = acount;
      for (uint32_t i = 0u; i < acount; i++) {
        const dp_achievement_desc *src = &info->achievements[i];
        dp_catalog_achievement *dst = &g->achievements[i];
        copy_str(dst->id, sizeof dst->id, src->id);
        copy_str(dst->title, sizeof dst->title, (src->title && src->title[0]) ? src->title : src->id);
        copy_str(dst->description, sizeof dst->description, src->description);
        dst->beaten = src->beaten ? 1 : 0;
        g->module_achievements[i].id = dst->id;
        g->module_achievements[i].title = dst->title;
        g->module_achievements[i].description = dst->description;
        g->module_achievements[i].beaten = dst->beaten;
      }
    } else {
      free(g->achievements);
      free(g->module_achievements);
      g->achievements = NULL;
      g->module_achievements = NULL;
      g->achievement_count = 0u;
    }
  }

  dp_catalog_sync_game_from_copies(g, copies, profile);
  free(copies);
  dp_loader_close(&mod);
}

void dp_catalog_sync_achievements(dp_catalog *cat, const dp_achievements_store *store) {
  if (!cat) return;
  for (uint32_t gi = 0u; gi < cat->count; gi++) {
    dp_catalog_game *g = &cat->games[gi];
    if (g->achievement_count == 0u || !g->achievements || !g->module_achievements) {
      g->achievements_earned = 0u;
      g->achievement_status = DP_GAME_STATUS_NONE;
      continue;
    }
    uint32_t earned = 0u;
    for (uint32_t ai = 0u; ai < g->achievement_count; ai++) {
      int64_t ts = 0;
      if (store && dp_achievements_earned_at(store, g->game_id, g->achievements[ai].id, &ts)) {
        g->achievements[ai].earned = 1;
        g->achievements[ai].timestamp_ms = ts;
        earned++;
      } else {
        g->achievements[ai].earned = 0;
        g->achievements[ai].timestamp_ms = 0;
      }
    }
    g->achievements_earned = earned;
    g->achievement_status = store
      ? dp_achievements_game_status(store, g->game_id, g->module_achievements, g->achievement_count)
      : DP_GAME_STATUS_NONE;
  }
}

static int compare_names_ci(const void *a, const void *b) {
  const char *sa = *(const char *const *)a;
  const char *sb = *(const char *const *)b;
  return strcmp(sa, sb);
}

/* how long a title is without the word every one of them ends in, so that a game comes before its sequels (`named`) */
static size_t named_len(const char *title) {
  static const char WORD[] = " Dreamport";
  size_t len = strlen(title), word = sizeof WORD - 1u;
  return (len > word && strcmp(title + len - word, WORD) == 0) ? len - word : len;
}

/* The order of the site's row (Intl.Collator('en', { numeric: true, sensitivity: 'base' })): capitals count for nothing,
 * and digits in a row are read as one number, so 2 comes before 10. */
static int compare_names(const char *a, size_t alen, const char *b, size_t blen) {
  size_t i = 0u, j = 0u;
  while (i < alen && j < blen) {
    unsigned char ca = (unsigned char)a[i], cb = (unsigned char)b[j];
    if (isdigit(ca) && isdigit(cb)) {
      while (i < alen && a[i] == '0') i++;
      while (j < blen && b[j] == '0') j++;
      size_t si = i, sj = j;
      while (i < alen && isdigit((unsigned char)a[i])) i++;
      while (j < blen && isdigit((unsigned char)b[j])) j++;
      if (i - si != j - sj) return (i - si < j - sj) ? -1 : 1;
      int r = memcmp(a + si, b + sj, i - si);
      if (r != 0) return r < 0 ? -1 : 1;
      continue;
    }
    int la = tolower(ca), lb = tolower(cb);
    if (la != lb) return la < lb ? -1 : 1;
    i++;
    j++;
  }
  if (i < alen) return 1;
  if (j < blen) return -1;
  return 0;
}

int dp_catalog_compare_titles(const char *a, const char *b) {
  if (!a) a = "";
  if (!b) b = "";
  return compare_names(a, named_len(a), b, named_len(b));
}

static int compare_games_ci(const void *a, const void *b) {
  const dp_catalog_game *ga = (const dp_catalog_game *)a;
  const dp_catalog_game *gb = (const dp_catalog_game *)b;
  int r = dp_catalog_compare_titles(ga->title, gb->title);
  if (r != 0) return r;
  return strcmp(ga->game_id, gb->game_id);
}

static void scan_one_dir(
  dp_catalog *cat,
  const char *dir,
  const char *entries_dir,
  const dp_profile *profile,
  const char *copies_store_path
) {
  if (!dir || !dir[0]) return;

  size_t cap = 16u;
  size_t cnt = 0u;
  char **names = (char **)calloc(cap, sizeof(char *));
  if (!names) return;

#ifdef _WIN32
  char pattern[DP_CATALOG_PATH_MAX];
  if (snprintf(pattern, sizeof pattern, "%s/*", dir) >= (int)sizeof pattern) {
    free(names);
    return;
  }
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA(pattern, &fd);
  if (h == INVALID_HANDLE_VALUE) {
    free(names);
    return;
  }
  do {
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
    if (!has_native_lib_ext(fd.cFileName)) continue;
    if (strncmp(fd.cFileName, "libSDL", 6) == 0 || strcmp(fd.cFileName, "libmain.so") == 0) continue;
    if (cnt == cap) {
      size_t ncap = cap * 2u;
      char **grown = (char **)realloc(names, ncap * sizeof(char *));
      if (!grown) break;
      names = grown;
      cap = ncap;
    }
    size_t len = strlen(fd.cFileName);
    char *cp = (char *)malloc(len + 1u);
    if (cp) {
      memcpy(cp, fd.cFileName, len + 1u);
      names[cnt++] = cp;
    }
  } while (FindNextFileA(h, &fd));
  FindClose(h);
#else
  DIR *d = opendir(dir);
  if (!d) {
    free(names);
    return;
  }
  struct dirent *ent = NULL;
  while ((ent = readdir(d)) != NULL) {
    if (!has_native_lib_ext(ent->d_name)) continue;
    if (strncmp(ent->d_name, "libSDL", 6) == 0 || strcmp(ent->d_name, "libmain.so") == 0) continue;
    char full[DP_CATALOG_PATH_MAX];
    if (snprintf(full, sizeof full, "%s/%s", dir, ent->d_name) >= (int)sizeof full) continue;
    if (!is_regular_file(full)) continue;
    if (cnt == cap) {
      size_t ncap = cap * 2u;
      char **grown = (char **)realloc(names, ncap * sizeof(char *));
      if (!grown) break;
      names = grown;
      cap = ncap;
    }
    size_t len = strlen(ent->d_name);
    char *cp = (char *)malloc(len + 1u);
    if (cp) {
      memcpy(cp, ent->d_name, len + 1u);
      names[cnt++] = cp;
    }
  }
  closedir(d);
#endif

  if (cnt > 1u) qsort(names, cnt, sizeof(char *), compare_names_ci);
  for (size_t i = 0u; i < cnt; i++) {
    char full[DP_CATALOG_PATH_MAX];
    if (snprintf(full, sizeof full, "%s/%s", dir, names[i]) < (int)sizeof full) {
      inspect_module_file(cat, full, entries_dir, profile, copies_store_path);
    }
    free(names[i]);
  }
  free(names);
}

int dp_catalog_scan_dirs(
  dp_catalog *cat,
  const char *const *module_dirs,
  int dir_count,
  const char *entries_dir,
  const dp_profile *profile,
  const char *copies_store_path
) {
  if (!cat) return 0;
  char saved_media[DP_CATALOG_PATH_MAX];
  copy_str(saved_media, sizeof saved_media, cat->media_dir);
  dp_catalog_free(cat);
  dp_catalog_init(cat);
  copy_str(cat->media_dir, sizeof cat->media_dir, saved_media);

  if (module_dirs && dir_count > 0) {
    for (int i = 0; i < dir_count; i++) {
      scan_one_dir(cat, module_dirs[i], entries_dir, profile, copies_store_path);
    }
  }
  if (cat->count > 1u) {
    qsort(cat->games, cat->count, sizeof(dp_catalog_game), compare_games_ci);
  }
  return 1;
}

int dp_catalog_scan(
  dp_catalog *cat,
  const char *modules_dir,
  const char *entries_dir,
  const dp_profile *profile,
  const char *copies_store_path
) {
  const char *dirs[1] = { modules_dir };
  return dp_catalog_scan_dirs(cat, dirs, modules_dir ? 1 : 0, entries_dir, profile, copies_store_path);
}
