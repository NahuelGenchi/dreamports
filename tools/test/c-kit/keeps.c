// A made-up game that keeps a save, for the kit's test (both-ways.mjs): it counts its starts in the first byte of its
// save memory and the presses of A in the second, writes the save memory each time one changes, and shows both counts,
// so the test can see a save kept by one run of the program read by the next. Nothing from any game is in it.
#include "console.h"

#define SAVE_BYTES 32
static uint8_t *save;
static uint32_t before;

void game_start(void) {
  save = kit_save(SAVE_BYTES);
  // a cartridge never written holds 0xFF: this is its first start
  save[0] = save[0] == 0xFF ? 1 : (uint8_t)(save[0] + 1);
  if (save[1] == 0xFF) save[1] = 0;
  kit_save_write();
}

void game_step(uint32_t held) {
  if ((held & BUTTON_A) && !(before & BUTTON_A)) {
    save[1]++;
    kit_save_write();
  }
  before = held;
}

void game_draw(void) {
  uint32_t *px = kit_screen(SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) px[i] = 0xFF000000u | (uint32_t)save[0] | (uint32_t)save[1] << 8;
}

void game_sound(float *left, float *right, int count) {}
