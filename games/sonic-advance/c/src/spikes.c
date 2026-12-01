// The spikes that point up: solid to stand beside, and a hurt for a player who lands on them.
#include "core.h"
#include "stage_objects.h"
#include "task.h"

u32 sub_80096B0(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p);
u32 Coll_Player_Entity_Intersection(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p);
u32 Coll_DamagePlayer(struct StagePlayer *p);

// their sprite, and where their tiles always are
#define ANIM_SPIKES 454
#define VRAM_SPIKES ((void *)0x06011B00)
// the sound of a player hurt by them
#define SE_SPIKES 171
// the game where players collect rings against each other, where spikes come and go
#define GAME_MODE_COLLECT_RINGS 6
// what the solid check says of a player: standing on them, or under them
#define ON_TOP 0x8
#define PUSHED 0x20
#define UNDER 0x10000
// the stage turned upside down
#define GRAVITY_IS_INVERTED (gStageFlags & 0x80)

/** The spikes' task: their entity and sprite, and what the solid check last said of each player. */
struct Spikes {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ u32 touched[2];
};

void CreateEntity_Spikes_Up(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_Spikes_Up(void);
bool32 SpikesHurtFromAbove(struct Sprite *s, struct MapEntity *me, struct Spikes *spikes, struct StagePlayer *p);
bool32 SpikesHurtFromBelow(struct Sprite *s, struct MapEntity *me, struct Spikes *spikes, struct StagePlayer *p);

/** CreateEntity_Spikes_Up, 0x0801FF94: the task of spikes that point up, for their entity, and their sprite where
 *  they are in the stage. */
void CreateEntity_Spikes_Up(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_Spikes_Up), sizeof(struct Spikes), 0x2000, 0, NULL);
  struct Spikes *spikes = TASK_DATA(t);
  struct Sprite *s = &spikes->s;

  spikes->touched[1] = 0;
  spikes->touched[0] = 0;

  spikes->base.regionX = regionX;
  spikes->base.regionY = regionY;
  spikes->base.me = me;
  spikes->base.meX = me->x;
  spikes->base.id = id;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);

  SET_MAP_ENTITY_INITIALIZED(me);

  s->graphics.dest = VRAM_SPIKES;
  s->oamFlags = SPRITE_OAM_ORDER(17);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_SPIKES;
  s->variant = 2;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);
  UpdateSpriteAnimation(s);
}

/** Task_Spikes_Up, 0x08020160: a frame of the spikes: each player checked against them, from above or, with the
 *  stage upside down, from below, and the spikes drawn. In the ring-collecting game spikes whose entity's first
 *  number is 0 are away while the game's counter is 0, and let go of whoever stood on them. Off the screen they go. */
void Task_Spikes_Up(void) {
  struct Spikes *spikes = TASK_DATA(gCurTask);
  struct Sprite *s = &spikes->s;
  struct MapEntity *me = spikes->base.me;
  s16 worldX, worldY;
  s32 i, j;

  worldX = TO_WORLD_POS(spikes->base.meX, spikes->base.regionX);
  worldY = TO_WORLD_POS(me->y, spikes->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  if (gGameMode != GAME_MODE_COLLECT_RINGS || (s8)me->d[0] != 0 || gUnknown_03004FE0 != 0) {
    i = 0;
    do {
      if (!GRAVITY_IS_INVERTED) {
        SpikesHurtFromAbove(s, me, spikes, PLAYER(i));
      } else {
        SpikesHurtFromBelow(s, me, spikes, PLAYER(i));
      }
    } while (++i < (s8)gUnknown_03005088);
  }

  if (gGameMode == GAME_MODE_COLLECT_RINGS && (s8)me->d[0] == 0 && gUnknown_03004FE0 == 0) {
    j = 0;
    do {
      if (spikes->touched[j] & PUSHED) {
        PLAYER_AT(j).moveState &= ~PUSHED;
      }

      if (spikes->touched[j] & ON_TOP) {
        PLAYER_AT(j).moveState &= ~ON_TOP;
      }
    } while (++j < (s8)gUnknown_03005088);
  }

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    SET_MAP_ENTITY_NOT_INITIALIZED(me, spikes->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  if (gGameMode != GAME_MODE_COLLECT_RINGS || (s8)me->d[0] != 0 || gUnknown_03004FE0 != 0) {
    DisplaySprite(s);
  }
}

/** SpikesHurtFromAbove, 0x08020D14: the spikes solid for a player, and hurting one who stands on them, with their
 *  sound. In the ring-collecting game, spikes just back, with the counter at 30, hurt a player they come up into, put
 *  on top of them first. It says whether the player was hurt. */
bool32 SpikesHurtFromAbove(struct Sprite *s, struct MapEntity *me, struct Spikes *spikes, struct StagePlayer *p) {
  s32 playerId = p->playerId;
  s16 worldX, worldY;
  u32 touched;

  worldX = TO_WORLD_POS(spikes->base.meX, spikes->base.regionX);
  worldY = TO_WORLD_POS(me->y, spikes->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  if (gGameMode == GAME_MODE_COLLECT_RINGS && (s8)me->d[0] == 0 && gUnknown_03004FE0 == 30
      && Coll_Player_Entity_Intersection(s, worldX, worldY, p) == 0x80000) {
    // the player's own box: left, top, right and bottom of where it is
    s8 box[4] = { -(p->unkE + 5), 1 - p->unkF, p->unkE + 5, p->unkF - 1 };

    if (!GRAVITY_IS_INVERTED) {
      p->y = (worldY + s->hitboxes[0].top - box[3]) << 8;
    } else {
      p->y = (worldY + s->hitboxes[0].bottom + box[3]) << 8;
    }

    if (Coll_DamagePlayer(p)) {
      m4aSongNumStart(SE_SPIKES);
      return TRUE;
    }
  }

  touched = sub_80096B0(s, worldX, worldY, p);
  spikes->touched[playerId] = touched;

  if (touched & ON_TOP) {
    if (Coll_DamagePlayer(p)) {
      m4aSongNumStart(SE_SPIKES);
      return TRUE;
    }
  }

  return FALSE;
}

/** SpikesHurtFromBelow, 0x08020E68: the same with the stage upside down, where the spikes hurt a player under
 *  them, unless something else holds the player. */
bool32 SpikesHurtFromBelow(struct Sprite *s, struct MapEntity *me, struct Spikes *spikes, struct StagePlayer *p) {
  s32 playerId = p->playerId;
  s16 worldX, worldY;
  u32 touched;

  worldX = TO_WORLD_POS(spikes->base.meX, spikes->base.regionX);
  worldY = TO_WORLD_POS(me->y, spikes->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  if (!(p->moveState & 0x400000)) {
    touched = sub_80096B0(s, worldX, worldY, p);
    spikes->touched[playerId] = touched;

    if (touched & UNDER) {
      if (Coll_DamagePlayer(p)) {
        m4aSongNumStart(SE_SPIKES);
        return TRUE;
      }
    }
  }

  return FALSE;
}
