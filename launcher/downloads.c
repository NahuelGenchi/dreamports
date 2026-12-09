/*
 * Account-free, forge-independent signed module downloader for Dreamports.
 * Verifies manifest and module Ed25519 signatures BEFORE installing into
 * <profile>/modules/. Pure C11, MIT licensed, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "downloads.h"
#include "ed25519.h"
#include "module.h"
#include "net.h"
#include "profile.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

static void set_err(char *buf, size_t sz, const char *msg) {
  if (!buf || sz == 0u) return;
  snprintf(buf, sz, "%s", msg ? msg : "Download failed.");
}

static int ensure_dir_private(const char *path) {
  if (!path || !path[0]) return 0;
#ifdef _WIN32
  if (_mkdir(path) == 0 || errno == EEXIST) return 1;
#else
  if (mkdir(path, 0700) == 0 || errno == EEXIST) return 1;
#endif
  return 0;
}

static int atomic_move_file(const char *src, const char *dst) {
#ifdef _WIN32
  return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING) ? 1 : 0;
#else
  return rename(src, dst) == 0 ? 1 : 0;
#endif
}

int dp_downloads_valid_game_id(const char *s) {
  if (!s || !s[0]) return 0;
  size_t len = strlen(s);
  if (len == 0u || len > 64u) return 0;
  if (!((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= '0' && s[0] <= '9'))) return 0;
  for (size_t i = 1u; i < len; i++) {
    char c = s[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return 0;
  }
  return 1;
}

int dp_downloads_valid_filename(const char *s) {
  if (!s || !s[0]) return 0;
  const char *dot = strrchr(s, '.');
  if (!dot || dot == s) return 0;
  if (strcmp(dot, ".so") != 0 && strcmp(dot, ".dylib") != 0 && strcmp(dot, ".dll") != 0) return 0;
  size_t stem_len = (size_t)(dot - s);
  if (stem_len == 0u || stem_len > 64u) return 0;
  if (!((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= '0' && s[0] <= '9'))) return 0;
  for (size_t i = 1u; i < stem_len; i++) {
    char c = s[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return 0;
  }
  return 1;
}

static int valid_sha256_hex(const char *s, char out[65]) {
  if (!s) return 0;
  for (size_t i = 0u; i < 64u; i++) {
    char c = s[i];
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) out[i] = c;
    else if (c >= 'A' && c <= 'F') out[i] = (char)(c - 'A' + 'a');
    else return 0;
  }
  if (s[64] != '\0') return 0;
  out[64] = '\0';
  return 1;
}

static int valid_sha1_hex(const char *s, char out[41]) {
  if (!s) return 0;
  for (size_t i = 0u; i < 40u; i++) {
    char c = s[i];
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) out[i] = c;
    else if (c >= 'A' && c <= 'F') out[i] = (char)(c - 'A' + 'a');
    else return 0;
  }
  if (s[40] != '\0') return 0;
  out[40] = '\0';
  return 1;
}

static int valid_rad_nid(const char *s) {
  if (!s) return 0;
  size_t len = strlen(s);
  if (s[0] != 'z' || len < 21u || len > 65u) return 0;
  for (size_t i = 1u; i < len; i++) {
    char c = s[i];
    int ok = (c >= '1' && c <= '9') || (c >= 'A' && c <= 'H') ||
             (c >= 'J' && c <= 'N') || (c >= 'P' && c <= 'Z') ||
             (c >= 'a' && c <= 'k') || (c >= 'm' && c <= 'z');
    if (!ok) return 0;
  }
  return 1;
}

static int eq_nocase_prefix(const char *s, const char *p) {
  while (*p) {
    if (tolower((unsigned char)*s) != tolower((unsigned char)*p)) return 0;
    s++;
    p++;
  }
  return 1;
}

/* Splits a full release/asset URL into validated server origin + path/query, refusing downgrades. */
static int split_url_checked(
  const char *full_url,
  const char *base_hint,
  char *out_origin,
  size_t origin_sz,
  char *out_path,
  size_t path_sz
) {
  if (!full_url || !full_url[0] || !out_origin || !out_path) return 0;
  int base_https = base_hint && eq_nocase_prefix(base_hint, "https://");

  int is_https = eq_nocase_prefix(full_url, "https://");
  int is_http = eq_nocase_prefix(full_url, "http://");
  if (!is_https && !is_http) return 0;
  if (base_https && !is_https) return 0;

  const char *rest = full_url + (is_https ? 8u : 7u);
  const char *slash = strchr(rest, '/');
  size_t auth_len = slash ? (size_t)(slash - rest) : strlen(rest);
  if (auth_len == 0u || auth_len >= 240u) return 0;

  char raw_origin[256];
  snprintf(raw_origin, sizeof raw_origin, "%s://%.*s", is_https ? "https" : "http", (int)auth_len, rest);
  if (!dp_profile_normalize_server_url(raw_origin, out_origin, origin_sz)) return 0;

  const char *path = slash ? slash : "/";
  if (strlen(path) >= path_sz) return 0;
  snprintf(out_path, path_sz, "%s", path);
  return 1;
}

/* --- Strict Minimal JSON Scanner for Signed modules-manifest.json ---------------------- */

static const char *skip_ws(const char *p, const char *end) {
  while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
  return p;
}

static int parse_json_string(const char **pp, const char *end, char *out, size_t cap) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '"') return 0;
  p++;
  size_t out_len = 0u;
  while (p < end) {
    char c = *p++;
    if (c == '"') {
      if (out && cap > 0u) out[out_len < cap ? out_len : cap - 1u] = '\0';
      *pp = p;
      return 1;
    }
    if (c == '\\') {
      if (p >= end) return 0;
      char esc = *p++;
      if (esc == '"' || esc == '\\' || esc == '/') c = esc;
      else if (esc == 'n') c = '\n';
      else if (esc == 'r') c = '\r';
      else if (esc == 't') c = '\t';
      else if (esc == 'u') {
        if (p + 4 > end) return 0;
        unsigned val = 0u;
        for (int k = 0; k < 4; k++) {
          char h = p[k];
          unsigned d;
          if (h >= '0' && h <= '9') d = (unsigned)(h - '0');
          else if (h >= 'a' && h <= 'f') d = 10u + (unsigned)(h - 'a');
          else if (h >= 'A' && h <= 'F') d = 10u + (unsigned)(h - 'A');
          else return 0;
          val = (val << 4) | d;
        }
        p += 4;
        c = (val >= 0x20u && val < 0x7Fu) ? (char)val : ' ';
      } else {
        return 0;
      }
    }
    if (out && out_len + 1u < cap) out[out_len++] = c;
  }
  return 0;
}

static int parse_json_u64(const char **pp, const char *end, uint64_t *out) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || !isdigit((unsigned char)*p)) return 0;
  uint64_t v = 0u;
  while (p < end && isdigit((unsigned char)*p)) {
    uint64_t d = (uint64_t)(*p - '0');
    if (v > (UINT64_MAX - d) / 10u) return 0;
    v = v * 10u + d;
    p++;
  }
  *pp = p;
  *out = v;
  return 1;
}

static int skip_json_value(const char **pp, const char *end) {
  const char *p = skip_ws(*pp, end);
  if (p >= end) return 0;
  if (*p == '"') return parse_json_string(pp, end, NULL, 0u);
  if (*p == '{' || *p == '[') {
    char close = (*p == '{') ? '}' : ']';
    int depth = 0;
    int in_str = 0;
    while (p < end) {
      char c = *p++;
      if (in_str) {
        if (c == '\\') {
          if (p >= end) return 0;
          p++;
        } else if (c == '"') {
          in_str = 0;
        }
      } else {
        if (c == '"') in_str = 1;
        else if (c == '{' || c == '[') depth++;
        else if (c == '}' || c == ']') {
          depth--;
          if (depth == 0) {
            if (c != close) return 0;
            *pp = p;
            return 1;
          }
        }
      }
    }
    return 0;
  }
  if (isdigit((unsigned char)*p) || *p == '-') {
    if (*p == '-') p++;
    if (p >= end || !isdigit((unsigned char)*p)) return 0;
    while (p < end && (isdigit((unsigned char)*p) || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-')) p++;
    *pp = p;
    return 1;
  }
  if (p + 4 <= end && memcmp(p, "true", 4) == 0) { *pp = p + 4; return 1; }
  if (p + 5 <= end && memcmp(p, "false", 5) == 0) { *pp = p + 5; return 1; }
  if (p + 4 <= end && memcmp(p, "null", 4) == 0) { *pp = p + 4; return 1; }
  return 0;
}

static void sanitize_single_line(char *s) {
  if (!s) return;
  for (size_t i = 0u; s[i]; i++) {
    if ((unsigned char)s[i] < 0x20u) s[i] = ' ';
  }
}

static int parse_module_object(
  const char **pp,
  const char *end,
  const char *base_hint,
  dp_download_item *out,
  char *err,
  size_t err_size
) {
  memset(out, 0, sizeof *out);
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '{') return 0;
  p++;
  p = skip_ws(p, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) {
      if (*p != ',') return 0;
      p = skip_ws(p + 1, end);
    }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) return 0;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') return 0;
    p = skip_ws(p + 1, end);

    if (strcmp(key, "game_id") == 0) {
      if (!parse_json_string(&p, end, out->game_id, sizeof out->game_id)) return 0;
    } else if (strcmp(key, "title") == 0) {
      if (!parse_json_string(&p, end, out->title, sizeof out->title)) return 0;
    } else if (strcmp(key, "platform") == 0) {
      if (!parse_json_string(&p, end, out->platform, sizeof out->platform)) return 0;
    } else if (strcmp(key, "year") == 0) {
      if (!parse_json_string(&p, end, out->year, sizeof out->year)) return 0;
    } else if (strcmp(key, "developer") == 0) {
      if (!parse_json_string(&p, end, out->developer, sizeof out->developer)) return 0;
    } else if (strcmp(key, "summary") == 0) {
      if (!parse_json_string(&p, end, out->summary, sizeof out->summary)) return 0;
    } else if (strcmp(key, "glow") == 0) {
      if (!parse_json_string(&p, end, out->glow, sizeof out->glow)) return 0;
    } else if (strcmp(key, "target") == 0) {
      if (!parse_json_string(&p, end, out->target, sizeof out->target)) return 0;
    } else if (strcmp(key, "abi_version") == 0) {
      uint64_t av = 0u;
      if (!parse_json_u64(&p, end, &av)) return 0;
      out->abi_version = (uint32_t)av;
    } else if (strcmp(key, "filename") == 0) {
      if (!parse_json_string(&p, end, out->filename, sizeof out->filename)) return 0;
    } else if (strcmp(key, "url") == 0) {
      if (!parse_json_string(&p, end, out->url, sizeof out->url)) return 0;
    } else if (strcmp(key, "sig_url") == 0) {
      if (!parse_json_string(&p, end, out->sig_url, sizeof out->sig_url)) return 0;
    } else if (strcmp(key, "size_bytes") == 0) {
      if (!parse_json_u64(&p, end, &out->size_bytes)) return 0;
    } else if (strcmp(key, "sha256") == 0) {
      char raw_hex[80];
      if (!parse_json_string(&p, end, raw_hex, sizeof raw_hex)) return 0;
      if (!valid_sha256_hex(raw_hex, out->sha256)) {
        set_err(err, err_size, "Release manifest contains invalid module sha256.");
        return 0;
      }
    } else {
      if (!skip_json_value(&p, end)) return 0;
    }
    p = skip_ws(p, end);
  }
  if (p >= end || *p != '}') return 0;
  *pp = p + 1;

  if (!dp_downloads_valid_game_id(out->game_id) ||
      !dp_downloads_valid_filename(out->filename) ||
      out->size_bytes == 0u || out->size_bytes > DP_VERIFY_MAX_MODULE_BYTES ||
      !out->sha256[0]) {
    set_err(err, err_size, "Release manifest rejected: unsafe module filename or invalid entry fields.");
    return 0;
  }

  char orig[256];
  char *path_buf = (char *)malloc(1024u);
  if (!path_buf) return 0;
  int urls_ok = split_url_checked(out->url, base_hint, orig, sizeof orig, path_buf, 1024u) &&
                split_url_checked(out->sig_url, base_hint, orig, sizeof orig, path_buf, 1024u);
  free(path_buf);
  if (!urls_ok) {
    set_err(err, err_size, "Release manifest rejected: unsafe asset download URL.");
    return 0;
  }

  sanitize_single_line(out->title);
  sanitize_single_line(out->platform);
  sanitize_single_line(out->year);
  sanitize_single_line(out->developer);
  sanitize_single_line(out->summary);
  sanitize_single_line(out->glow);
  if (!out->title[0]) snprintf(out->title, sizeof out->title, "%s", out->game_id);
  return 1;
}

static int parse_manifest_json(
  const char *json,
  size_t len,
  const char *base_hint,
  const char *target_triple,
  dp_download_list *out,
  char *err,
  size_t err_size
) {
  const char *p = skip_ws(json, json + len);
  const char *end = json + len;
  if (p >= end || *p != '{') {
    set_err(err, err_size, "Malformed release manifest JSON.");
    return 0;
  }
  p = skip_ws(p + 1, end);

  uint64_t version = 0u;
  int saw_modules = 0;
  int first = 1;
  dp_download_item *tmp_item = (dp_download_item *)malloc(sizeof *tmp_item);
  if (!tmp_item) return 0;

  while (p < end && *p != '}') {
    if (!first) {
      if (*p != ',') { free(tmp_item); return 0; }
      p = skip_ws(p + 1, end);
    }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) {
      free(tmp_item);
      set_err(err, err_size, "Malformed release manifest key.");
      return 0;
    }
    p = skip_ws(p, end);
    if (p >= end || *p != ':') { free(tmp_item); return 0; }
    p = skip_ws(p + 1, end);

    if (strcmp(key, "version") == 0) {
      if (!parse_json_u64(&p, end, &version)) { free(tmp_item); return 0; }
    } else if (strcmp(key, "modules") == 0) {
      saw_modules = 1;
      if (p >= end || *p != '[') { free(tmp_item); return 0; }
      p = skip_ws(p + 1, end);
      int af = 1;
      while (p < end && *p != ']') {
        if (!af) {
          if (*p != ',') { free(tmp_item); return 0; }
          p = skip_ws(p + 1, end);
        }
        af = 0;
        if (!parse_module_object(&p, end, base_hint, tmp_item, err, err_size)) {
          free(tmp_item);
          return 0;
        }
        if (strcmp(tmp_item->target, target_triple) == 0 &&
            tmp_item->abi_version == DP_MODULE_ABI_VERSION &&
            out->count < DP_DOWNLOADS_MAX) {
          out->items[out->count++] = *tmp_item;
        }
        p = skip_ws(p, end);
      }
      if (p >= end || *p != ']') { free(tmp_item); return 0; }
      p++;
    } else {
      if (!skip_json_value(&p, end)) { free(tmp_item); return 0; }
    }
    p = skip_ws(p, end);
  }
  free(tmp_item);
  if (p >= end || *p != '}' || version != 1u || !saw_modules) {
    set_err(err, err_size, "Unsupported or malformed release manifest version.");
    return 0;
  }
  return 1;
}

static int fetch_url_bytes(
  const char *full_url,
  const char *accept,
  size_t max_bytes,
  dp_http_res *out,
  char *err,
  size_t err_size
) {
  char orig[256];
  char *path_q = (char *)malloc(1024u);
  if (!path_q) {
    set_err(err, err_size, "Out of memory building download URL.");
    return 0;
  }
  if (!split_url_checked(full_url, full_url, orig, sizeof orig, path_q, 1024u)) {
    free(path_q);
    set_err(err, err_size, "Invalid or insecure release URL.");
    return 0;
  }
  dp_http_req req;
  memset(&req, 0, sizeof req);
  req.method = "GET";
  req.server_url = orig;
  req.path_query = path_q;
  req.max_redirects = DP_NET_MAX_REDIRECTS;
  req.max_response_bytes = max_bytes;
  req.accept = accept;
  req.timeout_ms = 20000;
  int ok = dp_http_request(&req, out, err, err_size);
  free(path_q);
  return ok;
}

/*
 * A file of a source that is a folder, read as a web answer is: 200 with its bytes, or 404 when it is not
 * there. A file over `max_bytes` is refused, as an answer that long is.
 */
static int read_local_file(const char *path, size_t max_bytes, dp_http_res *out, char *err, size_t err_size) {
  memset(out, 0, sizeof *out);
  FILE *f = fopen(path, "rb");
  if (!f) {
    out->status_code = 404;
    return 1;
  }
  size_t cap = max_bytes > 0u ? max_bytes : DP_NET_MAX_RESPONSE_BYTES;
  size_t have = 0u;
  size_t room = 65536u < cap + 1u ? 65536u : cap + 1u;
  char *buf = (char *)malloc(room + 1u);
  if (!buf) {
    fclose(f);
    set_err(err, err_size, "Out of memory reading a release file.");
    return 0;
  }
  for (;;) {
    size_t got = fread(buf + have, 1u, room - have, f);
    have += got;
    if (have > cap) {
      free(buf);
      fclose(f);
      set_err(err, err_size, "A release file in that folder is larger than a release file may be.");
      return 0;
    }
    if (got == 0u) break;
    if (have == room) {
      size_t more = room * 2u < cap + 1u ? room * 2u : cap + 1u;
      char *grown = (char *)realloc(buf, more + 1u);
      if (!grown) {
        free(buf);
        fclose(f);
        set_err(err, err_size, "Out of memory reading a release file.");
        return 0;
      }
      buf = grown;
      room = more;
    }
  }
  int bad = ferror(f);
  fclose(f);
  if (bad) {
    free(buf);
    set_err(err, err_size, "Could not read a release file in that folder.");
    return 0;
  }
  buf[have] = '\0';
  out->status_code = 200;
  out->body = buf;
  out->body_len = have;
  return 1;
}

/* A release file from wherever it is: over the web, or in a folder. */
static int fetch_location(
  const char *location,
  const char *accept,
  size_t max_bytes,
  dp_http_res *out,
  char *err,
  size_t err_size
) {
  if (dp_profile_source_is_web(location)) return fetch_url_bytes(location, accept, max_bytes, out, err, err_size);
  return read_local_file(location, max_bytes, out, err, err_size);
}

/* --- Strict Minimal JSON Scanner for radicle-httpd v1 APIs ------------------------------- */

static void parse_radicle_meta_head(const char **pp, const char *end, char out_head[41]) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '{') { (void)skip_json_value(pp, end); return; }
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') break; p = skip_ws(p + 1, end); }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) break;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') break;
    p = skip_ws(p + 1, end);
    if (strcmp(key, "head") == 0) {
      char val[64];
      if (parse_json_string(&p, end, val, sizeof val)) (void)valid_sha1_hex(val, out_head);
      else if (!skip_json_value(&p, end)) break;
    } else if (!skip_json_value(&p, end)) break;
    p = skip_ws(p, end);
  }
  if (p < end && *p == '}') *pp = p + 1;
}

static void parse_radicle_project_payload(const char **pp, const char *end, char out_head[41]) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '{') { (void)skip_json_value(pp, end); return; }
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') break; p = skip_ws(p + 1, end); }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) break;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') break;
    p = skip_ws(p + 1, end);
    if (strcmp(key, "meta") == 0) parse_radicle_meta_head(&p, end, out_head);
    else if (!skip_json_value(&p, end)) break;
    p = skip_ws(p, end);
  }
  if (p < end && *p == '}') *pp = p + 1;
}

static void parse_radicle_payloads(const char **pp, const char *end, char out_head[41]) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '{') { (void)skip_json_value(pp, end); return; }
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') break; p = skip_ws(p + 1, end); }
    first = 0;
    char key[96];
    if (!parse_json_string(&p, end, key, sizeof key)) break;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') break;
    p = skip_ws(p + 1, end);
    if (strcmp(key, "xyz.radicle.project") == 0) parse_radicle_project_payload(&p, end, out_head);
    else if (!skip_json_value(&p, end)) break;
    p = skip_ws(p, end);
  }
  if (p < end && *p == '}') *pp = p + 1;
}

static void parse_radicle_sha_map(
  const char **pp,
  const char *end,
  const char *k1,
  const char *k2,
  char out_sha[41]
) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '{') { (void)skip_json_value(pp, end); return; }
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') break; p = skip_ws(p + 1, end); }
    first = 0;
    char key[160];
    if (!parse_json_string(&p, end, key, sizeof key)) break;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') break;
    p = skip_ws(p + 1, end);
    if ((k1 && strcmp(key, k1) == 0) || (k2 && strcmp(key, k2) == 0)) {
      char val[64];
      if (parse_json_string(&p, end, val, sizeof val)) (void)valid_sha1_hex(val, out_sha);
      else if (!skip_json_value(&p, end)) break;
    } else if (!skip_json_value(&p, end)) break;
    p = skip_ws(p, end);
  }
  if (p < end && *p == '}') *pp = p + 1;
}

static void parse_radicle_refs_obj(const char **pp, const char *end, const char *want_ref, char out_ref_sha[41]) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '{') { (void)skip_json_value(pp, end); return; }
  char head_key[128], tag_key[128];
  snprintf(head_key, sizeof head_key, "refs/heads/%s", want_ref);
  snprintf(tag_key, sizeof tag_key, "refs/tags/%s", want_ref);
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') break; p = skip_ws(p + 1, end); }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) break;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') break;
    p = skip_ws(p + 1, end);
    if (strcmp(key, "refs") == 0) parse_radicle_sha_map(&p, end, head_key, tag_key, out_ref_sha);
    else if (strcmp(key, "tags") == 0 && !out_ref_sha[0]) parse_radicle_sha_map(&p, end, want_ref, tag_key, out_ref_sha);
    else if (!skip_json_value(&p, end)) break;
    p = skip_ws(p, end);
  }
  if (p < end && *p == '}') *pp = p + 1;
}

static void add_delegate_id(const char *raw, char nids[8][80], int *io_count) {
  if (!raw || !io_count || *io_count >= 8) return;
  const char *nid = raw;
  if (strncmp(nid, "did:key:", 8) == 0) nid += 8;
  if (!valid_rad_nid(nid)) return;
  for (int i = 0; i < *io_count; i++) {
    if (strcmp(nids[i], nid) == 0) return;
  }
  snprintf(nids[*io_count], 80u, "%s", nid);
  (*io_count)++;
}

static void parse_radicle_delegates(const char **pp, const char *end, char nids[8][80], int *out_count) {
  const char *p = skip_ws(*pp, end);
  if (p >= end || *p != '[') { (void)skip_json_value(pp, end); return; }
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != ']') {
    if (!first) { if (*p != ',') break; p = skip_ws(p + 1, end); }
    first = 0;
    p = skip_ws(p, end);
    if (p < end && *p == '"') {
      char did[128];
      if (!parse_json_string(&p, end, did, sizeof did)) break;
      add_delegate_id(did, nids, out_count);
    } else if (p < end && *p == '{') {
      p = skip_ws(p + 1, end);
      int kf = 1;
      while (p < end && *p != '}') {
        if (!kf) { if (*p != ',') break; p = skip_ws(p + 1, end); }
        kf = 0;
        char k[64];
        if (!parse_json_string(&p, end, k, sizeof k)) break;
        p = skip_ws(p, end);
        if (p >= end || *p != ':') break;
        p = skip_ws(p + 1, end);
        if (strcmp(k, "id") == 0) {
          char did[128];
          if (parse_json_string(&p, end, did, sizeof did)) add_delegate_id(did, nids, out_count);
          else if (!skip_json_value(&p, end)) break;
        } else if (!skip_json_value(&p, end)) break;
        p = skip_ws(p, end);
      }
      if (p < end && *p == '}') p++;
    } else if (!skip_json_value(&p, end)) break;
    p = skip_ws(p, end);
  }
  if (p < end && *p == ']') *pp = p + 1;
}

static int parse_radicle_repo_json(
  const char *json,
  size_t len,
  const char *want_ref,
  char out_head_sha[41],
  char out_ref_sha[41],
  char nids[8][80],
  int *out_nid_count
) {
  out_head_sha[0] = '\0';
  out_ref_sha[0] = '\0';
  *out_nid_count = 0;
  const char *end = json + len;
  const char *p = skip_ws(json, end);
  if (p >= end || *p != '{') return 0;
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') return 0; p = skip_ws(p + 1, end); }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) return 0;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') return 0;
    p = skip_ws(p + 1, end);
    if (strcmp(key, "payloads") == 0) parse_radicle_payloads(&p, end, out_head_sha);
    else if (strcmp(key, "refs") == 0) parse_radicle_refs_obj(&p, end, want_ref, out_ref_sha);
    else if (strcmp(key, "delegates") == 0) parse_radicle_delegates(&p, end, nids, out_nid_count);
    else if (!skip_json_value(&p, end)) return 0;
    p = skip_ws(p, end);
  }
  return (p < end && *p == '}') ? 1 : 0;
}

static int parse_radicle_remote_json(const char *json, size_t len, const char *want_ref, char out_ref_sha[41]) {
  out_ref_sha[0] = '\0';
  const char *end = json + len;
  const char *p = skip_ws(json, end);
  if (p >= end || *p != '{') return 0;
  p = skip_ws(p + 1, end);
  int first = 1;
  while (p < end && *p != '}') {
    if (!first) { if (*p != ',') return 0; p = skip_ws(p + 1, end); }
    first = 0;
    char key[64];
    if (!parse_json_string(&p, end, key, sizeof key)) return 0;
    p = skip_ws(p, end);
    if (p >= end || *p != ':') return 0;
    p = skip_ws(p + 1, end);
    if (strcmp(key, "heads") == 0) parse_radicle_sha_map(&p, end, want_ref, NULL, out_ref_sha);
    else if (!skip_json_value(&p, end)) return 0;
    p = skip_ws(p, end);
  }
  return (p < end && *p == '}') ? 1 : 0;
}

static int format_radicle_raw_base(
  const char *seed_origin,
  const char *rid,
  const char *rev,
  const char *subpath_opt,
  char *out_base_url,
  size_t out_base_url_size
) {
  const char *sub = (subpath_opt && subpath_opt[0]) ? subpath_opt : NULL;
  int n = snprintf(out_base_url, out_base_url_size, "%s/raw/%s/%s%s%s",
                   seed_origin, rid, rev, sub ? "/" : "", sub ? sub : "");
  return (n > 0 && (size_t)n < out_base_url_size) ? 1 : 0;
}

int dp_downloads_resolve_radicle_base(
  const char *seed_origin,
  const char *rid,
  const char *ref_opt,
  const char *subpath_opt,
  char *out_base_url,
  size_t out_base_url_size,
  char *out_commit_sha,
  size_t out_commit_sha_size,
  char *err,
  size_t err_size
) {
  if (out_base_url && out_base_url_size > 0u) out_base_url[0] = '\0';
  if (out_commit_sha && out_commit_sha_size > 0u) out_commit_sha[0] = '\0';
  if (!seed_origin || !rid || !out_base_url || out_base_url_size == 0u) {
    set_err(err, err_size, "Invalid Radicle seed or repository identifier.");
    return 0;
  }

  char clean_origin[256];
  if (!dp_profile_normalize_server_url(seed_origin, clean_origin, sizeof clean_origin)) {
    set_err(err, err_size, "Invalid Radicle seed address.");
    return 0;
  }
  if (strncmp(rid, "rad:", 4) != 0 || !valid_rad_nid(rid + 4)) {
    set_err(err, err_size, "Invalid Radicle repository identifier.");
    return 0;
  }

  if (ref_opt && strcmp(ref_opt, "head") == 0) {
    if (!format_radicle_raw_base(clean_origin, rid, "head", subpath_opt, out_base_url, out_base_url_size)) {
      set_err(err, err_size, "Radicle release URL is too long.");
      return 0;
    }
    return 1;
  }
  char direct_sha[41];
  if (ref_opt && valid_sha1_hex(ref_opt, direct_sha)) {
    if (out_commit_sha && out_commit_sha_size > 0u) snprintf(out_commit_sha, out_commit_sha_size, "%s", direct_sha);
    if (!format_radicle_raw_base(clean_origin, rid, direct_sha, subpath_opt, out_base_url, out_base_url_size)) {
      set_err(err, err_size, "Radicle release URL is too long.");
      return 0;
    }
    return 1;
  }

  const char *want_ref = (ref_opt && ref_opt[0]) ? ref_opt : "releases";
  char repo_path[256];
  snprintf(repo_path, sizeof repo_path, "/api/v1/repos/%.80s", rid);

  dp_http_req req;
  dp_http_res res;
  memset(&req, 0, sizeof req);
  memset(&res, 0, sizeof res);
  req.method = "GET";
  req.server_url = clean_origin;
  req.path_query = repo_path;
  req.max_redirects = DP_NET_MAX_REDIRECTS;
  req.max_response_bytes = DP_NET_MAX_RESPONSE_BYTES;
  req.accept = "application/json";
  req.timeout_ms = 15000;
  if (!dp_http_request(&req, &res, err, err_size)) return 0;
  if (res.status_code != 200) {
    if (err && err_size > 0u) {
      snprintf(err, err_size, "Radicle seed returned HTTP %d for %s.", res.status_code, rid);
    }
    dp_http_res_free(&res);
    return 0;
  }

  char head_sha[41], ref_sha[41];
  char nids[8][80];
  int n_nids = 0;
  int parsed = parse_radicle_repo_json(res.body, res.body_len, want_ref, head_sha, ref_sha, nids, &n_nids);
  dp_http_res_free(&res);
  if (!parsed) {
    set_err(err, err_size, "Radicle seed returned an unexpected repository response.");
    return 0;
  }

  for (int i = 0; i < n_nids && !ref_sha[0]; i++) {
    char rem_path[256];
    snprintf(rem_path, sizeof rem_path, "/api/v1/repos/%.80s/remotes/%.80s", rid, nids[i]);
    memset(&req, 0, sizeof req);
    memset(&res, 0, sizeof res);
    req.method = "GET";
    req.server_url = clean_origin;
    req.path_query = rem_path;
    req.max_redirects = DP_NET_MAX_REDIRECTS;
    req.max_response_bytes = DP_NET_MAX_RESPONSE_BYTES;
    req.accept = "application/json";
    req.timeout_ms = 15000;
    if (dp_http_request(&req, &res, NULL, 0u)) {
      if (res.status_code == 200) (void)parse_radicle_remote_json(res.body, res.body_len, want_ref, ref_sha);
      dp_http_res_free(&res);
    }
  }

  const char *resolved = NULL;
  if (ref_sha[0]) {
    resolved = ref_sha;
  } else if (ref_opt && ref_opt[0]) {
    if (err && err_size > 0u) snprintf(err, err_size, "Radicle repository %s has no ref named %s.", rid, ref_opt);
    return 0;
  } else if (head_sha[0]) {
    resolved = head_sha;
  } else {
    resolved = "head";
  }

  if (out_commit_sha && out_commit_sha_size > 0u && valid_sha1_hex(resolved, direct_sha)) {
    snprintf(out_commit_sha, out_commit_sha_size, "%s", direct_sha);
  }
  if (!format_radicle_raw_base(clean_origin, rid, resolved, subpath_opt, out_base_url, out_base_url_size)) {
    set_err(err, err_size, "Radicle release URL is too long.");
    return 0;
  }
  return 1;
}

static int try_fetch_from_base(
  const char *base_url,
  const dp_verify_policy *pol,
  dp_download_list *out,
  int *out_sig_failed,
  int *out_missing,
  char *err,
  size_t err_size
) {
  if (out_sig_failed) *out_sig_failed = 0;
  if (out_missing) *out_missing = 0;
  char *man_url = (char *)malloc(512u);
  char *sig_url = (char *)malloc(512u);
  if (!man_url || !sig_url) {
    free(man_url);
    free(sig_url);
    return 0;
  }
  snprintf(man_url, 512u, "%s/modules-manifest.json", base_url);
  snprintf(sig_url, 512u, "%s/modules-manifest.json.sig", base_url);

  dp_http_res man_res, sig_res;
  memset(&man_res, 0, sizeof man_res);
  memset(&sig_res, 0, sizeof sig_res);

  int web = dp_profile_source_is_web(base_url);
  if (!fetch_location(man_url, "application/json", DP_NET_MAX_RESPONSE_BYTES, &man_res, err, err_size)) {
    free(man_url); free(sig_url);
    return 0;
  }
  if (man_res.status_code != 200) {
    int code = man_res.status_code;
    dp_http_res_free(&man_res);
    free(man_url); free(sig_url);
    if (out_missing && (!web || code == 404 || code == 410 || code == 500)) *out_missing = 1;
    if (err && err_size > 0u) {
      if (web) snprintf(err, err_size, "Release server returned HTTP %d for manifest.", code);
      else snprintf(err, err_size, "That folder has no modules-manifest.json in it.");
    }
    return 0;
  }

  if (!fetch_location(sig_url, "text/plain", DP_VERIFY_MAX_SIG_FILE_BYTES, &sig_res, err, err_size)) {
    dp_http_res_free(&man_res);
    free(man_url); free(sig_url);
    return 0;
  }
  free(man_url);
  free(sig_url);

  if (sig_res.status_code != 200) {
    if (out_sig_failed) *out_sig_failed = 1;
    dp_http_res_free(&man_res);
    dp_http_res_free(&sig_res);
    set_err(err, err_size, web ? "Release manifest signature file is missing from server."
                               : "That folder has no modules-manifest.json.sig in it.");
    return 0;
  }

  /* Verify Ed25519 signature strictly BEFORE parsing a single byte of manifest JSON. */
  if (!dp_verify_manifest_bytes(man_res.body, man_res.body_len, sig_res.body, sig_res.body_len, pol, err, err_size)) {
    if (out_sig_failed) *out_sig_failed = 1;
    dp_http_res_free(&man_res);
    dp_http_res_free(&sig_res);
    return 0;
  }
  dp_http_res_free(&sig_res);

  const char *target = (pol && pol->target_triple && pol->target_triple[0])
    ? pol->target_triple : dp_verify_target_triple();
  int parsed = parse_manifest_json(man_res.body, man_res.body_len, base_url, target, out, err, err_size);
  dp_http_res_free(&man_res);
  if (!parsed) {
    if (out_sig_failed) *out_sig_failed = 1;
    return 0;
  }
  snprintf(out->source_url, sizeof out->source_url, "%s", base_url);
  /*
   * Each game's file is read from the source that served the list, whose signature says what the file must
   * be. The addresses inside the list are kept as a second place to look.
   */
  for (uint32_t i = 0u; i < out->count; i++) {
    dp_download_item *it = &out->items[i];
    snprintf(it->alt_url, sizeof it->alt_url, "%s", it->url);
    snprintf(it->alt_sig_url, sizeof it->alt_sig_url, "%s", it->sig_url);
    int n1 = snprintf(it->url, sizeof it->url, "%s/%s", base_url, it->filename);
    int n2 = snprintf(it->sig_url, sizeof it->sig_url, "%s/%s.sig", base_url, it->filename);
    if (n1 <= 0 || n2 <= 0 || (size_t)n1 >= sizeof it->url || (size_t)n2 >= sizeof it->sig_url) {
      /* a source too long to name its files: keep to the list's own addresses */
      snprintf(it->url, sizeof it->url, "%s", it->alt_url);
      snprintf(it->sig_url, sizeof it->sig_url, "%s", it->alt_sig_url);
    }
  }
  return 1;
}

static int try_fetch_from_radicle(
  const char *rad_source,
  const dp_verify_policy *pol,
  dp_download_list *out,
  int *out_sig_failed,
  int *out_missing,
  char *err,
  size_t err_size
) {
  if (out_sig_failed) *out_sig_failed = 0;
  if (out_missing) *out_missing = 0;
  char seed_origin[256], rid[80], ref_opt[80], subpath[256];
  if (!dp_profile_parse_radicle_source(rad_source, seed_origin, sizeof seed_origin,
                                       rid, sizeof rid, ref_opt, sizeof ref_opt,
                                       subpath, sizeof subpath)) {
    set_err(err, err_size, "Invalid Radicle release source.");
    return 0;
  }

  char seeds[DP_DOWNLOADS_MAX_SOURCES][256];
  int n_seeds = 0;
  if (seed_origin[0]) {
    snprintf(seeds[n_seeds++], sizeof seeds[0], "%s", seed_origin);
  } else {
    for (const char *p = DP_DOWNLOADS_DEFAULT_RADICLE_SEEDS; *p && n_seeds < DP_DOWNLOADS_MAX_SOURCES;) {
      const char *nl = strchr(p, '\n');
      size_t len = nl ? (size_t)(nl - p) : strlen(p);
      if (len > 0u && len < sizeof seeds[0]) {
        memcpy(seeds[n_seeds], p, len);
        seeds[n_seeds][len] = '\0';
        n_seeds++;
      }
      p = nl ? nl + 1 : p + len;
    }
  }

  int any_missing = 0;
  int any_transport_fail = 0;
  for (int i = 0; i < n_seeds; i++) {
    char raw_base[512];
    if (!dp_downloads_resolve_radicle_base(seeds[i], rid,
                                           ref_opt[0] ? ref_opt : NULL,
                                           subpath[0] ? subpath : NULL,
                                           raw_base, sizeof raw_base, NULL, 0u,
                                           err, err_size)) {
      if (err && (strstr(err, "HTTP 404") || strstr(err, "HTTP 500") || strstr(err, "no ref named"))) {
        any_missing = 1;
      } else {
        any_transport_fail = 1;
      }
      continue;
    }
    int sig_fail = 0;
    int seed_missing = 0;
    out->count = 0u;
    if (try_fetch_from_base(raw_base, pol, out, &sig_fail, &seed_missing, err, err_size)) {
      return 1;
    }
    if (sig_fail && out_sig_failed) *out_sig_failed = 1;
    if (seed_missing) any_missing = 1;
    else if (!sig_fail) any_transport_fail = 1;
  }
  if (out_missing && any_missing && !any_transport_fail) *out_missing = 1;
  return 0;
}

int dp_downloads_fetch_manifest(
  const char *sources_opt,
  const dp_verify_policy *policy,
  dp_download_list *out,
  char *err,
  size_t err_size
) {
  if (!out) return 0;
  memset(out, 0, sizeof *out);
  const dp_verify_policy *pol = policy ? policy : dp_verify_global_policy();

  /* The sources to try, in order: the player's, or the built-in ones when there are none. */
  int using_defaults = !(sources_opt && sources_opt[0] && strcmp(sources_opt, DP_PROFILE_DEFAULT_RELEASES) != 0);
  const char *spec = using_defaults ? DP_DOWNLOADS_DEFAULT_SOURCES : sources_opt;
  char (*cands)[DP_PROFILE_SOURCE_MAX] = calloc((size_t)DP_DOWNLOADS_MAX_SOURCES, sizeof *cands);
  if (!cands) {
    set_err(err, err_size, "Out of memory listing the sources.");
    return 0;
  }
  int n_cands = 0;
  for (const char *p = spec; *p && n_cands < DP_DOWNLOADS_MAX_SOURCES;) {
    const char *nl = strchr(p, '\n');
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    char raw[DP_PROFILE_SOURCE_MAX];
    if (len > 0u && len < sizeof raw) {
      memcpy(raw, p, len);
      raw[len] = '\0';
      if (!dp_profile_normalize_source(raw, cands[n_cands], sizeof cands[n_cands])) {
        free(cands);
        set_err(err, err_size,
                "A source must be https://..., http://127.0.0.1/localhost, rad:<rid>, rad://<seed>/<rid>, or a folder's full path.");
        return 0;
      }
      n_cands++;
    }
    p = nl ? nl + 1 : p + len;
  }
  if (n_cands == 0) {
    free(cands);
    set_err(err, err_size, "There is no source to look for games in.");
    return 0;
  }

  /*
   * No source counts for more than another. One whose list is not signed by the release key is passed over
   * and named, never trusted and never quietly hidden: if none has a good list, that is what is reported.
   */
  char sig_err[256];
  char warning[sizeof out->warning];
  sig_err[0] = '\0';
  warning[0] = '\0';
  int found = 0;
  int any_missing = 0;
  int any_transport_fail = 0;
  for (int i = 0; i < n_cands && !found; i++) {
    int sig_fail = 0;
    int cand_missing = 0;
    out->count = 0u;
    int ok = dp_profile_source_is_radicle(cands[i])
      ? try_fetch_from_radicle(cands[i], pol, out, &sig_fail, &cand_missing, err, err_size)
      : try_fetch_from_base(cands[i], pol, out, &sig_fail, &cand_missing, err, err_size);
    if (ok) {
      found = 1;
    } else if (sig_fail && !warning[0]) {
      snprintf(sig_err, sizeof sig_err, "%s", (err && err[0]) ? err : "Its list is not signed by the release key.");
      snprintf(warning, sizeof warning, "Passed over %.150s: its list of games is not signed by the release key.",
               cands[i]);
    } else if (!sig_fail) {
      if (cand_missing) any_missing = 1;
      else any_transport_fail = 1;
    }
  }
  free(cands);
  if (found) {
    snprintf(out->warning, sizeof out->warning, "%s", warning);
    return 1;
  }
  out->count = 0u;
  if (sig_err[0]) {
    set_err(err, err_size, sig_err);
  } else if (using_defaults && any_missing && !any_transport_fail) {
    set_err(err, err_size, "No signed Dreamports are published online yet.");
  }
  return 0;
}

static int file_sha256_hex(const char *path, char out[65]) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
  long sz = ftell(f);
  if (sz <= 0 || (unsigned long)sz > DP_VERIFY_MAX_MODULE_BYTES || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return 0;
  }
  uint8_t *buf = (uint8_t *)malloc((size_t)sz);
  if (!buf) { fclose(f); return 0; }
  size_t got = fread(buf, 1u, (size_t)sz, f);
  fclose(f);
  if (got != (size_t)sz) { free(buf); return 0; }
  uint8_t d[32];
  dp_net_sha256(buf, got, d);
  free(buf);
  dp_ed25519_bytes_to_hex(d, sizeof d, out);
  return 1;
}

void dp_downloads_compare_installed(dp_download_list *list, const char *modules_dir) {
  if (!list) return;
  for (uint32_t i = 0u; i < list->count; i++) {
    dp_download_item *it = &list->items[i];
    if (!modules_dir || !modules_dir[0] || !dp_downloads_valid_filename(it->filename)) {
      it->state = DP_DL_STATE_AVAILABLE;
      continue;
    }
    char *path = (char *)malloc(2048u);
    if (!path) {
      it->state = DP_DL_STATE_AVAILABLE;
      continue;
    }
    snprintf(path, 2048u, "%s/%s", modules_dir, it->filename);
    char hex[65];
    if (!file_sha256_hex(path, hex)) {
      it->state = DP_DL_STATE_AVAILABLE;
    } else if (strcmp(hex, it->sha256) == 0) {
      it->state = DP_DL_STATE_INSTALLED;
    } else {
      it->state = DP_DL_STATE_UPDATE;
    }
    free(path);
  }
}

static int write_exact_file(const char *path, const void *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f) return 0;
  size_t w = len > 0u ? fwrite(data, 1u, len, f) : 0u;
  int ok = (w == len) && (fflush(f) == 0);
  if (fclose(f) != 0) ok = 0;
  if (!ok) remove(path);
  return ok;
}

/* A game's file from one place, kept only when its size and SHA-256 are the signed list's. */
static int fetch_module_checked(
  const dp_download_item *item,
  const char *location,
  dp_http_res *res,
  char *err,
  size_t err_size
) {
  if (!fetch_location(location, "application/octet-stream", DP_VERIFY_MAX_MODULE_BYTES, res, err, err_size)) {
    return 0;
  }
  if (res->status_code != 200) {
    if (err && err_size > 0u) {
      if (dp_profile_source_is_web(location)) {
        snprintf(err, err_size, "Server returned HTTP %d downloading %s.", res->status_code, item->filename);
      } else {
        snprintf(err, err_size, "That folder has no %s in it.", item->filename);
      }
    }
    return 0;
  }
  if ((uint64_t)res->body_len != item->size_bytes) {
    set_err(err, err_size, "Downloaded module byte size did not match signed manifest.");
    return 0;
  }
  uint8_t digest[32];
  char hex[65];
  dp_net_sha256(res->body, res->body_len, digest);
  dp_ed25519_bytes_to_hex(digest, sizeof digest, hex);
  if (strcmp(hex, item->sha256) != 0) {
    set_err(err, err_size, "Downloaded module SHA-256 did not match signed manifest.");
    return 0;
  }
  return 1;
}

int dp_downloads_install_game(
  const dp_download_item *item,
  const char *modules_dir,
  const dp_verify_policy *policy,
  char *err,
  size_t err_size
) {
  if (!item || !modules_dir || !modules_dir[0]) {
    set_err(err, err_size, "Download target or modules directory missing.");
    return 0;
  }
  if (!dp_downloads_valid_game_id(item->game_id) || !dp_downloads_valid_filename(item->filename)) {
    set_err(err, err_size, "Refused invalid module name or game ID.");
    return 0;
  }
  if (item->size_bytes == 0u || item->size_bytes > DP_VERIFY_MAX_MODULE_BYTES) {
    set_err(err, err_size, "Refused module with invalid size limit.");
    return 0;
  }

  char *staging_dir = (char *)malloc(2048u);
  char *st_bin = (char *)malloc(2048u);
  char *st_sig = (char *)malloc(2048u);
  char *st_ent = (char *)malloc(2048u);
  char *dst_bin = (char *)malloc(2048u);
  char *dst_sig = (char *)malloc(2048u);
  char *dst_ent = (char *)malloc(2048u);
  if (!staging_dir || !st_bin || !st_sig || !st_ent || !dst_bin || !dst_sig || !dst_ent) {
    free(staging_dir); free(st_bin); free(st_sig); free(st_ent);
    free(dst_bin); free(dst_sig); free(dst_ent);
    set_err(err, err_size, "Out of memory preparing module install.");
    return 0;
  }

  snprintf(staging_dir, 2048u, "%s/.staging", modules_dir);
  if (!ensure_dir_private(modules_dir) || !ensure_dir_private(staging_dir)) {
    free(staging_dir); free(st_bin); free(st_sig); free(st_ent);
    free(dst_bin); free(dst_sig); free(dst_ent);
    set_err(err, err_size, "Could not create modules staging folder.");
    return 0;
  }

  snprintf(st_bin, 2048u, "%s/%s", staging_dir, item->filename);
  snprintf(st_sig, 2048u, "%s/%s.sig", staging_dir, item->filename);
  snprintf(st_ent, 2048u, "%s/%s.entry.md", staging_dir, item->game_id);
  snprintf(dst_bin, 2048u, "%s/%s", modules_dir, item->filename);
  snprintf(dst_sig, 2048u, "%s/%s.sig", modules_dir, item->filename);
  snprintf(dst_ent, 2048u, "%s/%s.entry.md", modules_dir, item->game_id);
  remove(st_bin);
  remove(st_sig);
  remove(st_ent);

  dp_http_res bin_res, sig_res;
  memset(&bin_res, 0, sizeof bin_res);
  memset(&sig_res, 0, sizeof sig_res);
  int ok = 0;

  /*
   * The file from the source that served the list, and from the address inside the list when that source is
   * a web address that does not have it as the list describes it. A folder is never left for the web.
   */
  const char *sig_from = item->sig_url;
  int got = fetch_module_checked(item, item->url, &bin_res, err, err_size);
  if (!got && item->alt_url[0] && dp_profile_source_is_web(item->url) && strcmp(item->alt_url, item->url) != 0) {
    dp_http_res_free(&bin_res);
    memset(&bin_res, 0, sizeof bin_res);
    got = fetch_module_checked(item, item->alt_url, &bin_res, err, err_size);
    if (got && item->alt_sig_url[0]) sig_from = item->alt_sig_url;
  }
  if (!got) goto cleanup;

  if (!fetch_location(sig_from, "text/plain", DP_VERIFY_MAX_SIG_FILE_BYTES, &sig_res, err, err_size)) {
    goto cleanup;
  }
  if (sig_res.status_code != 200) {
    if (err && err_size > 0u) {
      if (dp_profile_source_is_web(sig_from)) {
        snprintf(err, err_size, "Server returned HTTP %d downloading %s.sig.", sig_res.status_code, item->filename);
      } else {
        snprintf(err, err_size, "That folder has no %s.sig in it.", item->filename);
      }
    }
    goto cleanup;
  }

  if (!write_exact_file(st_bin, bin_res.body, bin_res.body_len) ||
      !write_exact_file(st_sig, sig_res.body, sig_res.body_len)) {
    set_err(err, err_size, "Failed writing downloaded module to staging folder.");
    goto cleanup;
  }

  /* Verify Ed25519 module signature BEFORE moving out of .staging/. */
  if (!dp_verify_module_file(st_bin, st_sig, policy, err, err_size)) {
    goto cleanup;
  }

  if (item->title[0] || item->platform[0] || item->glow[0]) {
    FILE *ef = fopen(st_ent, "wb");
    if (ef) {
      fputs("---\n", ef);
      if (item->title[0]) fprintf(ef, "title: %s\n", item->title);
      if (item->platform[0]) fprintf(ef, "platform: %s\n", item->platform);
      if (item->year[0]) fprintf(ef, "year: %s\n", item->year);
      if (item->developer[0]) fprintf(ef, "developer: %s\n", item->developer);
      if (item->summary[0]) fprintf(ef, "summary: %s\n", item->summary);
      if (item->glow[0]) fprintf(ef, "glow: \"%s\"\n", item->glow);
      fputs("---\n", ef);
      fclose(ef);
    }
  }

  if (!atomic_move_file(st_sig, dst_sig) || !atomic_move_file(st_bin, dst_bin)) {
    set_err(err, err_size, "Failed moving verified module into modules directory.");
    goto cleanup;
  }
  if (item->title[0] || item->platform[0] || item->glow[0]) {
    (void)atomic_move_file(st_ent, dst_ent);
  }
  ok = 1;

cleanup:
  remove(st_bin);
  remove(st_sig);
  remove(st_ent);
#ifdef _WIN32
  _rmdir(staging_dir);
#else
  rmdir(staging_dir);
#endif
  dp_http_res_free(&bin_res);
  dp_http_res_free(&sig_res);
  free(staging_dir); free(st_bin); free(st_sig); free(st_ent);
  free(dst_bin); free(dst_sig); free(dst_ent);
  return ok;
}
