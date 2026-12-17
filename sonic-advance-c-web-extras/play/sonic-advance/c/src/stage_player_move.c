// Player jump initiation, look-up/crouch handling, and underwater physics in C.
#include "stage_init.h"

void m4aSongNumStop(u16 n);

extern const s16 gSineTable[];

typedef s32 (*SensorFunc)(s32 pos, s32 other, u32 layer, u8 *outRotation);
s32 PlayerSensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation, SensorFunc func);
s32 GetTileWidthAndRotation(s32 x, s32 y, u32 layerAndFlags, u8 *outRotation);
s32 PlayerSensorPairDown(struct StagePlayer *p, u8 *rot, s32 *out);
s32 PlayerSensorPairLeft(struct StagePlayer *p, u8 *rot, s32 *out);
s32 PlayerSensorPairUp(struct StagePlayer *p, u8 *rot, s32 *out);
s32 PlayerSensorPairRight(struct StagePlayer *p, u8 *rot, s32 *out);
s32 PlayerCastCeilingSensor(u8 angle, struct StagePlayer *p);
struct Task *CreateWaterSplash(s32 x, s32 y);
struct Task *CreateDrowningCountdown(struct StagePlayer *p, s32 num);
struct Task *CreateAirBubble(s32 x, s32 y, s32 a, s32 b);
struct Task *PlayerDrown(struct StagePlayer *p);

/** PlayerCheckCrouchOrRoll, 0x0804421C: checks ceiling clearance and launches a ground jump or Amy hammer jump. */
s32 PlayerCheckCrouchOrRoll(struct StagePlayer *p) {
  u8 rot = p->unk14;
  s32 jumpForce = 0;

  if (!(p->unk3A & gUnknown_030060E0[0])) return 0;

  if (gStageFlags & 0x80) {
    rot += 64;
    rot = -rot;
    rot -= 64;
  }

  if (PlayerCastCeilingSensor((u8)(rot + 128), p) <= 3) return 0;

  p->moveState |= 2;
  p->moveState &= ~0x1000020;
  p->moveState |= 0x100;
  p->moveState &= ~0x800;

  switch (p->character) {
    case 0:
    case 1:
    case 2:
      p->unk40 = 5;
      jumpForce = (p->moveState & 0x40) ? 0x2A0 : 0x4E0;
      break;
    case 3:
      if (!(p->unk38 & 0x80)) {
        p->unk40 = 85;
        jumpForce = (p->moveState & 0x40) ? 0x2A0 : 0x4E0;
      } else {
        s32 horiz;
        p->unk40 = 91;
        p->moveState &= ~0x2000000;
        p->moveState |= 0x4000000;
        p->moveState &= ~0x100;
        p->charState.amy.unk80 = 2;
        if (p->moveState & 0x40) {
          horiz = 0x280;
          jumpForce = 0xC0;
        } else {
          horiz = 0x400;
          jumpForce = 0x140;
        }
        if (p->moveState & 1) {
          p->speedAirX = (-((gSineTable[p->unk14 * 4 + 256] >> 6) * horiz)) >> 8;
          p->speedAirY = (-((gSineTable[p->unk14 * 4] >> 6) * horiz)) >> 8;
        } else {
          p->speedAirX = ((gSineTable[p->unk14 * 4 + 256] >> 6) * horiz) >> 8;
          p->speedAirY = ((gSineTable[p->unk14 * 4] >> 6) * horiz) >> 8;
        }
      }
      break;
  }

  rot = p->unk14 - 64;
  p->speedAirX += ((gSineTable[rot * 4 + 256] >> 6) * jumpForce) >> 8;
  p->speedAirY += ((gSineTable[rot * 4] >> 6) * jumpForce) >> 8;

  m4aSongNumStart(116);

  if (p->character != 3) {
    if (!(p->moveState & 4)) {
      p->moveState |= 4;
      PlayerSetHeight(p, 9);
      p->unkE = 6;
      p->unkF = 9;
    } else {
      p->moveState |= 0x10;
    }
  }

  return 1;
}

// the sounds of grinding on a rail, as Amy and as the others, and of a jump
#define SE_GRINDING 114
#define SE_AMY_GRINDING 134
#define SE_JUMP 116
#define CHARACTER_AMY 3
// the player's bits: in the air, curled up, jumped with the way kept, grinding, and a jump's
#define MOVESTATE_IN_AIR 0x2
#define MOVESTATE_SPIN_ATTACK 0x4
#define MOVESTATE_KEEPS_ITS_WAY 0x10
#define MOVESTATE_IN_WATER 0x40
#define MOVESTATE_JUMPED 0x100
// what the player does: curled up, and Amy's jump
#define CHARSTATE_SPIN 5
#define CHARSTATE_AMY_JUMP 85
// how fast a jump off a rail goes up, in the air and under water
#define RAIL_JUMP 0x4E0
#define RAIL_JUMP_IN_WATER 0x2A0

/** PlayerCheckRailJump, 0x08044400: jump pressed while grinding: the player leaves the rail for the other layer, if
 *  there's room above there, with the grinding's sound stopped and the jump's started, curled up unless it's Amy, and
 *  keeping their speed across. It says whether they jumped. */
s32 PlayerCheckRailJump(struct StagePlayer *p) {
  u8 rot = p->unk14;
  s32 jumpForce = 0;

  if (!(p->unk3A & gUnknown_030060E0[0])) return 0;

  if (gStageFlags & 0x80) {
    rot += 64;
    rot = -rot;
    rot -= 64;
  }

  p->unk27 ^= 1;

  if (PlayerCastCeilingSensor((u8)(rot + 128), p) <= 3) {
    p->unk27 ^= 1;
    return 0;
  }

  if (gStagePlayer.character == CHARACTER_AMY) {
    m4aSongNumStop(SE_AMY_GRINDING);
  } else {
    m4aSongNumStop(SE_GRINDING);
  }

  p->moveState |= MOVESTATE_IN_AIR;
  p->moveState &= ~0x1000020;
  p->moveState |= MOVESTATE_JUMPED;
  p->moveState &= ~0x800;

  gStagePlayer.itemEffect &= ~0x80;

  switch (p->character) {
    case 0:
    case 1:
    case 2:
      p->unk40 = CHARSTATE_SPIN;
      break;
    case CHARACTER_AMY:
      p->unk40 = CHARSTATE_AMY_JUMP;
      break;
  }

  if (p->moveState & MOVESTATE_IN_WATER) {
    jumpForce = RAIL_JUMP_IN_WATER;
  } else {
    jumpForce = RAIL_JUMP;
  }

  rot = p->unk14 - 64;
  p->speedAirY = ((gSineTable[rot * 4] >> 6) * jumpForce) >> 8;

  m4aSongNumStart(SE_JUMP);

  p->bodySprite->s.frameFlags &= ~SPRITE_PRIORITY(3);
  p->bodySprite->s.frameFlags |= SPRITE_PRIORITY(2);
  p->tailSprite->s.frameFlags &= ~SPRITE_PRIORITY(3);
  p->tailSprite->s.frameFlags |= SPRITE_PRIORITY(2);

  if (p->character != CHARACTER_AMY) {
    if (!(p->moveState & MOVESTATE_SPIN_ATTACK)) {
      p->moveState |= MOVESTATE_SPIN_ATTACK;
      PlayerSetHeight(p, 9);
      p->unkE = 6;
      p->unkF = 9;
    } else {
      p->moveState |= MOVESTATE_KEEPS_ITS_WAY;
    }
  }

  return 1;
}

/** PlayerLookUp, 0x0804471C: the first player looking up: once its wait has run out, the camera rises by 2 a frame
 *  until it shows 72 pixels more above, or below with the stage upside down; while it waits, the camera goes back by 2
 *  a frame. */
void PlayerLookUp(struct StagePlayer *p) {
  struct StageCamera *cam = &gStageCamera;

  if (p->unk15 == 0 || --p->unk15 == 0) {
    if (p->playerId == 0) {
      if (!(gStageFlags & 0x80)) {
        if (cam->unk22 + cam->unkE > -72) {
          cam->unk22 -= 2;
        }
      } else {
        if (cam->unk22 + cam->unkE < 72) {
          cam->unk22 += 2;
        }
      }
    }
  } else if (p->playerId == 0) {
    if (cam->unk22 > 0) {
      cam->unk22 -= 2;
    } else if (cam->unk22 < 0) {
      cam->unk22 += 2;
    }
  }
}

/** PlayerCrouchOrRoll, 0x080447A4: down held on the ground. Standing still, the player crouches, and once the first
 *  player's wait has run out the camera lowers by 2 a frame until it shows 60 pixels more below, or above with the stage
 *  upside down; while it waits, the camera goes back by 2 a frame. Moving, anyone but Amy curls into a roll with its
 *  sound, at a roll's height, and for the first player the wait starts again at 120 frames and the camera goes back by 2. */
void PlayerCrouchOrRoll(struct StagePlayer *p) {
  struct StageCamera *cam = &gStageCamera;

  p->unk40 = 2;

  if (p->speedGroundX == 0) {
    if (p->unk15 == 0 || --p->unk15 == 0) {
      if (p->playerId == 0) {
        if (!(gStageFlags & 0x80)) {
          if (cam->unk22 + cam->unkE < 60) {
            cam->unk22 += 2;
          }
        } else {
          if (cam->unk22 + cam->unkE > -60) {
            cam->unk22 -= 2;
          }
        }
      }
    } else if (p->playerId == 0) {
      if (cam->unk22 > 0) {
        cam->unk22 -= 2;
      } else if (cam->unk22 < 0) {
        cam->unk22 += 2;
      }
    }
  } else if (p->character != 3) {
    m4aSongNumStart(109);
    p->moveState |= 4;
    PlayerSetHeight(p, 9);
    p->unkE = 6;
    p->unkF = 9;
    p->unk40 = 5;

    if (p->playerId == 0) {
      p->unk15 = 120;
      if (p->playerId == 0) {
        if (cam->unk22 > 0) {
          cam->unk22 -= 2;
        } else if (cam->unk22 < 0) {
          cam->unk22 += 2;
        }
      }
    }
  }
}

/** PlayerLookUpDown, 0x0804489C: handles standing look-up, crouching, and vertical camera shift return. */
void PlayerLookUpDown(struct StagePlayer *p) {
  if ((u8)(p->unk40 - 12) <= 1) {
    if (p->playerId == 0) {
      p->unk15 = 120;
      if (p->playerId == 0) {
        if (gStageCamera.unk22 > 0) {
          gStageCamera.unk22 -= 2;
        } else if (gStageCamera.unk22 < 0) {
          gStageCamera.unk22 += 2;
        }
      }
    }
    return;
  }

  switch (p->unk38 & 0xC0) {
    case 0:
      if (p->playerId == 0) {
        p->unk15 = 120;
        if (p->playerId == 0) {
          if (gStageCamera.unk22 > 0) {
            gStageCamera.unk22 -= 2;
          } else if (gStageCamera.unk22 < 0) {
            gStageCamera.unk22 += 2;
          }
        }
      }
      if ((s8)p->unk40 == 2) {
        p->unk40 = 3;
      } else if ((s8)p->unk40 == 10) {
        p->unk40 = 11;
      }
      break;
    case 0x40:
      if (p->speedGroundX == 0) {
        p->unk40 = 10;
        PlayerLookUp(p);
      } else if (p->playerId == 0) {
        p->unk15 = 120;
        if (p->playerId == 0) {
          if (gStageCamera.unk22 > 0) {
            gStageCamera.unk22 -= 2;
          } else if (gStageCamera.unk22 < 0) {
            gStageCamera.unk22 += 2;
          }
        }
      }
      break;
    case 0x80:
      PlayerCrouchOrRoll(p);
      break;
  }
}

/** PlayerWaterUpdate, 0x08044A38: updates player underwater state, physics constants, drowning countdown, and bubbles. */
void PlayerWaterUpdate(struct StagePlayer *p) {
  p->moveState &= ~0x1000;

  if (gStageWater.currentWaterLevel >= 0 && (p->y >> 8) - 4 >= gStageWater.currentWaterLevel) {
    if (!(p->moveState & 0x40)) {
      p->moveState |= 0x40;
      p->moveState |= 0x1000;
      p->speedAirX >>= 1;
      p->speedAirY >>= 2;
      if ((p->character != 2 || (s8)p->unk3D != 9) && (s8)p->unk5C <= 0) {
        p->unk5C = 10;
        CreateWaterSplash(p->x >> 8, gStageWater.currentWaterLevel);
        m4aSongNumStart(190);
      }
    }

    if (!(p->moveState & 0x2000)) {
      p->unk2C = 0x240;
      p->unk30 = 4;
      p->unk34 = 48;
    } else {
      p->unk2C = 0x3C0;
      p->unk30 = 18;
      p->unk34 = 96;
    }

    p->unk5B--;
    if ((s8)p->unk5B <= 0) {
      u8 air = p->unk5A;
      p->unk5A = air - 1;
      switch ((s8)(air - 2)) {
        case 9:
          if (p->playerId == 0) {
            gUnknown_03005040[4] = 16;
          }
          break;
        case 10:
          CreateDrowningCountdown(p, 5);
          break;
        case 8:
          CreateDrowningCountdown(p, 4);
          break;
        case 6:
          CreateDrowningCountdown(p, 3);
          break;
        case 4:
          CreateDrowningCountdown(p, 2);
          break;
        case 2:
          CreateDrowningCountdown(p, 1);
          break;
        case 0:
          CreateDrowningCountdown(p, 0);
          break;
      }

      if ((s8)p->unk5A < 0) {
        p->moveState |= 0x80;
        p->speedAirY = 0;
        CreateAirBubble(p->x, p->y - 0xC00, 0, 1);
        PlayerDrown(p);
      }
      p->unk5B = 60;
    }

    if ((gUnknown_03005120 & 0xF) == 0) {
      gPseudoRandom = gPseudoRandom * 0x196225 + 0x3C6EF35F;
      if ((gPseudoRandom & 0x300) == 0) {
        s32 bx = (p->moveState & 1) ? -0x400 : 0x400;
        CreateAirBubble(p->x + bx, p->y - 0x400, 0, 0);
      }
    }
  } else {
    if (p->moveState & 0x40) {
      p->moveState &= ~0x40;
      p->moveState |= 0x1000;
      p->speedAirY <<= 1;
      if ((p->character != 2 || (s8)p->unk3D != 9) && (s8)p->unk5C <= 0) {
        p->unk5C = 10;
        CreateWaterSplash(p->x >> 8, gStageWater.currentWaterLevel);
        m4aSongNumStart(190);
      }
    }

    if (!(p->moveState & 0x2000)) {
      p->unk2C = 0x480;
      p->unk30 = 8;
      p->unk34 = 96;
    } else {
      p->unk2C = 0x780;
      p->unk30 = 36;
      p->unk34 = 192;
    }

    p->unk5B = 60;
    p->unk5A = 30;
    if (p->playerId == 0) {
      m4aSongNumStop(27);
    }
  }

  if (p->itemEffect & 4) {
    p->unk2C <<= 1;
    p->unk30 <<= 1;
    p->unk34 <<= 1;
  } else if (p->itemEffect & 0x10) {
    p->unk2C >>= 2;
    p->unk30 >>= 2;
    p->unk34 >>= 2;
  }

  if ((s8)p->unk5C != 0) {
    p->unk5C--;
  }
}


/** PlayerSensorPairDown, 0x08046EAC: how far the ground is under the player's two feet, the nearer of the two, which
 *  way it turns there and the farther in `out`; going up, the platforms one passes through are left out. */
s32 PlayerSensorPairDown(struct StagePlayer *p, u8 *rot, s32 *out) {
  u8 rotLocal;
  s32 outLocal;
  u8 firstRot, secondRot;
  s32 pos, other;
  s32 pos2, other2;
  u32 layer;
  s32 first, second;
  s32 result;

  if (rot == NULL) rot = &rotLocal;
  if (out == NULL) out = &outLocal;

  pos = (p->y >> 8) + p->unkF;
  other = (p->x >> 8) - (2 + p->unkE);
  layer = p->unk27;
  if (p->speedAirY < 0) layer |= 0x80;
  first = PlayerSensorCast(pos, other, layer, 8, &firstRot, CODE(GetTileHeightAndRotation));
  pos2 = (p->y >> 8) + p->unkF;
  other2 = (p->x >> 8) + (2 + p->unkE);
  layer = p->unk27;
  if (p->speedAirY < 0) layer |= 0x80;
  second = PlayerSensorCast(pos2, other2, layer, 8, &secondRot, CODE(GetTileHeightAndRotation));
  if (first < second) {
    result = first;
    *rot = firstRot;
    *out = second;
  } else {
    result = second;
    *rot = secondRot;
    *out = first;
  }
  return result;
}

/** PlayerSensorPairLeft, 0x08042590: how far a wall is to the player's left at its head and its feet, the nearer of
 *  the two, which way it turns there and the farther in `out`; rising fast, the platforms one passes through count. */
s32 PlayerSensorPairLeft(struct StagePlayer *p, u8 *rot, s32 *out) {
  u8 rotLocal;
  s32 outLocal;
  u8 firstRot, secondRot;
  s32 pos, other;
  s32 pos2, other2;
  u32 layer;
  s32 first, second;
  s32 result;

  if (rot == NULL) rot = &rotLocal;
  if (out == NULL) out = &outLocal;

  pos = (p->x >> 8) - (2 + p->unkE);
  other = (p->y >> 8) - p->unkF;
  layer = p->unk27;
  if (p->speedAirY < 0x300) layer |= 0x80;
  first = PlayerSensorCast(pos, other, layer, -8, &firstRot, CODE(GetTileWidthAndRotation));
  pos2 = (p->x >> 8) - (2 + p->unkE);
  other2 = (p->y >> 8) + p->unkF;
  layer = p->unk27;
  if (p->speedAirY < 0x300) layer |= 0x80;
  second = PlayerSensorCast(pos2, other2, layer, -8, &secondRot, CODE(GetTileWidthAndRotation));
  if (first < second) {
    result = first;
    *rot = firstRot;
    *out = second;
  } else {
    result = second;
    *rot = secondRot;
    *out = first;
  }
  return result;
}

/** PlayerSensorPairUp, 0x0804273C: how far the ceiling is over the player's two sides, the nearer of the two, which
 *  way it turns there and the farther in `out`; rising fast, the platforms one passes through count. */
s32 PlayerSensorPairUp(struct StagePlayer *p, u8 *rot, s32 *out) {
  u8 rotLocal;
  s32 outLocal;
  u8 firstRot, secondRot;
  s32 pos, other;
  s32 pos2, other2;
  u32 layer;
  s32 first, second;
  s32 result;

  if (rot == NULL) rot = &rotLocal;
  if (out == NULL) out = &outLocal;

  pos = (p->y >> 8) - p->unkF;
  other = (p->x >> 8) - (2 + p->unkE);
  layer = p->unk27;
  if (p->speedAirY < 0x300) layer |= 0x80;
  first = PlayerSensorCast(pos, other, layer, -8, &firstRot, CODE(GetTileHeightAndRotation));
  pos2 = (p->y >> 8) - p->unkF;
  other2 = (p->x >> 8) + (2 + p->unkE);
  layer = p->unk27;
  if (p->speedAirY < 0x300) layer |= 0x80;
  second = PlayerSensorCast(pos2, other2, layer, -8, &secondRot, CODE(GetTileHeightAndRotation));
  if (first < second) {
    result = first;
    *rot = firstRot;
    *out = second;
  } else {
    result = second;
    *rot = secondRot;
    *out = first;
  }
  return result;
}

/** PlayerSensorPairRight, 0x08042668: how far a wall is to the player's right at its head and its feet, the nearer
 *  of the two, which way it turns there and the farther in `out`; rising fast, the platforms one passes through count. */
s32 PlayerSensorPairRight(struct StagePlayer *p, u8 *rot, s32 *out) {
  u8 rotLocal;
  s32 outLocal;
  u8 firstRot, secondRot;
  s32 pos, other;
  s32 pos2, other2;
  u32 layer;
  s32 first, second;
  s32 result;

  if (rot == NULL) rot = &rotLocal;
  if (out == NULL) out = &outLocal;

  pos = (p->x >> 8) + (2 + p->unkE);
  other = (p->y >> 8) - p->unkF;
  layer = p->unk27;
  if (p->speedAirY < 0x300) layer |= 0x80;
  first = PlayerSensorCast(pos, other, layer, 8, &firstRot, CODE(GetTileWidthAndRotation));
  pos2 = (p->x >> 8) + (2 + p->unkE);
  other2 = (p->y >> 8) + p->unkF;
  layer = p->unk27;
  if (p->speedAirY < 0x300) layer |= 0x80;
  second = PlayerSensorCast(pos2, other2, layer, 8, &secondRot, CODE(GetTileWidthAndRotation));
  if (first < second) {
    result = first;
    *rot = firstRot;
    *out = second;
  } else {
    result = second;
    *rot = secondRot;
    *out = first;
  }
  return result;
}

/** PlayerCastCeilingSensor, 0x08043AA4: how far the ceiling is from the player in the direction given, rounded to
 *  its quarter of a turn, through the pair of sensors that faces that way. */
s32 PlayerCastCeilingSensor(u8 angle, struct StagePlayer *p) {
  u8 rot[4];
  s32 outs[4];
  s32 result = 0;
  s32 quarter, side;
#ifdef MATCHING
  // the original's compiler kept what the sensor found in r3
  register s32 found asm("r3");
#else
  s32 found;
#endif

  p->unk19 = angle;
  p->unk18 = angle;

  quarter = (angle + 0x20) & 0xC0;
#ifdef MATCHING
  // and shifted the quarter as a signed number
  asm("asr %0, %1, #6" : "=r"(side) : "r"(quarter));
#else
  side = quarter >> 6;
#endif

  switch (side) {
    case 0: {
      u8 *at = rot;
      u8 turn;
      found = PlayerSensorPairDown(p, at, &outs[0]);
      turn = *at;
      // the way the ceiling turns there, which nothing after reads
      if (rot[0] & 1) {
        *at = result;
      } else if (gStageFlags & 0x80) {
        s32 upside = -0x80 - turn;
        *at = upside;
      }
      result = found;
    } break;
    case 1: {
      u8 *at = rot;
      u8 turn;
      found = PlayerSensorPairLeft(p, at, &outs[1]);
      turn = *at;
      // the way the ceiling turns there, which nothing after reads
      if (turn & 1) {
        *at = result;
      } else if (gStageFlags & 0x80) {
        s32 upside = -0x80 - turn;
        *at = upside;
      }
      result = found;
    } break;
    case 2: {
      u8 *at = rot;
      u8 turn;
      found = PlayerSensorPairUp(p, at, &outs[2]);
      turn = *at;
      // the way the ceiling turns there, which nothing after reads
      if (turn & 1) {
        *at = result;
      } else if (gStageFlags & 0x80) {
        s32 upside = -0x80 - turn;
        *at = upside;
      }
      result = found;
    } break;
    case 3: {
      u8 *at = rot;
      u8 turn;
      found = PlayerSensorPairRight(p, at, &outs[3]);
      turn = *at;
      // the way the ceiling turns there, which nothing after reads
      if (turn & 1) {
        *at = result;
      } else if (gStageFlags & 0x80) {
        s32 upside = -0x80 - turn;
        *at = upside;
      }
      result = found;
    } break;
  }

  return result;
}

void PlayerUpdateAirInput(struct StagePlayer *p);

/** PlayerSensorPairUpTurned, 0x08046DB4: the ceiling over the player as PlayerSensorPairUp finds it, with the way it
 *  turns put right: none on a flat tile, and turned over when the stage is upside down. */
s32 PlayerSensorPairUpTurned(struct StagePlayer *p, u8 *rot, s32 *out) {
  s32 result;
  u8 rotLocal;
  s32 outLocal;
  s32 turn;

  if (rot == NULL) rot = &rotLocal;
  if (out == NULL) out = &outLocal;

  result = PlayerSensorPairUp(p, rot, out);
  turn = *rot;
  if (turn & 1) {
    *rot = 0;
  } else if (gStageFlags & 0x80) {
    s32 upside = -0x80;
    upside -= turn;
    *rot = upside;
  }
  return result;
}

/** PlayerSensorPairDownTurned, 0x08046E00: the ground under the player as PlayerSensorPairDown finds it, with the way
 *  it turns put right: none on a flat tile, and turned over when the stage is upside down. */
s32 PlayerSensorPairDownTurned(struct StagePlayer *p, u8 *rot, s32 *out) {
  s32 result;
  u8 rotLocal;
  s32 outLocal;
  s32 turn;

  if (rot == NULL) rot = &rotLocal;
  if (out == NULL) out = &outLocal;

  result = PlayerSensorPairDown(p, rot, out);
  turn = *rot;
  if (turn & 1) {
    *rot = 0;
  } else if (gStageFlags & 0x80) {
    s32 upside = -0x80;
    upside -= turn;
    *rot = upside;
  }
  return result;
}

/** PlayerLand, 0x08042814: the player touches the ground: its standing pose and height unless it's on a spring's
 *  run, out of its roll, and the jump's, the air dash's and the characters' own air moves over. */
void PlayerLand(struct StagePlayer *p) {
  if (!(p->moveState & 0x200)) {
    if (!(p->moveState & 0x800000)) p->unk40 = 4;
    if (p->moveState & 4) {
      p->moveState &= ~4;
      PlayerSetHeight(p, 14);
    }
    p->unkE = 6;
    p->unkF = 14;
  }

  p->moveState &= ~0x20;
  p->moveState &= ~0x100;
  p->moveState &= ~0x400;
  p->unk3D = 0;
  p->unk3E = 0;
  p->unk3F = 0;
  p->moveState &= ~0x8000;

  if (p->character == 1) m4aSongNumStop(120);
  if (p->character == 3) p->moveState &= ~0x6000000;

  p->unk58 = 0;
  PlayerUpdateAirInput(p);
  p->moveState &= ~0x12;
}
