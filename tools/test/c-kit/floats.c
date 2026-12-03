// A made-up game of sums of products, for the kit's test (../c-kit.mjs): a processor that can multiply and add in one
// step, as an ARM one and a newer Intel one can, rounds once where two steps round twice, so a compiler that joins
// them gives other last bits than WebAssembly, which never does. The game shows those last bits as its picture and
// plays them as its sound, so a build for a computer that joins the two is found. Nothing from any game is in it.
#include "console.h"

static double mix = 1.0;
static float small = 1.0f;
static uint32_t frames;

// the bits of a number, as its picture
static uint32_t bits_of(double value) {
  uint64_t bits;
  __builtin_memcpy(&bits, &value, sizeof bits);
  return (uint32_t)bits ^ (uint32_t)(bits >> 32);
}

void game_start(void) {}

void game_step(uint32_t held) {
  frames++;
  double grow = 1.0000001 + (double)(held & 7) * 1e-9, add = (double)frames * 0.1;
  // a product and a sum, in doubles and in floats
  mix = mix * grow + add;
  if (mix > 1e12) mix *= 1e-9;
  small = small * 1.0001f + (float)(frames & 31) * 0.3f;
  if (small > 1e6f) small *= 1e-4f;
}

void game_draw(void) {
  uint32_t *px = kit_screen(SCREEN_W, SCREEN_H);
  double row = mix;
  for (int y = 0; y < SCREEN_H; y++) {
    row = row * 0.999999 + (double)y * 1.5;
    uint32_t colour = bits_of(row) ^ bits_of((double)small);
    for (int x = 0; x < SCREEN_W; x++) px[y * SCREEN_W + x] = 0xFF000000u | ((colour + (uint32_t)x) & 0xFFFFFF);
  }
}

void game_sound(float *left, float *right, int count) {
  for (int i = 0; i < count; i++) {
    // the last bits again, loud enough to hear
    left[i] = (float)(bits_of(mix * 1.5 + (double)i * 0.25) & 0xFF) / 256.0f - 0.5f;
    right[i] = (float)(bits_of((double)(small * 3.0f + (float)i * 0.125f)) & 0xFF) / 256.0f - 0.5f;
  }
}
