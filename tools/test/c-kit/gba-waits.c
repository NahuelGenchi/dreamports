// A made-up Game Boy Advance game for the kit's checks both ways (both-ways.mjs): under kit_run, it waits for the screen
// from inside loops and from four calls deep, and between its waits it draws with the kit's video hardware, a text
// background of its own tiles, a sprite it moves, colours it fades, and an H-blank that bends the background's lines,
// and reads the buttons the V-blank finds held. Built for the computer and as WebAssembly, every frame and sample has to
// be the same. Nothing from any game is in it.
#include "gba.h"

static uint16_t keys, vblank;
static uint32_t frames, bend;

static void wait(int n) {
  while (n--) kit_wait_frame();
}

// each line's background moved across by a little more than the one above it, from the H-blank before it
static void hblank(int y) { gba_write(0x10, (uint16_t)((bend * (uint32_t)(y + 1)) >> 4)); }

// the backdrop and the background's colours faded over sixteen steps, a frame or two each
static void fade(void) {
  for (int i = 0; i < 16; i++) {
    gba_pal[0] = (uint16_t)(i << 10 | (15 - i) << 5);
    for (int c = 1; c < 16; c++) gba_pal[c] = (uint16_t)((c * 2 + i) & 31) << (c % 3 * 5);
    bend = (uint32_t)i;
    wait(1 + (i & 1));
  }
}

// the sprite moved a step a frame, waiting at every depth with values kept on the stack
static uint32_t descend(int n, uint32_t seed) {
  uint32_t mine[3] = { seed, seed * 7 + (uint32_t)n, seed ^ 0x5A5A5A5Au };
  if (n) mine[1] += descend(n - 1, seed * 1103515245u + 12345u);
  gba_oam[1] = (uint16_t)(0x4000 | ((frames * 3 + mine[0]) & 0x1FF));
  gba_oam[0] = (uint16_t)((mine[2] + keys) & 0x7F);
  kit_wait_frame();
  return mine[0] + mine[1] + mine[2];
}

static void play(void) {
  for (;;) {
    fade();
    uint32_t got = descend(4, frames);
    gba_pal[256 + 1] = (uint16_t)(got & 0x7FFF);
    // with A held, the background scrolls down a line a frame for a while
    if (keys & 1) for (int i = 0; i < 8; i++) {
      gba_write(0x12, (uint16_t)(frames + (uint32_t)i));
      wait(1);
    }
    wait(3);
  }
}

void game_start(void) {
  // mode 0, the first background and the sprites on, the sprites' tiles one after another
  gba_write(0x00, 0x1140);
  // the background's tiles from 0x0000, its map from 0x4000, 16 colours a tile
  gba_write(0x08, 0x0800);
  for (int t = 0; t < 4; t++) {
    for (int b = 0; b < 32; b++) gba_vram[t * 32 + b] = (uint8_t)((t * 4 + b * 3) % 15 + 1) * 0x11;
  }
  for (int i = 0; i < 32 * 32; i++) {
    // each entry's tile, and every other one flipped across
    gba_vram[0x4000 + i * 2] = (uint8_t)((i * 7) & 3);
    gba_vram[0x4000 + i * 2 + 1] = (uint8_t)((i & 1) << 2);
  }
  // the sprite's tile, 16 by 16, its colours from the sprites' first palette
  for (int b = 0; b < 4 * 32; b++) gba_vram[0x10000 + b] = (uint8_t)(b % 2 + 1) * 0x11;
  gba_oam[2] = 0;
  gba_pal[256 + 2] = 0x7FFF;
  gba_on_hblank(hblank);
}

void game_step(uint16_t held) {
  keys = held;
  kit_run(play);
  // what the V-blank that ends the frame finds held, shown in the corner's sprite colour
  vblank = gba_vblank_keys();
  gba_pal[256 + 3] = (uint16_t)(vblank * 3);
  frames++;
}
