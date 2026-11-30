// Secret Base's swing rope: a rope with no sprite of its own that a character catches and swings on.
#include "core.h"
#include "stage_objects.h"
#include "task.h"

// the most characters an act has
#define ROPE_CHARACTERS 2

/** The rope's task: its entity, a number of its own, and for each character what they do with it and two numbers of
 *  their swing. */
struct SwingRope {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ u8 fillerC[0x30];
  /* 0x3C */ u8 unk3C;
  /* 0x3D */ u8 unk3D[ROPE_CHARACTERS];
  /* 0x40 */ s32 unk40[ROPE_CHARACTERS];
  /* 0x48 */ s32 unk48[ROPE_CHARACTERS];
  /* 0x50 */ s32 unk50[ROPE_CHARACTERS];
};

void Task_SwingRope(void);

/** CreateEntity_SwingRope, 0x08088CF0: the rope's task for its entity on the map, with nobody on it. */
void CreateEntity_SwingRope(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_SwingRope), sizeof(struct SwingRope), 0x2000, 0, NULL);
  struct SwingRope *rope = TASK_DATA(t);
  s32 i;

  rope->base.regionX = regionX;
  rope->base.regionY = regionY;
  rope->base.me = me;
  rope->base.meX = me->x;
  rope->base.id = id;

  rope->unk3C = 0;

  for (i = 0; i < ROPE_CHARACTERS; i++) {
    rope->unk40[i] = 0;
    rope->unk48[i] = 0;
    rope->unk3D[i] = 0;
  }

  SET_MAP_ENTITY_INITIALIZED(me);
}
