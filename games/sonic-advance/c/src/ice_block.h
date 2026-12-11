// Ice Mountain's block of ice, declared for the table that calls them by their addresses (main.c).
#ifndef ICE_BLOCK_H
#define ICE_BLOCK_H
#include "console.h"

struct Task;

void CreateIceBlockShards(s16 x, s16 y);
void Task_IceBlockShards(void);
void TaskDestructor_IceBlockShards(struct Task *t);

#endif
