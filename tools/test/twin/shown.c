// A function of the function check's test (../twin.mjs) that reads a register of the hardware through a pointer worked
// out from memory, and not as the kit gives registers, in a file of its own so the other tests' calls stay as they are.
// Its version keeps the registers where the console has them and says so, so the check gives it the original's there
// (#2188); one that doesn't has nothing there, and differs.
#include "program.h"

extern u8 gNear;

#ifndef MATCHING
const u32 console_registers_at = 0x04000000;
#endif

/** Peer, 0x08001380: the frame the display's control, or the sound's bias, both as the console set them at power-on, by
 *  the top bit of a byte. */
void Peer(void) {
  gFrame = *(volatile u16 *)(0x04000000 + (gNear >> 7) * 0x88);
}
