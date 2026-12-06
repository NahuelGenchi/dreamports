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

s32 PlayerSensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation,
                     s32 (*func)(s32 pos, s32 other, u32 layer, u8 *outRotation));
s32 GetTileWidthAndRotation(s32 x, s32 y, u32 layerAndFlags, u8 *outRotation);
void PlayerSetHeight(struct StagePlayer *p, s32 height);
void PlayerLand(struct StagePlayer *p);

// what a solid object says of a player: standing on it, pushing it, under it, and against its left or right side
#define SOLID_ON_TOP 0x8
#define SOLID_PUSHED 0x20
#define SOLID_UNDER 0x10000
#define SOLID_AT_LEFT 0x20000
#define SOLID_AT_RIGHT 0x40000

/** sub_800C934, 0x0800C934: a player whose box meets a solid object's put on top of it or under it, by which half
 *  of it they're in, and the other way up with the stage upside down. On top and not rising, they stand on it: the
 *  fall ended, the object kept as what they stand on, and unless they stood on it already, landed. Under it, they
 *  stop rising. It says whether the object holds them. A place past the stage's top or bottom is put back there. */
bool32 sub_800C934(struct Sprite *s, s32 x, s32 y, struct Box *player, u32 stoodOn, struct StagePlayer *p,
                   u32 *result) {
  u16 inverted = gStageFlags & 0x80;
#ifdef MATCHING
  register s32 middleY asm("r10") = y + ((s->hitboxes[0].top + s->hitboxes[0].bottom) >> 1);
#else
  s32 middleY = y + ((s->hitboxes[0].top + s->hitboxes[0].bottom) >> 1);
#endif
  s32 wholePixels = 0xFFFFFF00;

  if (!BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *player)) {
    return FALSE;
  }

  if (!inverted) {
    if ((p->y >> 8) > middleY) {
      s32 posY = (s->hitboxes[0].bottom + y - player->top) << 8;
#ifdef MATCHING
      p->y = *(u8 *)&p->y + posY;
#else
      p->y = (p->y & 0xFF) + posY;
#endif
      goto under;
    }
  } else {
    if ((p->y >> 8) < middleY) {
      goto under_inverted;
    }
  }

  {
#ifdef MATCHING
    register s32 posY asm("r0");
#else
    s32 posY;
#endif
    if (!inverted) {
      posY = s->hitboxes[0].top + y - player->bottom;
    } else {
      posY = s->hitboxes[0].bottom + y + player->bottom;
    }
    posY <<= 8;
#ifdef MATCHING
    p->y = *(u8 *)&p->y + posY;
#else
    p->y = (p->y & 0xFF) + posY;
#endif
  }

#ifdef MATCHING
  asm("" : "+m"(p->y));
  {
    register struct StageCamera *cam asm("r3") = &gStageCamera;
    s32 limit = cam->minY << 8;
    if (p->y < limit) {
      p->y = limit;
      return FALSE;
    }
  }
  {
    register struct StageCamera *cam asm("r2") = &gStageCamera;
    s32 limit = cam->maxY << 8;
    if (p->y >= limit) {
      p->y = limit;
      return FALSE;
    }
  }
#else
  if (p->y < gStageCamera.minY << 8) {
    p->y = gStageCamera.minY << 8;
    return FALSE;
  }
  if (p->y >= gStageCamera.maxY << 8) {
    p->y = gStageCamera.maxY << 8;
    return FALSE;
  }
#endif

  if (p->speedAirY < 0) {
    return FALSE;
  }

  player->top = -p->unkF;
  player->bottom = p->unkF;
#ifdef MATCHING
  {
    register s32 zero asm("r0") = 0;
    p->speedAirY = zero;
  }
#else
  p->speedAirY = 0;
#endif

  if (!(p->moveState & 2) && ((p->unk14 + 0x20) & 0x40)) {
    p->speedGroundX = 0;
  }

  p->moveState |= SOLID_ON_TOP;
  *result |= SOLID_ON_TOP;

  // Knuckles gliding or climbing, and Amy in her hammer jump, stay in the air
  if (p->character == 2 && ((s8)p->unk3D == 1 || (s8)p->unk3D == 3)) {
  } else if (p->character != 3 || !(p->moveState & 0x04000000) || (s8)p->unk3E == 0) {
    p->moveState &= ~2;
  }

  p->unk28 = (u32)s;

  if (stoodOn == 0) {
    if (p->character != 2 || ((s8)p->unk3D != 1 && (s8)p->unk3D != 3)) {
      PlayerLand(p);
      p->speedGroundX = p->speedAirX;
    }
    p->unk14 = 0;
  }
  return TRUE;

under_inverted : {
  s32 posY = (s->hitboxes[0].top + y + player->top) << 8;
  p->y = (p->y & ~wholePixels) + posY;
}

under:
#ifdef MATCHING
  {
    register struct StageCamera *cam asm("r1") = &gStageCamera;
    s32 limit = cam->minY << 8;
    if (p->y < limit) {
      p->y = limit;
      return FALSE;
    }
  }
  {
    register struct StageCamera *cam asm("r3") = &gStageCamera;
    s32 limit = cam->maxY << 8;
    if (p->y >= limit) {
      p->y = limit;
      return FALSE;
    }
  }
#else
  if (p->y < gStageCamera.minY << 8) {
    p->y = gStageCamera.minY << 8;
    return FALSE;
  }
  if (p->y >= gStageCamera.maxY << 8) {
    p->y = gStageCamera.maxY << 8;
    return FALSE;
  }
#endif

  *result |= SOLID_UNDER;

  if (p->speedAirY <= 0) {
    p->speedAirY = 0;
    if (!(p->moveState & 2) && ((p->unk14 + 0x20) & 0x40)) {
      p->speedGroundX = 0;
    }
    return TRUE;
  }

  return FALSE;
}

/** sub_800CBBC, 0x0800CBBC: a player whose box meets a solid object's put beside it, on the side of its middle
 *  they're on, or on the other side when a wall of the stage is in the way. Moving into it they stop, and on the
 *  ground, walking into it, they push it: stopped, facing it, as tall as when they stand. It says whether the
 *  object holds them. Nothing happens to a player on a wall. */
bool32 sub_800CBBC(struct Sprite *s, s32 x, s32 y, struct Box *player, u32 unused, struct StagePlayer *p,
                   u32 *result) {
  s32 left = s->hitboxes[0].left;
  s32 right = s->hitboxes[0].right;
  s32 middleX = x + ((left + right) >> 1);
  s32 at;

  if ((((p->unk14 + 0x20) & 0xC0) >> 6) & 1) {
    return FALSE;
  }

  if (!BOXES_MEET_X(x, s->hitboxes[0], p->x >> 8, *player)) {
    return FALSE;
  }

  if (!BOXES_MEET_Y(y, s->hitboxes[0], p->y >> 8, *player)) {
    return FALSE;
  }

  if ((p->x >> 8) <= middleX) {
    at = x + s->hitboxes[0].left - player->right;
    if (PlayerSensorCast(at, p->y >> 8, p->unk27, -8, NULL, CODE(GetTileWidthAndRotation)) >= 0) {
      p->x = at << 8;
    } else {
      p->x = (x + s->hitboxes[0].right - player->left + 1) << 8;
    }

    if (p->speedAirX < 0) {
      return FALSE;
    }

    *result |= SOLID_AT_LEFT;

    // in the air, or on something, they only stop
    if ((p->moveState & 2) || (s8)p->unk3E != 0) {
      p->speedAirX = 0;
      return TRUE;
    }

    if (p->speedAirX > 0) {
      p->moveState |= SOLID_PUSHED;
      *result |= SOLID_PUSHED;
      p->moveState &= ~4;
      *result &= ~4;
      p->moveState &= ~1;
      *result &= ~1;
      p->speedGroundX = 0;
      p->speedAirX = 0;
      PlayerSetHeight(p, 14);
      p->unkE = 6;
      p->unkF = 14;
    }
    return TRUE;
  } else {
    at = x + s->hitboxes[0].right - player->left + 1;
    if (PlayerSensorCast(at, p->y >> 8, p->unk27, 8, NULL, CODE(GetTileWidthAndRotation)) >= 0) {
      p->x = at << 8;
    } else {
      p->x = (x + s->hitboxes[0].left - player->right) << 8;
    }

    if (p->speedAirX <= 0) {
      *result |= SOLID_AT_RIGHT;

      if ((p->moveState & 2) || (s8)p->unk3E != 0) {
        p->speedAirX = 0;
        return TRUE;
      }

      if (p->speedAirX < 0) {
        p->moveState |= SOLID_PUSHED;
        *result |= SOLID_PUSHED;
        p->moveState &= ~4;
        *result &= ~4;
        p->moveState |= 1;
        *result |= 1;
        p->speedGroundX = 0;
        p->speedAirX = 0;
        PlayerSetHeight(p, 14);
        p->unkE = 6;
        p->unkF = 14;
      }
      return TRUE;
    }
  }

  return FALSE;
}

/** sub_80096B0, 0x080096B0: a solid object's sprite at a place against a player who is alive: stood on, when they
 *  come down on it, or else pushed out of its side, or else held under or over it. One who stood on it and no
 *  longer does is in the air again. It answers what the object says of the player. */
u32 sub_80096B0(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  s8 body[4] = { -(p->unkE + 5), 1 - p->unkF, p->unkE + 5, p->unkF - 1 };
  s8 whole[4] = { -p->unkE, -p->unkF, +p->unkE, +p->unkF };
  u32 result = 0;
  bool32 inAir;
  bool32 stoodOn = FALSE;

  if (s->hitboxes[0].index == -1 || (p->moveState & 0x80)) {
    return result;
  }

  inAir = p->moveState & 2;
  if ((p->moveState & SOLID_ON_TOP) && p->unk28 == (u32)s) {
    p->moveState &= ~SOLID_ON_TOP;
    inAir |= 2;
    stoodOn = TRUE;
  }

  if (!inAir || !sub_800C934(s, x, y, (struct Box *)whole, stoodOn, p, &result)) {
    if (!sub_800CBBC(s, x, y, (struct Box *)body, stoodOn, p, &result)) {
      if (!sub_800C934(s, x, y, (struct Box *)whole, stoodOn, p, &result)) {
        if (stoodOn && !(p->moveState & SOLID_ON_TOP)) {
          p->moveState &= ~SOLID_PUSHED;
          p->moveState |= 2;
        }
      }
    }
  }

  return result;
}

// Amy's hammer at its swing, as her character state numbers it
#define CHARACTER_AMY 3
#define AMY_HAMMER_FIRST 87
#define AMY_HAMMER_LAST 90

/** Coll_AmyHammer_Spring, 0x0800A768: whether Amy, swinging her hammer, hits a spring's sprite at a place with the
 *  hammer's box. */
u32 Coll_AmyHammer_Spring(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  bool32 hit = FALSE;

  if (p->character == CHARACTER_AMY) {
    if (p->unk40 == AMY_HAMMER_FIRST || p->unk40 == AMY_HAMMER_FIRST + 1 || p->unk40 == AMY_HAMMER_FIRST + 2
        || p->unk40 == AMY_HAMMER_LAST) {
      if (p->bodySprite->s.hitboxes[1].index != -1) {
        if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, p->bodySprite->s.hitboxes[1])) {
          hit = TRUE;
        }
      }
    }
  }

  return hit;
}

/** Coll_Player_Spring_Sideways, 0x0800A850: a spring that points sideways, its sprite at a place, against a player
 *  who is alive. In the air, one who comes down on it stands on it, as on a solid object, and one who meets its side
 *  stops beside it. Then a player whose body meets its side, moving into it or still, is against it, 0x20000 on its
 *  left and 0x40000 on its right, and one moving into it pushes it, 0x20, put beside it and facing it. It answers
 *  what the spring says of the player, with 2 while they're in the air. */
u32 Coll_Player_Spring_Sideways(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  s8 body[4] = { -(p->unkE + 5), 1 - p->unkF, p->unkE + 5, p->unkF - 1 };
  s8 whole[4] = { -(p->unkE + 0), 0 - p->unkF, p->unkE + 0, p->unkF + 0 };
  struct Box *wholeBox;
  u32 result = 0;
  bool32 stoodOn = FALSE;

  if (s->hitboxes[0].index == -1) {
    return result;
  }

  if (p->moveState & 0x80) {
    return result;
  }

  result = p->moveState & 2;
  wholeBox = (struct Box *)&whole[0];
  if ((p->moveState & SOLID_ON_TOP) && p->unk28 == (u32)s) {
    p->moveState &= ~SOLID_ON_TOP;
    result |= 2;
    stoodOn = TRUE;
  }

  if (result & 2) {
    if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *wholeBox)) {
      if (sub_800C934(s, x, y, (struct Box *)&whole, stoodOn, p, &result)) {
        return result;
      }
    } else if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *(struct Box *)&body)) {
      if ((p->x >> 8) <= x) {
        if (p->speedAirX >= 0) {
          p->speedAirX = 0;
          p->x = (x + s->hitboxes[0].left - body[2]) << 8;
          result |= SOLID_AT_LEFT;
        }
      } else if (p->speedAirX <= 0) {
        p->speedAirX = 0;
        p->x = ((x + s->hitboxes[0].right - body[0]) + 1) << 8;
        result |= SOLID_AT_RIGHT;
      }
    }
  }

  if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *(struct Box *)&body)) {
    if ((p->x >> 8) <= x) {
      if (p->speedAirX >= 0) {
        result |= SOLID_AT_LEFT;

        if (p->speedAirX > 0) {
          result |= SOLID_PUSHED;
          result &= ~1;
          p->x = (x + s->hitboxes[0].left - body[2]) << 8;
        }
      }
    } else {
      if (p->speedAirX <= 0) {
        result |= SOLID_AT_RIGHT;

        if (p->speedAirX < 0) {
          result |= SOLID_PUSHED;
          result |= 1;
          p->x = ((x + s->hitboxes[0].right - body[0]) + 1) << 8;
        }
      }
    }
  }

  return result;
}

/** Coll_Player_Itembox, 0x0800ABEC: an item box's sprite at a place against a player who is alive. A player whose
 *  attack box touches it opens it, 0x20, bouncing back up if they were falling. In the air, one who comes down on
 *  it opens it too, 8, and bounces, though Tails flying stands on it instead; one who comes up under it stops
 *  there and knocks it, 0x10000; and one who meets its side stops beside it. */
u32 Coll_Player_Itembox(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  s8 body[4] = { -(p->unkE + 5), 1 - p->unkF, p->unkE + 5, p->unkF - 1 };
  s8 whole[4] = { -(p->unkE + 0), 0 - p->unkF, p->unkE + 0, p->unkF + 0 };
  struct Box *wholeBox = (struct Box *)&whole[0];
  u32 result;
  s32 middleX;

  result = 0;
  if (s->hitboxes[0].index == -1) {
    return result;
  }

  if (p->moveState & 0x80) {
    return result;
  }

  if (p->bodySprite->s.hitboxes[1].index != -1) {
    if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, p->bodySprite->s.hitboxes[1])) {
      result |= 0x20;
      if (p->moveState & 2) {
        if (p->speedAirY > 0) {
          p->speedAirY = -p->speedAirY;
        }
      }
    }
  }

  if (p->moveState & 2) {
    middleX = x + ((s->hitboxes[0].left + s->hitboxes[0].right) >> 1);
    // the middle down is worked out after the middle across, in a block of its own, as the original's compiler kept it
    {
      s32 middleY = y + ((s->hitboxes[0].top + s->hitboxes[0].bottom) >> 1);

      if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *wholeBox)) {
        if ((!(gStageFlags & 0x80) && (p->y >> 8) <= middleY) || ((gStageFlags & 0x80) && (p->y >> 8) >= middleY)) {
          if (p->character == 1 && (s8)p->unk3D != 0) {
            sub_80096B0(s, x, y, p);
            return 0;
          } else if (p->speedAirY >= 0) {
            result |= 8;

            if (p->speedAirY > 0) {
              p->speedAirY = -p->speedAirY;
            }
          }
        } else if (p->speedAirY < 0) {
          p->speedAirY = 0;

          if (!(gStageFlags & 0x80)) {
            p->y = p->y + ((((y + s->hitboxes[0].bottom) - whole[1]) << 8) - (0xFFFFFF00 & p->y));
          } else {
            p->y = p->y - ((((y + s->hitboxes[0].bottom) - whole[1]) << 8) - (0xFFFFFF00 & p->y));
          }

          result |= 0x10000;
        }
      } else if (BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *(struct Box *)&body[0])) {
        if ((p->x >> 8) <= middleX) {
          if (p->speedAirX > 0) {
            p->speedAirX = 0;
            p->x = (x + s->hitboxes[0].left - body[2]) << 8;
          }
        } else {
          if (p->speedAirX < 0) {
            p->speedAirX = 0;
            p->x = ((x + s->hitboxes[0].right - body[0]) + 1) << 8;
          }
        }
      }
    }
  }

  return result;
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

/** A box at a place in pixels against one at a place in 1/256 pixels, compared in 1/256 pixels: its sides. */
#define Q_BOX_LEFT(qx, box) ((qx) + ((box).left << 8))
#define Q_BOX_RIGHT(qx, box) (Q_BOX_LEFT(qx, box) + (((box).right - (box).left) << 8))
#define Q_BOX_TOP(qy, box) ((qy) + ((box).top << 8))
#define Q_BOX_BOTTOM(qy, box) (Q_BOX_TOP(qy, box) + (((box).bottom - (box).top) << 8))
/** Whether they meet: across, one's left side between the other's sides, and the same down. */
#define BOXES_MEET_Q(x0, y0, b0, qx1, qy1, b1)                                                                      \
  (((Q_BOX_LEFT((x0) << 8, b0) <= Q_BOX_LEFT(qx1, b1) && Q_BOX_RIGHT((x0) << 8, b0) >= Q_BOX_LEFT(qx1, b1))       \
    || (Q_BOX_LEFT((x0) << 8, b0) >= Q_BOX_LEFT(qx1, b1) && Q_BOX_RIGHT(qx1, b1) >= Q_BOX_LEFT((x0) << 8, b0)))   \
   && ((Q_BOX_TOP((y0) << 8, b0) <= Q_BOX_TOP(qy1, b1) && Q_BOX_BOTTOM((y0) << 8, b0) >= Q_BOX_TOP(qy1, b1))      \
       || (Q_BOX_TOP((y0) << 8, b0) >= Q_BOX_TOP(qy1, b1) && Q_BOX_BOTTOM(qy1, b1) >= Q_BOX_TOP((y0) << 8, b0))))

/** Coll_Player_PlatformCrumbling, 0x0800B2BC: a platform that crumbles, its sprite at a place, against a player who
 *  is alive. One whose box meets it, not rising, stands on it, 8: on its top, or under it with the stage upside down,
 *  their fall ended, and unless they stood on it already, landed. Knuckles gliding or climbing, and Amy in her hammer
 *  jump, stay in the air. One who stood on it and no longer does is in the air again. */
u32 Coll_Player_PlatformCrumbling(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  s8 whole[4] = { -p->unkE, -p->unkF, +p->unkE, +p->unkF };
  u32 result = 0;
  bool32 stoodOn = FALSE;

  if (s->hitboxes[0].index == -1 || (p->moveState & 0x80)) {
    return result;
  }

  if ((p->moveState & SOLID_ON_TOP) && p->unk28 == (u32)s) {
    p->moveState &= ~SOLID_ON_TOP;
    stoodOn = TRUE;
  }

  if (BOXES_MEET_Q(x, y, s->hitboxes[0], p->x, p->y, *(struct Box *)whole) && p->speedAirY >= 0) {
    // the player's new place down, in the register the original's compiler kept it in
#ifdef MATCHING
    register s32 placeY asm("r0");
#else
    s32 placeY;
#endif
    s32 wholePixels = 0xFFFFFF00;

    whole[1] = -p->unkF;
    whole[3] = +p->unkF;
    p->moveState |= SOLID_ON_TOP;
    result |= SOLID_ON_TOP;

    if ((p->character != 2 || ((s8)p->unk3D != 1 && (s8)p->unk3D != 3))
        && (p->character != 3 || !(p->moveState & 0x04000000) || (s8)p->unk3E == 0)) {
      p->moveState &= ~2;
    }

    if (!stoodOn) {
      if (p->character != 2 || ((s8)p->unk3D != 1 && (s8)p->unk3D != 3)) {
        PlayerLand(p);
        p->speedGroundX = p->speedAirX;
      }
      p->unk14 = 0;
    }

    p->unk28 = (u32)s;
    p->speedAirY = 0;

    if (!(gStageFlags & 0x80)) {
      placeY = (y + s->hitboxes[0].top - whole[3]) << 8;
    } else {
      placeY = (y + s->hitboxes[0].bottom + whole[3]) << 8;
    }
    // the part of a pixel the player was at kept
    p->y = (p->y & ~wholePixels) + placeY;
  } else if (stoodOn && !(p->moveState & SOLID_ON_TOP)) {
    p->moveState &= ~SOLID_PUSHED;
    p->moveState |= 2;
  }

  return result;
}

/** sub_800C394, 0x0800C394: whether a player who is alive breaks a rock's sprite at a place: coming down on it rolled
 *  up in the air, with a box a little wider than their body, or touching it with their attack box when not in the
 *  air. A player coming down bounces back up. */
u32 sub_800C394(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  s8 body[4] = { -(p->unkE + 5), -(p->unkF + 1), p->unkE + 5, p->unkF + 1 };

  if (s->hitboxes[0].index == -1 || (p->moveState & 0x80)) {
    return FALSE;
  }

  if (((p->moveState & 6) == 6 && p->speedAirY > 0
       && BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, *(struct Box *)&body[0]))
      || (p->bodySprite->s.hitboxes[1].index != -1
          && BOXES_MEET(x, y, s->hitboxes[0], p->x >> 8, p->y >> 8, p->bodySprite->s.hitboxes[1])
          && !(p->moveState & 6))) {
    if (p->speedAirY > 0) {
      p->speedAirY = -p->speedAirY;
    }
    return TRUE;
  }

  return FALSE;
}

/** A box around a point: how far each side is from it. */
struct CollisionBox {
  s8 left, top, right, bottom;
};

// a box's sides from the point it's around
#define BOX_LEFT(x, box) ((x) + (box)->left)
#define BOX_RIGHT(x, box) (BOX_LEFT(x, box) + ((box)->right - (box)->left))
#define BOX_TOP(y, box) ((y) + (box)->top)
#define BOX_BOTTOM(y, box) (BOX_TOP(y, box) + ((box)->bottom - (box)->top))
// whether two boxes touch: across, then down, each with either one first
#define BOXES_TOUCH(x0, y0, b0, x1, y1, b1)                                                          \
  (((BOX_LEFT(x0, b0) <= BOX_LEFT(x1, b1) && BOX_RIGHT(x0, b0) >= BOX_LEFT(x1, b1))                  \
    || (BOX_LEFT(x0, b0) >= BOX_LEFT(x1, b1) && BOX_RIGHT(x1, b1) >= BOX_LEFT(x0, b0)))              \
   && ((BOX_TOP(y0, b0) <= BOX_TOP(y1, b1) && BOX_BOTTOM(y0, b0) >= BOX_TOP(y1, b1))                 \
       || (BOX_TOP(y0, b0) >= BOX_TOP(y1, b1) && BOX_BOTTOM(y1, b1) >= BOX_TOP(y0, b0))))

// what the test answers when they touch
#define COLL_TOUCHING 0x80000

/** Coll_Player_Entity_RectIntersection, 0x0800A6A4: whether an object's sprite, with a box, touches the box given
 *  around a character who is alive. */
u32 Coll_Player_Entity_RectIntersection(struct Sprite *s, s16 sx, s16 sy, struct StagePlayer *p,
                                        struct CollisionBox *box) {
  u32 result = 0;

  if (s->hitboxes[0].index == -1 || (p->moveState & 0x80)) {
    return result;
  }

  if (BOXES_TOUCH(sx, sy, (struct CollisionBox *)&s->hitboxes[0].left, p->x >> 8, p->y >> 8, box)) {
    result |= COLL_TOUCHING;
  }

  return result;
}

/** Coll_Player_Entity_Intersection, 0x0800CE34: whether an object's sprite touches a character, by the box as wide
 *  and as high as they are now. */
u32 Coll_Player_Entity_Intersection(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p) {
  s8 box[4] = { -p->unkE, -p->unkF, +p->unkE, +p->unkF };

  return Coll_Player_Entity_RectIntersection(s, x, y, p, (struct CollisionBox *)&box);
}
