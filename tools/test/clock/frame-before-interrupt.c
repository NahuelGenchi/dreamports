// One run of the clock's (kit/gba/c/clock.c) that a frame's end and then the V-blank's interrupt both fall in, as a
// game's C times a long stretch at once: a cartridge of nothing but mov r8, r8, run from its start with the V-blank's
// interrupt let in. On the console the display reaches its V-blank, the frame is over, and the interrupt comes a few
// cycles after, so the game's wait for the frame's end has to end the Dreamport's frame before the handler starts, as
// it does when the two fall in two runs (tools/test/clock.mjs).

#include "clock.h"

const uint8_t *kit_copy;
uint32_t kit_copy_size;

static uint8_t code[0x10000];
// the frames the game's wait ended, and how many it had when the handler first started
static int ended, seen = -1;
static void wait(void) { ended++; }
static void handler(void) {
  if (seen < 0) seen = ended;
  gba_clock_write16(0x04000202, 0x0001);   // the V-blank's, acknowledged
}

__attribute__((export_name("ended"))) int frames_ended(void) { return ended; }

__attribute__((export_name("run"))) int run(void) {
  for (uint32_t i = 0; i < sizeof code; i += 2) {
    code[i] = 0xC0;
    code[i + 1] = 0x46;
  }
  kit_copy = code;
  kit_copy_size = sizeof code;
  gba_clock_start();
  gba_clock_on_frame_end(wait);
  gba_clock_on_interrupt(0x08000000, handler);
  gba_clock_write16(0x04000004, 0x0008);   // the display asks for the V-blank's interrupt
  gba_clock_write16(0x04000200, 0x0001);   // which is let in
  gba_clock_write16(0x04000208, 0x0001);   // with every interrupt
  gba_clock_run(0x08000000, 0x08000000 + sizeof code - 2, 0x08000000 + sizeof code + 1, 0, 0);
  return seen;
}
