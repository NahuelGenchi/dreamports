// The twins of the bosses, declared for the table that calls them by their addresses (main.c).
#ifndef BOSSES_H
#define BOSSES_H
#include "console.h"
#include "task.h"

struct MapEntity;

// egg_hammer_tank.c
void CreateEntity_EggHammerTank_Intro(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_EggHammerTank_Intro(void);
void Task_8025CC4(void);
void Task_8025D80(void);
void Task_8025E6C(void);
struct Task *CreateEHTArm(u8 segment);
struct Task *CreateEHTHammer(void);
void Task_EggHammerTankMain(void);
void TaskDestructor_EggHammerTank(struct Task *t);
void Task_EHTArm(void);
void TaskDestructor_EHTArm(struct Task *t);
void TaskDestructor_EHTHammer(struct Task *t);

#endif
