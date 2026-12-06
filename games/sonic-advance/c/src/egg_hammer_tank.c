// The Egg Hammer Tank, Neo Green Hill Zone's boss: Eggman's car on wheels, with a hammer on an arm of five segments.
#include "core.h"
#include "bosses.h"
#include "malloc.h"
#include "sprite.h"
#include "stage_init.h"
#include "stage_objects.h"
#include "task.h"

// the arm's segments and the hammer: their sprites, and the tiles each takes
#define ANIM_HAMMER_SEGMENT 608
#define TILES_HAMMER_SEGMENT 4
#define ANIM_HAMMER 609
#define TILES_HAMMER 64
// how many segments the arm has, and how far each is from the one before it
#define ARM_SEGMENTS 5
#define ARM_SEGMENT_LENGTH 16
// how far along the arm the hammer is
#define HAMMER_DISTANCE 96
// the hammer's place among the tasks, after the arm's segments
#define HAMMER_PRIORITY 0x2005
// how the segments and the hammer are drawn: turned and stretched, with the set of values they share
#define ARM_FRAME_FLAGS 0x2030
// a scale of 1, in 256ths
#define SCALE_1 0x100
// the frames the tank waits before its arm comes
#define TANK_ARM_WAIT 120
// a player who has lost a life
#define MOVESTATE_DEAD 0x80
// the display's window for objects
#define DISPCNT_OBJWIN_ON 0x8000

/** How a sprite is turned, stretched and placed, as TransformSprite takes it. */
struct EHTTransform {
  /* 0x00 */ s16 rotation;
  /* 0x02 */ s16 scaleX;
  /* 0x04 */ s16 scaleY;
  /* 0x06 */ s16 x;
  /* 0x08 */ s16 y;
};

/** A segment of the arm, or the hammer at its end: its sprite, how it's turned, and which segment it is. */
struct EHTArm {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ struct EHTTransform transform;
  /* 0x3C */ s16 unk3C;
  /* 0x3E */ s16 unk3E;
  /* 0x40 */ u16 unk40;
  /* 0x44 */ s32 qUnk44;
  /* 0x48 */ s32 qUnk48;
  /* 0x4C */ s16 qUnk4C;
  /* 0x4E */ s16 qUnk4E;
  /* 0x50 */ u8 segment;
};

/** The tank's task: its entity, Eggman's sprite and the car's, and the tasks of its hammer and its arm. */
struct EggHammerTank {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ struct Hitbox reserved;
  /* 0x44 */ struct Sprite s2;
  /* 0x74 */ struct Task *taskHammer;
  /* 0x78 */ struct Task *tasksArm[ARM_SEGMENTS];
  /* 0x8C */ s32 qUnk8C;
  /* 0x90 */ s32 qUnk90;
  /* 0x94 */ s16 unk94;
  /* 0x96 */ s16 unk96;
  /* 0x98 */ u16 timer;
  /* 0x9A */ s8 unk9A;
  /* 0x9B */ s8 unk9B;
  /* 0x9C */ u8 unk9C;
  /* 0x9D */ u8 unk9D;
  /* 0x9E */ s16 qUnk9E;
};

void UnusedTransform(struct Sprite *s, struct EHTTransform *transform);
struct Task *CreatePreBossCameraPan(s16 top, s16 bottom);
void Task_802611C(void);
void Task_EHTHammer(void);

// Eggman's car as he comes to look in act 1, and Eggman in it: their sprites, and the tiles each takes
#define ANIM_EGGMOBILE 693
#define TILES_EGGMOBILE 30
#define ANIM_EGGMAN 694
#define TILES_EGGMAN 12
// the screen's size
#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 160
// how far over the car the camera's top goes for him
#define INTRO_CAMERA_ABOVE 48
// how far right of the car the camera may go, and how near the screen's right edge the car is when the player stops
#define INTRO_CAMERA_RIGHT 64
// how far off the screen's right edge the car is when it's gone
#define INTRO_GONE_RIGHT 64
// how fast the car leaves, in 256ths of a pixel a frame
#define INTRO_LEAVE_SPEED 0x200
// what UpdateSpriteAnimation says when an animation has ended
#define ANIM_ENDED 0
// a sprite flipped left to right
#define SPRITE_FLAG_X_FLIP 0x400
// more than one console linked
#define IS_MULTI_PLAYER (gGameMode > 1)
// a player whose buttons aren't read
#define MOVESTATE_IGNORE_INPUT 0x200000
// the buttons the player has set to jump and to attack
#define BUTTON_JUMP gUnknown_030060E0[0]
#define BUTTON_ATTACK gUnknown_030060E0[1]
// what the music's manager is asked next
#define gMusicRequest gUnknown_03005040[1]
#define MUSIC_REQUEST_BOSS_INTRO 0x11

/** CreateEntity_EggHammerTank_Intro, 0x080259C0: Eggman in his car, come to look at the end of act 1, in the story's
 *  game only: his task for its entity, the two sprites, and the camera kept to the screens around him. */
void CreateEntity_EggHammerTank_Intro(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t;
  struct EggHammerTank *tank;
  struct Sprite *s;
  struct Sprite *s2;
  s16 tempY;
  struct SpriteBase *base;

  if (IS_MULTI_PLAYER) {
    SET_MAP_ENTITY_INITIALIZED(me);
    return;
  }

  t = TaskCreate(CODE(Task_EggHammerTank_Intro), sizeof(struct EggHammerTank), 0x2000, 0,
                 CODE(TaskDestructor_EggHammerTank));
  tank = TASK_DATA(t);
  s = &tank->s;
  base = &tank->base;
  s2 = &tank->s;
  base->regionX = regionX;
  base->regionY = regionY;

  base->me = me;
  base->meX = (u8)me->x;
  base->id = id;
  tank->unk94 = 0;
  tank->timer = 0;
  tank->unk9A = 0;
  tank->unk96 = -4;
  tank->unk9B = 0;
  tank->qUnk8C = 0;
  tank->unk9C = 0;
  s->x = TO_WORLD_POS(me->x, regionX);
  s->graphics.dest = VramMalloc(TILES_EGGMOBILE);
  s->oamFlags = SPRITE_OAM_ORDER(19);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_EGGMOBILE;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->hitboxes[1].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);

  s2 = &tank->s2;
  s2->x = TO_WORLD_POS(me->x, regionX);
  s2->y = TO_WORLD_POS(me->y, regionY);
  SET_MAP_ENTITY_INITIALIZED(me);

  s2->graphics.dest = VramMalloc(TILES_EGGMAN);
  s2->oamFlags = SPRITE_OAM_ORDER(18);
  s2->graphics.size = 0;
  s2->graphics.anim = ANIM_EGGMAN;
  s2->variant = 0;
  s2->animCursor = 0;
  s2->qAnimDelay = 0;
  s2->prevVariant = -1;
  s2->animSpeed = SPRITE_ANIM_SPEED_1;
  s2->palId = 0;
  s2->hitboxes[0].index = -1;
  s2->frameFlags = SPRITE_PRIORITY(2);

  gStageCamera.minX = s2->x - DISPLAY_WIDTH;

  if (gStageCamera.minX < 0) {
    gStageCamera.minX = 0;
  }

  gStageCamera.maxX = s2->x + INTRO_CAMERA_RIGHT;
  tempY = s2->y + (DISPLAY_HEIGHT - INTRO_CAMERA_ABOVE);
  CreatePreBossCameraPan((s16)(s2->y - INTRO_CAMERA_ABOVE), tempY);

  if (tempY > (gStageCamera.y + DISPLAY_HEIGHT)) {
    gStageCamera.maxY = tempY;
  }
}

/** Task_EggHammerTank_Intro, 0x08025BB0: a frame of Eggman waiting for the player: the camera's left edge follows
 *  it, and once he's 64 pixels from the screen's right edge the player is stopped and Eggman starts to look. */
void Task_EggHammerTank_Intro(void) {
  struct EggHammerTank *tank;
  struct SpriteBase *base;
  struct MapEntity *me;
  struct Sprite *s, *s2;
  s16 worldX, worldY;

  tank = TASK_DATA(gCurTask);
  base = &tank->base;
  s = &tank->s;
  s2 = &tank->s2;
  me = tank->base.me;

  worldX = TO_WORLD_POS(base->meX, base->regionX);
  worldY = TO_WORLD_POS(me->y, base->regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;
  s2->x = s->x;
  s2->y = s->y;

  UpdateSpriteAnimation(s);
  UpdateSpriteAnimation(s2);
  DisplaySprite(s);
  DisplaySprite(s2);

  if (gStageCamera.x < (gStageCamera.maxX - DISPLAY_WIDTH)) {
    gStageCamera.minX = (u16)gStageCamera.x;
  } else {
    gStageCamera.minX = (u16)gStageCamera.maxX - DISPLAY_WIDTH;
  }

  if (worldX - gStageCamera.x <= DISPLAY_WIDTH - INTRO_CAMERA_RIGHT) {
    gStagePlayer.speedGroundX = 0;
    gStagePlayer.moveState |= MOVESTATE_IGNORE_INPUT;
    gStagePlayer.unk38 = 0;
    s2->graphics.anim = ANIM_EGGMAN;
    s2->variant = 2;
    gCurTask->main = CODE(Task_8025CC4);
    gMusicRequest = MUSIC_REQUEST_BOSS_INTRO;
  }
}

/** Task_8025CC4, 0x08025C94: a frame of Eggman looking at the player, until his animation ends and the car starts
 *  to turn. */
void Task_8025CC4(void) {
  struct EggHammerTank *tank;
  struct SpriteBase *base;
  struct MapEntity *me;
  struct Sprite *s, *s2;
  s16 worldX, worldY;
  s32 acmdRes;

  tank = TASK_DATA(gCurTask);
  base = &tank->base;
  s = &tank->s;
  s2 = &tank->s2;
  me = tank->base.me;

  worldX = TO_WORLD_POS(base->meX, base->regionX);
  worldY = TO_WORLD_POS(me->y, base->regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;
  s2->x = s->x;
  s2->y = s->y;

  UpdateSpriteAnimation(s);
  acmdRes = UpdateSpriteAnimation(s2);
  DisplaySprite(s);
  DisplaySprite(s2);

  if (acmdRes == ANIM_ENDED) {
    s->graphics.anim = ANIM_EGGMOBILE;
    s->variant = 1;
    s2->graphics.anim = ANIM_EGGMAN;
    s2->variant = 9;
    gCurTask->main = CODE(Task_8025D80);
  }
}

/** Task_8025D80, 0x08025D50: a frame of the car turning round, until its animation ends: then both sprites are
 *  flipped to face right, and the camera is taken back to where the car is. */
void Task_8025D80(void) {
  struct EggHammerTank *tank;
  struct SpriteBase *base;
  struct MapEntity *me;
  struct Sprite *s, *s2;
  s16 worldX, worldY;
  s32 acmdRes;

  tank = TASK_DATA(gCurTask);
  base = &tank->base;
  s = &tank->s;
  s2 = &tank->s2;
  me = tank->base.me;

  worldX = TO_WORLD_POS(base->meX, base->regionX);
  worldY = TO_WORLD_POS(me->y, base->regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;
  s2->x = s->x;
  s2->y = s->y;

  acmdRes = UpdateSpriteAnimation(s);
  UpdateSpriteAnimation(s2);
  DisplaySprite(s);
  DisplaySprite(s2);

  if (acmdRes == ANIM_ENDED) {
    gCurTask->main = CODE(Task_8025E6C);
    s->graphics.anim = ANIM_EGGMOBILE;
    s->variant = 0;
    s->frameFlags |= SPRITE_FLAG_X_FLIP;
    s2->graphics.anim = ANIM_EGGMAN;
    s2->variant = 0;
    s2->frameFlags |= SPRITE_FLAG_X_FLIP;
    CreatePreBossCameraPan((worldY - INTRO_CAMERA_ABOVE), (worldY + (DISPLAY_HEIGHT - INTRO_CAMERA_ABOVE)));
  }
}

/** Task_8025E6C, 0x08025E3C: a frame of the car leaving to the right, two pixels a frame: once it's 64 pixels off
 *  the screen the player's buttons are read again, with jump and attack held, the task ends and the camera may go
 *  to the stage's end. */
void Task_8025E6C(void) {
  struct EggHammerTank *tank;
  struct SpriteBase *base;
  struct MapEntity *me;
  struct Sprite *s, *s2;
  s16 worldX, worldY;

  tank = TASK_DATA(gCurTask);
  base = &tank->base;
  s = &tank->s;
  s2 = &tank->s2;
  me = tank->base.me;

  tank->qUnk8C += INTRO_LEAVE_SPEED;

  worldX = TO_WORLD_POS(base->meX, base->regionX) + (tank->qUnk8C >> 8);
  worldY = TO_WORLD_POS(me->y, base->regionY);

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y;
  s2->x = s->x;
  s2->y = s->y;

  if (s->x > DISPLAY_WIDTH + INTRO_GONE_RIGHT) {
    gStagePlayer.moveState &= ~MOVESTATE_IGNORE_INPUT;
    gStagePlayer.unk38 |= BUTTON_JUMP | BUTTON_ATTACK;
    TaskDestroy(gCurTask);
    gStageCamera.maxX = (s16)gRefCollision->pxWidth;
    return;
  }

  UpdateSpriteAnimation(s);
  UpdateSpriteAnimation(s2);
  DisplaySprite(s);
  DisplaySprite(s2);
}

/** CreateEHTArm, 0x080270D0: the task of one segment of the arm, with its sprite, as far along the arm as its
 *  number says. */
struct Task *CreateEHTArm(u8 segment) {
  struct Task *t;
  struct EHTArm *arm;
  struct Sprite *s;
  struct EHTTransform *tf;

  t = TaskCreate(CODE(Task_EHTArm), sizeof(struct EHTArm), 0x2000 | segment, 0, CODE(TaskDestructor_EHTArm));
  arm = TASK_DATA(t);
  s = &arm->s;
  tf = &arm->transform;
  arm->segment = segment;

  s->x = 0;
  s->y = 0;
  s->graphics.dest = VramMalloc(TILES_HAMMER_SEGMENT);
  s->oamFlags = SPRITE_OAM_ORDER(17);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_HAMMER_SEGMENT;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = ARM_FRAME_FLAGS;

  tf->rotation = 0;
  tf->scaleX = SCALE_1;
  tf->scaleY = SCALE_1;
  tf->x = segment * ARM_SEGMENT_LENGTH;
  tf->y = 0;

  UpdateSpriteAnimation(s);

  return t;
}

/** CreateEHTHammer, 0x080273B4: the hammer's task, with its sprite, at the arm's end. */
struct Task *CreateEHTHammer(void) {
  struct Task *t;
  struct EHTArm *hammer;
  struct Sprite *s;
  struct EHTTransform *tf;

  t = TaskCreate(CODE(Task_EHTHammer), sizeof(struct EHTArm), HAMMER_PRIORITY, 0, CODE(TaskDestructor_EHTHammer));
  hammer = TASK_DATA(t);
  s = &hammer->s;
  tf = &hammer->transform;

  s->x = 0;
  s->y = 0;
  s->graphics.dest = VramMalloc(TILES_HAMMER);
  s->oamFlags = SPRITE_OAM_ORDER(17);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_HAMMER;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = ARM_FRAME_FLAGS;

  tf->rotation = 0;
  tf->scaleX = SCALE_1;
  tf->scaleY = SCALE_1;
  tf->x = HAMMER_DISTANCE;
  tf->y = 0;

  UpdateSpriteAnimation(s);

  return t;
}

/** Task_EggHammerTankMain, 0x08027838: the tank waiting, and then its arm and its hammer made, and its fight begun
 *  in the same frame. */
void Task_EggHammerTankMain(void) {
  struct EggHammerTank *tank;
  u8 i;

  tank = TASK_DATA(gCurTask);
  if (tank->timer++ > TANK_ARM_WAIT) {
    for (i = 0; i < ARM_SEGMENTS; i++) {
      tank->tasksArm[i] = CreateEHTArm(i);
    }
    tank->taskHammer = CreateEHTHammer();

    gCurTask->main = CODE(Task_802611C);
    CALL(gCurTask->main)();
  }
}

/** TaskDestructor_EggHammerTank, 0x08027898: the tank gone, its two sprites' tiles given back, and the window and
 *  the blending it used put away unless the player has just lost a life. */
void TaskDestructor_EggHammerTank(struct Task *t) {
  struct EggHammerTank *tank = TASK_DATA(t);

  if (!(gStagePlayer.moveState & MOVESTATE_DEAD)) {
    gDispCnt &= ~DISPCNT_OBJWIN_ON;
    gWinRegs[5] = 0;
    gBldRegs.bldCnt = 0;
    gBldRegs.bldY = 0;
  }

  VramFree(tank->s.graphics.dest);
  VramFree(tank->s2.graphics.dest);
}

/** Task_EHTArm, 0x080278E8: a frame of a segment before the fight moves it: drawn with no turn. */
void Task_EHTArm(void) {
  struct EHTArm *arm;
  struct Sprite *s;
  struct EHTTransform *tf;

  arm = TASK_DATA(gCurTask);
  s = &arm->s;

  tf = &arm->transform;
  tf->rotation = 0;

  UnusedTransform(s, tf);
  DisplaySprite(s);
}

/** TaskDestructor_EHTArm, 0x08027918: a segment gone, its tiles given back. */
void TaskDestructor_EHTArm(struct Task *t) {
  struct EHTArm *arm = TASK_DATA(t);
  VramFree(arm->s.graphics.dest);
}

/** TaskDestructor_EHTHammer, 0x0802792C: the hammer gone, its tiles given back. */
void TaskDestructor_EHTHammer(struct Task *t) {
  struct EHTArm *hammer = TASK_DATA(t);
  VramFree(hammer->s.graphics.dest);
}
