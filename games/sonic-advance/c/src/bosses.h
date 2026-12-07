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
void CreateEntity_EggHammerTank(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_802611C(void);
void Task_80264C8(void);
void Task_8026C44(void);
void Task_8026ED0(void);
void Task_80271E4(void);
void Task_80272D0(void);
void Task_EHTHammer(void);
void Task_8027600(void);
void Task_8027714(void);
struct Task *CreateEHTArm(u8 segment);
struct Task *CreateEHTHammer(void);
void Task_EggHammerTankMain(void);
void TaskDestructor_EggHammerTank(struct Task *t);
void Task_EHTArm(void);
void TaskDestructor_EHTArm(struct Task *t);
void TaskDestructor_EHTHammer(struct Task *t);

// egg_mobile.c
void CreatePostBossEggMobile(s16 worldX, s16 worldY);
void Task_EggMobileAscent(void);
void Task_EggMobileTurnAround(void);
void Task_EggMobileEscape(void);

#endif
