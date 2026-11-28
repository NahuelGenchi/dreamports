// Secret Base's tracks: a stretch that carries the characters along it, each with its own state.
#include "core.h"
#include "stage_objects.h"
#include "task.h"

/** The track's task: its entity, its sprite, and for the player and the partner each, how long they wait, whether
 *  they ride it, and where they are on it. */
struct Track {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ u8 wait[2];
  /* 0x3E */ u8 kind;
  /* 0x3F */ u8 riding[2];
  /* 0x44 */ s32 unk44[2];
  /* 0x4C */ s32 unk4C[2];
  /* 0x54 */ s32 offsetX;
  /* 0x58 */ s32 offsetY;
  /* 0x5C */ s32 unk5C[2];
  /* 0x64 */ s32 unk64[2];
  /* 0x6C */ u8 unk6C;
};

void Task_Track(void);

/** CreateEntity_Track, 0x08093F3C: the track's task for its entity, run in the order its fourth number gives, of the
 *  kind its third says, with nobody on it, its start as far from its entity as its first two numbers say, in tiles,
 *  and each character's wait the fourth. */
void CreateEntity_Track(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_Track), sizeof(struct Track), me->d[3] | 0x2000, 0, NULL);
  struct Track *track = TASK_DATA(t);

  track->base.regionX = regionX;
  track->base.regionY = regionY;
  track->base.me = me;
  track->base.meX = me->x;
  track->base.id = id;

  track->kind = me->d[2];
  track->riding[0] = 0;
  track->unk44[0] = 0;
  track->unk4C[0] = 0;
  track->unk5C[0] = 0;
  track->unk64[0] = 0;
  track->riding[1] = 0;
  track->unk44[1] = 0;
  track->unk4C[1] = 0;
  track->unk5C[1] = 0;
  track->unk64[1] = 0;

  track->offsetX = (s8)me->d[0] * 8;
  track->offsetY = (s8)me->d[1] * 8;

  track->unk6C = 0;
  track->wait[0] = me->d[3];
  track->wait[1] = me->d[3];

  SET_MAP_ENTITY_INITIALIZED(me);
}

/** Task_Track, 0x08094010: the track carrying each character on it, not ported yet. */
void Task_Track(void) { // dp:stop 0x08094010
}
