// What a player's moves show beside it, each a sprite task of its own: Sonic's shield in the air, in C.
#include "stage_init.h"
#include "sprite.h"
#include "malloc.h"
#include "time.h"

/** A sprite a player's move shows: where it is, how its place is worked out, and whose it is. */
struct PlayerEffect {
  /* 0x00 */ s32 x;
  /* 0x04 */ s32 y;
  /* 0x08 */ u8 filler8[0xC];
  /* 0x14 */ u16 flags;
  /* 0x16 */ s8 playerId;
  /* 0x18 */ struct Sprite s;
  /* 0x48 */ u8 filler48[0xC];
};

// what flags asks for: whose place the sprite takes, and what it's drawn against
#define EFFECT_PLACE 0x03          // 0 the stage's camera, 1 the camera's second place, 2 the screen
#define EFFECT_FOLLOW 0x30         // 0x10 the water's level, 0x20 its player
#define EFFECT_FOLLOW_WATER 0x10
#define EFFECT_FOLLOW_PLAYER 0x20
#define EFFECT_FACE_PLAYER 0x40    // turned the way the player faces
#define EFFECT_STAGE_FLIP 0x80     // upside down while the stage is

/** Another console's player in a multiplayer game, as far as its place on the screen. */
struct MultiplayerPlayerPlace {
  /* 0x00 */ u8 filler0[0x50];
  /* 0x50 */ s16 x;
  /* 0x52 */ s16 y;
};

struct Task *PlayerCreateEffect(s16 x, s16 y, u8 flags, s8 playerId, void (*main)(void),
                                void (*destructor)(struct Task *));
void Task_PlayerEffect(void);
void TaskDestructor_PlayerEffect(struct Task *t);
struct Task *PlayerCreateInstaShield(struct StagePlayer *p);
void PlayerSonicAirAction(struct StagePlayer *p);

/** Task_PlayerEffect, 0x08040244: a frame of a player's effect: gone once its animation has ended, or else put where
 *  its flags say, turned as they say, animated and drawn. */
void Task_PlayerEffect(void) {
  struct Task *t = gCurTask;
  struct PlayerEffect *e = TASK_DATA(t);
  struct Sprite *s = &e->s;

  if (s->frameFlags & 0x4000) {
    TaskDestroy(t);
    return;
  }

  switch (e->flags & EFFECT_PLACE) {
    case 0:
      switch (e->flags & EFFECT_FOLLOW) {
        case EFFECT_FOLLOW_PLAYER: {
          u8 id = e->playerId;

          if (gGameMode > 1) {
            struct MultiplayerPlayerPlace *mp = TASK_DATA(gMultiplayerPlayerTasks[(s8)id]);

            s->x = mp->x;
            s->y = mp->y;
          } else {
            struct StagePlayer *p = id != 0 ? &gStagePartner : &gStagePlayer;

            e->x = p->x >> 8;
            e->y = p->y >> 8;
          }
          break;
        }
        case EFFECT_FOLLOW_WATER:
          e->y = gStageWater.currentWaterLevel;
          break;
      }
      {
        struct StageCamera *cam = &gStageCamera;

        s->x = e->x - cam->x;
        s->y = e->y - cam->y;
      }
      break;
    case 1: {
      struct StageCamera *cam = &gStageCamera;

      s->x = e->x - cam->unk28;
      s->y = e->y - cam->unk2A;
      break;
    }
    case 2:
      s->x = e->x;
      s->y = e->y;
      break;
  }

  if (e->flags & EFFECT_FACE_PLAYER) {
    if (!(gStagePlayer.moveState & 1)) {
      s->frameFlags |= 0x400;
    } else {
      s->frameFlags &= ~0x400;
    }
  }

  if (e->flags & EFFECT_STAGE_FLIP) {
    if (gStageFlags & 0x80) {
      s->frameFlags |= 0x800;
    } else {
      s->frameFlags &= ~0x800;
    }
  }

  UpdateSpriteAnimation(s);
  DisplaySprite(s);
}

/** PlayerCreateEffect, 0x080403A8: a task for a player's effect, its place and flags kept and its sprite empty, for
 *  its maker to fill. */
struct Task *PlayerCreateEffect(s16 x, s16 y, u8 flags, s8 playerId, void (*main)(void),
                                void (*destructor)(struct Task *)) {
  struct Task *t = TaskCreate(main, sizeof(struct PlayerEffect), 0x4001, 0, destructor);
  struct PlayerEffect *e = TASK_DATA(t);
  struct Sprite *s = &e->s;

  e->x = x;
  e->y = y;
  e->flags = flags;
  e->playerId = playerId;
  s->graphics.dest = NULL;
  s->graphics.size = 0;
  s->graphics.anim = 0;
  s->variant = 0;
  s->prevVariant = 0xFF;
  s->oamFlags = 0;
  s->qAnimDelay = 0;
  s->animSpeed = 16;
  s->palId = 0;
  s->frameFlags = 0;
  return t;
}

/** TaskDestructor_PlayerEffect, 0x08040454: an effect gone, its tiles given back. */
void TaskDestructor_PlayerEffect(struct Task *t) {
  struct PlayerEffect *e = TASK_DATA(t);
  struct Sprite *s = &e->s;

  TIME(0x08040454, 0x08040460, 0x08006C35, IW, IW);
  VramFree(s->graphics.dest);
  TIME(0x08040462, 0x08040464, BACK);
}

/** PlayerCreateInstaShield, 0x080478F8: the shield Sonic's second jump press draws round him, following its player
 *  and turned the way he faces. */
struct Task *PlayerCreateInstaShield(struct StagePlayer *p) {
  struct Task *t = PlayerCreateEffect(0, 0, EFFECT_STAGE_FLIP | EFFECT_FOLLOW_PLAYER, p->playerId,
                                      CODE(Task_PlayerEffect), CODE(TaskDestructor_PlayerEffect));
  struct PlayerEffect *e = TASK_DATA(t);
  struct Sprite *s = &e->s;

  s->graphics.dest = VramMalloc(16);
  s->graphics.anim = 50;
  s->variant = 1;
  s->oamFlags = 0x200;
  s->frameFlags = 0x2000;
  return t;
}

// the splash's sprite, the hit on the water's surface
#define ANIM_WATER_SURFACE_HIT 0x245
#define TILES_WATER_SURFACE_HIT 12

/** CreateWaterSplash, 0x0804C878: the splash where a player went into the water or out of it, at its place across
 *  and down: a player's effect following the water's level, its sprite the surface hit's, drawn seventh with
 *  priority 2. */
struct Task *CreateWaterSplash(s16 x, s16 y) {
  struct Task *t = PlayerCreateEffect(x, y, EFFECT_FOLLOW_WATER, 0, CODE(Task_PlayerEffect),
                                      CODE(TaskDestructor_PlayerEffect));
  struct PlayerEffect *e = TASK_DATA(t);
  struct Sprite *s = &e->s;

  s->graphics.dest = VramMalloc(TILES_WATER_SURFACE_HIT);
  s->graphics.anim = ANIM_WATER_SURFACE_HIT;
  s->variant = 0;
  s->oamFlags = SPRITE_OAM_ORDER(7);
  s->frameFlags = SPRITE_PRIORITY(2);
  return t;
}

/** PlayerSonicAirAction, 0x080478AC: Sonic's own move in the air: his shield, with its pose and sound, drawn the way
 *  he faces. */
void PlayerSonicAirAction(struct StagePlayer *p) {
  struct PlayerEffect *e;
  struct Sprite *s;

  p->unk40 = 43;
  m4aSongNumStart(113);
  e = TASK_DATA(PlayerCreateInstaShield(p));
  s = &e->s;
  if (!(p->moveState & 1)) {
    s->frameFlags |= 0x400;
  } else {
    s->frameFlags &= ~0x400;
  }
}
