// A made-up game that waits, for the kit's test (../c-kit.mjs): it waits for the screen from inside loops and from five
// calls deep, pauses partway through a frame as a game does for its disc's sectors, and runs a second program beside
// itself, from inside its own code and from outside it, which comes back after three turns and starts again. Built for
// the computer and as WebAssembly, every frame and sample has to be the same. Nothing from any game is in it.
#include "console.h"
#include "page.h"

static uint32_t buttons, frames, colour, pauses, turns, deep;
// a double kept across waits, as a game's sound keeps one
static double phase;

static void wait(int n) {
  while (n--) kit_wait_frame();
}

// sixteen steps of a backdrop, a frame or two each, as a fade written as a loop is
static void fade(void) {
  for (int i = 0; i < 16; i++) {
    colour = (uint32_t)i * 0x101010;
    phase += 0.1 * i;
    wait(1 + (i & 1));
  }
}

// values kept on the stack at every depth, across a wait at every depth
static uint32_t descend(uint32_t n, uint32_t seed) {
  uint32_t mine[4] = { seed, seed * 3 + n, seed ^ 0xA5A5A5A5, n };
  double half = seed * 0.5;
  if (n) mine[1] += descend(n - 1, seed * 1664525 + 1013904223);
  kit_wait_frame();
  return mine[0] + mine[1] + mine[2] + mine[3] + (uint32_t)half + buttons;
}

// the second program: three turns, then it comes back, and the next call starts it again
static void second(void) {
  for (uint32_t i = 0; i < 3; i++) {
    turns += i + 1;
    kit_wait_beside();
  }
  turns ^= 0x10000;
}

static void play(void) {
  for (;;) {
    fade();
    deep = descend(5, frames);
    if (buttons & BUTTON_A) {
      // twice in one frame: the same frame goes on each time the page calls again
      pauses++;
      kit_pause();
      pauses += 0x100;
      kit_pause();
    }
    // from inside the game's own code
    if (kit_run_beside(second)) colour ^= 0xFF;
    else colour ^= 0xFF00;
    wait(3);
  }
}

/** Whether the game is paused partway through its frame, for the test's page to call the frame again. */
EXPORT("waits_paused") int waits_paused(void) { return kit_frame_paused(); }

void game_start(void) {}

void game_step(uint32_t held) {
  buttons = held;
  // paused partway: nothing that comes after the frame is done
  if (!kit_run(play)) return;
  frames++;
  // and from outside it
  if (frames % 7 == 0) kit_run_beside(second);
}

void game_draw(void) {
  uint32_t *px = kit_screen(SCREEN_W, SCREEN_H);
  for (int y = 0; y < SCREEN_H; y++) {
    for (int x = 0; x < SCREEN_W; x++) {
      uint32_t v = colour + (uint32_t)(x * 3 + y * 5) * (frames & 15) + deep * (uint32_t)(x == y) + turns * (uint32_t)(x + y == 40) + pauses * (uint32_t)(x == 7);
      px[y * SCREEN_W + x] = 0xFF000000u | (v & 0xFFFFFF);
    }
  }
}

void game_sound(float *left, float *right, int count) {
  for (int i = 0; i < count; i++) {
    phase += 0.01 + (colour & 0xFF) * 0.0001;
    if (phase > 1e6) phase -= 1e6;
    double saw = phase - (double)(long long)phase;
    left[i] = (float)(saw * 2 - 1) * 0.25f;
    right[i] = (float)(1 - saw * 2) * 0.125f * (float)((deep & 3) + 1);
  }
}
