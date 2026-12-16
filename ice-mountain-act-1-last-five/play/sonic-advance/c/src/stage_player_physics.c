// Player slope/movement physics, special move dispatch, and wall collision in C.
#include "stage_init.h"
#include "extra_hooks.h"

extern const s16 gSineTable[];

typedef s32 (*SensorFunc)(s32 pos, s32 other, u32 layer, u8 *outRotation);
s32 PlayerSensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation, SensorFunc func);
s32 GetTileWidthAndRotation(s32 x, s32 y, u32 layerAndFlags, u8 *outRotation);
s32 PlayerCastWallSensor(u8 angle, struct StagePlayer *p);
void PlayerGroundCollisionWall(struct StagePlayer *p);
void PlayerAirGravity(struct StagePlayer *p);
void PlayerAirControl(struct StagePlayer *p);
void PlayerApplyGravity(struct StagePlayer *p);
void PlayerUpdateAirRotation(struct StagePlayer *p);
void PlayerUpdateAirInput(struct StagePlayer *p);
void PlayerUpdateAirTimer(struct StagePlayer *p);
void PlayerSpecialState(struct StagePlayer *p);
s32 PlayerCheckRailJump(struct StagePlayer *p);
void PlayerRailSpeed(struct StagePlayer *p);
void PlayerAirCollision(struct StagePlayer *p);
void PlayerSpecialMove1(struct StagePlayer *p);
void PlayerSpecialMove2(struct StagePlayer *p);
void PlayerAirSpecialAction(struct StagePlayer *p);

/** PlayerApplySlopeForce, 0x08046F78: adds slope gravity to ground speed when standing on an incline. */
void PlayerApplySlopeForce(struct StagePlayer *p) {
  u8 rot = p->unk14;
  if (((rot + 96) & 0xFF) <= 191) {
    s32 force = ((gSineTable[rot * 4] >> 6) * 3) >> 5;
    if (p->speedGroundX != 0) {
      p->speedGroundX += force;
    }
  }
}

/** PlayerRollSlopeForce, 0x08046FE4: a rolling player on a slope that isn't too steep, and moving, speeds up by 60
 *  256ths of the slope's sine down it, and slows by a quarter of that going up it. */
void PlayerRollSlopeForce(struct StagePlayer *p) {
  s32 speed = p->speedGroundX;
  u8 rot = p->unk14;

  if (((rot + 96) & 0xFF) <= 191 && speed != 0) {
    s32 force = (gSineTable[rot * 4] >> 6) * 60;
    s32 change = force >> 8;

    if ((speed > 0 && change > 0) || (speed <= 0 && change < 0)) {
      // rolling down the slope: all of it
    } else {
      change = force >> 10;
    }
    speed += change;
    p->speedGroundX = speed;
  }
}

/** PlayerSetSpeedFromGround, 0x08047078: the player's speed along the ground split into its speeds across and down,
 *  by the ground's angle. */
void PlayerSetSpeedFromGround(struct StagePlayer *p) {
  s32 speed = p->speedGroundX;
  u8 rot = p->unk14;

  p->speedAirX = ((gSineTable[rot * 4 + 256] >> 6) * speed) >> 8;
  p->speedAirY = ((gSineTable[rot * 4] >> 6) * speed) >> 8;
}

/** PlayerUpdatePosition, 0x080470B4: integrates air velocity into player coordinates, inverting Y on gravity flip. */
void PlayerUpdatePosition(struct StagePlayer *p) {
  p->x += p->speedAirX;
  if ((gStageFlags ^ gUnknown_0300502C) & 0x80) {
    p->speedAirY = -p->speedAirY;
  }
  if (gStageFlags & 0x80) {
    p->y -= p->speedAirY;
  } else {
    p->y += p->speedAirY;
  }
}

/** PlayerCheckSlopeFall, 0x080471A0: decrements control lock or detaches the player from steep slopes when too slow. */
void PlayerCheckSlopeFall(struct StagePlayer *p) {
  if (!(p->moveState & 0x800)) {
    if ((s16)p->unk1A != 0) {
      p->unk1A--;
    } else if ((p->unk14 + 32) & 0xC0) {
      s32 spd = p->speedGroundX;
      if (spd < 0) spd = -spd;
      if (spd <= 0x1DF) {
        p->speedGroundX = 0;
        p->moveState |= 2;
        p->unk1A = 30;
      }
    }
  }
}

/** PlayerTrySpindash, 0x080474D4: initiates a ground special attack when the action button is pressed on flat ground. */
void PlayerTrySpindash(struct StagePlayer *p) {
  if (!(p->moveState & 0x400) && (s8)(p->unk14 + 64) > 0 && !(p->moveState & 0x20) && (p->unk3A & gUnknown_030060E0[1])) {
    if (p->moveState & 1) {
      p->speedGroundX = -0x200;
    } else {
      p->speedGroundX = 0x200;
    }
    p->speedAirX = 0;
    p->unk3E++;
    p->unk40 = 45;
    m4aSongNumStart(109);
  }
}

// how much a roll slows each frame, in 256ths of a pixel a frame, and how fast the somersault sends the player
#define ROLL_SLOWING 8
#define SOMERSAULT_SPEED 0x300
// the player faces left
#define MOVESTATE_FACING_LEFT 0x1
// what the player does: standing, and the somersault
#define CHARSTATE_IDLE 0
#define CHARSTATE_SOMERSAULT 46
// the somersault's sound
#define SE_SOMERSAULT 121

/** PlayerSpecialMove1, 0x08047538: a frame of Sonic's roll along the ground: it slows by 8 a frame to a stop, when he
 *  stands again, and attack pressed turns it into a somersault the way he faces, with its sound. Then the walls. */
void PlayerSpecialMove1(struct StagePlayer *p) {
  s32 speed = p->speedGroundX;

  if (speed > 0) {
    if (speed - ROLL_SLOWING < 0) {
      speed = 0;
    } else {
      speed -= ROLL_SLOWING;
    }
    p->speedGroundX = speed;
  } else if (speed < 0) {
    if (speed + ROLL_SLOWING > 0) {
      speed = 0;
    } else {
      speed += ROLL_SLOWING;
    }
    p->speedGroundX = speed;
  }

  PlayerSetSpeedFromGround(p);

  if (p->speedGroundX == 0) {
    p->unk40 = CHARSTATE_IDLE;
    p->unk3E = 0;
  }

  // the buttons pressed this frame
  if (p->unk3A & gUnknown_030060E0[1]) {
    if (p->moveState & MOVESTATE_FACING_LEFT) {
      p->speedGroundX = -SOMERSAULT_SPEED;
    } else {
      p->speedGroundX = SOMERSAULT_SPEED;
    }

    p->unk3E++;
    p->unk3F = 0;
    p->unk40 = CHARSTATE_SOMERSAULT;

    m4aSongNumStart(SE_SOMERSAULT);
  }

  PlayerGroundCollisionWall(p);
}

// what follows the somersault, by the button pressed first during it: attack's, or jump's
#define SOMERSAULT_THEN_ATTACK 1
#define SOMERSAULT_THEN_JUMP 2

/** PlayerSpecialMove2, 0x080475C8: a frame of Sonic's somersault: it slows as the roll does, and the first of attack
 *  and jump pressed during it is kept for when it ends. Then the walls. */
void PlayerSpecialMove2(struct StagePlayer *p) {
  s32 speed = p->speedGroundX;

  if (speed > 0) {
    if (speed - ROLL_SLOWING < 0) {
      speed = 0;
    } else {
      speed -= ROLL_SLOWING;
    }
    p->speedGroundX = speed;
  } else if (speed < 0) {
    if (speed + ROLL_SLOWING > 0) {
      speed = 0;
    } else {
      speed += ROLL_SLOWING;
    }
    p->speedGroundX = speed;
  }

  PlayerSetSpeedFromGround(p);

  if ((s8)p->unk3F == 0 && (p->unk3A & gUnknown_030060E0[1])) {
    p->unk3F = SOMERSAULT_THEN_ATTACK;
  }
  if ((s8)p->unk3F == 0 && (p->unk3A & gUnknown_030060E0[0])) {
    p->unk3F = SOMERSAULT_THEN_JUMP;
  }

  PlayerGroundCollisionWall(p);
}

/** PlayerSpecialMoveDispatch, 0x08047634: steps the player's ground attack state machine. */
s32 PlayerSpecialMoveDispatch(struct StagePlayer *p) {
  switch ((s8)p->unk3E) {
    case 0:
      PlayerTrySpindash(p);
      return (s8)p->unk3E;
    case 1:
      PlayerSpecialMove1(p);
      return (s8)p->unk3E;
    case 2:
      PlayerSpecialMove2(p);
      return (s8)p->unk3E;
    case 3: {
      s32 spd = p->speedGroundX;
      if (spd > 0) {
        spd -= 32;
        if (spd < 0) spd = 0;
        p->speedGroundX = spd;
      } else if (spd < 0) {
        spd += 32;
        if (spd > 0) spd = 0;
        p->speedGroundX = spd;
      }
      PlayerSetSpeedFromGround(p);
      if (p->speedGroundX == 0) {
        p->unk40 = 48;
        p->unk3E++;
      }
      PlayerGroundCollisionWall(p);
      return (s8)p->unk3E;
    }
    case 4:
      return (s8)p->unk3E;
    default:
      return 0;
  }
}

// the slowest a player grinds, how much a rail slows them each frame, and what they look like on it
#define GRIND_SPEED_MIN 0xC0
#define GRIND_SLOWING 8
#define CHARSTATE_GRINDING 16
// the buttons: left, and right or down
#define DPAD_LEFT 0x20
#define DPAD_RIGHT_DOWN 0x90

/** PlayerRailSpeed, 0x080449A4: a frame of a grind's speed: with right or down held, what the rail's slope adds, then 8
 *  less, and 8 less again with left held, but never too slow to go on. */
void PlayerRailSpeed(struct StagePlayer *p) {
  s32 speed;
  s32 rot;
  s32 slowest;

  if (p->unk38 & DPAD_RIGHT_DOWN) {
    if (((p->unk14 + 96) & 0xFF) < 192) {
      p->speedGroundX += ((gSineTable[p->unk14 * 4] >> 6) * 5) >> 5;
    }
  }

  speed = p->speedGroundX;

  if (p->unk38 & DPAD_LEFT) {
    speed -= GRIND_SLOWING;
    slowest = GRIND_SPEED_MIN;
    if (speed < slowest) speed = slowest;
  }

  speed -= GRIND_SLOWING;
  slowest = GRIND_SPEED_MIN;
  if (speed < slowest) speed = slowest;

  p->speedGroundX = speed;

  p->unk40 = CHARSTATE_GRINDING;

  speed = p->speedGroundX;
  rot = p->unk14;
  p->speedAirX = ((gSineTable[rot * 4 + 256] >> 6) * speed) >> 8;
  p->speedAirY = ((gSineTable[rot * 4] >> 6) * speed) >> 8;
}

/** PlayerSpecialState, 0x08047284: a frame of grinding on a rail: unless the player jumps off, their speed along it,
 *  the stage's edges, where that takes them, and the floor. */
void PlayerSpecialState(struct StagePlayer *p) {
  if (!PlayerCheckRailJump(p)) {
    PlayerRailSpeed(p);
    PlayerClampToStageBounds(p);

    p->x += p->speedAirX;
    if ((gStageFlags ^ gUnknown_0300502C) & 0x80) {
      p->speedAirY = -p->speedAirY;
    }
    if (gStageFlags & 0x80) {
      p->y -= p->speedAirY;
    } else {
      p->y += p->speedAirY;
    }

    PlayerFloorCollision(p);
  }
}

/** PlayerUpdateMovementState, 0x08047378: dispatches ground, airborne, rolling, and jumping player physics. */
void PlayerUpdateMovementState(struct StagePlayer *p) {
  switch (p->moveState & 6) {
    case 0:
      if (p->moveState & 0x1000000) {
        PlayerSpecialState(p);
      } else if ((s8)p->unk3E == 0) {
#ifndef MATCHING
        {
          int boosting = sa_rush_ground(p);
          if (boosting == 2) break;
          if (boosting == 1) goto ground_move;
        }
#endif
        if (gGameMode != 6 && PlayerSpecialMoveDispatch(p) != 0) break;
        if (PlayerCheckJump(p) != 0) break;
        if (PlayerCheckCrouchOrRoll(p) != 0) break;
        PlayerApplySlopeForce(p);
        PlayerGroundAccel(p);
        goto ground_move;
      } else {
        PlayerApplySlopeForce(p);
        if (gGameMode != 6) {
          PlayerSpecialMoveDispatch(p);
        }
        goto ground_move;
      }
      break;
    case 2:
      PlayerUpdateAirInput(p);
      PlayerUpdateAirTimer(p);
      PlayerAirControl(p);
      PlayerAirGravity(p);
      PlayerClampToStageBounds(p);
      PlayerUpdatePosition(p);
      PlayerApplyGravity(p);
      PlayerUpdateAirRotation(p);
      PlayerAirCollision(p);
      break;
    case 4:
      PlayerUpdateAirInput(p);
      PlayerUpdateAirTimer(p);
      if (PlayerCheckCrouchOrRoll(p) != 0) break;
      PlayerRollSlopeForce(p);
      PlayerRollDecel(p);
    ground_move:
      PlayerClampToStageBounds(p);
      PlayerUpdatePosition(p);
      PlayerFloorCollision(p);
      PlayerCheckSlopeFall(p);
      break;
    case 6:
      PlayerUpdateAirInput(p);
      PlayerUpdateAirTimer(p);
      if (gGameMode != 6) {
        PlayerAirSpecialAction(p);
      }
      PlayerAirControl(p);
      PlayerAirGravity(p);
      PlayerClampToStageBounds(p);
      PlayerUpdatePosition(p);
      PlayerApplyGravity(p);
      PlayerUpdateAirRotation(p);
      PlayerAirCollision(p);
      break;
  }
}

/** PlayerWallCollision, 0x08043C64: casts a forward wall sensor and halts the player against solid surfaces. */
void PlayerWallCollision(struct StagePlayer *p) {
  u8 angle;
  s32 dist;

  if (p->speedGroundX == 0) return;

  {
    u8 offset = 64;
    if (p->speedGroundX >= 0) offset = 192;
    angle = p->unk14;
    angle += offset;
  }
  dist = PlayerCastWallSensor(angle, p) << 8;
  if (dist > 0) return;

  switch ((s32)((angle + 32) & 0xC0) >> 6) {
    case 0:
      p->y += dist;
      p->speedAirY = 0;
      break;
    case 1:
      p->x -= dist;
      goto hit_wall;
    case 2:
      p->y -= dist;
      p->speedAirY = 0;
      p->moveState |= 2;
      break;
    case 3:
      p->x += dist;
    hit_wall:
      p->speedAirX = 0;
      p->moveState = (p->moveState | 0x20) & ~4;
      PlayerSetHeight(p, 14);
      p->unkE = 6;
      p->unkF = 14;
      p->speedGroundX = 0;
      break;
  }

  p->unk3E = 0;
  p->unk3F = 0;
}

/** PlayerGroundCollisionWall, 0x08043D0C: a player moving along the ground in a special move casts the wall sensor the
 *  way it moves, and against a wall is put back out of it: on a floor or a ceiling its speed down stops, a ceiling
 *  putting it in the air, and on a wall to either side its speed across and along the ground stop, its spin with
 *  them, and it stands up again. */
void PlayerGroundCollisionWall(struct StagePlayer *p) {
  u8 turn;
  u32 sum;
  u8 angle;
  s32 dist;

  if (p->speedGroundX == 0) {
    return;
  }

  turn = 64;
  if (p->speedGroundX >= 0) {
    turn = 192;
  }

  // the turn added to the ground's angle the way the original adds them
  sum = p->unk14 + turn;
  angle = sum;

  dist = PlayerCastWallSensor(angle, p) << 8;

  if (dist <= 0) {
    switch (((angle + 32) & 0xC0) >> 6) {
      case 0:
        p->y += dist;
        p->speedAirY = 0;
        break;
      case 1:
        p->x -= dist;
        p->speedAirX = 0;
        p->moveState &= ~4;
        STAND_UP(p);
        p->speedGroundX = 0;
        break;
      case 2:
        p->y -= dist;
        p->speedAirY = 0;
        p->moveState |= 2;
        break;
      case 3:
        p->x += dist;
        p->speedAirX = 0;
        p->moveState &= ~4;
        STAND_UP(p);
        p->speedGroundX = 0;
        break;
    }
  }
}

/** PlayerRollDecel, 0x08043DA8: a rolling player, when its controls aren't locked, brakes by 24 a frame holding against
 *  its roll, to 96 the other way once it passes 0, or faces the way it holds; it slows by half its acceleration, never
 *  past 0, and stopped it stands, or crouches with down held, at a standing height, unless it's made to roll, when it
 *  rolls on at 0x300 the way it faces, with the roll's sound. Then its speed is split into its axes and walls stop it. */
void PlayerRollDecel(struct StagePlayer *p) {
  s32 speed;

  if ((s16)p->unk1A == 0) {
    switch (p->unk38 & 0x30) {
      case 0x20: {
        s32 left = p->speedGroundX;

        if (left <= 0) {
          p->moveState |= 1;
        } else {
          left -= 24;
          if (left < 0) {
            left = -96;
          }
          p->speedGroundX = left;
        }
        break;
      }
      case 0x10: {
        s32 right = p->speedGroundX;

        if (right >= 0) {
          p->moveState &= ~1;
        } else {
          right += 24;
          if (right > 0) {
            right = 96;
          }
          p->speedGroundX = right;
        }
        break;
      }
    }
  }

  {
    s32 decel = p->unk30 >> 1;

    speed = p->speedGroundX;
    if (speed < 0) {
      speed += decel;
      if (speed > 0) {
        speed = 0;
      }
      p->speedGroundX = speed;
    } else if (speed > 0) {
      speed -= decel;
      if (speed < 0) {
        speed = 0;
      }
      p->speedGroundX = speed;
    }
  }

  if (speed == 0) {
    if (!(p->moveState & 0x200)) {
      p->moveState &= ~4;
      if (p->unk38 & 0x80) {
        p->unk40 = 2;
      } else {
        p->unk40 = 4;
      }
      PlayerSetHeight(p, 14);
      p->unkE = 6;
      p->unkF = 14;
    } else {
      speed = 0x300;
      if (p->moveState & 1) {
        speed = -speed;
      }
      p->speedGroundX = speed;
      m4aSongNumStart(109);
    }
  }

  PlayerSetSpeedFromGround(p);
  PlayerWallCollision(p);
}

/** PlayerCastWallSensor, 0x08043B74: how far a wall is from the player in the direction given, rounded to its quarter
 *  of a turn, looking along the ground's columns or rows from just past the player's side. */
s32 PlayerCastWallSensor(u8 angle, struct StagePlayer *p) {
  s32 turn;
  s32 result;
  s32 x = p->x >> 8;
  s32 y = p->y >> 8;

  p->unk19 = angle;
  turn = (s8)angle;
  p->unk18 = ((u32)angle << 24) >> 24;

  // to the nearest quarter of a turn, an eighth either way of it
  if (((angle + 0x20) << 24) > 0) {
    if (turn <= 0) {
#ifdef MATCHING
      // the original's compiler kept this way apart from the other +0x20
      asm("");
#endif
      angle += 0x20;
    } else {
      angle += 0x1F;
    }
  } else {
    if (turn <= 0) {
      angle += 0x1F;
    } else {
      angle += 0x20;
    }
  }

  switch (angle >> 6) {
    case 0: {
      s32 at = y + 2;
      result = PlayerSensorCast(at + p->unkE, x, p->unk27, 8, NULL, CODE(GetTileHeightAndRotation));
    } break;
    case 2: {
      s32 at = y - 2;
      result = PlayerSensorCast(at - p->unkE, x, p->unk27, -8, NULL, CODE(GetTileHeightAndRotation));
    } break;
    case 1: {
      s32 at = x - 2;
      result = PlayerSensorCast(at - p->unkE, y, p->unk27, -8, NULL, CODE(GetTileWidthAndRotation));
    } break;
    case 3: {
      s32 at = x + 2;
      result = PlayerSensorCast(at + p->unkE, y, p->unk27, 8, NULL, CODE(GetTileWidthAndRotation));
    } break;
    default:
      result = 0;
  }

  return result;
}

s32 PlayerDoubleTapDirection(s32 frames);

/** PlayerAirSpecialAction, 0x080476E0: in the air, once a jump, a double tap of left or right within ten frames is
 *  the air dash: its pose and sound, and a push that way of a quarter of the top speed, with the fall stopped. */
void PlayerAirSpecialAction(struct StagePlayer *p) {
  s32 dir;

  if ((s8)p->unk3D != 0) return;
  if (!(p->moveState & 0x100)) return;

  dir = PlayerDoubleTapDirection(10);
  if (dir == 0) return;

  p->unk3D = 2;
  p->unk40 = 44;
  m4aSongNumStart(112);
  if (dir > 0) {
    p->speedAirX += p->unk2C >> 2;
  } else if (dir < 0) {
    p->speedAirX -= p->unk2C >> 2;
  }
  p->speedAirY = 0;
}

void PlayerSonicAirAction(struct StagePlayer *p);
void PlayerTailsAirAction(struct StagePlayer *p);
void PlayerKnucklesAirAction(struct StagePlayer *p);

/** PlayerAirGravity, 0x0804456C: left and right in the air, twice as quick as on the ground and up to the top speed,
 *  turning the player to face that way unless it's springing, and while it rises, the air slowing it a little. */
void PlayerAirGravity(struct StagePlayer *p) {
  s32 accel = p->unk30 * 2;
  s32 top = p->unk2C;

  if ((s8)p->unk40 == 15) return;
#ifndef MATCHING
  if (sa_rush_air(p)) return;
#endif

  if (!(p->moveState & 0x10)) {
    // the speed as the original's compiler kept it: a halfword, and the signed number it reads as
    s16 signedSpeed;
    u16 speed = p->speedAirX;

    if (p->unk38 & 0x20) {
#ifdef MATCHING
      signedSpeed = speed;
#endif
      if ((s8)p->unk40 != 23) p->moveState |= 1;
      signedSpeed = speed;
      speed = signedSpeed - accel;
      signedSpeed = speed;
      if (signedSpeed < -top) {
        speed = signedSpeed + accel;
        signedSpeed = speed;
        if (signedSpeed > -top) speed = -top;
      }
    } else if (p->unk38 & 0x10) {
      if ((s8)p->unk40 != 23) p->moveState &= ~1;
      signedSpeed = speed;
      speed = signedSpeed + accel;
      signedSpeed = speed;
      if (signedSpeed > top) {
        speed = signedSpeed - accel;
        signedSpeed = speed;
        if (signedSpeed < top) speed = top;
      }
    }
#ifdef MATCHING
    p->speedAirX = (accel = speed);
#else
    p->speedAirX = speed;
#endif
  }

  // the air's drag, a thirty-second of the speed, while rising
  if ((u16)p->speedAirY > 0xBCFF) {
    s16 speed = p->speedAirX;
    s16 drag = p->speedAirX >> 5;
    if (drag < 0) {
      speed -= drag;
      if (speed > 0) speed = 0;
      p->speedAirX = speed;
    } else if (drag > 0) {
      speed -= drag;
      if (speed < 0) speed = 0;
      p->speedAirX = speed;
    }
  }
}

/** PlayerAirControl, 0x0804463C: a jump cut short when its button is let go, the character's own move when it's
 *  pressed again in the air, and a fall's speed kept under its limit. */
void PlayerAirControl(struct StagePlayer *p) {
  u32 state = p->moveState;
  u32 underwater = state & 0x40;
  s16 cap = -0x180;

  if (!underwater) cap = -0x300;

  if (state & 0x100) {
    if (p->speedAirY < cap) {
      if (!(p->unk38 & gUnknown_030060E0[0])) p->speedAirY = cap;
    } else if (gGameMode != 6 && (s8)p->unk3D == 0 && (p->unk3A & gUnknown_030060E0[0]) && (s8)p->unk40 != 15) {
      p->moveState = state & ~0x10;
      p->unk3D = 1;
      switch (p->character) {
        case 0:
          PlayerSonicAirAction(p);
          break;
        case 1:
          PlayerTailsAirAction(p);
          break;
        case 2:
          PlayerKnucklesAirAction(p);
          break;
      }
    }
  } else if (!(state & 0x200)) {
    if (p->speedAirY < -0xBD0) p->speedAirY = -0xBD0;
  }
}

/** PlayerApplyGravity, 0x08047100: the fall a frame faster, less under water. */
void PlayerApplyGravity(struct StagePlayer *p) {
  if (!(p->moveState & 0x40)) {
    p->speedAirY += 42;
  } else {
    p->speedAirY += 12;
  }
}

/** PlayerUpdateAirRotation, 0x080471F0: in the air the player turns back upright two steps a frame, or spins four
 *  a frame the way it faces in its tumbling pose. */
void PlayerUpdateAirRotation(struct StagePlayer *p) {
  s32 rot = (s8)p->unk14;

  if ((s8)p->unk40 == 23) {
    if (p->moveState & 1) {
      p->unk14 -= 4;
    } else {
      p->unk14 += 4;
    }
    return;
  }

  if (rot < 0) {
    rot += 2;
    if (rot > 0) rot = 0;
  } else if (rot > 0) {
    rot -= 2;
    if (rot < 0) rot = 0;
  }
  p->unk14 = rot;
}

u16 ArcTan2(s32 x, s32 y);
s32 PlayerSensorPairUpTurned(struct StagePlayer *p, u8 *rot, s32 *out);
s32 PlayerSensorPairDownTurned(struct StagePlayer *p, u8 *rot, s32 *out);
void PlayerLand(struct StagePlayer *p);

/** PlayerAirCollideDown, 0x080428CC: falling, the walls at the player's sides stop it, and the ground under its feet,
 *  if it's near enough for the fall's speed, lands it: on a wall-steep slope its speed is the fall's, at most
 *  0xBD0, on a flat one its run is the air's, and between, half the fall's. */
void PlayerAirCollideDown(struct StagePlayer *p) {
  u8 rotation;
  s32 fnOut;
  s32 result;
  s32 playerX, playerY;
  s32 playerX2, playerY2;
  s32 *ptr;
  u32 mask;
  u32 mask2 = p->unk27;

  playerX = (p->x >> 8) - (3 + p->unkE);
  playerY = p->y >> 8;
  mask = mask2;
  if (p->speedAirY < 0x300) {
    mask = 0x80;
    mask |= mask2;
  }
  result = PlayerSensorCast(playerX, playerY, mask, -8, NULL, CODE(GetTileWidthAndRotation));
  if (result <= 0) {
    p->x -= result << 8;
    p->speedAirX = 0;
  }

  playerX2 = (p->x >> 8) + (3 + p->unkE);
  playerY2 = p->y >> 8;
  mask = mask2;
  if (p->speedAirY < 0x300) mask |= 0x80;
  result = PlayerSensorCast(playerX2, playerY2, mask, 8, NULL, CODE(GetTileWidthAndRotation));
  if (result <= 0) {
    p->x += result << 8;
    p->speedAirX = 0;
  }

  ptr = &fnOut;
  if (gStageFlags & 0x80) {
    result = PlayerSensorPairUpTurned(p, &rotation, ptr);
  } else {
    result = PlayerSensorPairDownTurned(p, &rotation, ptr);
  }

  if (result < 0) {
    s8 rotCopy;
    s32 near = p->speedAirY >> 8;
    near += 6;
    near = -near;

    if (result >= near || fnOut >= near) {
      s32 airY;
      p->unk14 = rotation;
      if (gStageFlags & 0x80) result = -result;
      p->y += result << 8;
      PlayerLand(p);

      if ((rotation + 32) & 0x40) {
        p->speedAirX = 0;
        if (p->speedAirY > 0xBD0) p->speedAirY = 0xBD0;
      } else if (!((rotation + 16) & 0x20)) {
        p->speedAirY = 0;
        p->speedGroundX = p->speedAirX;
        return;
      } else {
        p->speedAirY >>= 1;
      }

      airY = p->speedAirY;
      if (airY < 0) airY = -airY;
      p->speedGroundX = airY;
      rotCopy = rotation;
      if (rotCopy < 0) p->speedGroundX = -airY;
    }
  }
}

/** PlayerAirCollideUp, 0x08042A34: rising, the walls at the player's sides stop it, and a ceiling over it stops the
 *  rise, or, steep enough to run on, takes the player onto it at the rise's speed. */
void PlayerAirCollideUp(struct StagePlayer *p) {
  u8 rotation;
  s32 fnOut;
  s32 result;
  s32 playerX, playerY;
  s32 playerX2, playerY2;
  s32 *ptr;
  u32 mask;
  u32 mask2 = p->unk27;

  playerX = (p->x >> 8) - (3 + p->unkE);
  playerY = p->y >> 8;
  mask = mask2;
  if (p->speedAirY < 0x300) {
    mask = 0x80;
    mask |= mask2;
  }
  result = PlayerSensorCast(playerX, playerY, mask, -8, NULL, CODE(GetTileWidthAndRotation));
  if (result <= 0) {
    p->x -= result << 8;
    p->speedAirX = 0;
  }

  playerX2 = (p->x >> 8) + (3 + p->unkE);
  playerY2 = p->y >> 8;
  mask = mask2;
  if (p->speedAirY < 0x300) mask |= 0x80;
  result = PlayerSensorCast(playerX2, playerY2, mask, 8, NULL, CODE(GetTileWidthAndRotation));
  if (result <= 0) {
    p->x += result << 8;
    p->speedAirX = 0;
  }

  ptr = &fnOut;
  if (gStageFlags & 0x80) {
    result = PlayerSensorPairDownTurned(p, &rotation, ptr);
  } else {
    result = PlayerSensorPairUpTurned(p, &rotation, ptr);
  }

  if (result <= 0) {
    if (gStageFlags & 0x80) result = -result;
    p->y -= result << 8;

    if ((rotation + 32) & 0x40) {
      s8 *pt = (s8 *)&rotation;
      if ((*pt - 0x40) > 0) {
        s32 speed;
        p->unk14 = rotation;
        PlayerLand(p);
        speed = p->speedAirY;
        if (speed < 0) speed = -speed;
        p->speedGroundX = speed;
        return;
      }
    }
    p->speedAirY = 0;
  }
}

/** PlayerAirCollideLeft, 0x08042B5C: going left, a wall there stops the player, keeping the fall as its run; a
 *  ceiling stops a rise, and the ground under its feet lands it, its run the air's. */
void PlayerAirCollideLeft(struct StagePlayer *p) {
  u8 rotation;
  s32 fnOut;
  s32 result;
  s32 *ptr;
  u16 gravity;
  u32 mask;
  u32 mask2 = p->unk27;

  gravity = gStageFlags & 0x80;
  if (!gravity) {
    s32 playerX = (p->x >> 8) - (3 + p->unkE);
    s32 playerY = p->y >> 8;
    mask = mask2;
    if (p->speedAirY < 0x300) mask |= 0x80;
    result = PlayerSensorCast(playerX, playerY, mask, -8, NULL, CODE(GetTileWidthAndRotation));
  } else {
    s32 playerX = (p->x >> 8) - (3 + p->unkE);
    s32 playerY = p->y >> 8;
    result = PlayerSensorCast(playerX, playerY, mask2, -8, NULL, CODE(GetTileWidthAndRotation));
  }

  if (result <= 0) {
    p->x -= result << 8;
    p->speedAirX = 0;
    p->speedGroundX = p->speedAirY;
  }

  ptr = &fnOut;
  if (gStageFlags & 0x80) {
    result = PlayerSensorPairDownTurned(p, &rotation, ptr);
  } else {
    result = PlayerSensorPairUpTurned(p, &rotation, ptr);
  }

  if (result <= 0) {
    if (gStageFlags & 0x80) result = -result;
    p->y -= result << 8;
    if (p->speedAirY < 0) p->speedAirY = 0;
  } else if (p->speedAirY >= 0) {
    if (gStageFlags & 0x80) {
      result = PlayerSensorPairUpTurned(p, &rotation, &fnOut);
    } else {
      result = PlayerSensorPairDownTurned(p, &rotation, &fnOut);
    }
    if (result <= 0) {
      if (gStageFlags & 0x80) result = -result;
      p->y += result << 8;
      p->unk14 = rotation;
      PlayerLand(p);
      p->speedAirY = 0;
      p->speedGroundX = p->speedAirX;
    }
  }
}

/** PlayerAirCollideRight, 0x08042CB8: going right, the same as PlayerAirCollideLeft going left. */
void PlayerAirCollideRight(struct StagePlayer *p) {
  u8 rotation;
  s32 fnOut;
  s32 result;
  s32 *ptr;
  u16 gravity;
  u32 mask;
  u32 mask2 = p->unk27;

  gravity = gStageFlags & 0x80;
  if (!gravity) {
    s32 playerX = (p->x >> 8) + (3 + p->unkE);
    s32 playerY = p->y >> 8;
    mask = mask2;
    if (p->speedAirY < 0x300) mask |= 0x80;
    result = PlayerSensorCast(playerX, playerY, mask, 8, NULL, CODE(GetTileWidthAndRotation));
  } else {
    s32 playerX = (p->x >> 8) + (3 + p->unkE);
    s32 playerY = p->y >> 8;
    result = PlayerSensorCast(playerX, playerY, mask2, 8, NULL, CODE(GetTileWidthAndRotation));
  }

  if (result <= 0) {
    p->x += result << 8;
    p->speedAirX = 0;
    p->speedGroundX = p->speedAirY;
  }

  ptr = &fnOut;
  if (gStageFlags & 0x80) {
    result = PlayerSensorPairDownTurned(p, &rotation, ptr);
  } else {
    result = PlayerSensorPairUpTurned(p, &rotation, ptr);
  }

  if (result <= 0) {
    if (gStageFlags & 0x80) result = -result;
    p->y -= result << 8;
    if (p->speedAirY < 0) p->speedAirY = 0;
  } else if (p->speedAirY >= 0) {
    if (gStageFlags & 0x80) {
      result = PlayerSensorPairUpTurned(p, &rotation, &fnOut);
    } else {
      result = PlayerSensorPairDownTurned(p, &rotation, &fnOut);
    }
    if (result <= 0) {
      if (gStageFlags & 0x80) result = -result;
      p->y += result << 8;
      p->unk14 = rotation;
      PlayerLand(p);
      p->speedAirY = 0;
      p->speedGroundX = p->speedAirX;
    }
  }
}

/** PlayerAirCollision, 0x08042E08: the player's collision in the air, by which way it's moving, a quarter of a turn
 *  each, the way being straight down when it's still. */
void PlayerAirCollision(struct StagePlayer *p) {
  s16 airY = p->speedAirY;
  u8 arcResult = (gStageFlags & 0x80) ? 0x80 : 0;
  s16 airX = p->speedAirX;

  if (airX || airY) arcResult = ArcTan2(airX, airY) >> 8;
  arcResult = (arcResult - 0x20) & 0xC0;

  switch (arcResult >> 6) {
    case 0:
      PlayerAirCollideDown(p);
      break;
    case 2:
      PlayerAirCollideUp(p);
      break;
    case 1:
      PlayerAirCollideLeft(p);
      break;
    case 3:
      PlayerAirCollideRight(p);
      break;
  }
}
