// The twins of the trampolines, the bounce blocks and the boosters, declared for the table that calls them by their addresses (main.c).
#ifndef BOUNCERS_H
#define BOUNCERS_H
#include "console.h"
#include "task.h"

struct MapEntity;
struct Sprite;

// trampoline.c
void CreateEntity_Trampoline(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_Trampoline(void);
void Task_Trampoline1(void);
bool32 sub_8074FB0(struct Sprite *s, s16 worldX, s16 worldY);
void TaskDestructor_Trampoline(struct Task *t);

// bounce_block.c
void CreateEntity_BounceBlock(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_BounceBlock(void);
void Task_80752A4(void);
bool32 sub_80753D0(struct Sprite *s, s32 worldX, s32 worldY);
void TaskDestructor_BounceBlock(struct Task *t);

// booster.c
void CreateEntity_Booster(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void CreateEntity_Booster_SlightLeft(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void CreateEntity_Booster_SlightRight(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void CreateEntity_Booster_Wall(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void CreateEntity_Booster_Steep(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void CreateEntity_Booster_Steep2(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_Booster(void);
void TaskDestructor_Booster(struct Task *t);

#endif
