// A made-up game that goes deeper than its stack, for the kit's test (../c-kit.mjs): on a computer a waiting game runs
// on a stack of its own with a page below it that nothing may touch (kit/c/pause.c), so this one has to stop there,
// not go on writing over whatever comes next. Nothing from any game is in it.
#include "console.h"

static volatile uint32_t sum;

// 4 KB of its own at every depth, and far more depths than any stack holds
static uint32_t down(uint32_t n) {
  volatile uint8_t room[4096];
  if (n > 100000000) return 0;
  room[n & 4095] = (uint8_t)n;
  uint32_t below = down(n + 1) + room[n & 4095];
  sum = below;
  return below;
}

static void play(void) {
  kit_wait_frame();
  down(1);
}

void game_start(void) {}
void game_step(uint32_t held) { kit_run(play); }
void game_draw(void) { kit_screen(SCREEN_W, SCREEN_H); }
void game_sound(float *left, float *right, int count) {}
