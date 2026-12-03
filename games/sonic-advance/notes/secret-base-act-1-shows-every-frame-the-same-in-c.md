# Secret Base act 1 shows every frame the same in C, and what's left is two words on the stack.

About: Secret Base Zone act 1

Proof: #1884; #2216; #2218; secret-base-act-1

With `&given=1710` in `secret-base-act-1`'s start and C for the 69 functions the recording runs from frame 1700 on that had none, among them `StageInit_Zone2Act1` (0x0803DD44) and `CreateSpotlightsManager` (0x080177B4), which `StageInit` calls and the C named `CheckEmeraldFlag` before, every picture of its 11,895 frames was the original's, on 3 December 2026. The sound differed on frame 10013 alone, around 125 Hz on the right. The work memory differed from frame 2019 to 2640 and from 3206 on.

Frame 2019's difference is 6 bytes of the stack, two pushes of r5 the stack tool left as gaps: `animCmd_AddHitbox` (0x08003660) pushes the animation's script at 0x03007DF0, which `UpdateSpriteAnimation` sets in two places (#2216), and `VramMalloc` (0x08006B54), called from `CreateEntity_HookRail`, pushes the hook rail's task data offset at 0x03007DFC, which no local holds (#2218). What differs at frame 3206 isn't read yet.

Two calls the original's compiler merged were gaps too, and are written as the original has them now: `Task_EntitiesManager` makes its first calls of `SpawnMapEntities` through the one further down, and `CreateEntity_HookRail` makes the moving hooks with one call of `TaskCreate` and the still ones with another.
