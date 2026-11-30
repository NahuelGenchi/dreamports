// The hook rail: a hook on a rail that a character grabs and rides along, at the speed they came with.
#include "core.h"
#include "sprite.h"
#include "stage_objects.h"
#include "task.h"

// its hook, and the one Egg Rocket's rails have, and the tiles each takes
#define ANIM_HOOK_RAIL 504
#define ANIM_HOOK_RAIL_EGG_ROCKET 569
#define TILES_HOOK_RAIL 6
// the zone whose rails have their own hook
#define ZONE_EGG_ROCKET 3

#define SE_HOOK_RAIL 180
#define MOVESTATE_STOOD_ON_OBJ 0x8
#define MOVESTATE_DEAD 0x80
#define MOVESTATE_IA_OVERRIDE 0x400000
// the character held by an object, which nothing else can then take
#define ITEM_EFFECT_HELD 0x80
// how the character looks carried
#define CHARSTATE_CARRIED 38
// where the character hangs under the hook, in pixels
#define HOOK_PLAYER_OFFSET_X 6
#define HOOK_PLAYER_OFFSET_Y 36

#define ABS(value) ((value) >= 0 ? (value) : -(value))

/** The hook's task: its entity and sprite, how fast it goes and gets faster, in 256ths of a pixel, where the
 *  character grabbed it, and whether it has come to the lower rail. */
struct HookRail {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ s32 unk3C;
  /* 0x40 */ s32 qAcceleration;
  /* 0x44 */ s32 unk44;
  /* 0x48 */ s32 qStartX;
  /* 0x4C */ s32 qVelocity;
  /* 0x50 */ u8 hitLowerRail;
};

u32 Coll_Player_Entity_Intersection(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p);
void Player_TransitionCancelFlyingAndBoost(struct StagePlayer *p);
void PlayerSetHeight(struct StagePlayer *p, s32 offsetY);

void Task_HookRail_Type0(void);
void Task_HookRail_Type1(void);
void Task_HookRail_Type0_2(void);
void Task_HookRail_Type1_2(void);
void Task_HookRail_Type2(void);
void sub_8087678(struct Task *t);   // TaskDestructor_HookRail, in secret_base_objects.c

/** CreateEntity_HookRail, 0x080862CC: the hook's task for its entity on the map, of the kind its first number says,
 *  still, and its sprite where it is in the stage. */
void CreateEntity_HookRail(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t;
  struct Sprite *s;
  struct HookRail *hookRail;

  if ((s8)me->d[0] == 1) {
    t = TaskCreate(CODE(Task_HookRail_Type1), sizeof(struct HookRail), 0x2000, 0, CODE(sub_8087678));
  } else if ((s8)me->d[0] == 2) {
    t = TaskCreate(CODE(Task_HookRail_Type2), sizeof(struct HookRail), 0x2000, 0, CODE(sub_8087678));
  } else {
    t = TaskCreate(CODE(Task_HookRail_Type0), sizeof(struct HookRail), 0x2000, 0, CODE(sub_8087678));
  }

  hookRail = TASK_DATA(t);
  s = &hookRail->s;

  hookRail->base.regionX = regionX;
  hookRail->base.regionY = regionY;
  hookRail->base.me = me;
  hookRail->base.meX = me->x;
  hookRail->base.id = id;

  hookRail->unk3C = 0;
  hookRail->qAcceleration = 0;
  hookRail->unk44 = 0;
  hookRail->qVelocity = 0;
  hookRail->hitLowerRail = 0;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);
  SET_MAP_ENTITY_INITIALIZED(me);

  if ((gCurrentLevel >> 1) == ZONE_EGG_ROCKET) {
    s->graphics.dest = VramMalloc(TILES_HOOK_RAIL);
    s->graphics.anim = ANIM_HOOK_RAIL_EGG_ROCKET;
    s->variant = 0;
  } else {
    s->graphics.dest = VramMalloc(TILES_HOOK_RAIL);
    s->graphics.anim = ANIM_HOOK_RAIL;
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

/** Task_HookRail_Type1, 0x08086418: a hook that goes right, waiting: the player who touches it hangs 36 pixels under
 *  it and 6 to its left, and it starts at their speed, a pixel a frame or more. Off the screen it goes. */
void Task_HookRail_Type1(void) {
  struct HookRail *hookRail = TASK_DATA(gCurTask);
  struct Sprite *s = &hookRail->s;
  struct MapEntity *me = hookRail->base.me;
  s16 worldX, worldY;

  worldX = TO_WORLD_POS(hookRail->base.meX, hookRail->base.regionX);
  worldY = TO_WORLD_POS(hookRail->base.me->y, hookRail->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  if (!(gStagePlayer.moveState & MOVESTATE_DEAD)) {
    if (!(gStagePlayer.moveState & MOVESTATE_STOOD_ON_OBJ) || (gStagePlayer.unk28 == (u32)s)) {
      if (Coll_Player_Entity_Intersection(s, worldX, worldY, &gStagePlayer)) {
        Player_TransitionCancelFlyingAndBoost(&gStagePlayer);

        gStagePlayer.moveState = MOVESTATE_IA_OVERRIDE;
        gStagePlayer.speedAirY = 0;
        gStagePlayer.unk40 = CHARSTATE_CARRIED;

        gStagePlayer.y = (worldY + HOOK_PLAYER_OFFSET_Y) << 8;
        gStagePlayer.x = (worldX - HOOK_PLAYER_OFFSET_X) << 8;

        hookRail->qAcceleration = ABS(gStagePlayer.speedGroundX);

        if (hookRail->qAcceleration < 0x100) {
          hookRail->qAcceleration = 0x100;
        }
        hookRail->unk44 = 0;
        hookRail->qStartX = gStagePlayer.x;

        gStagePlayer.unk14 = 0;

        PlayerSetHeight(&gStagePlayer, 14);
        gStagePlayer.unkE = 6;
        gStagePlayer.unkF = 14;

        m4aSongNumStart(SE_HOOK_RAIL);

        gCurTask->main = CODE(Task_HookRail_Type1_2);

        gStagePlayer.moveState |= gStagePlayer.moveState | MOVESTATE_STOOD_ON_OBJ;
        gStagePlayer.unk28 = (u32)s;

        gStagePlayer.itemEffect |= gStagePlayer.itemEffect | ITEM_EFFECT_HELD;
      }
    }
  }

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    if ((gStagePlayer.moveState & MOVESTATE_STOOD_ON_OBJ) && (gStagePlayer.unk28 == (u32)s)) {
      gStagePlayer.unk28 = 0;
      gStagePlayer.moveState &= ~MOVESTATE_STOOD_ON_OBJ;
    }

    SET_MAP_ENTITY_NOT_INITIALIZED(me, hookRail->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  DisplaySprite(s);
}

/** Task_HookRail_Type0, 0x08086854: a hook that goes left, waiting: the player who touches it hangs 36 pixels under
 *  it, and it starts at their speed. Off the screen it goes. */
void Task_HookRail_Type0(void) {
  struct HookRail *hookRail = TASK_DATA(gCurTask);
  struct Sprite *s = &hookRail->s;
  struct MapEntity *me = hookRail->base.me;
  s16 worldX, worldY;
  s16 screenX, screenY;

  worldX = TO_WORLD_POS(hookRail->base.meX, hookRail->base.regionX);
  worldY = TO_WORLD_POS(hookRail->base.me->y, hookRail->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  screenX = s->x;
  screenY = s->y;

  if (!(gStagePlayer.moveState & MOVESTATE_DEAD)) {
    if (!(gStagePlayer.moveState & MOVESTATE_STOOD_ON_OBJ) || (gStagePlayer.unk28 == (u32)s)) {
      if (Coll_Player_Entity_Intersection(s, worldX, worldY, &gStagePlayer)) {
        hookRail->qAcceleration = -ABS(gStagePlayer.speedGroundX);
        hookRail->unk44 = 0;

        gStagePlayer.y = (worldY + HOOK_PLAYER_OFFSET_Y) << 8;
        gStagePlayer.x = worldX << 8;
        hookRail->qStartX = gStagePlayer.x;

        Player_TransitionCancelFlyingAndBoost(&gStagePlayer);

        gStagePlayer.moveState = MOVESTATE_IA_OVERRIDE;

        gStagePlayer.unk14 = 0;
        gStagePlayer.speedAirY = 0;
        gStagePlayer.unk40 = CHARSTATE_CARRIED;

        PlayerSetHeight(&gStagePlayer, 14);
        gStagePlayer.unkE = 6;
        gStagePlayer.unkF = 14;

        m4aSongNumStart(SE_HOOK_RAIL);

        gCurTask->main = CODE(Task_HookRail_Type0_2);

        gStagePlayer.moveState |= gStagePlayer.moveState | MOVESTATE_STOOD_ON_OBJ;
        gStagePlayer.unk28 = (u32)s;

        gStagePlayer.itemEffect |= gStagePlayer.itemEffect | ITEM_EFFECT_HELD;
      }
    }
  }

  if (IS_OUT_OF_CAM_RANGE(screenX, screenY)) {
    if ((gStagePlayer.moveState & MOVESTATE_STOOD_ON_OBJ) && (gStagePlayer.unk28 == (u32)s)) {
      gStagePlayer.unk28 = 0;
      gStagePlayer.moveState &= ~MOVESTATE_STOOD_ON_OBJ;
    }

    SET_MAP_ENTITY_NOT_INITIALIZED(me, hookRail->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  DisplaySprite(s);
}

/** Task_HookRail_Shared0, 0x08086D5C: a hook left at the end of a rail that goes right, 480 pixels along and 240
 *  down from its entity, until it's off the screen. */
void Task_HookRail_Shared0(void) {
  struct HookRail *hookRail = TASK_DATA(gCurTask);
  struct Sprite *s = &hookRail->s;
  struct MapEntity *me = hookRail->base.me;
  s16 worldX, worldY;

  worldX = TO_WORLD_POS(hookRail->base.meX, hookRail->base.regionX);
  worldY = TO_WORLD_POS(hookRail->base.me->y, hookRail->base.regionY);

  s->x = worldX - gStageCamera.x + 480;
  s->y = worldY - gStageCamera.y + 240;

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    if ((gStagePlayer.moveState & MOVESTATE_STOOD_ON_OBJ) && (gStagePlayer.unk28 == (u32)s)) {
      gStagePlayer.unk28 = 0;
      gStagePlayer.moveState &= ~MOVESTATE_STOOD_ON_OBJ;
    }

    SET_MAP_ENTITY_NOT_INITIALIZED(me, hookRail->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  DisplaySprite(s);
}

/** Task_HookRail_Shared1, 0x08086E0C: a hook left at the end of a rail that goes left, 240 pixels down from its
 *  entity, until it's off the screen. */
void Task_HookRail_Shared1(void) {
  struct HookRail *hookRail = TASK_DATA(gCurTask);
  struct Sprite *s = &hookRail->s;
  struct MapEntity *me = hookRail->base.me;
  s16 worldX, worldY;

  worldX = TO_WORLD_POS(hookRail->base.meX, hookRail->base.regionX);
  worldY = TO_WORLD_POS(hookRail->base.me->y, hookRail->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y + 240;

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    if ((gStagePlayer.moveState & MOVESTATE_STOOD_ON_OBJ) && (gStagePlayer.unk28 == (u32)s)) {
      gStagePlayer.unk28 = 0;
      gStagePlayer.moveState &= ~MOVESTATE_STOOD_ON_OBJ;
    }

    SET_MAP_ENTITY_NOT_INITIALIZED(me, hookRail->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  DisplaySprite(s);
}
