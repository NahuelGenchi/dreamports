// The skating stone: a round stone on Ice Mountain that waits where it was left, until a player lands on it,
// when it slides away along the ground at speed, breaking into pieces if it lands too hard or hits a wall.
#include "core.h"
#include "malloc.h"
#include "sprite.h"
#include "stage_init.h"
#include "stage_objects.h"
#include "task.h"
#include "skating_stone.h"

void m4aSongNumStop(u16 n);
u32 Coll_Player_SkatingStone(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p);
void PlayerSetHeight(struct StagePlayer *p, s32 height);
void *CreateRoomEvent(void);

// a player dead, in the air, stood on something, curled up spinning, and turned with its run
#define MOVESTATE_IN_AIR 0x2
#define MOVESTATE_SPIN_ATTACK 0x4
#define MOVESTATE_STOOD_ON_OBJ 0x8
#define MOVESTATE_DEAD 0x80
// a solid object answers for a player on top of it, or held under it
#define SOLID_ON_TOP 0x8
#define SOLID_UNDER 0x10000
// a player climbing a wall: up, and down
#define CHARSTATE_CLIMB_UP 72
#define CHARSTATE_CLIMB_DOWN 73
// a stone another console in the game has started
#define MAP_ENTITY_SET_OFF_ELSEWHERE -3
// what this console tells the others when a player starts a stone
#define ROOMEVENT_PLATFORM_CHANGE 1

/** What this console tells the others of a stone a player started: which region its entity is in, which
 *  entity, and what it does. */
struct RoomEventPlatform {
  /* 0x00 */ u8 type;
  /* 0x01 */ u8 x;
  /* 0x02 */ u8 y;
  /* 0x03 */ u8 id;
  /* 0x04 */ u8 action;
};

// the stone's sound, started when it lands after a fall and stopped when it breaks or goes
#define SONG_SKATING_STONE 198
// its sprite and the tiles it takes, and its animations on Ice Mountain and elsewhere
#define TILES_SKATING_STONE 24
#define ANIM_ICE_STONE 0x211
#define ANIM_SKATING_STONE 0x223
// Ice Mountain, by its number counted from 0, whose stone is ice
#define ZONE_ICE_MOUNTAIN 3

/** A skating stone: its entity and sprite, what it keeps in the stretch between its sprite and its speeds,
 *  its speeds and offsets in 256ths of a pixel, whether it is falling, how many landings it has left, which
 *  players are on it, and which way it slides. */
struct SkatingStone {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ u8 filler3C[96];
  /* 0x9C */ s32 unk9C;
  /* 0xA0 */ s32 qVelX;
  /* 0xA4 */ s32 qVelY;
  /* 0xA8 */ s32 qOffX;
  /* 0xAC */ s32 qOffY;
  /* 0xB0 */ u8 air;
  /* 0xB1 */ u8 hops;
  /* 0xB2 */ u8 riding;
  /* 0xB3 */ u8 left;
};

/** CreateEntity_SkatingStone, 0x0808C4BC: the stone's task for its entity, waiting where it is in the stage,
 *  its sprite drawn eighteenth with priority 2: ice in Ice Mountain, stone elsewhere. */
void CreateEntity_SkatingStone(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_SkatingStoneInit), sizeof(struct SkatingStone), 0x2000, 0,
                              CODE(TaskDestructor_SkatingStone));
  struct SkatingStone *stone = TASK_DATA(t);
  struct Sprite *s = &stone->s;

  stone->base.regionX = regionX;
  stone->base.regionY = regionY;
  stone->base.me = me;
  stone->base.meX = me->x;
  stone->base.id = id;

  stone->unk9C = 0;
  stone->qVelX = 0;
  stone->qVelY = 0;
  stone->qOffX = 0;
  stone->qOffY = 0;
  stone->air = 0;
  stone->hops = me->d[0];
  stone->riding = 0;
  stone->left = me->d[1];

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);
  SET_MAP_ENTITY_INITIALIZED(me);

  if ((gCurrentLevel >> 1) == ZONE_ICE_MOUNTAIN) {
    s->graphics.dest = VramMalloc(TILES_SKATING_STONE);
    s->graphics.anim = ANIM_ICE_STONE;
    s->variant = 0;
  } else {
    s->graphics.dest = VramMalloc(TILES_SKATING_STONE);
    s->graphics.anim = ANIM_SKATING_STONE;
    s->variant = 0;
  }

  s->oamFlags = SPRITE_OAM_ORDER(18);
  s->graphics.size = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);
  UpdateSpriteAnimation(s);
}

/** Task_SkatingStoneInit, 0x0808C628: the stone waiting where it was left. Knuckles climbing against it is
 *  held to it, stopped 6 pixels under it when he is below and not climbing down, and tested once when he is
 *  above and not climbing up. A player landing on it is put in the air 44 pixels above where it was left,
 *  standing, and the stone starts to slide; another console starting it does the same. When no player starts
 *  it and its sprite is off the screen, it goes. */
void Task_SkatingStoneInit(void) {
  bool32 sliding = FALSE;
  struct SkatingStone *stone = TASK_DATA(gCurTask);
  struct Sprite *s = &stone->s;
  s16 worldX, worldY;
  s32 i;
  struct MapEntity *me;

  me = stone->base.me;
  worldX = TO_WORLD_POS(stone->base.meX, stone->base.regionX);
  worldY = TO_WORLD_POS(me->y, stone->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  i = 0;
  do {
    if (!(PLAYER_AT(i).moveState & MOVESTATE_DEAD)) {
      if (sub_80549FC()) {
        if (PLAYER_AT(i).y > (worldY << 8)) {
          if ((s8)PLAYER_AT(i).unk40 != CHARSTATE_CLIMB_DOWN) {
            if (Coll_Player_SkatingStone(s, worldX, worldY, &PLAYER_AT(i)) & SOLID_UNDER) {
              PLAYER_AT(i).y = (worldY + 6) << 8;
            }
          }
        } else if ((s8)PLAYER_AT(i).unk40 != CHARSTATE_CLIMB_UP) {
          Coll_Player_SkatingStone(s, worldX, worldY, &PLAYER_AT(i));
        }
      } else if (Coll_Player_SkatingStone(s, worldX, worldY, &PLAYER_AT(i)) & SOLID_ON_TOP) {
        PLAYER_AT(i).moveState &= ~MOVESTATE_STOOD_ON_OBJ;
        PLAYER_AT(i).moveState |= MOVESTATE_IN_AIR;
        PLAYER_AT(i).moveState &= ~0x100;
        PLAYER_AT(i).moveState &= ~MOVESTATE_SPIN_ATTACK;
        PLAYER_AT(i).moveState &= ~0x10;

        PlayerSetHeight(&PLAYER_AT(i), 14);
        PLAYER_AT(i).unkE = 6;
        PLAYER_AT(i).unkF = 14;
        PLAYER_AT(i).y = (worldY - 44) << 8;

        stone->riding |= 1 << i;
        stone->qVelX = 0;
        stone->qVelY = 0;
        stone->qOffX = 0;
        stone->qOffY = 0;
        sliding = TRUE;

        if (gGameMode > 1) {
          struct RoomEventPlatform *roomEvent = CreateRoomEvent();
          roomEvent->type = ROOMEVENT_PLATFORM_CHANGE;
          roomEvent->x = stone->base.regionX;
          roomEvent->y = stone->base.regionY;
          roomEvent->id = stone->base.id;
          roomEvent->action = 1;
        }
      }
    }

    if (gGameMode > 1 && (s8)me->x == MAP_ENTITY_SET_OFF_ELSEWHERE) {
      sliding = TRUE;
    }
  } while (++i < (s8)gUnknown_03005088);

  if (sliding) {
    gCurTask->main = CODE(Task_SkatingStoneSlide);
  }

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    SET_MAP_ENTITY_NOT_INITIALIZED(me, stone->base.meX);
    TaskDestroy(gCurTask);
    return;
  } else {
    DisplaySprite(s);
  }
}

/** TaskDestructor_SkatingStone, 0x0808DB20: the stone gone, its tiles given back and its sound stopped. */
void TaskDestructor_SkatingStone(struct Task *t) {
  struct SkatingStone *stone = TASK_DATA(t);

  VramFree(stone->s.graphics.dest);
  m4aSongNumStop(SONG_SKATING_STONE);
}

/** The pieces a skating stone breaks into: their four sprites, their transforms, and how far they have
 *  fallen and how fast. */
struct SkatingStoneDebris {
  /* 0x00 */ struct Sprite s1;
  /* 0x30 */ struct Sprite s2;
  /* 0x60 */ struct Sprite s3;
  /* 0x90 */ struct Sprite s4;
  /* 0xC0 */ u8 fillerC0[48];
  /* 0xF0 */ u16 frame;
  /* 0xF2 */ s16 fallSpeed;
};

/** TaskDestructor_SkatingStoneDebris, 0x0808DB3C: the pieces gone, the first and third sprites' tiles given
 *  back (the second and fourth share them). */
void TaskDestructor_SkatingStoneDebris(struct Task *t) {
  struct SkatingStoneDebris *debris = TASK_DATA(t);

  VramFree(debris->s1.graphics.dest);
  VramFree(debris->s3.graphics.dest);
}
