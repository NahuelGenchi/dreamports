/*
 * The native launcher's Settings screen, drawn as the site's Settings card (src/components/SettingsCard.astro and
 * its rules in src/styles/global.css): a column 760 wide in the middle, its title, then one box with a row for
 * each setting, its name on the left and its switch or choice on the right, with no line of description (#1328).
 * The logo's row shows the logo big with its pose and colour under it. The settings only the launcher has come
 * after the logo's row, drawn the same way, and under the box are the note and Forget my choices. The top bar
 * keeps the logo and the sound's button, and the bar along the bottom keeps Back, as the site's do while Settings
 * is open. The title, the box and the note move up and down as one, between the two bars.
 * Renders at the window's own size with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "settings_ui.h"
#include "font.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What focus moves through, in order: each setting, then Forget my choices, then Back. */
enum {
  ROW_MENU_SOUNDS = 0,
  ROW_THEME = 1,
  ROW_MOTION = 2,
  ROW_EARLY = 3,
  ROW_TRANSITION = 4,
  ROW_LOGO_POSE = 5,
  ROW_LOGO_COLOUR = 6,
  ROW_VOLUME = 7,
  ROW_MUTE = 8,
  ROW_SCALE = 9,
  ROW_TOUCH_OPACITY = 10,
  ROW_CONTROLS = 11,
  ROW_EXPORT = 12,
  ROW_IMPORT = 13,
  ROW_SYNC_TOGGLE = 14,
  ROW_SERVER = 15,
  ROW_SIGN_IN_BROWSER = 16,
  ROW_SIGN_IN_CODE = 17,
  ROW_SYNC_NOW = 18,
  ROW_SIGN_OUT = 19,
  ROW_FORGET = 20,
  ROW_BACK = 21,
  SETTINGS_FOCUS_COUNT = 22
};

/* The rows of the box: the logo's pose and colour share one. */
enum {
  BOX_LOGO = 5,
  BOX_COUNT = 19
};

/* what a row holds on its right */
enum { KIND_SWITCH, KIND_SEG, KIND_STEP, KIND_BTN, KIND_BTN_ALT, KIND_LOGO };

/* the site's sizes, by their rules */
#define TITLE_LINE 32   /* .card-title: 24px/32px */
#define LABEL_LINE 20   /* .set-label: 15px/20px */
#define DESC_GAP 4      /* .set-desc: 4px over 13.5px/20px */
#define DESC_LINE 20
#define SWITCH_W 40     /* .switch: 2px of padding each side of a 32px track with 2px of margin */
#define SWITCH_H 32     /* 6px of padding over and under a 16px track with 2px of margin */
#define SEG_H 32        /* .seg label: 6px over and under a 20px line */
#define SEG_PAD 12      /* .seg label: 12px each side */
#define BTN_H 42        /* .card-profile .set-row .btn: at least 42 high */
#define BTN_PAD 22      /* .btn: 22px each side */
#define MARK_SZ 96      /* .set-mark */
#define PICK_W 228      /* .set-picks .seg: min(228px, 100%) */
#define NOTE_LINE 20    /* .card-note and .card-links: 13.5px/20px */
#define WHEEL_STEP 48

typedef struct set_box {
  int y, h;     /* in the page, before it moves */
  int content_h; /* the tallest of its name and what it holds */
} set_box;

typedef struct settings_layout {
  int w, h;
  int top_h, bot_h;
  int band_y, band_h; /* the page's room, between the two bars */
  int x0, cw;         /* the column's insides */
  int title_y;
  int list_x, list_y, list_w, list_h;
  int row_pad;
  int content_x, content_r; /* a row's insides, left and right */
  int mark_margin;
  int picks_stacked;
  set_box box[BOX_COUNT];
  int note_y, links_y;
  int content_h;
  int max_scroll;
  int corner_y, corner_h, back_x, back_w;
  dp_ui_status_box status;
  int flow_y, flow_h, cancel_x, cancel_y, cancel_w, cancel_h;
} settings_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *settings_fb(dp_settings_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_SETTINGS_UI_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_SETTINGS_UI_HEIGHT;
  if (w == DP_SETTINGS_UI_WIDTH && h == DP_SETTINGS_UI_HEIGHT) {
    *out_w = w;
    *out_h = h;
    return ui->pixels;
  }
  int need = w * h;
  if (!ui->dyn_pixels || ui->dyn_cap < need) {
    free(ui->dyn_pixels);
    ui->dyn_pixels = (uint32_t *)calloc((size_t)need, sizeof(uint32_t));
    if (!ui->dyn_pixels) {
      ui->dyn_cap = 0;
      *out_w = DP_SETTINGS_UI_WIDTH;
      *out_h = DP_SETTINGS_UI_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

/* which row of the box a focus stop is in, or -1 for Forget my choices and Back */
static int box_of(int focus) {
  if (focus < 0) return -1;
  if (focus <= ROW_TRANSITION) return focus;
  if (focus <= ROW_LOGO_COLOUR) return BOX_LOGO;
  if (focus <= ROW_SIGN_OUT) return focus - 1;
  return -1;
}

/* the first focus stop in a row of the box */
static int focus_of_box(int box) {
  if (box <= ROW_TRANSITION) return box;
  if (box == BOX_LOGO) return ROW_LOGO_POSE;
  return box + 1;
}

static int box_kind(int box) {
  switch (focus_of_box(box)) {
    case ROW_MENU_SOUNDS:
    case ROW_EARLY:
    case ROW_MUTE:
    case ROW_SCALE:
    case ROW_SYNC_TOGGLE:
      return KIND_SWITCH;
    case ROW_THEME:
    case ROW_MOTION:
    case ROW_TRANSITION:
      return KIND_SEG;
    case ROW_LOGO_POSE:
      return KIND_LOGO;
    case ROW_VOLUME:
    case ROW_TOUCH_OPACITY:
      return KIND_STEP;
    case ROW_EXPORT:
    case ROW_SIGN_IN_BROWSER:
    case ROW_SYNC_NOW:
      return KIND_BTN;
    default:
      return KIND_BTN_ALT;
  }
}

/* rows whose second line says something that changes, as the site's profile card has them */
static int box_has_desc(int box) {
  int f = focus_of_box(box);
  return f == ROW_EXPORT || f == ROW_SYNC_TOGGLE || f == ROW_SERVER;
}

static int control_h(int kind) {
  switch (kind) {
    case KIND_SWITCH: return SWITCH_H;
    case KIND_SEG:
    case KIND_STEP: return SEG_H + 4;
    default: return BTN_H + 4;
  }
}

static void compute_layout(const dp_settings_ui *ui, settings_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_SETTINGS_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_SETTINGS_UI_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;
  /* the menu's bars, as the main screen has them (catalog_ui.c) */
  int narrow = w < 560;
  lay->top_h = narrow ? 50 : 56;
  lay->bot_h = narrow ? 60 : 68;
  lay->band_y = lay->top_h;
  lay->band_h = h - lay->top_h - lay->bot_h;
  if (lay->band_h < 40) lay->band_h = 40;

  /* .view.card-settings .card-body: at most 760 wide, 24px each side, 30 over and 16 under (24 on a narrow one) */
  int phone = w <= 640;
  int col_w = w < 760 ? w : 760;
  int pad = phone ? 16 : 24;
  lay->x0 = (w - col_w) / 2 + pad;
  lay->cw = col_w - 2 * pad;
  lay->title_y = phone ? 22 : 30;
  int pad_bottom = (w >= 700) ? 16 : 24;

  /* .set-list: 22px under the title, 2px in from each side */
  lay->list_x = lay->x0 + 2;
  lay->list_w = lay->cw - 4;
  lay->list_y = lay->title_y + TITLE_LINE + 22;
  /* .set-row: 14px over and under, 10 on a wide screen that isn't tall, and 16 each side */
  lay->row_pad = (w >= 700 && h <= 820) ? 10 : 14;
  lay->content_x = lay->list_x + 16;
  lay->content_r = lay->list_x + lay->list_w - 16;
  lay->mark_margin = (w >= 700) ? 6 : 14;
  int inner = lay->content_r - lay->content_x;
  lay->picks_stacked = (2 * (PICK_W + 4) + 12) > inner;

  int y = lay->list_y;
  for (int b = 0; b < BOX_COUNT; b++) {
    int kind = box_kind(b);
    if (kind == KIND_LOGO) {
      int picks_h = lay->picks_stacked ? (SEG_H + 4) * 2 + 8 : SEG_H + 4;
      lay->box[b].content_h = 0;
      lay->box[b].h = lay->row_pad + LABEL_LINE + 14 + MARK_SZ + 2 * lay->mark_margin + 14 + picks_h + 16;
    } else {
      int text_h = LABEL_LINE + (box_has_desc(b) ? DESC_GAP + DESC_LINE : 0);
      int ch = control_h(kind);
      lay->box[b].content_h = ch > text_h ? ch : text_h;
      lay->box[b].h = lay->row_pad * 2 + lay->box[b].content_h;
    }
    lay->box[b].y = y;
    y += lay->box[b].h + 2;
  }
  lay->list_h = y - 2 - lay->list_y;

  /* .card-settings .card-note: 14px under the box; .card-links 10px under that */
  lay->note_y = lay->list_y + lay->list_h + 14;
  lay->links_y = lay->note_y + NOTE_LINE + 10;
  lay->content_h = lay->links_y + NOTE_LINE + 4 + pad_bottom;
  lay->max_scroll = lay->content_h - lay->band_h;
  if (lay->max_scroll < 0) lay->max_scroll = 0;

  /* Back, in the bottom bar, as on the main screen */
  lay->corner_h = 38;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  dp_ui_input_mode imode = ui ? ui->input_mode : DP_UI_INPUT_KEYS;
  lay->back_w = dp_ui_corner_width_for(DP_HINT_BACK, imode);
  dp_ui_status_layout_for(w, lay->top_h, ui ? ui->last_pad : 0, imode, &lay->status);

  /* a sign-in's card, in the box's place */
  lay->flow_h = (h >= 520) ? 260 : 226;
  lay->flow_y = lay->list_y;
  lay->cancel_w = 136;
  lay->cancel_h = BTN_H;
  lay->cancel_x = lay->x0 + (lay->cw - lay->cancel_w) / 2;
  lay->cancel_y = lay->flow_y + lay->flow_h - lay->cancel_h - 18;
}

void dp_settings_ui_init(dp_settings_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_settings_ui_free(dp_settings_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_settings_ui_set_viewport(dp_settings_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

void dp_settings_ui_set_theme(dp_settings_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_settings_ui_set_note(dp_settings_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

static void clamp_scroll(dp_settings_ui *ui, const settings_layout *lay) {
  if (ui->scroll_px > lay->max_scroll) ui->scroll_px = lay->max_scroll;
  if (ui->scroll_px < 0) ui->scroll_px = 0;
}

/* moves the page so the focused setting shows whole, a little in from the bars */
static void show_focus(dp_settings_ui *ui, const settings_layout *lay) {
  if (ui->focus == ROW_BACK) return;
  if (ui->focus == ROW_MENU_SOUNDS) {
    ui->scroll_px = 0;
    return;
  }
  if (ui->focus == ROW_FORGET) {
    ui->scroll_px = lay->max_scroll;
    return;
  }
  int b = box_of(ui->focus);
  if (b < 0) return;
  int top = lay->box[b].y - 2, bottom = lay->box[b].y + lay->box[b].h + 2;
  if (top - 8 < ui->scroll_px) ui->scroll_px = top - 8;
  if (bottom + 8 > ui->scroll_px + lay->band_h) ui->scroll_px = bottom + 8 - lay->band_h;
  clamp_scroll(ui, lay);
}

int dp_settings_ui_scroll_pixels(dp_settings_ui *ui, int dy) {
  if (!ui || ui->flow_active || dy == 0) return 0;
  settings_layout lay;
  compute_layout(ui, &lay);
  int was = ui->scroll_px;
  ui->scroll_px += dy;
  clamp_scroll(ui, &lay);
  return ui->scroll_px != was;
}

int dp_settings_ui_scroll_wheel(dp_settings_ui *ui, int wheel_y) {
  if (!ui || ui->flow_active || wheel_y == 0) return 0;
  return dp_settings_ui_scroll_pixels(ui, (wheel_y < 0 ? 1 : -1) * WHEEL_STEP);
}

/* ---- the controls, at the site's measures ---- */

/* a line of text in a line box `line` high whose top is `y`, where the site's would stand */
static int text_y(int y, int line, dp_font_style style) {
  return y + dp_font_line_top(style, line);
}

/* .seg: its labels' widths, each 12px either side of its words, every one after the first with a 2px line before it */
static int seg_width(const char *const *labels, int count, int *widths, int value_idx) {
  int total = 0;
  for (int i = 0; i < count; i++) {
    int tw = dp_font_measure(DP_FONT_13_5, labels[i]);
    /* a value keeps the width of its longest, so its buttons stay where they are as it changes */
    if (i == value_idx) {
      int most = dp_font_measure(DP_FONT_13_5, "100%");
      if (tw < most) tw = most;
    }
    int lw = tw + 2 * SEG_PAD + (i > 0 ? 2 : 0);
    if (widths) widths[i] = lw;
    total += lw;
  }
  return total;
}

/*
 * A .seg whose box is at `x`,`y`, `w` wide, with its labels as wide as `widths` say. The checked one is on the sky,
 * the one under the pointer on the hover colour. `ink_idx` is a label drawn in ink though not checked (a value).
 * Fills `out_x`/`out_w` with the checked label's box, for focus.
 */
static void draw_seg(uint32_t *fb, int fw, int fh, int x, int y, const char *const *labels, int count,
                     const int *widths, int active, int ink_idx, int hover_idx, const dp_theme_palette *pal,
                     int *out_x, int *out_w) {
  int w = 0;
  for (int i = 0; i < count; i++) w += widths[i];
  dp_ui_draw_notched_box(fb, fw, fh, x, y, w, SEG_H, pal->paper, pal->line, 2);
  int lx = x;
  for (int i = 0; i < count; i++) {
    int lw = widths[i];
    int inner_x = lx + (i > 0 ? 2 : 0), inner_w = lw - (i > 0 ? 2 : 0);
    if (i > 0) dp_ui_fill_rect(fb, fw, fh, lx, y, 2, SEG_H, pal->line);
    uint32_t fg = pal->dim;
    if (i == active) {
      dp_ui_fill_rect(fb, fw, fh, inner_x, y, inner_w, SEG_H, pal->sky);
      fg = 0xFF38170Au;
      if (out_x) *out_x = lx;
      if (out_w) *out_w = lw;
    } else if (i == hover_idx) {
      dp_ui_fill_rect(fb, fw, fh, inner_x, y, inner_w, SEG_H, pal->hover);
      fg = pal->ink;
    } else if (i == ink_idx) {
      fg = pal->ink;
    }
    int tw = dp_font_measure(DP_FONT_13_5, labels[i]);
    /* text-align: center, a half pixel to the right as a browser rounds it */
    dp_font_draw(fb, fw, fh, inner_x + (inner_w - tw + 1) / 2, text_y(y + 6, 20, DP_FONT_13_5), DP_FONT_13_5, fg,
                 labels[i]);
    lx += lw;
  }
}

/* which label of a seg at `x` the point is over, or -1 */
static int seg_hit(int px, int py, int x, int y, const int *widths, int count) {
  if (py < y || py >= y + SEG_H) return -1;
  int lx = x;
  for (int i = 0; i < count; i++) {
    if (px >= lx && px < lx + widths[i]) return i;
    lx += widths[i];
  }
  return -1;
}

/* a .btn's box, 22px each side of its 15px words, at least 42 high */
static int btn_width(const char *label) {
  return dp_font_measure(DP_FONT_15, label) + 2 * BTN_PAD;
}

static void draw_btn(uint32_t *fb, int fw, int fh, int x, int y, int w, const char *label, int alt, int hover,
                     const dp_theme_palette *pal) {
  uint32_t bg, frame, fg;
  if (alt) {
    bg = hover ? pal->hover : 0u;
    frame = hover ? pal->sky : pal->line;
    fg = pal->ink;
  } else {
    bg = hover ? pal->act : pal->sky;
    frame = bg;
    fg = hover ? pal->on_act : 0xFF38170Au;
  }
  dp_ui_draw_notched_box(fb, fw, fh, x, y, w, BTN_H, bg, frame, 2);
  int tw = dp_font_measure(DP_FONT_15, label);
  dp_font_draw(fb, fw, fh, x + (w - tw) / 2, y + (BTN_H - dp_font_line_height(DP_FONT_15)) / 2, DP_FONT_15, fg, label);
}

/* ---- what each row says and holds ---- */

static const char *const THEME_LABS[3] = { "System", "Light", "Dark" };
static const char *const MOTION_LABS[2] = { "Full", "Calm" };
static const char *const TRANS_LABS[3] = { "Pixels", "Power", "Dive" };
static const char *const POSE_LABS[3] = { "Leap", "Jump", "Sleep" };
static const char *const COL_LABS[3] = { "Deep", "Soft", "Lagoon" };

typedef struct row_text {
  const char *label;
  char desc[192];
  const char *labels[3]; /* a seg's or a step's labels, or a button's word in [0] */
  char value[16];
  int count;
  int active;
  int on;
} row_text;

static void row_text_of(const dp_settings_ui *ui, const dp_settings_view *v, int box, row_text *t) {
  memset(t, 0, sizeof *t);
  t->active = -1;
  const char *srv = (v->server_url && v->server_url[0]) ? v->server_url : "https://dreamports.net";
  switch (focus_of_box(box)) {
    case ROW_MENU_SOUNDS: t->label = "Menu sounds"; t->on = v->menu_sounds; break;
    case ROW_THEME:
      t->label = "Appearance";
      memcpy(t->labels, THEME_LABS, sizeof THEME_LABS);
      t->count = 3;
      t->active = (ui->theme_pref == DP_THEME_LIGHT) ? 1 : ((ui->theme_pref == DP_THEME_DARK) ? 2 : 0);
      break;
    case ROW_MOTION:
      t->label = "Motion";
      memcpy(t->labels, MOTION_LABS, sizeof MOTION_LABS);
      t->count = 2;
      t->active = (v->motion == DP_MOTION_CALM) ? 1 : 0;
      break;
    case ROW_EARLY: t->label = "Early Dreamports"; t->on = v->early_dreamports; break;
    case ROW_TRANSITION:
      t->label = "Transition";
      memcpy(t->labels, TRANS_LABS, sizeof TRANS_LABS);
      t->count = 3;
      t->active = (v->transition == DP_TRANSITION_POWER) ? 1 : ((v->transition == DP_TRANSITION_DIVE) ? 2 : 0);
      break;
    case ROW_LOGO_POSE: t->label = "Logo"; break;
    case ROW_VOLUME: {
      float vol = isfinite(v->volume) ? v->volume : 1.0f;
      if (vol < 0.0f) vol = 0.0f;
      if (vol > 2.0f) vol = 2.0f;
      t->label = "Sound volume";
      snprintf(t->value, sizeof t->value, "%d%%", (int)(vol * 100.0f + 0.5f));
      break;
    }
    case ROW_MUTE: t->label = "Mute sound"; t->on = v->muted; break;
    case ROW_SCALE: t->label = "Integer pixel scaling"; t->on = v->integer_scale; break;
    case ROW_TOUCH_OPACITY: {
      int pct = v->touch_opacity;
      if (pct < 20) pct = 60;
      if (pct > 100) pct = 100;
      t->label = "Button opacity";
      snprintf(t->value, sizeof t->value, "%d%%", pct);
      break;
    }
    case ROW_CONTROLS: t->label = "Controls"; t->labels[0] = "Customize"; break;
    case ROW_EXPORT:
      t->label = "Export profile";
      t->labels[0] = "Export";
      snprintf(t->desc, sizeof t->desc, "%u save%s, %u troph%s", (unsigned)v->save_count,
               v->save_count == 1u ? "" : "s", (unsigned)v->achievement_count,
               v->achievement_count == 1u ? "y" : "ies");
      break;
    case ROW_IMPORT: t->label = "Import profile"; t->labels[0] = "Import"; break;
    case ROW_SYNC_TOGGLE:
      t->label = "Sync achievements";
      t->on = v->sync_enabled;
      if (v->signed_in && v->player_name && v->player_name[0]) {
        snprintf(t->desc, sizeof t->desc, "Signed in as %.40s on %.96s", v->player_name, srv);
      } else {
        snprintf(t->desc, sizeof t->desc, "Not signed in");
      }
      break;
    case ROW_SERVER:
      t->label = "Server address";
      t->labels[0] = strcmp(srv, "https://dreamports.net") == 0 ? "Default" : "Reset";
      snprintf(t->desc, sizeof t->desc, "%.160s", srv);
      break;
    case ROW_SIGN_IN_BROWSER:
      t->label = "Sign in (browser)";
      t->labels[0] = v->signed_in ? "Reconnect" : "Open browser";
      break;
    case ROW_SIGN_IN_CODE: t->label = "Sign in with code"; t->labels[0] = "Get code"; break;
    case ROW_SYNC_NOW:
      t->label = "Sync now";
      t->labels[0] = v->signed_in ? "Sync now" : "Sign in";
      break;
    case ROW_SIGN_OUT:
      t->label = "Sign out";
      t->labels[0] = v->signed_in ? "Sign out" : "Signed out";
      break;
    default: t->label = ""; break;
  }
  if (box_kind(box) == KIND_STEP) {
    t->labels[0] = "-";
    t->labels[1] = t->value;
    t->labels[2] = "+";
    t->count = 3;
  }
}

/*
 * The logo's choices' three columns (.set-picks .seg: repeat(3, 1fr)), `w` between them: one width each, but a
 * column whose word and padding need more than that keeps what it needs and the others share the rest, as a
 * browser's grid does. Each of the two lays its own out.
 */
static void pick_columns(int w, const char *const *labels, int *widths) {
  int need[3];
  for (int i = 0; i < 3; i++) need[i] = dp_font_measure(DP_FONT_13_5, labels[i]) + 2 * SEG_PAD + (i > 0 ? 2 : 0);
  int fixed[3] = { 0, 0, 0 };
  for (int round = 0; round < 3; round++) {
    int left = w, n = 0;
    for (int i = 0; i < 3; i++) {
      if (fixed[i]) left -= need[i];
      else n++;
    }
    if (!n) break;
    int grew = 0;
    for (int i = 0; i < 3; i++) {
      if (!fixed[i] && need[i] * n > left) {
        fixed[i] = 1;
        grew = 1;
      }
    }
    if (grew) continue;
    int k = 0;
    for (int i = 0; i < 3; i++) {
      if (fixed[i]) {
        widths[i] = need[i];
      } else {
        widths[i] = ((k + 1) * left) / n - (k * left) / n;
        k++;
      }
    }
    return;
  }
  for (int i = 0; i < 3; i++) widths[i] = need[i];
}

/* Where a row's control is, in the page before it moves: its box, without its frame or margin. */
typedef struct row_control {
  int x, y, w, h;
  int widths[3];
  /* the logo's row: its mark and its two choices */
  int mark_x, mark_y;
  int pose_x, pose_y, col_x, col_y;
  int pose_widths[3], col_widths[3];
} row_control;

static void row_control_of(const settings_layout *lay, int box, const row_text *t, row_control *c) {
  memset(c, 0, sizeof *c);
  const set_box *sb = &lay->box[box];
  int kind = box_kind(box);
  int mid = sb->y + lay->row_pad + sb->content_h / 2;
  switch (kind) {
    case KIND_SWITCH:
      /* .card-settings .switch: its right edge 2px past the row's, so its frame ends where a choice's does */
      c->w = SWITCH_W;
      c->h = SWITCH_H;
      c->x = lay->content_r + 2 - SWITCH_W;
      c->y = mid - SWITCH_H / 2;
      break;
    case KIND_SEG:
    case KIND_STEP:
      c->w = seg_width(t->labels, t->count, c->widths, kind == KIND_STEP ? 1 : -1);
      c->h = SEG_H;
      c->x = lay->content_r - 2 - c->w;
      c->y = mid - SEG_H / 2;
      break;
    case KIND_BTN:
    case KIND_BTN_ALT:
      c->w = btn_width(t->labels[0] ? t->labels[0] : "");
      c->h = BTN_H;
      c->x = lay->content_r - 2 - c->w;
      c->y = mid - BTN_H / 2;
      break;
    case KIND_LOGO: {
      int inner_l = lay->content_x, inner_r = lay->content_r;
      int y = sb->y + lay->row_pad + LABEL_LINE + 14;
      c->mark_x = inner_l + (inner_r - inner_l - MARK_SZ) / 2;
      c->mark_y = y + lay->mark_margin;
      y += MARK_SZ + 2 * lay->mark_margin + 14;
      int pw = PICK_W;
      if (pw > inner_r - inner_l - 4) pw = inner_r - inner_l - 4;
      pick_columns(pw, POSE_LABS, c->pose_widths);
      pick_columns(pw, COL_LABS, c->col_widths);
      if (lay->picks_stacked) {
        c->pose_x = c->col_x = inner_l + (inner_r - inner_l - pw) / 2;
        c->pose_y = y + 2;
        c->col_y = y + SEG_H + 4 + 8 + 2;
      } else {
        int total = 2 * (pw + 4) + 12;
        int left = inner_l + (inner_r - inner_l - total) / 2;
        c->pose_x = left + 2;
        c->col_x = left + pw + 4 + 12 + 2;
        c->pose_y = c->col_y = y + 2;
      }
      c->w = pw;
      c->h = SEG_H;
      break;
    }
  }
}

static void render_flow_card(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  const dp_settings_view *v,
  uint32_t *fb,
  int fw,
  int fh,
  int oy
) {
  int fy = lay->flow_y + oy;
  dp_ui_draw_notched_box(fb, fw, fh, lay->list_x, fy, lay->list_w, lay->flow_h, pal->paper, pal->line, 2);
  int tx = lay->content_x;
  int mw = lay->content_r - lay->content_x;
  int cy = fy + 20;

  if (v->flow_kind == 1) {
    dp_font_draw_clipped(fb, fw, fh, tx, cy, mw, DP_FONT_24, pal->ink, "Waiting for browser sign-in");
    cy += TITLE_LINE + 10;
    dp_font_draw_wrapped(fb, fw, fh, tx, cy, mw, 2, 4, DP_FONT_15, pal->dim,
                         "Approve this app in your browser, then return here.");
    cy += 48;
    if (v->server_url && v->server_url[0]) {
      char srv_line[128];
      snprintf(srv_line, sizeof srv_line, "Server: %.96s", v->server_url);
      dp_font_draw_clipped(fb, fw, fh, tx, cy, mw, DP_FONT_13_5, pal->dim, srv_line);
    }
  } else {
    dp_font_draw_clipped(fb, fw, fh, tx, cy, mw, DP_FONT_24, pal->ink, "Sign in with device code");
    cy += TITLE_LINE + 8;
    if (v->flow_url && v->flow_url[0]) {
      char url_line[160];
      snprintf(url_line, sizeof url_line, "Open: %.110s", v->flow_url);
      dp_font_draw_clipped(fb, fw, fh, tx, cy, mw, DP_FONT_13_5, pal->dim, url_line);
      cy += NOTE_LINE + 8;
    }
    if (v->flow_code && v->flow_code[0]) {
      int bw = 280;
      if (bw > mw) bw = mw;
      int bx = lay->x0 + (lay->cw - bw) / 2;
      int bh = 48;
      dp_ui_draw_notched_box(fb, fw, fh, bx, cy, bw, bh, pal->hover, pal->line, 2);
      int cw = dp_font_measure(DP_FONT_24, v->flow_code);
      int cx = bx + (bw - cw) / 2;
      if (cx < bx + 8) cx = bx + 8;
      dp_font_draw_clipped(fb, fw, fh, cx, cy + (bh - dp_font_line_height(DP_FONT_24)) / 2, bw - 16, DP_FONT_24,
                           pal->ink, v->flow_code);
      cy += bh + 12;
    }
    dp_font_draw_clipped(fb, fw, fh, tx, cy, mw, DP_FONT_13_5, pal->dim,
                         "Checking automatically until you allow or cancel...");
  }

  int hov = point_in_box(ui->hover_x, ui->hover_y - lay->band_y, lay->cancel_x, lay->cancel_y + oy, lay->cancel_w,
                         lay->cancel_h);
  draw_btn(fb, fw, fh, lay->cancel_x, lay->cancel_y + oy, lay->cancel_w, "Cancel", 0, hov, pal);
}

void dp_settings_ui_render(
  dp_settings_ui *ui,
  const dp_settings_view *view,
  dp_frame *out_frame
) {
  if (!ui) return;
  int W = 0, H = 0;
  uint32_t *fb = settings_fb(ui, &W, &H);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  dp_settings_view def_view;
  memset(&def_view, 0, sizeof def_view);
  def_view.volume = 1.0f;
  def_view.touch_opacity = 60;
  const dp_settings_view *v = view ? view : &def_view;
  ui->flow_active = (v->flow_kind != 0) ? 1 : 0;
  ui->last_pad = v->pad_connected ? 1 : 0;
  ui->input_mode = v->input_mode;

  settings_layout lay;
  compute_layout(ui, &lay);
  if (ui->flow_active) ui->scroll_px = 0;
  clamp_scroll(ui, &lay);

  /* the page, drawn in its room between the bars, so what moves past them is cut where they start */
  uint32_t *band = fb + (size_t)lay.band_y * (size_t)W;
  int BH = lay.band_h;
  if (lay.band_y + BH > H) BH = H - lay.band_y;
  int oy = -ui->scroll_px;
  int hx = ui->hover_x;
  int hy = (ui->hover_y >= lay.band_y && ui->hover_y < lay.band_y + BH) ? ui->hover_y - lay.band_y - oy : -100000;
  uint32_t focus_col = pal->blue;
  int show_focus_ring = ui->keyed;

  /* .card-title */
  dp_font_draw(band, W, BH, lay.x0, text_y(lay.title_y + oy, TITLE_LINE, DP_FONT_24), DP_FONT_24, pal->ink,
               "Settings");

  if (ui->flow_active) {
    render_flow_card(ui, &lay, pal, v, band, W, BH, oy);
  } else {
    /* .set-list: one box, a line between its rows */
    dp_ui_draw_notched_box(band, W, BH, lay.list_x, lay.list_y + oy, lay.list_w, lay.list_h, pal->paper, pal->line, 2);
    for (int b = 0; b < BOX_COUNT; b++) {
      const set_box *sb = &lay.box[b];
      if (sb->y + sb->h + oy < 0 || sb->y + oy > BH) continue;
      if (b > 0) dp_ui_fill_rect(band, W, BH, lay.list_x, sb->y - 2 + oy, lay.list_w, 2, pal->line);
      int kind = box_kind(b);
      row_text t;
      row_text_of(ui, v, b, &t);
      row_control c;
      row_control_of(&lay, b, &t, &c);
      int focus_here = box_of(ui->focus) == b;

      if (kind == KIND_LOGO) {
        dp_font_draw(band, W, BH, lay.content_x, text_y(sb->y + lay.row_pad + oy, LABEL_LINE, DP_FONT_15), DP_FONT_15,
                     pal->ink, t.label);
        dp_mark_draw(band, W, BH, c.mark_x, c.mark_y + oy, MARK_SZ, v->logo_pose, v->logo_colour, ui->theme_mode, 0);
        int pi = (v->logo_pose == DP_LOGO_POSE_JUMP) ? 1 : ((v->logo_pose == DP_LOGO_POSE_SLEEP) ? 2 : 0);
        int ci = (v->logo_colour == DP_LOGO_COLOUR_SOFT) ? 1 : ((v->logo_colour == DP_LOGO_COLOUR_LAGOON) ? 2 : 0);
        int ax = 0, aw = 0;
        draw_seg(band, W, BH, c.pose_x, c.pose_y + oy, POSE_LABS, 3, c.pose_widths, pi, -1,
                 seg_hit(hx, hy, c.pose_x, c.pose_y, c.pose_widths, 3), pal, &ax, &aw);
        if (show_focus_ring && ui->focus == ROW_LOGO_POSE) {
          dp_ui_draw_outline(band, W, BH, ax, c.pose_y + oy, aw, SEG_H, 2, 2, focus_col);
        }
        draw_seg(band, W, BH, c.col_x, c.col_y + oy, COL_LABS, 3, c.col_widths, ci, -1,
                 seg_hit(hx, hy, c.col_x, c.col_y, c.col_widths, 3), pal, &ax, &aw);
        if (show_focus_ring && ui->focus == ROW_LOGO_COLOUR) {
          dp_ui_draw_outline(band, W, BH, ax, c.col_y + oy, aw, SEG_H, 2, 2, focus_col);
        }
        continue;
      }

      /* the name, and under it what changes, in the middle of the row's height */
      int text_h = LABEL_LINE + (t.desc[0] ? DESC_GAP + DESC_LINE : 0);
      int ty = sb->y + lay.row_pad + (sb->content_h - text_h) / 2 + oy;
      int name_w = c.x - 18 - lay.content_x;
      dp_font_draw_clipped(band, W, BH, lay.content_x, text_y(ty, LABEL_LINE, DP_FONT_15), name_w, DP_FONT_15, pal->ink,
                           t.label);
      if (t.desc[0]) {
        dp_font_draw_clipped(band, W, BH, lay.content_x, text_y(ty + LABEL_LINE + DESC_GAP, DESC_LINE, DP_FONT_13_5),
                             name_w, DP_FONT_13_5, pal->dim, t.desc);
      }

      int over = point_in_box(hx, hy, c.x, c.y, c.w, c.h);
      if (kind == KIND_SWITCH) {
        /* .switch-track sits in the button's 2px and 6px of padding; the knob turns to ink under the pointer */
        dp_ui_draw_switch(band, W, BH, c.x + 2, c.y + oy + 6, t.on, pal);
        if (over && !t.on) dp_ui_fill_rect(band, W, BH, c.x + 2 + 4, c.y + oy + 6 + 4, 12, 12, pal->ink);
        if (show_focus_ring && focus_here) dp_ui_draw_outline(band, W, BH, c.x, c.y + oy, c.w, c.h, 4, 2, focus_col);
      } else if (kind == KIND_SEG) {
        int ax = 0, aw = 0;
        draw_seg(band, W, BH, c.x, c.y + oy, t.labels, t.count, c.widths, t.active, -1,
                 seg_hit(hx, hy, c.x, c.y, c.widths, t.count), pal, &ax, &aw);
        if (show_focus_ring && focus_here) dp_ui_draw_outline(band, W, BH, ax, c.y + oy, aw, SEG_H, 2, 2, focus_col);
      } else if (kind == KIND_STEP) {
        int hit = seg_hit(hx, hy, c.x, c.y, c.widths, 3);
        draw_seg(band, W, BH, c.x, c.y + oy, t.labels, 3, c.widths, -1, 1, hit == 1 ? -1 : hit, pal, NULL, NULL);
        if (show_focus_ring && focus_here) dp_ui_draw_outline(band, W, BH, c.x, c.y + oy, c.w, SEG_H, 2, 2, focus_col);
      } else {
        draw_btn(band, W, BH, c.x, c.y + oy, c.w, t.labels[0] ? t.labels[0] : "", kind == KIND_BTN_ALT, over, pal);
        if (show_focus_ring && focus_here) dp_ui_draw_outline(band, W, BH, c.x, c.y + oy, c.w, BTN_H, 4, 2, focus_col);
      }
    }

    /* .card-note, then .card-links with Forget my choices */
    if (ui->note[0]) {
      dp_font_draw_clipped(band, W, BH, lay.x0 + 2, text_y(lay.note_y + oy, NOTE_LINE, DP_FONT_13_5), lay.cw - 4,
                           DP_FONT_13_5, ui->note_is_error ? pal->err : pal->ok, ui->note);
    } else {
      dp_font_draw_clipped(band, W, BH, lay.x0 + 2, text_y(lay.note_y + oy, NOTE_LINE, DP_FONT_13_5), lay.cw - 4,
                           DP_FONT_13_5, pal->dim, "What you change here stays in this profile.");
    }
    const char *forget = "Forget my choices";
    int fw_ = dp_font_measure(DP_FONT_13_5, forget);
    int fy = text_y(lay.links_y + oy, NOTE_LINE, DP_FONT_13_5);
    dp_font_draw(band, W, BH, lay.x0 + 2, fy, DP_FONT_13_5, pal->blue, forget);
    /* .linkish: underlined 3px under the words */
    dp_ui_fill_rect(band, W, BH, lay.x0 + 2, fy + dp_font_line_height(DP_FONT_13_5) + 1, fw_, 1, pal->blue);
    if (show_focus_ring && ui->focus == ROW_FORGET) {
      dp_ui_draw_outline(band, W, BH, lay.x0 + 2, lay.links_y + oy + 2, fw_, NOTE_LINE - 4, 4, 2, focus_col);
    }
  }

  /* a .dpprofile held over the window */
  if (v->drag_hover) {
    int dy = lay.title_y + TITLE_LINE + 1 + oy;
    dp_ui_draw_notched_box(band, W, BH, lay.x0 + 2, dy, lay.cw - 4, 18, pal->hover, pal->blue, 2);
    dp_font_draw_clipped(band, W, BH, lay.x0 + 10, dy + (18 - dp_font_line_height(DP_FONT_11_5)) / 2, lay.cw - 20,
                         DP_FONT_11_5, pal->ink, "Drop .dpprofile file to import saves, settings, controls, and trophies");
  }

  /* the top bar's corners: the logo, and the sound's button */
  dp_mark_draw(fb, W, H, 20, (lay.top_h - 26) / 2, 26, v->logo_pose, v->logo_colour, ui->theme_mode, 1);
  dp_ui_draw_status_for(fb, W, H, &lay.status, lay.top_h, v->menu_sounds,
                        point_in_box(ui->hover_x, ui->hover_y, lay.status.x, lay.status.y, lay.status.w, lay.status.h),
                        ui->input_mode, pal);

  /* Back, in the bar along the bottom */
  if (!ui->flow_active) {
    int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
    dp_ui_draw_corner_for(fb, W, H, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h,
                          DP_HINT_BACK, ui->input_mode, DP_ICON_BACK, pal->ink, back_hov, pal->line, pal);
    if (show_focus_ring && ui->focus == ROW_BACK) {
      dp_ui_draw_outline(fb, W, H, lay.back_x + 2, lay.corner_y + 2, lay.back_w - 4, lay.corner_h - 4, 4, 2, focus_col);
    }
  }

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = W;
    out_frame->height = H;
    out_frame->stride_pixels = W;
  }
}

static int action_for_row(int row, int delta) {
  switch (row) {
    case ROW_MENU_SOUNDS: return DP_SETTINGS_ACT_MENU_SOUNDS_TOGGLE;
    case ROW_THEME: return DP_SETTINGS_ACT_THEME;
    case ROW_MOTION: return DP_SETTINGS_ACT_MOTION_TOGGLE;
    case ROW_EARLY: return DP_SETTINGS_ACT_EARLY_TOGGLE;
    case ROW_TRANSITION: return delta < 0 ? DP_SETTINGS_ACT_TRANSITION_PREV : DP_SETTINGS_ACT_TRANSITION_NEXT;
    case ROW_LOGO_POSE: return delta < 0 ? DP_SETTINGS_ACT_POSE_PREV : DP_SETTINGS_ACT_POSE_NEXT;
    case ROW_LOGO_COLOUR: return delta < 0 ? DP_SETTINGS_ACT_COLOUR_PREV : DP_SETTINGS_ACT_COLOUR_NEXT;
    case ROW_FORGET: return DP_SETTINGS_ACT_FORGET_CHOICES;
    case ROW_VOLUME: return delta < 0 ? DP_SETTINGS_ACT_VOLUME_DOWN : DP_SETTINGS_ACT_VOLUME_UP;
    case ROW_MUTE: return DP_SETTINGS_ACT_MUTE_TOGGLE;
    case ROW_SCALE: return DP_SETTINGS_ACT_SCALE_TOGGLE;
    case ROW_CONTROLS: return DP_SETTINGS_ACT_CONTROLS;
    case ROW_EXPORT: return DP_SETTINGS_ACT_EXPORT;
    case ROW_IMPORT: return DP_SETTINGS_ACT_IMPORT;
    case ROW_SYNC_TOGGLE: return DP_SETTINGS_ACT_SYNC_TOGGLE;
    case ROW_SERVER: return DP_SETTINGS_ACT_SERVER_RESET;
    case ROW_SIGN_IN_BROWSER: return DP_SETTINGS_ACT_SIGN_IN_BROWSER;
    case ROW_SIGN_IN_CODE: return DP_SETTINGS_ACT_SIGN_IN_CODE;
    case ROW_SYNC_NOW: return DP_SETTINGS_ACT_SYNC_NOW;
    case ROW_SIGN_OUT: return DP_SETTINGS_ACT_SIGN_OUT;
    case ROW_TOUCH_OPACITY: return delta < 0 ? DP_SETTINGS_ACT_TOUCH_OPACITY_DOWN : DP_SETTINGS_ACT_TOUCH_OPACITY_UP;
    case ROW_BACK: return DP_SETTINGS_ACT_BACK;
    default: return DP_SETTINGS_ACT_NONE;
  }
}

static int row_accepts_lr(int row) {
  return row == ROW_MENU_SOUNDS || row == ROW_THEME || row == ROW_MOTION || row == ROW_EARLY ||
         row == ROW_TRANSITION || row == ROW_LOGO_POSE || row == ROW_LOGO_COLOUR ||
         row == ROW_VOLUME || row == ROW_MUTE || row == ROW_SCALE || row == ROW_SYNC_TOGGLE ||
         row == ROW_TOUCH_OPACITY;
}

/*
 * What the pointer is over: a focus stop (or -1), and the action a click there takes. In the logo's row only its
 * two choices are; anywhere else in a row is that row's setting, as before.
 */
static int pointer_target(const dp_settings_ui *ui, const settings_layout *lay, int mx, int my, int *out_click) {
  *out_click = DP_SETTINGS_ACT_NONE;
  if (point_in_box(mx, my, lay->back_x, lay->corner_y, lay->back_w, lay->corner_h)) {
    *out_click = DP_SETTINGS_ACT_BACK;
    return ROW_BACK;
  }
  if (point_in_box(mx, my, lay->status.x, lay->status.y, lay->status.w, lay->status.h)) {
    *out_click = DP_SETTINGS_ACT_MENU_SOUNDS_TOGGLE;
    return -1;
  }
  if (my < lay->band_y || my >= lay->band_y + lay->band_h) return -1;
  int py = my - lay->band_y + ui->scroll_px;
  int fw = dp_font_measure(DP_FONT_13_5, "Forget my choices");
  if (point_in_box(mx, py, lay->x0 + 2, lay->links_y, fw, NOTE_LINE)) {
    *out_click = DP_SETTINGS_ACT_FORGET_CHOICES;
    return ROW_FORGET;
  }
  for (int b = 0; b < BOX_COUNT; b++) {
    const set_box *sb = &lay->box[b];
    if (!point_in_box(mx, py, lay->list_x, sb->y, lay->list_w, sb->h)) continue;
    int row = focus_of_box(b);
    int kind = box_kind(b);
    if (kind == KIND_LOGO) {
      row_text t;
      memset(&t, 0, sizeof t);
      row_control c;
      row_control_of(lay, b, &t, &c);
      if (seg_hit(mx, py, c.pose_x, c.pose_y, c.pose_widths, 3) >= 0) {
        *out_click = DP_SETTINGS_ACT_POSE_NEXT;
        return ROW_LOGO_POSE;
      }
      if (seg_hit(mx, py, c.col_x, c.col_y, c.col_widths, 3) >= 0) {
        *out_click = DP_SETTINGS_ACT_COLOUR_NEXT;
        return ROW_LOGO_COLOUR;
      }
      return ui->focus == ROW_LOGO_COLOUR ? ROW_LOGO_COLOUR : ROW_LOGO_POSE;
    }
    if (kind == KIND_STEP) {
      row_text t;
      dp_settings_view none;
      memset(&none, 0, sizeof none);
      none.volume = 1.0f;
      none.touch_opacity = 100;
      row_text_of(ui, &none, b, &t);
      row_control c;
      row_control_of(lay, b, &t, &c);
      *out_click = action_for_row(row, seg_hit(mx, py, c.x, c.y, c.widths, 3) == 0 ? -1 : 1);
      return row;
    }
    *out_click = action_for_row(row, 1);
    return row;
  }
  return -1;
}

int dp_settings_ui_step_input(
  dp_settings_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_SETTINGS_ACT_NONE;
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  if (ui_keys) ui->keyed = 1;

  settings_layout lay;
  compute_layout(ui, &lay);

  if (ui->flow_active) {
    int cy = lay.band_y + lay.cancel_y - ui->scroll_px;
    if ((ui_keys & (DP_UI_BACK | DP_UI_ACTIVATE)) ||
        (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.cancel_x, cy, lay.cancel_w, lay.cancel_h))) {
      return DP_SETTINGS_ACT_FLOW_CANCEL;
    }
    return DP_SETTINGS_ACT_NONE;
  }

  if (ui_keys & DP_UI_BACK) return DP_SETTINGS_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_SETTINGS_ACT_THEME;
  if (ui_keys & DP_UI_SOUND) return DP_SETTINGS_ACT_MENU_SOUNDS_TOGGLE;

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if ((mouse_moved || mouse_clicked) && mouse_x >= 0 && mouse_y >= 0) {
    int click = DP_SETTINGS_ACT_NONE;
    int target = pointer_target(ui, &lay, mouse_x, mouse_y, &click);
    if (target >= 0) ui->focus = target;
    if (mouse_clicked && click != DP_SETTINGS_ACT_NONE) return click;
  }

  if (ui_keys & DP_UI_UP) {
    ui->focus = (ui->focus + SETTINGS_FOCUS_COUNT - 1) % SETTINGS_FOCUS_COUNT;
    show_focus(ui, &lay);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->focus = (ui->focus + 1) % SETTINGS_FOCUS_COUNT;
    show_focus(ui, &lay);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_LEFT) {
    if (row_accepts_lr(ui->focus)) return action_for_row(ui->focus, -1);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_RIGHT) {
    if (row_accepts_lr(ui->focus)) return action_for_row(ui->focus, 1);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_ACTIVATE) {
    return action_for_row(ui->focus, 1);
  }

  return DP_SETTINGS_ACT_NONE;
}
