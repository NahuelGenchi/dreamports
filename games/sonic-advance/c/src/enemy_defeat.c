// What a beaten enemy leaves: its dust cloud, the animal it held, its score and the points shown, and its tiles given
// back, in C.
#include "stage_init.h"
#include "stage_objects.h"
#include "malloc.h"
#include "task.h"

int Div(int num, int denom);

// the sprites' tiles in video memory, and how many bytes one takes
#define OBJ_VRAM 0x06010000
#define TILE_SIZE 32
// where the dust cloud's tiles always are
#define DUST_CLOUD_TILES ((void *)0x06011000)

#define ANIM_DUST_CLOUD 407
#define ANIM_DEFEAT_SCORE 709
#define SE_ENEMY_DEFEATED 138
// the score that gives a life each time it's passed
#define SCORE_PER_LIFE 50000
// the most a run of enemies beaten without landing counts
#define MAX_DEFEAT_CHAIN 4
// how many animals a zone has, freed in turn
#define ANIMALS_PER_ZONE 3

/** An enemy's task, as far as every enemy's is the same: its entity, then its sprite. */
struct EntityShared {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
};

/** The points a beaten enemy shows: their sprite and how long they've been up. */
struct DefeatScore {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ u16 timer;
};

// what the table of animals says of each: where its tiles are, in tiles, its animation and variant, and how it leaves
enum { ANIMAL_TILES, ANIMAL_ANIM, ANIMAL_VARIANT, ANIMAL_KIND, ANIMAL_VALUES };

/** A freed animal to make: its tiles, animation and variant, and where it is in the stage. */
struct AnimalInit {
  /* 0x00 */ s32 tiles;
  /* 0x04 */ s32 anim;
  /* 0x08 */ s32 variant;
  /* 0x0C */ s32 x;
  /* 0x10 */ s32 y;
};

/** An animal that hops away: its sprite, where it is in 1/256 pixels, how fast it goes, and its bounce. */
struct AnimalHopping {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s32 qX;
  /* 0x34 */ s32 qY;
  /* 0x38 */ s16 speedX;
  /* 0x3A */ s16 speedY;
  /* 0x3C */ u8 landed;
  /* 0x3D */ u8 gravity;
};

/** An animal that flies away: its sprite, where it is in 1/256 pixels, how fast it goes, and which way. */
struct AnimalFlying {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s32 qX;
  /* 0x34 */ s32 qY;
  /* 0x38 */ s16 speedX;
  /* 0x3A */ u8 rising;
};

/** An animal that jumps on the spot first: its sprite, where it is in 1/256 pixels, how fast it goes, and its fall. */
struct AnimalJumping {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s32 qX;
  /* 0x34 */ s32 qY;
  /* 0x38 */ s16 speedX;
  /* 0x3A */ s16 speedY;
  /* 0x3C */ u8 gravity;
};

extern const s32 gUnknown_08681154[][ANIMALS_PER_ZONE][ANIMAL_VALUES];   // each zone's animals
extern const u16 gUnknown_080B82BC[];                                   // the points of each enemy in a run

void Task_DustCloud(void);
void Task_DefeatScore(void);
void TaskDestructor_DefeatScore(struct Task *t);
void Task_AnimalHopping(void);
void Task_AnimalFlying(void);
void Task_AnimalJumping(void);
void CreateDefeatScore(s16 x, s16 y);
void CreateAnimalHopping(struct AnimalInit *init);
void CreateAnimalFlying(struct AnimalInit *init);
void CreateAnimalJumping(struct AnimalInit *init);

/** CreateEnemyDefeatScoreAndManageLives, 0x080095CC: a beaten enemy's score, more for each in a run, a life when the
 *  score passes 50,000 in the story, and the points shown where it was. */
void CreateEnemyDefeatScoreAndManageLives(s16 x, s16 y) {
  u32 before;

  m4aSongNumStart(SE_ENEMY_DEFEATED);

  before = gUnknown_03005030;
  gUnknown_03005030 = before + gUnknown_080B82BC[(s8)gStagePlayer.unk58];
  if (Div(gUnknown_03005030, SCORE_PER_LIFE) != Div(before, SCORE_PER_LIFE) && gGameMode == 0) {
    gUnknown_03005024++;
    gUnknown_03005040[3] = 16;
  }

  CreateDefeatScore(x, y);

  if ((s8)gStagePlayer.unk58 < MAX_DEFEAT_CHAIN) {
    gStagePlayer.unk58++;
  }
}

/** TaskDestructor_EntityShared, 0x08009670: an enemy gone, its tiles given back. */
void TaskDestructor_EntityShared(struct Task *t) {
  struct EntityShared *entity = TASK_DATA(t);
  VramFree(entity->s.graphics.dest);
}

/** CreateDefeatScore, 0x080126DC: the points a beaten enemy shows, at a place, as many as the run has reached. */
void CreateDefeatScore(s16 x, s16 y) {
  struct Task *t = TaskCreate(CODE(Task_DefeatScore), sizeof(struct DefeatScore), 0x2000, 0, CODE(TaskDestructor_DefeatScore));
  struct DefeatScore *score = TASK_DATA(t);
  struct Sprite *s = &score->s;

  score->timer = 0;
  s->x = x;
  s->y = y;
  s->graphics.dest = VramMalloc(2);
  s->oamFlags = SPRITE_OAM_ORDER(0);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_DEFEAT_SCORE;
  s->variant = gStagePlayer.unk58;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);
  UpdateSpriteAnimation(s);
}

/** CreateDustCloud, 0x0801FEA0: the cloud a beaten enemy leaves, at a place. */
void CreateDustCloud(s16 x, s16 y) {
  struct Task *t = TaskCreate(CODE(Task_DustCloud), sizeof(struct Sprite), 0x2000, 0, NULL);
  struct Sprite *s = TASK_DATA(t);

  s->x = x;
  s->y = y;
  s->graphics.dest = DUST_CLOUD_TILES;
  s->oamFlags = SPRITE_OAM_ORDER(15);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_DUST_CLOUD;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);
}

/** CreateAnimalFlying, 0x08054460: a freed animal that flies away, at two and a quarter pixels a frame. */
void CreateAnimalFlying(struct AnimalInit *init) {
  struct Task *t = TaskCreate(CODE(Task_AnimalFlying), sizeof(struct AnimalFlying), 0x2000, 0, NULL);
  struct AnimalFlying *animal = TASK_DATA(t);
  struct Sprite *s = &animal->s;

  animal->qX = init->x << 8;
  animal->qY = init->y << 8;
  animal->speedX = 0x240;
  animal->rising = 1;

  s->x = init->x;
  s->y = init->y;
  s->graphics.dest = (void *)(OBJ_VRAM + init->tiles * TILE_SIZE);
  s->oamFlags = SPRITE_OAM_ORDER(17);
  s->graphics.size = 0;
  s->graphics.anim = init->anim;
  s->variant = init->variant;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);
}

/** CreateAnimalHopping, 0x08054608: a freed animal that hops away, thrown up at four pixels a frame. */
void CreateAnimalHopping(struct AnimalInit *init) {
  struct Task *t = TaskCreate(CODE(Task_AnimalHopping), sizeof(struct AnimalHopping), 0x2000, 0, NULL);
  struct AnimalHopping *animal = TASK_DATA(t);
  struct Sprite *s = &animal->s;

  animal->qX = init->x << 8;
  animal->qY = init->y << 8;
  animal->speedX = 1;
  animal->speedY = -0x400;
  animal->landed = 0;
  animal->gravity = 42;

  s->x = init->x;
  s->y = init->y;
  s->graphics.dest = (void *)(OBJ_VRAM + init->tiles * TILE_SIZE);
  s->oamFlags = SPRITE_OAM_ORDER(17);
  s->graphics.size = 0;
  s->graphics.anim = init->anim;
  s->variant = init->variant;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);
}

/** CreateAnimalJumping, 0x080547A8: a freed animal that jumps where it is first, thrown up at four pixels a frame. */
void CreateAnimalJumping(struct AnimalInit *init) {
  struct Task *t = TaskCreate(CODE(Task_AnimalJumping), sizeof(struct AnimalJumping), 0x2000, 0, NULL);
  struct AnimalJumping *animal = TASK_DATA(t);
  struct Sprite *s = &animal->s;

  animal->qX = init->x << 8;
  animal->qY = init->y << 8;
  animal->speedX = 0;
  animal->speedY = -0x400;
  animal->gravity = 42;

  s->x = init->x;
  s->y = init->y;
  s->graphics.dest = (void *)(OBJ_VRAM + init->tiles * TILE_SIZE);
  s->oamFlags = SPRITE_OAM_ORDER(17);
  s->graphics.size = 0;
  s->graphics.anim = init->anim;
  s->variant = init->variant;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);
}

// the animal that's next in the zone the level is in, two acts to a zone
#define ZONE_ANIMAL() (gUnknown_08681154[level >> 1][(s8)gUnknown_0300501C])

/** CreateTrappedAnimal, 0x08054920: the animal a beaten enemy frees, at a place: the zone's next of three, each
 *  leaving its own way. */
void CreateTrappedAnimal(s16 x, s16 y) {
  struct AnimalInit init;
  s8 level = gCurrentLevel;
  s8 kind = ZONE_ANIMAL()[ANIMAL_KIND];

  init.tiles = ZONE_ANIMAL()[ANIMAL_TILES];
  init.anim = ZONE_ANIMAL()[ANIMAL_ANIM];
  init.variant = ZONE_ANIMAL()[ANIMAL_VARIANT];
  init.x = x;
  init.y = y;

  if ((s8)++gUnknown_0300501C >= ANIMALS_PER_ZONE) {
    gUnknown_0300501C = 0;
  }

  if (kind != 0) {
    if (kind & 1) {
      CreateAnimalHopping(&init);
    } else {
      CreateAnimalFlying(&init);
    }
  } else {
    CreateAnimalJumping(&init);
  }
}
