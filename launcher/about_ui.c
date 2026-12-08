/*
 * Pure-C11 Dreamports About screen matching src/components/AboutCard.astro
 * and src/styles/global.css (.card-about, .about, .about-nav, .about-text).
 * Zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "about_ui.h"
#include "font.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ABOUT_WHEEL_STEP 48
#define ABOUT_MAX_LINKS 32
#define ABOUT_MAX_LINES 32

#define VIEW_MENU_FADE_MS 300u
#define VIEW_PART_WAIT_MS 60u
#define VIEW_PART_IN_MS 480u
#define VIEW_OPEN_ALL_MS (VIEW_PART_WAIT_MS * 3u + VIEW_PART_IN_MS)
#define VIEW_PART_OUT_MS 160u
#define VIEW_CALM_IN_MS 160u
#define VIEW_CALM_OUT_MS 120u

typedef enum about_block_kind {
  BLK_HEADING = 0,
  BLK_PARA = 1,
  BLK_STEP = 2,
  BLK_BULLET = 3,
  BLK_LINK = 4
} about_block_kind;

typedef struct about_block {
  int sec;
  int kind;
  int step_num;
  const char *text;
  const char *url; /* NULL unless BLK_LINK; "profile:" opens native Profile */
} about_block;

static const char *const ABOUT_SEC_LABELS[DP_ABOUT_SEC_COUNT] = {
  "What a Dreamport is",
  "Bring your own game",
  "Not affiliated",
  "For rights holders",
  "For publishers",
  "Labels",
  "Your privacy",
  "Credits",
  "Get in touch"
};

static const about_block ABOUT_BLOCKS[] = {
  { DP_ABOUT_SEC_DREAMPORT, BLK_HEADING, 0, "What a Dreamport is", NULL },
  { DP_ABOUT_SEC_DREAMPORT, BLK_PARA, 0,
    "dreamports.net is a home for enhanced fan ports of classic games, made by a fan, for fans.", NULL },
  { DP_ABOUT_SEC_DREAMPORT, BLK_PARA, 0,
    "A Dreamport is the port fans always dreamed of: the game you remember, with the extras you wished it had.", NULL },

  { DP_ABOUT_SEC_OWN_GAME, BLK_HEADING, 0, "Bring your own game", NULL },
  { DP_ABOUT_SEC_OWN_GAME, BLK_PARA, 0,
    "Dreamports never hosts game files: no ROMs, no game data and nothing taken from a game. It only lists projects that ask you to use your own legal copy, and before every play or download link it asks you to confirm that you are.", NULL },
  { DP_ABOUT_SEC_OWN_GAME, BLK_STEP, 1, "You own the game, on a cartridge, a disc or from a store.", NULL },
  { DP_ABOUT_SEC_OWN_GAME, BLK_STEP, 2, "You copy it to your computer. That copy is called a ROM, or a game dump.", NULL },
  { DP_ABOUT_SEC_OWN_GAME, BLK_STEP, 3, "The port reads your copy on your device, and never uploads it.", NULL },

  { DP_ABOUT_SEC_LEGAL, BLK_HEADING, 0, "Not affiliated", NULL },
  { DP_ABOUT_SEC_LEGAL, BLK_PARA, 0,
    "Dreamports is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Sega, Nintendo or any other publisher. Game names and trademarks belong to their owners, and appear here only to say which game a project works with.", NULL },
  { DP_ABOUT_SEC_LEGAL, BLK_PARA, 0,
    "The site's own design never uses publishers' logos, box art or characters. Pictures of games are only short, silent captures of them being played.", NULL },

  { DP_ABOUT_SEC_RIGHTS, BLK_HEADING, 0, "For rights holders", NULL },
  { DP_ABOUT_SEC_RIGHTS, BLK_PARA, 0,
    "If you hold the rights to a game and want something on Dreamports taken down, write to hello@dreamports.net, with \"Rights notice\" in the subject. Say which game and what you'd like removed, who you are or whom you act for, and how to reach you. You can also send a notice through GitHub, where the source code lives.", NULL },
  { DP_ABOUT_SEC_RIGHTS, BLK_PARA, 0,
    "Every game here lives in a folder of its own, so the Dreamports team can take it off dreamports.net and out of the source code in one change, usually within one business day. The team answers every notice, and never makes the sender's details public.", NULL },
  { DP_ABOUT_SEC_RIGHTS, BLK_PARA, 0,
    "Clips that show the original game next to a Dreamport, to prove it plays the same, appear only in the source code's pull requests on GitHub, never on dreamports.net. To have one removed, say so on it or write to the address above.", NULL },
  { DP_ABOUT_SEC_RIGHTS, BLK_LINK, 0, "How a notice is handled",
    "https://github.com/NahuelGenchi/dreamports/blob/main/docs/RIGHTS.md" },
  { DP_ABOUT_SEC_RIGHTS, BLK_LINK, 0, "GitHub DMCA notice guide",
    "https://docs.github.com/en/site-policy/content-removal-policies/guide-to-submitting-a-dmca-takedown-notice" },

  { DP_ABOUT_SEC_PUBLISHERS, BLK_HEADING, 0, "For publishers", NULL },
  { DP_ABOUT_SEC_PUBLISHERS, BLK_PARA, 0,
    "If you hold the rights to a classic game, the Dreamports team would like to make its Dreamport with you: rebuilt to run on every device strong enough for it, proven to play like the original, and released only under your license and with your approval.", NULL },
  { DP_ABOUT_SEC_PUBLISHERS, BLK_PARA, 0,
    "Write to hello@dreamports.net with \"Working together\" in the subject. Say which game, who you are or whom you act for, and what you have in mind. Nothing about the conversation is made public until you agree.", NULL },
  { DP_ABOUT_SEC_PUBLISHERS, BLK_LINK, 0, "Working with publishers",
    "https://github.com/NahuelGenchi/dreamports/blob/main/docs/PUBLISHERS.md" },

  { DP_ABOUT_SEC_LABELS, BLK_HEADING, 0, "Labels", NULL },
  { DP_ABOUT_SEC_LABELS, BLK_PARA, 0,
    "Labels are the faint pictures that drift behind the menu. Anyone can ask for one, for free: a picture of exactly 240 by 60 pixels, filled with anything you like that's fit for everyone to see, such as your art, your studio or a project you love. It stays up for 30 days.", NULL },
  { DP_ABOUT_SEC_LABELS, BLK_PARA, 0,
    "To ask, write to hello@dreamports.net with \"Label\" in the subject, and attach your picture as a PNG. A person from the Dreamports team looks at every label before it goes up, and turns down anything hateful, sexual, violent or misleading, anything that isn't yours to share, and any game art, publishers' logos or characters. A label is a still picture and never a link, and the team never makes your email address public.", NULL },
  { DP_ABOUT_SEC_LABELS, BLK_PARA, 0,
    "A label appears only because someone asked for it. Every other place shows a small pixel-art scene the site draws itself, such as whales at sea, a castle or a rocket launch, each one different, and a few invite you to put your own art or brand there. The rows stand still when you pick calm motion in Settings.", NULL },

  { DP_ABOUT_SEC_PRIVACY, BLK_HEADING, 0, "Your privacy", NULL },
  { DP_ABOUT_SEC_PRIVACY, BLK_PARA, 0,
    "Nothing follows you around the web. The pictures behind the menu are free labels people asked for and the site's own scenes, not paid ads: they come from dreamports.net itself, know nothing about you and aren't links. Your menu choices (menu sounds, appearance, motion, transition, logo pose and colour, and early Dreamports) stay on your device, and \"Forget my choices\" in Settings clears them at any time.", NULL },
  { DP_ABOUT_SEC_PRIVACY, BLK_PARA, 0,
    "Your saves, remembered copy paths, controls, and achievements stay locally on your computer. A profile is up to you, for players aged 13 or older. Cloud sync stays off unless you switch it on and sign in, and only shares your earned achievement ids and timestamps. Your profile is private unless you make it public.", NULL },
  { DP_ABOUT_SEC_PRIVACY, BLK_PARA, 0,
    "When something in a game looks wrong, \"Report a problem\" sends only what you just played: the buttons you pressed since the game started, which reason you picked, and your pre-session save so we can play the same thing again. It sends no game files, no message and nothing else about you, and only when you press Send. Reports are deleted after 90 days.", NULL },
  { DP_ABOUT_SEC_PRIVACY, BLK_LINK, 0, "Open your profile", "profile:" },

  { DP_ABOUT_SEC_CREDITS, BLK_HEADING, 0, "Credits", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_BULLET, 0,
    "The site and launcher. Made by Nahuel Genchi. Source code is free to reuse under the MIT License, with a read-only mirror on Codeberg and a peer-to-peer backup on Radicle.", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_BULLET, 0,
    "Type. Set in Monocraft by Idrees Hassan, under the SIL Open Font License.", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_BULLET, 0,
    "Icons. From Pixelarticons by Gerrit Halfmann, under the MIT License.", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_BULLET, 0,
    "Systems. Console drawings come from the single-colour icons of RetroArch's assets by their contributors, under the Creative Commons Attribution 4.0 License.", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_BULLET, 0,
    "The star. Drawn by Narik, from Pixel Art Animated Star.", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_BULLET, 0,
    "The menu's sounds. Made for Dreamports, and synthesized directly on your device.", NULL },
  { DP_ABOUT_SEC_CREDITS, BLK_LINK, 0, "Source code on GitHub", "https://github.com/NahuelGenchi/dreamports" },
  { DP_ABOUT_SEC_CREDITS, BLK_LINK, 0, "Mirror on Codeberg", "https://codeberg.org/dreamports/dreamports" },

  { DP_ABOUT_SEC_CONTACT, BLK_HEADING, 0, "Get in touch", NULL },
  { DP_ABOUT_SEC_CONTACT, BLK_PARA, 0,
    "To report a problem or share an idea, open an issue on GitHub. It takes a free GitHub account, and you don't need to be a developer to fill it in. Please never attach game files.", NULL },
  { DP_ABOUT_SEC_CONTACT, BLK_PARA, 0,
    "For anything else, write to hello@dreamports.net.", NULL },
  { DP_ABOUT_SEC_CONTACT, BLK_LINK, 0, "Open an issue on GitHub",
    "https://github.com/NahuelGenchi/dreamports/issues/new?template=work-item.yml" },
  { DP_ABOUT_SEC_CONTACT, BLK_LINK, 0, "Write to hello@dreamports.net", "mailto:hello@dreamports.net" }
};

#define ABOUT_BLOCK_COUNT ((int)(sizeof(ABOUT_BLOCKS) / sizeof(ABOUT_BLOCKS[0])))

typedef struct about_link_hit {
  int x, y, w, h; /* document-space y inside prose column */
  const char *url;
} about_link_hit;

typedef struct about_layout {
  int w, h;
  int top_h, bot_h;
  int band_y, band_h;
  int narrow;
  int col_x, col_w;
  int nav_x, nav_w;
  int title_y;
  int nav_y[DP_ABOUT_SEC_COUNT];
  int nav_h;
  int div_x;
  int prose_x, prose_w;
  int sec_y[DP_ABOUT_SEC_COUNT];
  int content_h;
  int max_scroll;
  int corner_y, corner_h, back_x, back_w;
  dp_ui_status_box status;
  about_link_hit links[ABOUT_MAX_LINKS];
  int link_count;
} about_layout;

static int pt_in(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t blend_px(uint32_t bg, uint32_t fg, uint8_t a) {
  if (a == 0u) return bg;
  if (a == 255u) return fg;
  uint32_t inv = 255u - (uint32_t)a;
  uint32_t r = (((fg & 0xFFu) * a) + ((bg & 0xFFu) * inv)) / 255u;
  uint32_t g = ((((fg >> 8) & 0xFFu) * a) + (((bg >> 8) & 0xFFu) * inv)) / 255u;
  uint32_t b = ((((fg >> 16) & 0xFFu) * a) + (((bg >> 16) & 0xFFu) * inv)) / 255u;
  return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static double about_bezier(double x1, double y1, double x2, double y2, double x) {
  if (x <= 0.0) return 0.0;
  if (x >= 1.0) return 1.0;
  double lo = 0.0, hi = 1.0, t = x;
  for (int i = 0; i < 14; i++) {
    double u = 1.0 - t;
    double bx = 3.0 * u * u * t * x1 + 3.0 * u * t * t * x2 + t * t * t;
    if (bx < x) lo = t;
    else hi = t;
    t = 0.5 * (lo + hi);
  }
  double u = 1.0 - t;
  return 3.0 * u * u * t * y1 + 3.0 * u * t * t * y2 + t * t * t;
}

static void about_draw_ext_arrow(uint32_t *fb, int fw, int fh, int x, int y, uint32_t col) {
  dp_ui_fill_rect(fb, fw, fh, x + 2, y, 5, 1, col);
  dp_ui_fill_rect(fb, fw, fh, x + 6, y, 1, 5, col);
  for (int i = 0; i < 7; i++) {
    dp_ui_fill_rect(fb, fw, fh, x + 6 - i, y + i, 1, 1, col);
  }
}

static int about_wrap(dp_font_style style, const char *s, int max_w, int st[ABOUT_MAX_LINES], int ln[ABOUT_MAX_LINES]) {
  if (!s || !s[0] || max_w <= 20) return 0;
  int n = 0;
  int len = (int)strlen(s);
  int i = 0;
  while (i < len && n < ABOUT_MAX_LINES) {
    while (i < len && s[i] == ' ') i++;
    if (i >= len) break;
    int ls = i;
    int last_ok = i;
    int cur = i;
    char tmp[512];
    while (cur < len) {
      int wend = cur;
      while (wend < len && s[wend] != ' ') wend++;
      int seg_len = wend - ls;
      if (seg_len >= (int)sizeof(tmp)) seg_len = (int)sizeof(tmp) - 1;
      memcpy(tmp, s + ls, (size_t)seg_len);
      tmp[seg_len] = '\0';
      int mw = dp_font_measure(style, tmp);
      if (mw <= max_w || last_ok == ls) {
        last_ok = wend;
        cur = wend;
        while (cur < len && s[cur] == ' ') cur++;
      } else {
        break;
      }
    }
    if (last_ok <= ls) last_ok = len;
    st[n] = ls;
    ln[n] = last_ok - ls;
    n++;
    i = last_ok;
  }
  return n;
}

static void about_draw_wrapped(
  uint32_t *fb,
  int fw,
  int fh,
  int x,
  int y,
  int max_w,
  int line_h,
  dp_font_style style,
  uint32_t col,
  const char *text
) {
  int st[ABOUT_MAX_LINES], ln[ABOUT_MAX_LINES];
  int n = about_wrap(style, text, max_w, st, ln);
  char buf[512];
  int top = dp_font_line_top(style, line_h);
  for (int i = 0; i < n; i++) {
    int c = ln[i];
    if (c >= (int)sizeof(buf)) c = (int)sizeof(buf) - 1;
    memcpy(buf, text + st[i], (size_t)c);
    buf[c] = '\0';
    dp_font_draw(fb, fw, fh, x, y + i * line_h + top, style, col, buf);
  }
}

static void about_dims(const dp_about_ui *ui, int *out_w, int *out_h) {
  *out_w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_ABOUT_UI_WIDTH;
  *out_h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_ABOUT_UI_HEIGHT;
}

static uint32_t *about_fb(dp_about_ui *ui, int w, int h) {
  if (w == DP_ABOUT_UI_WIDTH && h == DP_ABOUT_UI_HEIGHT && !ui->dyn_pixels) return ui->pixels;
  int need = w * h;
  if (ui->dyn_cap < need) {
    uint32_t *p = (uint32_t *)realloc(ui->dyn_pixels, (size_t)need * sizeof(uint32_t));
    if (!p) return ui->pixels;
    ui->dyn_pixels = p;
    ui->dyn_cap = need;
  }
  return ui->dyn_pixels;
}

static void about_compute(const dp_about_ui *ui, about_layout *L) {
  memset(L, 0, sizeof *L);
  about_dims(ui, &L->w, &L->h);
  int small = L->w < 560;
  L->narrow = (L->w <= 640);
  L->top_h = small ? 50 : 56;
  L->bot_h = small ? 60 : 68;
  L->band_y = L->top_h;
  L->band_h = L->h - L->top_h - L->bot_h;
  if (L->band_h < 80) L->band_h = 80;

  int max_col = L->w < 1120 ? L->w : 1120;
  int pad_x = L->narrow ? 18 : 24;
  L->col_x = (L->w - max_col) / 2 + pad_x;
  L->col_w = max_col - pad_x * 2;
  if (L->col_w < 200) L->col_w = 200;

  if (!L->narrow) {
    L->nav_x = L->col_x;
    L->nav_w = 232;
    L->div_x = L->nav_x + L->nav_w + 16;
    L->prose_x = L->div_x + 36;
    L->prose_w = L->col_x + L->col_w - L->prose_x - 6;
    if (L->prose_w > 640) L->prose_w = 640;
    if (L->prose_w < 180) L->prose_w = 180;
    L->title_y = L->band_y + 30;
    L->nav_h = 34;
    int ny = L->title_y + 28 + 14;
    for (int i = 0; i < DP_ABOUT_SEC_COUNT; i++) {
      L->nav_y[i] = ny;
      ny += L->nav_h + 4;
    }
  } else {
    L->nav_x = L->col_x;
    L->nav_w = L->col_w;
    L->div_x = -1;
    L->prose_x = L->col_x;
    L->prose_w = L->col_w;
    L->title_y = 20;
  }

  /* Measure prose sections and record clickable link boxes */
  int cy = L->narrow ? 60 : 30;
  int st[ABOUT_MAX_LINES], ln[ABOUT_MAX_LINES];
  int seen_sec[DP_ABOUT_SEC_COUNT];
  memset(seen_sec, 0, sizeof seen_sec);

  for (int i = 0; i < ABOUT_BLOCK_COUNT; i++) {
    const about_block *b = &ABOUT_BLOCKS[i];
    if (b->kind == BLK_HEADING) {
      if (i > 0) cy += 30;
      else cy += 2;
      if (b->sec >= 0 && b->sec < DP_ABOUT_SEC_COUNT && !seen_sec[b->sec]) {
        L->sec_y[b->sec] = cy - 16;
        if (L->sec_y[b->sec] < 0) L->sec_y[b->sec] = 0;
        seen_sec[b->sec] = 1;
      }
      int n = about_wrap(DP_FONT_16, b->text, L->prose_w, st, ln);
      if (n < 1) n = 1;
      cy += n * 26;
    } else if (b->kind == BLK_PARA) {
      cy += 10;
      int n = about_wrap(DP_FONT_15, b->text, L->prose_w, st, ln);
      if (n < 1) n = 1;
      cy += n * 24;
    } else if (b->kind == BLK_STEP) {
      cy += (b->step_num == 1) ? 14 : 12;
      int n = about_wrap(DP_FONT_15, b->text, L->prose_w - 36, st, ln);
      if (n < 1) n = 1;
      cy += n * 24;
    } else if (b->kind == BLK_BULLET) {
      cy += (i > 0 && ABOUT_BLOCKS[i - 1].kind == BLK_BULLET) ? 12 : 14;
      int n = about_wrap(DP_FONT_15, b->text, L->prose_w - 24, st, ln);
      if (n < 1) n = 1;
      cy += n * 24;
    } else if (b->kind == BLK_LINK) {
      cy += 10;
      int is_ext = (b->url && strncmp(b->url, "profile:", 8) != 0);
      int lw = dp_font_measure(DP_FONT_13_5, b->text) + (is_ext ? 12 : 0);
      if (lw > L->prose_w) lw = L->prose_w;
      if (L->link_count < ABOUT_MAX_LINKS) {
        L->links[L->link_count].x = L->prose_x;
        L->links[L->link_count].y = cy;
        L->links[L->link_count].w = lw;
        L->links[L->link_count].h = 20;
        L->links[L->link_count].url = b->url;
        L->link_count++;
      }
      cy += 22;
    }
  }
  L->content_h = cy + 36;
  L->max_scroll = L->content_h > L->band_h ? (L->content_h - L->band_h) : 0;

  L->corner_h = 38;
  L->corner_y = L->h - L->bot_h + (L->bot_h - L->corner_h) / 2;
  L->back_x = 18;
  L->back_w = dp_ui_corner_width_for(DP_HINT_BACK, ui->input_mode);
  dp_ui_status_layout_for(L->w, L->top_h, ui->pad_connected, ui->input_mode, &L->status);
}

static void about_sync_active_from_scroll(dp_about_ui *ui, const about_layout *L) {
  int cur = 0;
  for (int i = 0; i < DP_ABOUT_SEC_COUNT; i++) {
    if (L->sec_y[i] <= ui->scroll_px + 32) cur = i;
  }
  ui->active_sec = cur;
}

static void about_draw_prose(
  const dp_about_ui *ui,
  const about_layout *L,
  const dp_theme_palette *pal,
  uint32_t *fb
) {
  int W = L->w;
  int clip_y0 = L->band_y;
  int clip_h = L->band_h;
  if (clip_h <= 0) return;
  uint32_t *cb = fb + (size_t)clip_y0 * (size_t)W;
  int sy_off = -ui->scroll_px;

  if (L->narrow) {
    dp_font_draw(cb, W, clip_h, L->col_x, 20 + sy_off + dp_font_line_top(DP_FONT_24, 32), DP_FONT_24, pal->ink, "About");
  }

  int cy = L->narrow ? 60 : 30;
  int st[ABOUT_MAX_LINES], ln[ABOUT_MAX_LINES];
  for (int i = 0; i < ABOUT_BLOCK_COUNT; i++) {
    const about_block *b = &ABOUT_BLOCKS[i];
    if (b->kind == BLK_HEADING) {
      cy += (i > 0) ? 30 : 2;
      int n = about_wrap(DP_FONT_16, b->text, L->prose_w, st, ln);
      if (n < 1) n = 1;
      about_draw_wrapped(cb, W, clip_h, L->prose_x, cy + sy_off, L->prose_w, 26, DP_FONT_16, pal->ink, b->text);
      cy += n * 26;
    } else if (b->kind == BLK_PARA) {
      cy += 10;
      int n = about_wrap(DP_FONT_15, b->text, L->prose_w, st, ln);
      if (n < 1) n = 1;
      about_draw_wrapped(cb, W, clip_h, L->prose_x, cy + sy_off, L->prose_w, 24, DP_FONT_15, pal->dim, b->text);
      cy += n * 24;
    } else if (b->kind == BLK_STEP) {
      cy += (b->step_num == 1) ? 14 : 12;
      int n = about_wrap(DP_FONT_15, b->text, L->prose_w - 36, st, ln);
      if (n < 1) n = 1;
      char num[12];
      snprintf(num, sizeof num, "%02d", b->step_num);
      dp_font_draw(cb, W, clip_h, L->prose_x, cy + sy_off + dp_font_line_top(DP_FONT_12_5, 24),
                   DP_FONT_12_5, pal->blue, num);
      about_draw_wrapped(cb, W, clip_h, L->prose_x + 36, cy + sy_off, L->prose_w - 36, 24, DP_FONT_15, pal->dim, b->text);
      cy += n * 24;
    } else if (b->kind == BLK_BULLET) {
      cy += (i > 0 && ABOUT_BLOCKS[i - 1].kind == BLK_BULLET) ? 12 : 14;
      int n = about_wrap(DP_FONT_15, b->text, L->prose_w - 24, st, ln);
      if (n < 1) n = 1;
      dp_ui_fill_rect(cb, W, clip_h, L->prose_x + 2, cy + sy_off + 9, 6, 6, pal->sky);
      about_draw_wrapped(cb, W, clip_h, L->prose_x + 24, cy + sy_off, L->prose_w - 24, 24, DP_FONT_15, pal->dim, b->text);
      cy += n * 24;
    } else if (b->kind == BLK_LINK) {
      cy += 10;
      int is_ext = (b->url && strncmp(b->url, "profile:", 8) != 0);
      int tw = dp_font_measure(DP_FONT_13_5, b->text);
      int dy = cy + sy_off + dp_font_line_top(DP_FONT_13_5, 20);
      dp_font_draw(cb, W, clip_h, L->prose_x, dy, DP_FONT_13_5, pal->blue, b->text);
      if (is_ext) {
        about_draw_ext_arrow(cb, W, clip_h, L->prose_x + tw + 5, dy + dp_font_baseline(DP_FONT_13_5) - 8, pal->blue);
      }
      dp_ui_fill_rect(cb, W, clip_h, L->prose_x, dy + dp_font_baseline(DP_FONT_13_5) + 3,
                      tw + (is_ext ? 12 : 0), 1, pal->blue);
      cy += 22;
    }
  }
}

static void about_draw_nav(
  const dp_about_ui *ui,
  const about_layout *L,
  const dp_theme_palette *pal,
  uint32_t *fb
) {
  if (L->narrow) return;
  int W = L->w, H = L->h;
  dp_ui_fill_rect(fb, W, H, L->div_x, L->band_y + 12, 2, L->band_h - 24, pal->line);
  dp_font_draw(fb, W, H, L->nav_x + 8, L->title_y + dp_font_line_top(DP_FONT_22, 28), DP_FONT_22, pal->ink, "About");
  for (int i = 0; i < DP_ABOUT_SEC_COUNT; i++) {
    int active = (i == ui->active_sec);
    int hov = pt_in(ui->hover_x, ui->hover_y, L->nav_x, L->nav_y[i], L->nav_w, L->nav_h);
    if (active) {
      dp_ui_draw_notched_box(fb, W, H, L->nav_x + 2, L->nav_y[i] + 2, L->nav_w - 4, L->nav_h - 4,
                             pal->hover, pal->line, 2);
    } else if (hov) {
      dp_ui_fill_rect(fb, W, H, L->nav_x + 2, L->nav_y[i] + 2, L->nav_w - 4, L->nav_h - 4, pal->hover);
    }
    dp_font_draw(fb, W, H, L->nav_x + 12, L->nav_y[i] + dp_font_line_top(DP_FONT_13_5, L->nav_h),
                 DP_FONT_13_5, (active || hov) ? pal->ink : pal->dim, ABOUT_SEC_LABELS[i]);
    if (active && ui->keyed) {
      dp_ui_draw_outline(fb, W, H, L->nav_x + 2, L->nav_y[i] + 2, L->nav_w - 4, L->nav_h - 4, 4, 2, pal->blue);
    }
  }
}

static void about_draw_bars(
  const dp_about_ui *ui,
  const about_layout *L,
  const dp_theme_palette *pal,
  uint32_t *fb,
  int draw_back
) {
  int W = L->w, H = L->h;
  dp_mark_draw(fb, W, H, 18, (L->top_h - 26) / 2, 26, ui->logo_pose, ui->logo_colour, ui->theme_mode, 1);
  dp_ui_status_box st = L->status;
  int snd_hov = pt_in(ui->hover_x, ui->hover_y, st.x, st.y, st.w, st.h);
  if (snd_hov && ui->mouse_down) st.y += 2;
  dp_ui_draw_status_for(fb, W, H, &st, L->top_h, ui->menu_sounds, snd_hov, ui->input_mode, pal);
  if (draw_back) {
    int back_hov = pt_in(ui->hover_x, ui->hover_y, L->back_x, L->corner_y, L->back_w, L->corner_h);
    int bdy = (back_hov && ui->mouse_down) ? 2 : 0;
    dp_ui_draw_corner_for(fb, W, H, L->back_x, L->corner_y + bdy, L->back_w, L->corner_h,
                          DP_HINT_BACK, ui->input_mode, DP_ICON_BACK, pal->ink, back_hov, pal->line, pal);
  }
}

void dp_about_ui_init(dp_about_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->pending_jump_sec = -1;
  ui->last_sound = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_about_ui_free(dp_about_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  free(ui->underlay_pixels);
  ui->underlay_pixels = NULL;
  ui->underlay_w = ui->underlay_h = 0;
  free(ui->layer_pixels);
  ui->layer_pixels = NULL;
  ui->layer_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
  dp_ui_fade_buf_free(&ui->fade_buf);
}

void dp_about_ui_set_viewport(dp_about_ui *ui, int w, int h) {
  if (!ui || w <= 0 || h <= 0) return;
  ui->vp_w = w;
  ui->vp_h = h;
}

void dp_about_ui_set_theme(dp_about_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_about_ui_set_input_mode(dp_about_ui *ui, dp_ui_input_mode mode) {
  if (!ui) return;
  ui->input_mode = mode;
}

void dp_about_ui_set_bar(
  dp_about_ui *ui,
  dp_logo_pose pose,
  dp_logo_colour colour,
  int menu_sounds,
  int pad_connected
) {
  if (!ui) return;
  ui->logo_pose = pose;
  ui->logo_colour = colour;
  ui->menu_sounds = menu_sounds ? 1 : 0;
  ui->pad_connected = pad_connected ? 1 : 0;
}

void dp_about_ui_jump_section(dp_about_ui *ui, dp_about_section sec) {
  if (!ui) return;
  int idx = (int)sec;
  if (idx < 0) idx = 0;
  if (idx >= DP_ABOUT_SEC_COUNT) idx = DP_ABOUT_SEC_COUNT - 1;
  ui->active_sec = idx;
  ui->pending_jump_sec = idx;
}

void dp_about_ui_set_mouse_down(dp_about_ui *ui, int mouse_down) {
  if (!ui) return;
  ui->mouse_down = mouse_down ? 1 : 0;
}

void dp_about_ui_begin_open(
  dp_about_ui *ui,
  const uint32_t *underlay,
  int w,
  int h,
  dp_motion_pref motion
) {
  if (!ui) return;
  ui->anim_motion = motion;
  ui->view_phase = 1;
  ui->view_ms = 0u;
  ui->open_ms = 0u;
  if (underlay && w > 0 && h > 0) {
    size_t n = (size_t)w * (size_t)h;
    uint32_t *cp = (uint32_t *)realloc(ui->underlay_pixels, n * sizeof(uint32_t));
    if (cp) {
      memcpy(cp, underlay, n * sizeof(uint32_t));
      ui->underlay_pixels = cp;
      ui->underlay_w = w;
      ui->underlay_h = h;
    }
  }
}

void dp_about_ui_begin_close(dp_about_ui *ui, dp_motion_pref motion) {
  if (!ui) return;
  ui->anim_motion = motion;
  ui->open_ms = (ui->view_phase == 1) ? ui->view_ms : VIEW_OPEN_ALL_MS;
  ui->view_phase = 2;
  ui->view_ms = 0u;
}

void dp_about_ui_tick(dp_about_ui *ui, uint32_t dt_ms) {
  if (!ui || ui->view_phase == 0 || ui->view_phase == 3) return;
  ui->view_ms += dt_ms;
  int calm = (ui->anim_motion == DP_MOTION_CALM);
  if (ui->view_phase == 1 && ui->view_ms >= (calm ? VIEW_CALM_IN_MS : VIEW_OPEN_ALL_MS)) {
    ui->view_phase = 0;
  } else if (ui->view_phase == 2 && ui->view_ms >= (calm ? VIEW_CALM_OUT_MS : VIEW_PART_OUT_MS)) {
    ui->view_phase = 3;
  }
}

int dp_about_ui_close_done(const dp_about_ui *ui) {
  return ui && ui->view_phase == 3;
}

int dp_about_ui_scroll_pixels(dp_about_ui *ui, int dy) {
  if (!ui || dy == 0) return 0;
  about_layout L;
  about_compute(ui, &L);
  ui->max_scroll = L.max_scroll;
  int next = ui->scroll_px + dy;
  if (next < 0) next = 0;
  if (next > L.max_scroll) next = L.max_scroll;
  if (next == ui->scroll_px) return 0;
  ui->scroll_px = next;
  about_sync_active_from_scroll(ui, &L);
  return 1;
}

int dp_about_ui_scroll_wheel(dp_about_ui *ui, int wheel_y) {
  if (!ui || wheel_y == 0) return 0;
  return dp_about_ui_scroll_pixels(ui, wheel_y > 0 ? -ABOUT_WHEEL_STEP : ABOUT_WHEEL_STEP);
}

void dp_about_ui_render(dp_about_ui *ui, dp_frame *out_frame) {
  if (!ui) return;
  about_layout L;
  about_compute(ui, &L);
  if (ui->pending_jump_sec >= 0 && ui->pending_jump_sec < DP_ABOUT_SEC_COUNT) {
    ui->scroll_px = L.sec_y[ui->pending_jump_sec];
    ui->active_sec = ui->pending_jump_sec;
    ui->pending_jump_sec = -1;
  }
  if (ui->scroll_px < 0) ui->scroll_px = 0;
  if (ui->scroll_px > L.max_scroll) ui->scroll_px = L.max_scroll;
  ui->max_scroll = L.max_scroll;

  uint32_t *fb = about_fb(ui, L.w, L.h);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, L.w, L.h, pal, ui->theme_mode, &ui->bg_cache);

  int animating = (ui->view_phase == 1 || ui->view_phase == 2 || ui->view_phase == 3);
  if (!animating) {
    about_draw_nav(ui, &L, pal, fb);
    dp_ui_fade_capture(&ui->fade_buf, fb, L.w, L.h, L.prose_x, L.band_y, L.prose_w, L.band_h, 26, 36);
    about_draw_prose(ui, &L, pal, fb);
    dp_ui_fade_apply(&ui->fade_buf, fb, L.w, L.h, L.prose_x, L.band_y, L.prose_w, L.band_h, 26, 36);
    about_draw_bars(ui, &L, pal, fb, 1);
  } else {
    int calm = (ui->anim_motion == DP_MOTION_CALM);
    int need = L.w * L.h;
    if (ui->layer_cap < need) {
      uint32_t *lp = (uint32_t *)realloc(ui->layer_pixels, (size_t)need * sizeof(uint32_t));
      if (lp) { ui->layer_pixels = lp; ui->layer_cap = need; }
    }
    if (ui->underlay_pixels && ui->underlay_w == L.w && ui->underlay_h == L.h) {
      double m_alpha = 0.0;
      if (ui->view_phase == 1) {
        double p = calm ? (double)ui->view_ms / (double)VIEW_CALM_IN_MS
                        : (double)ui->view_ms / (double)VIEW_MENU_FADE_MS;
        if (p > 1.0) p = 1.0;
        m_alpha = 1.0 - p;
      } else {
        double p = calm ? (double)ui->view_ms / (double)VIEW_CALM_OUT_MS
                        : (double)ui->view_ms / (double)VIEW_PART_OUT_MS;
        if (p > 1.0) p = 1.0;
        m_alpha = p;
      }
      uint8_t a = (uint8_t)(m_alpha * 255.0 + 0.5);
      if (a > 0u) {
        for (int i = 0; i < need; i++) fb[i] = blend_px(fb[i], ui->underlay_pixels[i], a);
      }
    }
    if (ui->layer_pixels && ui->view_phase != 3) {
      double t = 0.0;
      int dy = 0;
      if (ui->view_phase == 1) {
        if (calm) {
          t = (double)ui->view_ms / (double)VIEW_CALM_IN_MS;
          if (t > 1.0) t = 1.0;
        } else {
          double u = (ui->view_ms > VIEW_PART_WAIT_MS)
            ? (double)(ui->view_ms - VIEW_PART_WAIT_MS) / (double)VIEW_PART_IN_MS : 0.0;
          if (u > 1.0) u = 1.0;
          t = about_bezier(0.2, 0.9, 0.25, 1.0, u);
          dy = (int)floor((1.0 - t) * 18.0 + 0.5);
        }
      } else {
        double dur = calm ? (double)VIEW_CALM_OUT_MS : (double)VIEW_PART_OUT_MS;
        double u = (double)ui->view_ms / dur;
        if (u > 1.0) u = 1.0;
        t = 1.0 - (calm ? u : about_bezier(0.4, 0.0, 1.0, 1.0, u));
        dy = calm ? 0 : (int)floor(u * 10.0 + 0.5);
      }
      uint8_t a = (uint8_t)(t * 255.0 + 0.5);
      memcpy(ui->layer_pixels, fb, (size_t)need * sizeof(uint32_t));
      about_draw_nav(ui, &L, pal, ui->layer_pixels);
      dp_ui_fade_capture(&ui->fade_buf, ui->layer_pixels, L.w, L.h, L.prose_x, L.band_y, L.prose_w, L.band_h, 26, 36);
      about_draw_prose(ui, &L, pal, ui->layer_pixels);
      dp_ui_fade_apply(&ui->fade_buf, ui->layer_pixels, L.w, L.h, L.prose_x, L.band_y, L.prose_w, L.band_h, 26, 36);
      about_draw_bars(ui, &L, pal, ui->layer_pixels, 1);
      for (int y = 0; y < L.h; y++) {
        int sy = y - dy;
        if (sy < 0 || sy >= L.h) continue;
        const uint32_t *src = ui->layer_pixels + (size_t)sy * (size_t)L.w;
        uint32_t *dst = fb + (size_t)y * (size_t)L.w;
        for (int x = 0; x < L.w; x++) {
          if (src[x] != dst[x]) dst[x] = blend_px(dst[x], src[x], a);
        }
      }
    }
  }

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = L.w;
    out_frame->height = L.h;
    out_frame->stride_pixels = L.w;
  }
}

int dp_about_ui_step_input(
  dp_about_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_ABOUT_ACT_NONE;
  ui->last_sound = -1;
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  if (ui_keys != 0u) ui->keyed = 1;
  else if (mouse_clicked) ui->keyed = 0;

  about_layout L;
  about_compute(ui, &L);
  ui->max_scroll = L.max_scroll;

  if (ui_keys & DP_UI_SOUND) return DP_ABOUT_ACT_TOGGLE_SOUND;
  if (ui_keys & DP_UI_BACK) {
    ui->last_sound = DP_UI_SND_CLOSE;
    return DP_ABOUT_ACT_BACK;
  }

  if (mouse_clicked) {
    if (pt_in(mouse_x, mouse_y, L.status.x, L.status.y, L.status.w, L.status.h)) {
      return DP_ABOUT_ACT_TOGGLE_SOUND;
    }
    if (pt_in(mouse_x, mouse_y, L.back_x, L.corner_y, L.back_w, L.corner_h)) {
      ui->last_sound = DP_UI_SND_CLOSE;
      return DP_ABOUT_ACT_BACK;
    }
    if (!L.narrow) {
      for (int i = 0; i < DP_ABOUT_SEC_COUNT; i++) {
        if (pt_in(mouse_x, mouse_y, L.nav_x, L.nav_y[i], L.nav_w, L.nav_h)) {
          ui->active_sec = i;
          ui->scroll_px = L.sec_y[i];
          if (ui->scroll_px > L.max_scroll) ui->scroll_px = L.max_scroll;
          ui->last_sound = DP_UI_SND_MOVE;
          return DP_ABOUT_ACT_NONE;
        }
      }
    }
    if (mouse_y >= L.band_y && mouse_y < L.band_y + L.band_h) {
      int doc_y = (mouse_y - L.band_y) + ui->scroll_px;
      for (int i = 0; i < L.link_count; i++) {
        if (pt_in(mouse_x, doc_y, L.links[i].x, L.links[i].y, L.links[i].w, L.links[i].h)) {
          if (L.links[i].url && strcmp(L.links[i].url, "profile:") == 0) {
            ui->last_sound = DP_UI_SND_OPEN;
            return DP_ABOUT_ACT_OPEN_PROFILE;
          }
          if (L.links[i].url) {
            snprintf(ui->open_url, sizeof ui->open_url, "%s", L.links[i].url);
            ui->last_sound = DP_UI_SND_OPEN;
            return DP_ABOUT_ACT_OPEN_URL;
          }
        }
      }
    }
  }

  if (ui_keys & DP_UI_HOME) {
    ui->active_sec = 0;
    ui->scroll_px = 0;
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_ABOUT_ACT_NONE;
  }
  if (ui_keys & DP_UI_END) {
    ui->active_sec = DP_ABOUT_SEC_COUNT - 1;
    ui->scroll_px = L.max_scroll;
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_ABOUT_ACT_NONE;
  }
  if (ui_keys & (DP_UI_UP | DP_UI_LEFT)) {
    if (ui->active_sec > 0) {
      ui->active_sec--;
      ui->scroll_px = L.sec_y[ui->active_sec];
      if (ui->scroll_px > L.max_scroll) ui->scroll_px = L.max_scroll;
      ui->last_sound = DP_UI_SND_MOVE;
    } else if (ui->scroll_px > 0) {
      ui->scroll_px = 0;
      ui->last_sound = DP_UI_SND_MOVE;
    } else {
      ui->last_sound = DP_UI_SND_EDGE;
    }
    return DP_ABOUT_ACT_NONE;
  }
  if (ui_keys & (DP_UI_DOWN | DP_UI_RIGHT)) {
    if (ui->active_sec + 1 < DP_ABOUT_SEC_COUNT) {
      ui->active_sec++;
      ui->scroll_px = L.sec_y[ui->active_sec];
      if (ui->scroll_px > L.max_scroll) ui->scroll_px = L.max_scroll;
      ui->last_sound = DP_UI_SND_MOVE;
    } else if (ui->scroll_px < L.max_scroll) {
      ui->scroll_px = L.max_scroll;
      ui->last_sound = DP_UI_SND_MOVE;
    } else {
      ui->last_sound = DP_UI_SND_EDGE;
    }
    return DP_ABOUT_ACT_NONE;
  }
  return DP_ABOUT_ACT_NONE;
}
