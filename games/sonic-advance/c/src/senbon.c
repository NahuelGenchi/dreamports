// The Senbon: a spiked ball that floats in its place and puts its spikes out, which Secret Base has only when the
// game is set to Normal.
#include "core.h"
#include "save.h"
#include "stage_objects.h"
#include "task.h"

void TaskDestructor_EntityShared(struct Task *t);

// its sprite and the tiles it takes
#define ANIM_SENBON 411
#define TILES_SENBON 16
// the zone that has it only on Normal
#define ZONE_SECRET_BASE 1
#define DIFFICULTY_NORMAL 0

/** The Senbon's task: its entity and sprite, how far it is from its place, down and across, counts of its frames, and
 *  how fast it goes, in 256ths of a pixel. */
struct Senbon {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ s16 unk3C;
  /* 0x3E */ s16 unk3E;
  /* 0x40 */ s32 qUnk40;
  /* 0x44 */ s16 unk44;
  /* 0x46 */ s16 unk46;
  /* 0x48 */ s16 qUnk48;
};

void Task_SenbonInit(void);

/** CreateEntity_Senbon, 0x080706A8: the Senbon's task for its entity, and its sprite where it is in the stage. In
 *  Secret Base it's made only when the game is set to Normal. */
void CreateEntity_Senbon(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t;
  struct Senbon *senbon;
  struct Sprite *s;

  if (((gCurrentLevel >> 1) == ZONE_SECRET_BASE) && (gLoadedSaveGame.difficultyLevel != DIFFICULTY_NORMAL)) {
    return;
  }

  t = TaskCreate(CODE(Task_SenbonInit), sizeof(struct Senbon), 0x2000, 0, CODE(TaskDestructor_EntityShared));
  senbon = TASK_DATA(t);
  s = &senbon->s;

  senbon->base.regionX = regionX;
  senbon->base.regionY = regionY;
  senbon->base.me = me;
  senbon->base.meX = me->x;
  senbon->base.id = id;

  senbon->qUnk48 = -0xA0;
  senbon->qUnk40 = 0;
  senbon->unk3C = 0;
  senbon->unk44 = 0;
  senbon->unk46 = 0;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);

  SET_MAP_ENTITY_INITIALIZED(me);

  s->graphics.dest = VramMalloc(TILES_SENBON);
  s->oamFlags = SPRITE_OAM_ORDER(18);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_SENBON;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);

  UpdateSpriteAnimation(s);
}
