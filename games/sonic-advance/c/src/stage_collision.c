// The stage's collision with walls and with objects that Secret Base's parts first need: how wide a tile's wall is in
// a row, and how the player meets a gate.
#include "stage_init.h"

/** sub_803FC64, 0x0803FC30: how wide the wall is in the row of the tile at a place, with the tile flipped as its
 *  metatile says, and the platforms one passes through left out when asked: sa2__sub_801EC3C's height, across. */
s32 sub_803FC64(s32 x, s32 y, s32 layer) {
  u32 tile, index;
  s32 row, width;

  x = (x < 0) ? 0 : ((x > gRefCollision->pxWidth - 1) ? gRefCollision->pxWidth - 1 : x);
  y = (y < 0) ? 0 : ((y > gRefCollision->pxHeight - 1) ? gRefCollision->pxHeight - 1 : y);

  tile = GetMetatileId(x, y, layer & 1);
  index = tile & 0x3FF;
  row = y & 7;
  if (tile & 0x800) {
    row = 7 - row;
  }

  // each row's width is the bottom half of a signed byte
  width = ((const s8 *)gRefCollision->heightMap)[(index << 3) + row];
  width &= 0xF;
  if (width & 8) {
    width |= -16;
  }
  if (width == -8) {
    width = 8;
  }

  if (layer & 0x80) {
    if ((gRefCollision->flags[index >> 3] >> ((index & 7) * 2)) & 1) {
      width = 0;
    }
  }

  // mirrored, a row's wall stands from the tile's other side
  if (tile & 0x400) {
    s32 flipped;
    if (width != 8 && width != 0) {
      flipped = width + 8;
      flipped = (width > 0) ? width - 8 : flipped;
    } else {
      flipped = width;
    }
    width = flipped;
  }
  return width;
}

/** Whether two boxes meet, each at its place: across, one's left side between the other's sides, and the same down. */
#define BOX_LEFT(x, box) ((x) + (box).left)
#define BOX_RIGHT(x, box) (BOX_LEFT(x, box) + ((box).right - (box).left))
#define BOX_TOP(y, box) ((y) + (box).top)
#define BOX_BOTTOM(y, box) (BOX_TOP(y, box) + ((box).bottom - (box).top))
#define BOXES_MEET_X(x0, b0, x1, b1)                                                   \
  ((BOX_LEFT(x0, b0) <= BOX_LEFT(x1, b1) && BOX_RIGHT(x0, b0) >= BOX_LEFT(x1, b1))  \
   || (BOX_LEFT(x0, b0) >= BOX_LEFT(x1, b1) && BOX_RIGHT(x1, b1) >= BOX_LEFT(x0, b0)))
#define BOXES_MEET_Y(y0, b0, y1, b1)                                               \
  ((BOX_TOP(y0, b0) <= BOX_TOP(y1, b1) && BOX_BOTTOM(y0, b0) >= BOX_TOP(y1, b1))  \
   || (BOX_TOP(y0, b0) >= BOX_TOP(y1, b1) && BOX_BOTTOM(y1, b1) >= BOX_TOP(y0, b0)))
#define BOXES_MEET(x0, y0, b0, x1, y1, b1) (BOXES_MEET_X(x0, b0, x1, b1) && BOXES_MEET_Y(y0, b0, y1, b1))

/** A box's four sides, from its middle. */
struct Box {
  s8 left, top, right, bottom;
};

/** sub_800CBBC, 0x0800CBBC: the player pushed out of a solid object's box, which Neo Green Hill act 1's part has and
 *  no twin here yet. */
bool32 sub_800CBBC(struct Sprite *s, s32 x, s32 y, struct Box *player, u32 unused, struct StagePlayer *p,
                   u32 *result) { // dp:stop 0x0800CBBC
  return 0;
}

/** Coll_Player_Gate, 0x0800AFDC: how the player meets a gate or a wall that breaks, its sprite at a place: nothing
 *  with no box or a dead player; with `hit` set, the gate hit, 8, when the player's attack box or body touches it,
 *  bouncing them back down if they were going down in the air; and otherwise pushed out of it as a solid object. */
u32 Coll_Player_Gate(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p, u32 hit) {
  u32 result = 0;
  s8 body[4] = { -((u8)p->unkE + 5), 1 - (u8)p->unkF, (u8)p->unkE + 5, (u8)p->unkF - 1 };

  if (s->hitboxes[0].index == -1) return result;
  if (p->moveState & 0x80) return result;

  if (hit != 0 && p->bodySprite->s.hitboxes[1].index != -1) {
    if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, p->bodySprite->s.hitboxes[1])
        || BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *(struct Box *)body)) {
      result |= 8;
      if ((p->moveState & 2) && p->speedAirY > 0) p->speedAirY = -p->speedAirY;
      return result;
    }
  }

  sub_800CBBC(s, x, y, (struct Box *)body, 0, p, &result);
  return result;
}
