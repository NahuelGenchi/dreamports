# Secret Base act 1 shows every frame the same in C, and its memory matches to frame 3205.

About: Secret Base Zone act 1

Proof: #1884; #2216; #2218; secret-base-act-1

With C for the 69 functions `secret-base-act-1` runs from frame 1700 on that had none, among them `StageInit_Zone2Act1` (0x0803DD44) and `CreateSpotlightsManager` (0x080177B4), which `StageInit` calls and the C named `CheckEmeraldFlag` before, every picture of its 11,895 frames was the original's, on 3 December 2026, and the sound differed on frame 10013 alone. Its work memory differed from frame 2019, by 6 bytes of the stack: two pushes of r5 the stack tool left as gaps, the animation's script, which `UpdateSpriteAnimation` sets in two places (#2216), and the hook rail's task data offset, which `TASK_DATA(t)` reads (#2218). With both rules it matches to frame 3205.

At frame 3206 the original first runs `GetTileWidthAndRotation` (0x0803FE10) from `PlayerSensorCast`, which calls `GetMetatileId` (0x08040080), which divides through the BIOS, and the stack under them differs by 51 bytes. The stack tool lists gaps there: `PlayerCastWallSensor` makes a call of `PlayerSensorCast` the compiler merged, and `PlayerSensorCast` holds r5 from memory at its call through a pointer.

Two calls the original's compiler merged were gaps too, and are written as the original has them now: `Task_EntitiesManager`'s first calls of `SpawnMapEntities` and `CreateEntity_HookRail`'s calls of `TaskCreate`.
