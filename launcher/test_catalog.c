/*
 * Standalone unit and integration tests for launcher/catalog.c and launcher/catalog_ui.c.
 * Zero SDL3 dependencies; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#include "catalog.h"
#include "catalog_ui.h"
#include "verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fail_msg(const char *msg) {
  fprintf(stderr, "FAIL: %s\n", msg);
  exit(1);
}

#define CHECK(cond, msg) do { if (!(cond)) fail_msg(msg); } while (0)

static void test_entry_parser(void) {
  /* BOM + CRLF + nested ownCopy + glow + extras with sub-blocks + folded text */
  const char *sonic =
    "\xEF\xBB\xBF"
    "---\r\n"
    "# leading comment\r\n"
    "title: Sonic Advance Dreamport\r\n"
    "platform: Game Boy Advance\r\n"
    "year: 2001\r\n"
    "developer: Dimps, Sonic Team # studio\r\n"
    "publisher: Sega\r\n"
    "summary: >\r\n"
    "  Plays on your device.\r\n"
    "  No browser needed.\r\n"
    "needs: A Sonic Advance (USA) ROM (.gba)\r\n"
    "controls: [keyboard, controller, touch]\r\n"
    "ownCopy:\r\n"
    "  confirm: \"I own Sonic Advance\"\r\n"
    "extras:\r\n"
    "  - name: Widescreen\r\n"
    "    icon: aspect-ratio\r\n"
    "    text: See more of each act cleanly.\r\n"
    "    screen:\r\n"
    "      clip: /media/sonic-widescreen\r\n"
    "      still: /media/sonic-widescreen-still.webp\r\n"
    "  - name: Boost Mode\r\n"
    "    text: \"Break into an \\\"even faster\\\" run.\"\r\n"
    "    needs: Sonic Advance 2\r\n"
    "    icon: speed-fast\r\n"
    "lead: NahuelGenchi\r\n"
    "kit: gba\r\n"
    "issue: 146\r\n"
    "preview: https://preview.example/sonic\r\n"
    "facts:\r\n"
    "  - label: Article\r\n"
    "    href: https://nahuelgenchi.com/gaming/onsoku-advance/\r\n"
    "sources:\r\n"
    "  - name: mGBA window drawing\r\n"
    "    href: https://github.com/mgba-emu/mgba\r\n"
    "    license: MPL-2.0\r\n"
    "    use: code\r\n"
    "glow: '#8fd1ff'\r\n"
    "---\r\n"
    "## Notes\r\n"
    "Body text kept.\r\n";

  dp_entry_meta *mp = (dp_entry_meta *)calloc(1u, sizeof *mp);
  CHECK(mp != NULL, "alloc entry_meta");
  CHECK(dp_entry_parse_text(sonic, strlen(sonic), mp), "parse valid Sonic entry");
  CHECK(mp->has_frontmatter == 1, "has_frontmatter");
  CHECK(strcmp(mp->title, "Sonic Advance Dreamport") == 0, "title");
  CHECK(strcmp(mp->platform, "Game Boy Advance") == 0, "platform");
  CHECK(strcmp(mp->year, "2001") == 0, "year");
  CHECK(strcmp(mp->developer, "Dimps, Sonic Team") == 0, "developer inline comment stripped");
  CHECK(strcmp(mp->publisher, "Sega") == 0, "publisher");
  CHECK(strcmp(mp->summary, "Plays on your device. No browser needed.") == 0, "folded summary");
  CHECK(strcmp(mp->needs, "A Sonic Advance (USA) ROM (.gba)") == 0, "needs");
  CHECK(strcmp(mp->own_copy_confirm, "I own Sonic Advance") == 0, "ownCopy.confirm");
  CHECK(strcmp(mp->lead, "NahuelGenchi") == 0, "lead");
  CHECK(strcmp(mp->kit, "gba") == 0, "kit");
  CHECK(mp->issue == 146, "issue");
  CHECK(strcmp(mp->preview, "https://preview.example/sonic") == 0, "preview");
  CHECK(mp->fact_count == 1u && strcmp(mp->facts[0].label, "Article") == 0 &&
        strcmp(mp->facts[0].href, "https://nahuelgenchi.com/gaming/onsoku-advance/") == 0, "parsed entry facts");
  CHECK(mp->source_count == 1u && strcmp(mp->sources[0].name, "mGBA window drawing") == 0 &&
        strcmp(mp->sources[0].license, "MPL-2.0") == 0 && strcmp(mp->sources[0].use, "code") == 0, "parsed entry sources");
  CHECK(strstr(mp->body, "Body text kept.") != NULL, "parsed markdown body");
  CHECK(mp->has_glow == 1, "has_glow");
  CHECK(mp->glow_rgba == 0xFFFFD18Fu, "glow RGBA little-endian match");
  CHECK(mp->extra_count == 2u, "parsed 2 extras ignoring screen sub-block");
  CHECK(strcmp(mp->extras[0].name, "Widescreen") == 0, "extra 0 name");
  CHECK(strcmp(mp->extras[0].text, "See more of each act cleanly.") == 0, "extra 0 text");
  CHECK(strcmp(mp->extras[1].name, "Boost Mode") == 0, "extra 1 name");
  CHECK(strcmp(mp->extras[1].text, "Break into an \"even faster\" run.") == 0, "extra 1 escaped quotes");
  CHECK(strcmp(mp->extras[1].needs, "Sonic Advance 2") == 0, "extra 1 needs");
  CHECK(strcmp(mp->extras[0].icon, "aspect-ratio") == 0, "extra 0 icon");
  CHECK(strcmp(mp->extras[1].icon, "speed-fast") == 0, "extra 1 icon after its needs");
  CHECK(strcmp(mp->extras[0].clip, "/media/sonic-widescreen") == 0, "extra 0's own recording");
  CHECK(strcmp(mp->extras[0].still, "/media/sonic-widescreen-still.webp") == 0, "extra 0's own still");
  CHECK(!mp->extras[1].clip[0] && !mp->extras[1].still[0], "extra 1 has no capture of its own");
  CHECK(strcmp(mp->extras[1].needs, "Sonic Advance 2") == 0, "the screen block doesn't swallow the next extra");
  CHECK(mp->controls == (DP_CONTROLS_KEYBOARD | DP_CONTROLS_CONTROLLER | DP_CONTROLS_TOUCH), "controls list");

  /* Single quotes + short hex #RGB glow + literal block */
  const char *sq =
    "---\n"
    "title: 'Ghosts''n Goblins'\n"
    "summary: |\n"
    "  Classic\n"
    "  NES\n"
    "glow: #abc\n"
    "...\n";
  CHECK(dp_entry_parse_text(sq, strlen(sq), mp), "parse single-quote and ... end");
  CHECK(strcmp(mp->title, "Ghosts'n Goblins") == 0, "single quote '' unescape");
  CHECK(strcmp(mp->summary, "Classic NES") == 0, "literal summary collapsed cleanly");
  CHECK(mp->has_glow && mp->glow_rgba == 0xFFCCBBAAu, "3-digit hex #RGB");

  /* Malformed / unclosed / no frontmatter */
  const char *bad1 = "title: missing fences\n";
  const char *bad2 = "---\ntitle: unclosed\n";
  CHECK(!dp_entry_parse_text(bad1, strlen(bad1), mp), "reject missing opening fence");
  CHECK(!dp_entry_parse_text(bad2, strlen(bad2), mp), "reject missing closing fence");
  CHECK(!dp_entry_parse_text("", 0u, mp), "reject empty input");
  free(mp);

  /* Proof shortPercent formatting rules */
  char pct[32];
  dp_proof_format_percent(-1, 0, pct, sizeof pct); CHECK(strcmp(pct, "Not measured yet") == 0, "unmeasured title case");
  dp_proof_format_percent(-1, 1, pct, sizeof pct); CHECK(strcmp(pct, "not measured yet") == 0, "unmeasured lowercase");
  dp_proof_format_percent(0, 0, pct, sizeof pct); CHECK(strcmp(pct, "0%") == 0, "0%");
  dp_proof_format_percent(42, 0, pct, sizeof pct); CHECK(strcmp(pct, "<1%") == 0, "<1%");
  dp_proof_format_percent(9950, 0, pct, sizeof pct); CHECK(strcmp(pct, "99%") == 0, "99% cap below 100");
  dp_proof_format_percent(10000, 0, pct, sizeof pct); CHECK(strcmp(pct, "100%") == 0, "100%");
  CHECK(strcmp(dp_kit_display_name("gba"), "Game Boy Advance kit") == 0, "kit display name");

  /* Traversal protection in dp_catalog_find_entry */
  char out[512];
  CHECK(!dp_catalog_find_entry("../secret", "/tmp/x.so", "/tmp", out, sizeof out), "reject .. traversal");
  CHECK(!dp_catalog_find_entry("sub/game", "/tmp/x.so", "/tmp", out, sizeof out), "reject slash traversal");
  CHECK(!dp_catalog_find_entry("sub\\game", "/tmp/x.so", "/tmp", out, sizeof out), "reject backslash traversal");
}

static void test_catalog_scan_and_ui(
  const char *mod_dir,
  const char *entries_dir,
  const char *profile_dir
) {
  dp_profile prof;
  char err[256];
  dp_verify_policy vp;
  dp_verify_policy_default(&vp);
  vp.allow_unsigned = 1;
  dp_verify_set_global_policy(&vp);
  CHECK(dp_profile_init(&prof, profile_dir, 1, err, sizeof err), "profile init");
  CHECK(dp_profile_load_settings(&prof, err, sizeof err), "profile load");

  dp_catalog cat;
  dp_catalog_init(&cat);
  CHECK(dp_catalog_scan(&cat, mod_dir, entries_dir, &prof, prof.copies_path), "catalog scan");

  /* Expect 2 valid games sorted alphabetically by title, skipping ABI-mismatch and corrupt .so */
  CHECK(cat.warning_count >= 2u, "skipped ABI-mismatch and corrupt modules recorded as warnings");
  CHECK(cat.count == 2u, "2 valid games discovered");
  CHECK(strcmp(cat.games[0].game_id, "cat-beta") == 0, "game 0 fallback title 'Alpha Runner' sorts first");
  CHECK(cat.games[0].has_entry == 0, "cat-beta has no entry.md -> graceful fallback");
  CHECK(strcmp(cat.games[0].title, "Alpha Runner") == 0, "fallback title from module");

  const dp_catalog_game *sonic = &cat.games[1];
  CHECK(strcmp(sonic->game_id, "cat-sonic") == 0, "game 1 is cat-sonic");
  CHECK(sonic->has_entry == 1, "cat-sonic loaded entry.md");
  CHECK(strcmp(sonic->title, "Zeta Pinned Dreamport") == 0, "entry.md title overrides module title");
  CHECK(strcmp(sonic->platform, "Game Boy Advance") == 0, "entry.md platform");
  CHECK(strcmp(sonic->year, "2001") == 0, "entry.md year");
  CHECK(sonic->has_glow && sonic->glow_rgba == 0xFFFFD18Fu, "entry.md glow applied");

  /* Strict C-only extras rule: entry.md declared JS-only 'JS Magic', module declared ONLY 'palette' & 'boost' */
  CHECK(cat.games[1].extra_count == 2u, "JS-only extras excluded; only 2 C module extras shown");
  CHECK(strcmp(cat.games[1].extras[0].id, "palette") == 0, "C extra 0 is palette");
  CHECK(strcmp(cat.games[1].extras[1].id, "boost") == 0, "C extra 1 is boost");
  CHECK(strcmp(cat.games[1].extras[0].description, "Alt color enriched from entry.") == 0,
        "matching entry.md extra enriches empty C extra description");
  CHECK(cat.games[1].extras[0].available == 1, "palette available");
  CHECK(cat.games[1].extras[1].available == 0, "boost locked without optional bonus copy");

  /* Toggle locked extra -> refused cleanly */
  CHECK(!dp_catalog_toggle_extra(&cat.games[1], 1u, &prof, err, sizeof err), "locked extra refused");
  CHECK(strstr(err, "Bonus") != NULL, "locked error names missing optional copy");

  /* Toggle unlocked extra via catalog UI -> persisted in settings.tsv */
  dp_catalog_ui *ui = (dp_catalog_ui *)malloc(sizeof *ui);
  CHECK(ui != NULL, "alloc catalog_ui");
  dp_catalog_ui_init(ui, &cat);

  int out_idx = -1;
  /* the row starts with its systems, even with only one: Enter goes into it */
  CHECK(dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_ACTIVATE, -1, -1, 0, &out_idx) == DP_CATALOG_ACT_NONE, "into the system");
  CHECK(ui->in_system_view == 1 && ui->pane == DP_CATALOG_VIEW_ROW, "the system's games show");
  /* Select card 1 (DOWN), open its page (ACTIVATE): it opens on the box to tick, then Play, then extra 0 (palette),
     and pressing an extra switches it */
  CHECK(dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_DOWN, -1, -1, 0, &out_idx) == DP_CATALOG_ACT_NONE, "select zeta");
  CHECK(ui->selected == 1, "selected index 1");
  CHECK(dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_ACTIVATE, -1, -1, 0, &out_idx) == DP_CATALOG_ACT_NONE, "open inspect");
  CHECK(ui->detail_item == 0, "page opens on the box to tick");
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_DOWN, -1, -1, 0, &out_idx);
  CHECK(ui->detail_item == 1, "down lands on Play");
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_DOWN, -1, -1, 0, &out_idx);
  CHECK(ui->detail_item == 2 && ui->extra_sel == 0, "focused extra 0");
  CHECK(ui->keyed == 1, "a key shows the ring");
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_ACTIVATE, -1, -1, 0, &out_idx);
  CHECK(cat.games[1].extras[0].enabled == 1, "palette toggled ON in UI");
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_RIGHT, -1, -1, 0, &out_idx);
  CHECK(ui->detail_item == 3 && ui->extra_sel == 1, "right picks extra 1");
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_UP, -1, -1, 0, &out_idx);
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_UP, -1, -1, 0, &out_idx);
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_UP, -1, -1, 0, &out_idx);
  dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_UP, -1, -1, 0, &out_idx);
  CHECK(ui->detail_item == 0, "up stops at the box to tick");
  CHECK(dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_ACTIVATE, -1, -1, 0, &out_idx) == DP_CATALOG_ACT_COPIES,
        "the box to tick opens the copies");
  for (int i = 0; i < 20; i++) dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_DOWN, -1, -1, 0, &out_idx);
  CHECK(dp_catalog_ui_step_input(ui, &cat, &prof, DP_UI_ACTIVATE, -1, -1, 0, &out_idx) == DP_CATALOG_ACT_REPORT,
        "down stops at the last link, Report a problem");

  dp_frame frame;
  dp_catalog_ui_render(ui, &cat, &frame);
  CHECK(frame.width == DP_CATALOG_WIDTH && frame.height == DP_CATALOG_HEIGHT && frame.pixels != NULL, "rendered 640x400 frame");

  /* Error notes stay visible longer than routine status notes */
  dp_catalog_ui_set_note(ui, "Menu sounds: On", 0);
  CHECK(ui->note_is_error == 0 && ui->note_ms == 3200u, "info note keeps 3.2s lifetime");
  dp_catalog_ui_set_note(ui, "The game called CreatePauseMenu, which has no code in it yet", 1);
  CHECK(ui->note_is_error == 1 && ui->note_ms == 8000u, "error note uses 8s lifetime");
  dp_catalog_ui_tick(ui, &cat, 4000u);
  CHECK(ui->note[0] != '\0' && ui->note_ms == 4000u, "error note stays visible past 4s");
  dp_catalog_ui_tick(ui, &cat, 4000u);
  CHECK(ui->note[0] == '\0' && ui->note_ms == 0u, "error note clears after 8s");

  /* Re-scan fresh catalog from disk -> saved palette=1 preference restored */
  dp_catalog cat2;
  dp_catalog_init(&cat2);
  dp_profile prof2;
  CHECK(dp_profile_init(&prof2, profile_dir, 0, err, sizeof err), "reload profile");
  CHECK(dp_profile_load_settings(&prof2, err, sizeof err), "reload settings");
  CHECK(dp_catalog_scan(&cat2, mod_dir, entries_dir, &prof2, prof2.copies_path), "rescan");
  CHECK(cat2.games[1].extras[0].enabled == 1, "persisted palette toggle survives rescan");

  free(ui);
  dp_catalog_free(&cat2);
  dp_catalog_free(&cat);
}

/* The row's rules, as the site's: titles in its order, and a real capture in an entry. */
static void test_row_rules(void) {
  CHECK(dp_catalog_compare_titles("Sonic Advance Dreamport", "Sonic Advance 2 Dreamport") < 0, "a game comes before its sequels");
  CHECK(dp_catalog_compare_titles("Sonic Advance 2 Dreamport", "Sonic Advance 10 Dreamport") < 0, "2 comes before 10");
  CHECK(dp_catalog_compare_titles("mega man", "Mega Man") == 0, "capitals count for nothing");
  CHECK(dp_catalog_compare_titles("Sonic Battle Dreamport", "Sonic Battle") == 0, "the word Dreamport counts for nothing");
  CHECK(dp_catalog_compare_titles("Dreamport", "Dreamport") == 0, "a title of one word stays whole");
  CHECK(dp_catalog_compare_titles("The Sims Dreamport", "Sonic Battle Dreamport") > 0, "T comes after S");

  dp_entry_meta *meta = (dp_entry_meta *)calloc(1u, sizeof *meta);
  CHECK(meta != NULL, "alloc entry");
  const char *with = "---\ntitle: A\nscreen:\n  clip: /media/a\n---\n";
  CHECK(dp_entry_parse_text(with, strlen(with), meta) && meta->has_screen == 1, "an entry with a capture");
  CHECK(strcmp(meta->clip, "/media/a") == 0 && !meta->still[0], "its recording");
  const char *both = "---\ntitle: A\nscreen:\n  clip: /media/b\n  still: /media/b-still.webp\nshare: /media/b.png\n---\n";
  CHECK(dp_entry_parse_text(both, strlen(both), meta) && strcmp(meta->clip, "/media/b") == 0 &&
        strcmp(meta->still, "/media/b-still.webp") == 0, "its recording and still, and nothing after them");
  const char *without = "---\ntitle: A\n---\n";
  CHECK(dp_entry_parse_text(without, strlen(without), meta) && meta->has_screen == 0, "an entry without one");
  free(meta);
}

static void press(dp_catalog_ui *ui, dp_catalog *cat, uint32_t keys) {
  int idx = -1;
  CHECK(dp_catalog_ui_step_input(ui, cat, NULL, keys, -1, -1, 0, &idx) == DP_CATALOG_ACT_NONE, "a key in the row");
}

/* A game's proof read from its own folder, and what the row makes of it: `games_dir` holds proof-game, whose C version
 * has 10% of its code ported and whose main version has nothing left to do, and cat-sonic, with a capture and 10%. */
static void test_proof_and_row(const char *mod_dir, const char *games_dir, const char *profile_dir, const char *media_dir) {
  char path[2048];
  dp_proof proof;
  snprintf(path, sizeof path, "%s/proof-game", games_dir);
  CHECK(dp_proof_read(path, &proof) == 1 && proof.found == 1, "a proof is found");
  CHECK(proof.ported == 1000, "code ported is its C version's, without the function with a stop");
  CHECK(proof.done == 1, "its main version has nothing left to do");
  CHECK(proof.version_count == 2u && strcmp(proof.versions[0].language, "c") == 0 &&
        strcmp(proof.versions[1].language, "js") == 0, "versions ordered C then JavaScript");
  dp_proof_free(&proof);
  snprintf(path, sizeof path, "%s/cat-sonic", games_dir);
  CHECK(dp_proof_read(path, &proof) == 1 && proof.ported == 1000 && proof.done == 0, "a proof with code left to port");
  dp_proof_free(&proof);
  snprintf(path, sizeof path, "%s/no-such-game", games_dir);
  CHECK(dp_proof_read(path, &proof) == 0 && proof.found == 0, "no proof without the copy it is measured on");
  dp_proof_free(&proof);

  dp_profile prof;
  char err[256];
  dp_verify_policy vp;
  dp_verify_policy_default(&vp);
  vp.allow_unsigned = 1;
  dp_verify_set_global_policy(&vp);
  CHECK(dp_profile_init(&prof, profile_dir, 1, err, sizeof err), "profile init");
  dp_catalog cat;
  dp_catalog_init(&cat);
  CHECK(dp_catalog_scan(&cat, mod_dir, games_dir, &prof, prof.copies_path), "catalog scan");
  CHECK(cat.count == 2u, "2 games");
  const dp_catalog_game *beta = &cat.games[0], *sonic = &cat.games[1];
  CHECK(strcmp(sonic->game_id, "cat-sonic") == 0, "game 1 is cat-sonic");
  CHECK(beta->ported == -1 && beta->is_early == 0 && beta->is_making == 0, "a game with no proof is not early, nor in Make");
  CHECK(sonic->ported == 1000 && sonic->is_early == 1, "under half its code ported, a game is early");
  CHECK(sonic->is_making == 1, "with a capture and code left to port, a game is being made");

  dp_catalog_ui *ui = (dp_catalog_ui *)malloc(sizeof *ui);
  CHECK(ui != NULL, "alloc catalog_ui");
  dp_catalog_ui_init(ui, &cat);
  dp_frame frame;

  /* Dreamports: its one system first, then the one game that is not early */
  CHECK(ui->tab_idx == 0 && ui->in_system_view == 0, "the row starts with its systems");
  press(ui, &cat, DP_UI_ACTIVATE);
  CHECK(ui->in_system_view == 1 && ui->selected == 0, "into the system, on the game that is not early");
  press(ui, &cat, DP_UI_DOWN);
  CHECK(ui->selected == 0, "the early game is not in the row");
  press(ui, &cat, DP_UI_BACK);
  CHECK(ui->in_system_view == 0, "Back goes to the systems");

  /* with early ones shown, both are; test Home/End and edge bump sound */
  dp_catalog_ui_set_look(ui, DP_MOTION_CALM, 1, DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP);
  press(ui, &cat, DP_UI_ACTIVATE);
  press(ui, &cat, DP_UI_END);
  CHECK(ui->selected == 1 && ui->last_sound == DP_UI_SND_MOVE, "End jumps to last game");
  press(ui, &cat, DP_UI_RIGHT);
  CHECK(ui->selected == 1 && ui->last_sound == DP_UI_SND_EDGE, "bump at end plays edge sound");
  press(ui, &cat, DP_UI_HOME);
  CHECK(ui->selected == 0 && ui->last_sound == DP_UI_SND_MOVE, "Home jumps to first game");
  press(ui, &cat, DP_UI_BACK);
  dp_catalog_ui_set_look(ui, DP_MOTION_CALM, 0, DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP);

  /* Make: the game being made, early or not, switched with tab keys and directional filter sounds */
  press(ui, &cat, DP_UI_TAB_NEXT);
  CHECK(ui->tab_idx == 1 && ui->in_system_view == 0 && ui->last_sound == DP_UI_SND_FILTER_NEXT,
        "DP_UI_TAB_NEXT opens Make with rising filter sound");
  press(ui, &cat, DP_UI_ACTIVATE);
  CHECK(ui->in_system_view == 1 && ui->selected == 1, "Make holds the game being made");
  press(ui, &cat, DP_UI_UP);
  CHECK(ui->selected == 1, "and no other");
  dp_catalog_ui_render(ui, &cat, &frame);
  CHECK(frame.pixels != NULL, "Make draws");
  press(ui, &cat, DP_UI_BACK);
  press(ui, &cat, DP_UI_TAB_PREV);
  CHECK(ui->tab_idx == 0 && ui->last_sound == DP_UI_SND_FILTER_PREV,
        "DP_UI_TAB_PREV returns to Dreamports with falling filter sound");

  /* the chosen card wakes 150 ms after the row settles on it, its recording fading in over 180 ms with one pass of
     light, and a game's page plays it once its picture has landed (wakeRow(), play(), startShow() in launcher.ts) */
  if (media_dir) {
    dp_catalog_set_media_dir(&cat, media_dir);
    snprintf(cat.games[0].clip, sizeof cat.games[0].clip, "%s", "sonic-advance-2-dreamport");
    dp_catalog_ui_set_look(ui, DP_MOTION_FULL, 0, DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP);
    dp_catalog_ui_tick(ui, &cat, 16u); /* the menu's first look, on the systems: nothing to wake */
    CHECK(!ui->clip_now.video && ui->clip_want_game < 0, "a system's card has no recording");
    press(ui, &cat, DP_UI_ACTIVATE);
    CHECK(ui->in_system_view == 1 && ui->selected == 0, "into the system, on the game with a recording");
    int t = 0;
    while (!ui->clip_now.video && t < 1000) {
      dp_catalog_ui_tick(ui, &cat, 16u);
      t += 16;
    }
    CHECK(ui->clip_now.video && t >= 144 && t <= 176, "it wakes 150 ms after the row settles");
    CHECK(ui->clip_now.awake && ui->clip_now.scan_ms && ui->clip_now.level < 0.2f, "fading in, with its light");
    for (int i = 0; i < 12; i++) dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(ui->clip_now.level >= 1.0f && dp_video_current(ui->clip_now.video) >= 10, "shown in 180 ms, and playing");
    dp_catalog_ui_render(ui, &cat, &frame);
    CHECK(frame.pixels != NULL && ui->clip_now.rgba_frame >= 10, "its frame drawn on the card");

    /* its page: the row's recording flies with the picture, and the page's wakes over it once it lands */
    press(ui, &cat, DP_UI_ACTIVATE);
    CHECK(ui->pane == DP_CATALOG_VIEW_INSPECT, "the game's page opens");
    dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(ui->clip_held.video && ui->clip_held.level >= 1.0f && !ui->clip_held.page, "the row's recording goes along");
    CHECK(ui->clip_now.video && ui->clip_now.page && !ui->clip_now.awake, "the page's starts unseen");
    t = 16;
    while (!ui->clip_now.awake && t < 2000) {
      dp_catalog_ui_tick(ui, &cat, 16u);
      t += 16;
    }
    CHECK(ui->clip_now.awake && ui->clip_now.scan_ms && t >= 560 && t <= 592, "and wakes, with its light, as the picture lands");
    CHECK(ui->clip_held.video && ui->clip_held.frozen, "the row's stays under it, stopped");
    for (int i = 0; i < 16; i++) dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(!ui->clip_held.video && ui->clip_now.level >= 1.0f, "and goes once the page's has covered it");
    dp_catalog_ui_render(ui, &cat, &frame);
    CHECK(frame.pixels != NULL, "the page draws its recording");

    /* closing: the page's leaves in 70 ms, and the card wakes again once the row is back */
    press(ui, &cat, DP_UI_BACK);
    dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(!ui->clip_now.video && ui->clip_old.video && ui->clip_old.page && !ui->clip_old.awake, "the page's fades out");
    for (int i = 0; i < 5; i++) dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(!ui->clip_old.video || ui->clip_old.level <= 0.0f, "in 70 ms");
    t = 0;
    while (!ui->clip_now.video && t < 3000) {
      dp_catalog_ui_tick(ui, &cat, 16u);
      t += 16;
    }
    CHECK(ui->clip_now.video && !ui->clip_now.page && ui->clip_now.scan_ms, "the card wakes again in the row");

    /* calm motion keeps the stills */
    dp_catalog_ui_set_look(ui, DP_MOTION_CALM, 0, DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP);
    dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(!ui->clip_now.video && ui->clip_old.video && !ui->clip_old.awake, "calm: the recording fades out");
    for (int i = 0; i < 40; i++) dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(!ui->clip_now.video && !ui->clip_old.video, "and nothing wakes");

    /* a recording this launcher doesn't play leaves the still, and isn't tried again and again */
    dp_catalog_ui_set_look(ui, DP_MOTION_FULL, 0, DP_LOGO_POSE_LEAP, DP_LOGO_COLOUR_DEEP);
    snprintf(cat.games[0].clip, sizeof cat.games[0].clip, "%s", "no-such-recording");
    for (int i = 0; i < 40; i++) dp_catalog_ui_tick(ui, &cat, 16u);
    CHECK(!ui->clip_now.video && ui->clip_wait_ms == 0xFFFFFFFFu, "a missing recording leaves the still");
    press(ui, &cat, DP_UI_BACK);
    dp_catalog_ui_clips_off(ui);
    cat.games[0].clip[0] = '\0';
  }

  /* with every Dreamport early and left out, the row is one empty place */
  cat.games[0].is_early = 1;
  press(ui, &cat, DP_UI_ACTIVATE);
  CHECK(ui->in_system_view == 0 && ui->pane == DP_CATALOG_VIEW_ROW && ui->last_sound == DP_UI_SND_EMPTY,
        "an empty row has nothing to go into and plays empty sound");
  dp_catalog_ui_render(ui, &cat, &frame);
  CHECK(frame.pixels != NULL, "an empty row draws");

  dp_catalog_ui_free(ui);
  free(ui);
  dp_catalog_free(&cat);
}

int main(int argc, char **argv) {
  test_entry_parser();
  test_row_rules();
  if (argc >= 5 && strcmp(argv[1], "--proof") == 0) {
    test_proof_and_row(argv[2], argv[3], argv[4], argc >= 6 ? argv[5] : NULL);
  }

  if (argc >= 5 && strcmp(argv[1], "--scan") == 0) {
    test_catalog_scan_and_ui(argv[2], argv[3], argv[4]);
  }
  printf("catalog tests passed\n");
  return 0;
}
