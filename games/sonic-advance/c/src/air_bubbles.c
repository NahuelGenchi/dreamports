// Ice Mountain's air bubbles: a spot on the ground that fizzes, lets a stream of small bubbles out and, now
// and then, a big one the player can breathe from.
#include "core.h"
#include "malloc.h"
#include "sprite.h"
#include "stage_init.h"
#include "stage_objects.h"
#include "task.h"
#include "air_bubbles.h"

s32 Div(s32 num, s32 denom);
extern const s16 gSineTable[];

// the frames between two big bubbles, in turn, from the cartridge's table
extern const u16 gUnknown_086C8D7C[];

// the maker's sprite and the tiles it takes
#define ANIM_AIR_BUBBLES 0x215
#define TILES_AIR_BUBBLES 4
// the frames to its first small bubbles, its first big bubble, and the divisor of its delays for the small ones
#define AIR_BUBBLES_FIRST_SMALL 60
#define AIR_BUBBLES_FIRST_BIG 120
#define SMALL_DELAY_DIV 2
// a big bubble, by its kind byte, which keeps its sprite animating and lets the player breathe from it
#define BIG_BUBBLE_KIND 4

/** The air bubbles' maker: its entity and sprite, its timers to the next small bubbles and the next big
 *  bubble, and which delay comes next. */
struct AirBubbles {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ u16 smallTimer;
  /* 0x3E */ u16 bigTimer;
  /* 0x40 */ u16 nextDelay;
  /* 0x42 */ u8 filler42[2];
};

/** CreateEntity_AirBubbles, 0x08090B0C: the task of an air bubbles entity, fizzing where it is in the stage,
 *  its sprite drawn eighteenth with priority 2. */
void CreateEntity_AirBubbles(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_AirBubbles), sizeof(struct AirBubbles), 0x2000, 0,
                              CODE(TaskDestructor_AirBubbles));
  struct AirBubbles *maker = TASK_DATA(t);
  struct Sprite *s = &maker->s;

  maker->base.regionX = regionX;
  maker->base.regionY = regionY;
  maker->base.me = me;
  maker->base.meX = me->x;
  maker->base.id = id;

  maker->bigTimer = AIR_BUBBLES_FIRST_BIG;
  maker->nextDelay = 0;
  maker->smallTimer = AIR_BUBBLES_FIRST_SMALL;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);
  SET_MAP_ENTITY_INITIALIZED(me);

  s->graphics.dest = VramMalloc(TILES_AIR_BUBBLES);
  s->graphics.anim = ANIM_AIR_BUBBLES;
  s->variant = 0;
  s->oamFlags = SPRITE_OAM_ORDER(18);
  s->graphics.size = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);
}

/** Task_AirBubbles, 0x08090C10: the air bubbles' maker each frame: a big bubble now and then, and a stream
 *  of small ones starting every half of one of those delays, picked by the stage clock. It goes once its
 *  place is off the screen. */
void Task_AirBubbles(void) {
  struct AirBubbles *maker = TASK_DATA(gCurTask);
  struct Sprite *s = &maker->s;
  struct MapEntity *me = maker->base.me;
  s16 worldX = TO_WORLD_POS(maker->base.meX, maker->base.regionX);
  s16 worldY = TO_WORLD_POS(me->y, maker->base.regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;

  if (--maker->bigTimer == 0) {
    CreateBubbleContainingAir(worldX, worldY - 4, BIG_BUBBLE_KIND);
    maker->bigTimer = gUnknown_086C8D7C[maker->nextDelay];
    maker->nextDelay = (maker->nextDelay + 1) & 7;
  }

  if (--maker->smallTimer == 0) {
    CreateSmallBubble(worldX, worldY - 4, ((maker->bigTimer >> 3) + gUnknown_03005120) & 0xFF);
    maker->smallTimer = Div(gUnknown_086C8D7C[gUnknown_03005120 & 7], SMALL_DELAY_DIV);
  }

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    SET_MAP_ENTITY_NOT_INITIALIZED(me, maker->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  UpdateSpriteAnimation(s);
  DisplaySprite(s);
}

/** TaskDestructor_AirBubbles, 0x080913D0: the maker gone, its sprite's tiles given back. */
void TaskDestructor_AirBubbles(struct Task *t) {
  struct AirBubbles *maker = TASK_DATA(t);

  VramFree(maker->s.graphics.dest);
}

// a small bubble's sprite, in the fixed slots at the end of the sprites' tiles: the group's and the single one's
#define BUBBLE_TILES_SMALL ((void *)0x06012A20)
#define BUBBLE_TILES_GROUP ((void *)0x06012AA0)
#define ANIM_BUBBLE_SMALL 0x2F1
#define ANIM_BUBBLE_GROUP 0x2F2

/** A bubble rising from the maker's spot: its sprite, how far across from the spot it was set off, its
 *  frames, and where it was set off in the stage. */
struct AirBubble {
  /* 0x00 */ u8 filler0[12];
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ u8 dx;
  /* 0x3D */ u8 unk3D;
  /* 0x3E */ u16 timer;
  /* 0x40 */ s16 spawnX;
  /* 0x42 */ s16 spawnY;
};

// the big bubble's sprite and the tiles it takes
#define ANIM_BUBBLE_CONTAINING_AIR 0x214
#define TILES_BUBBLE_CONTAINING_AIR 9

/** CreateBubbleContainingAir, 0x08090D3C: a big bubble set off from a place in the stage, in pixels, of the
 *  kind it is told: its sprite drawn fifteenth with priority 2, made anew animating. */
void CreateBubbleContainingAir(s16 x, s16 y, u8 unk3C) {
  struct Task *t = TaskCreate(CODE(Task_BubbleContainingAir), sizeof(struct AirBubble), 0x2000, 0,
                              CODE(TaskDestructor_AirBubble));
  struct AirBubble *bubble = TASK_DATA(t);
  struct Sprite *s = &bubble->s;

  bubble->dx = unk3C;
  bubble->timer = 0;
  bubble->spawnX = x;
  bubble->spawnY = y;

  s->x = x;
  s->y = y;

  s->graphics.dest = VramMalloc(TILES_BUBBLE_CONTAINING_AIR);
  s->graphics.anim = ANIM_BUBBLE_CONTAINING_AIR;
  s->variant = 0;
  s->oamFlags = SPRITE_OAM_ORDER(15);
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

/** CreateSmallBubble, 0x08091200: a small bubble set off from a place in the stage, in pixels, turned by
 *  `n`'s low bits, or a group of them when its lowest bit is set: its sprite in its fixed slot in video
 *  memory, drawn eighteenth with priority 2. */
void CreateSmallBubble(s16 x, s16 y, u8 n) {
  struct Task *t = TaskCreate(CODE(Task_SmallBubble), sizeof(struct AirBubble), 0x2000, 0,
                              CODE(TaskDestructor_AirBubble));
  struct AirBubble *bubble = TASK_DATA(t);
  struct Sprite *s = &bubble->s;

  bubble->dx = n & 0xF;
  bubble->timer = 0;
  bubble->spawnX = (s16)x - 8;
  bubble->spawnY = y;

  s->x = x;
  s->y = y;

  if (n & 1) {
    s->graphics.dest = BUBBLE_TILES_GROUP;
    s->graphics.anim = ANIM_BUBBLE_GROUP;
    s->variant = 0;
  } else {
    s->graphics.dest = BUBBLE_TILES_SMALL;
    s->graphics.anim = ANIM_BUBBLE_SMALL;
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
}

/** Task_SmallBubble, 0x080912F8: a small bubble rising and swaying like the big one, half a pixel a frame up
 *  from where it was set off. It bursts at the water line or off the screen. */
void Task_SmallBubble(void) {
  struct AirBubble *bubble = TASK_DATA(gCurTask);
  struct Sprite *s = &bubble->s;

  s->x = bubble->spawnX - gStageCamera.x + (gSineTable[(bubble->timer * 3) & 0x3FF] >> 11) + bubble->dx;
  s->y = bubble->spawnY - gStageCamera.y - (bubble->timer >> 1);

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y) || gStageWater.currentWaterLevel < 0
      || bubble->spawnY - (bubble->timer >> 1) < gStageWater.currentWaterLevel) {
    TaskDestroy(gCurTask);
    return;
  }

  bubble->timer++;
  UpdateSpriteAnimation(s);
  DisplaySprite(s);
}

/** TaskDestructor_AirBubble, 0x080913E4: a bubble gone: a big bubble's tiles given back. A small bubble
 *  turned the same way by its dx keeps its fixed tiles, as the original does. */
void TaskDestructor_AirBubble(struct Task *t) {
  struct AirBubble *bubble = TASK_DATA(t);

  if (bubble->dx == BIG_BUBBLE_KIND) VramFree(bubble->s.graphics.dest);
}
