// Stage collision cache, braking dust stub, and player sprite initialization in C.
#include "stage_init.h"
#include "time.h"

int Div(int num, int denom);
void TaskDestructor_BrakingDust(struct Task *t);
void PlayerCollisionHelperA(void);
void PlayerCollisionHelperB(void);
void Task_PlayerMoonZone(void);
void Task_PlayerMain(void);
void Task_PartnerMain(void);
void TaskDestructor_Player(struct Task *t);
void PlayerResetSpriteBuffers(struct StagePlayer *player);
void CreateRingsScatterTask(void);
void InputRecorderReset(void);
void VramFree(void *addr);

#define CHARACTER_TAILS 1
void InitMoonZonePlayer(struct StagePlayer *player);

void Task_BrakingDustEffect(void);

struct PlayerSpriteTaskData {
  /* 0x00 */ u8 id;
  /* 0x04 */ u32 unk4;
};

/** A puff of the dust a player kicks up braking: where it is in the stage, how far it moves each frame, and its
 *  sprite. */
struct BrakingDustPuff {
  /* 0x00 */ u16 x;
  /* 0x02 */ u16 y;
  /* 0x04 */ u16 moveX;
  /* 0x06 */ u16 moveY;
  /* 0x08 */ struct Sprite s;
};

// the puff's sprite, and where its tiles always are
#define ANIM_BRAKING_DUST 748
#define BRAKING_DUST_TILES ((void *)0x06012100)
// a sprite drawn flipped across, and down
#define SPRITE_FLIPS 0xC00

/** StageInitCounters, 0x0804012C: clears the X and Y metatile division caches. */
void StageInitCounters(void) {
  DMA3_FILL32(0, &gStageColCacheX, sizeof(struct StageColCache));
  DMA3_FILL32(0, &gStageColCacheY, sizeof(struct StageColCache));
}

/** CreateBrakingDustEffect, 0x0804046C: a puff of braking dust at a place, flipped at random, while the braking dust's
 *  task is there and puffs are left of the twenty it allows at a time. It gives the puff's task, or none. */
struct Task *CreateBrakingDustEffect(s32 x, s32 y) {
  if (gStageBrakingDust.t == NULL || (s8)gStageBrakingDust.unk0 == 0) {
    return NULL;
  } else {
    struct Task *t;
    struct BrakingDustPuff *puff;
    struct Sprite *s;

    gStageBrakingDust.unk0--;

    t = TaskCreate(CODE(Task_BrakingDustEffect), sizeof(struct BrakingDustPuff), 0x4001, 0, NULL);

    puff = TASK_DATA(t);
    puff->x = x;
    puff->y = y;
    puff->moveX = 0;
    puff->moveY = 0;

    s = &puff->s;
    s->graphics.dest = BRAKING_DUST_TILES;
    s->graphics.size = 0;
    s->graphics.anim = ANIM_BRAKING_DUST;
    s->variant = 0;
    s->prevVariant = 0xFF;
    s->oamFlags = SPRITE_OAM_ORDER(8);
    s->qAnimDelay = 0;
    s->animSpeed = SPRITE_ANIM_SPEED_1;
    s->palId = 0;
    s->frameFlags = SPRITE_PRIORITY(2);
    s->frameFlags |= (gPseudoRandom = gPseudoRandom * 0x196225 + 0x3C6EF35F) & SPRITE_FLIPS;
    return t;
  }
}

/** Task_BrakingDustEffect, 0x0804053C: a frame of a puff of braking dust, drawn against the camera and moved on;
 *  when its animation is over, or the braking dust's task is gone, it goes, one more puff allowed. */
void Task_BrakingDustEffect(void) {
  struct StageBrakingDust *dust = &gStageBrakingDust;
  struct BrakingDustPuff *puff = TASK_DATA(gCurTask);
  struct Sprite *s = &puff->s;

  if (dust->t == NULL || (s->frameFlags & SPRITE_FLAG_ANIM_OVER)) {
    dust->unk0++;
    TaskDestroy(gCurTask);
    return;
  } else {
    s->x = puff->x - gStageCamera.x;
    s->y = puff->y - gStageCamera.y;
    UpdateSpriteAnimation(s);
    DisplaySprite(s);

    puff->x += puff->moveX;
    puff->y += puff->moveY;
  }
}

/** CreateBrakingDustTask, 0x080405B0: spawns the braking-dust placeholder task if not already present. */
void CreateBrakingDustTask(void) {
  if (gStageBrakingDust.t == NULL) {
    gStageBrakingDust.t = TaskCreate(CODE(Task_BrakingDustDummy), 0, 0x4000, 0, CODE(TaskDestructor_BrakingDust));
    gStageBrakingDust.unk0 = 20;
  }
}

/** TaskDestructor_BrakingDust, 0x08040604: the braking dust's task gone, none is kept. */
void TaskDestructor_BrakingDust(struct Task *t) {
  gStageBrakingDust.t = NULL;
  TIME(0x08040604, 0x0804060A, BACK, IW);
}

/** Task_BrakingDustDummy, 0x08040610: idle task body for braking dust. */
void Task_BrakingDustDummy(void) {}

/** PlayerCollisionDispatch, 0x08041FAC: dispatches stage player collision update based on stage flag bit 7. */
void PlayerCollisionDispatch(void) {
  TIME(0x08041FAC, 0x08041FB8, (gStageFlags & 0x80) ? 0x08041FBB : 0x08041FC5, IW);
  if (gStageFlags & 0x80) {
    TIME(0x08041FBA, 0x08041FBC, 0x08040D29);
    PlayerCollisionHelperA();
    TIME(0x08041FBE, 0x08041FBE, 0x08041FC9);
  } else {
    TIME(0x08041FC4, 0x08041FC6, 0x08041155);
    PlayerCollisionHelperB();
  }
  TIME(0x08041FC8, 0x08041FCA, BACK);
}

/** InitPlayerSprite, 0x08041FF8: creates the player or partner task and initializes its body and tail sprites. */
void InitPlayerSprite(s32 character, s32 level, struct StagePlayer *player) {
  s32 id = player->playerId;
  struct PlayerSpriteTaskData *data;

  if (id == 0) {
    if (level == 13) {
      player->spriteTask = TaskCreate(CODE(Task_PlayerMoonZone), 140, 0x3000, 0, CODE(TaskDestructor_Player));
    } else {
      player->spriteTask = TaskCreate(CODE(Task_PlayerMain), 8, 0x3000, 0, CODE(TaskDestructor_Player));
    }
    data = TASK_DATA(player->spriteTask);
    data->id = id;
    data->unk4 = 0;

    PlayerResetSpriteBuffers(player);
    CreateBrakingDustTask();
    CreateRingsScatterTask();

    {
      s32 mode = gInputRecorder.mode;
      if (mode == 1) {
        goto reset_recorder;
      }
      if (mode == 2) {
      reset_recorder:
        InputRecorderReset();
        gInputRecorder.mode = mode;
      }
    }
  } else {
    struct Task *t = TaskCreate(CODE(Task_PartnerMain), 8, 0x3001, 0, CODE(TaskDestructor_Player));
    player->spriteTask = t;
    data = TASK_DATA(t);
    data->id = id;
    data->unk4 = 0;
    PlayerResetSpriteBuffers(player);
  }

  InitPlayerBodySprite(player, player->bodySprite);
  InitPlayerTailSprite(player, player->tailSprite);
  if (level == 13) {
    InitMoonZonePlayer(player);
  }
}

/** TaskDestructor_Player, 0x08047320: a player's task gone, its player keeps none, and the partner's body and Tails's
 *  tails give back their tiles. */
void TaskDestructor_Player(struct Task *t) {
  struct PlayerSpriteTaskData *data = TASK_DATA(t);
  struct StagePlayer *p;

  TIME(0x08047320, 0x08047334, (s8)data->id == 0 ? 0x08047339 : 0x08047337, IW, IW);
  if ((s8)data->id != 0) {
    p = &gStagePartner;
    TIME(0x08047336, 0x08047336, 0x08047339);
  } else {
    p = &gStagePlayer;
  }

  p->spriteTask = NULL;

  TIME(0x08047338, 0x08047348, p->playerId != 0 ? 0x0804734B : 0x08047353, IW, IW);
  if (p->playerId != 0) {
    TIME(0x0804734A, 0x08047350, 0x08006C35, IW, IW);
    VramFree(p->bodySprite->s.graphics.dest);
  }

  TIME(0x08047352, 0x0804735E, p->character == CHARACTER_TAILS ? 0x08047361 : 0x08047369, IW);
  if (p->character == CHARACTER_TAILS) {
    TIME(0x08047360, 0x08047366, 0x08006C35, IW, IW);
    VramFree(p->tailSprite->s.graphics.dest);
  }
  TIME(0x08047368, 0x0804736C, BACK);
}

/** InitPlayerBodySprite, 0x080420D0: initializes a player's main sprite and transform fields. */
void InitPlayerBodySprite(struct StagePlayer *p, struct PlayerSpriteInfo *info) {
  s32 id = p->playerId;
  struct PlayerSprite2 *s = &info->s;

  if (id == 0) {
    s->graphics.dest = (void *)OBJ_VRAM0;
  } else {
    s->graphics.dest = VramMalloc(64);
  }

  s->graphics.size = 0;
  s->graphics.anim = p->anim;
  s->variant = p->variant;
  s->prevVariant = 0xFF;
  s->x = p->x >> 8;
  s->y = p->y >> 8;
  s->oamFlags = 0x400;
  s->qAnimDelay = 0;
  s->animSpeed = 0x10;
  s->palId = 0;
  s->frameFlags = 0x2000;
  if (gGameMode > 1) {
    s->frameFlags |= 0xC0000;
  }
  s->frameFlags |= 0x20;
  s->frameFlags |= id;
  s->hitboxes[0].index = -1;
  s->hitboxes[1].index = -1;

  info->rotation = 0;
  info->scaleX = 0x100;
  info->scaleY = 0x100;
  info->x = 0;
  info->y = 0;
}

/** InitPlayerTailSprite, 0x08042178: initializes Tails' secondary tail sprite and transform fields. */
void InitPlayerTailSprite(struct StagePlayer *p, struct PlayerSpriteInfo *info) {
  struct PlayerSprite2 *s = &info->s;
  s32 character = p->character;

  if (character == 1) {
    s->graphics.dest = VramMalloc(16);
    s->graphics.size = 0;
    s->graphics.anim = 107;
    s->variant = character;
    s->prevVariant = 0xFF;
    s->x = p->x >> 8;
    s->y = p->y >> 8;
    s->oamFlags = 0x440;
    s->qAnimDelay = 0;
    s->animSpeed = 0x10;
    s->palId = 0;
    s->frameFlags = 0x2024;

    info->rotation = 0;
    info->scaleX = 0x100;
    info->scaleY = 0x100;
    info->x = 0;
    info->y = 0;
  }
}
