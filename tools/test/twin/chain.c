// Synthetic functions for the function check's tests (../twin.mjs): one comparing a shifted sum where an inner
// offset cancels ((x + a) + (c - a) >= edge), and one walking a four-element null-initialized pointer array.
#include "program.h"

struct Box {
  signed char a;
  signed char b;
  signed char c;
  signed char d;
};

struct Carrier {
  s32 x;
  const struct Box *box;
};

struct Node {
  u32 flag;
};

extern struct Carrier gCarrier;
extern s32 gEdge;
extern struct Node *gChain[4];

/** Span, 0x08001400: bumps the ball's hits when the carried box crosses gEdge on both sides. */
void Span(void) {
  s32 x = gCarrier.x >> 8;
  if (x > gEdge
      && x + gCarrier.box->a <= gEdge
      && x + gCarrier.box->a + (gCarrier.box->c - gCarrier.box->a) >= gEdge) {
    gBall.hits++;
  }
}

/** Walk, 0x08001480: counts set flags along four node pointers and marks gFrame = 99 when all four exist. */
void Walk(void) {
  u8 i = 0;
  if (gChain[0] != 0) {
    for (i = 0; i < 4 && gChain[i] != 0; i++) {
      if (gChain[i]->flag) gBall.hits++;
    }
  }
  if (i == 4) gFrame = 99;
}
