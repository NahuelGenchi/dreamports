# Secret Base act 1 shows every frame the same in C, and what's left is two words on the stack.

About: Secret Base Zone act 1

Proof: #1884; #2216; #2218; secret-base-act-1

With `&given=1710` in `secret-base-act-1`'s start and the 69 functions the recording runs from frame 1700 on that had no C written (its start, `StageInit_Zone2Act1` at 0x0803DD44, the spotlights' manager, `CreateSpotlightsManager` at 0x080177B4, which `StageInit` calls and the C named `CheckEmeraldFlag` before, and the goal, springs, spikes, checkpoints, platforms, trampolines, bounce blocks, boosters and the player's floor on its other sides), every picture of the recording's 11,895 frames was the original's, on 3 December 2026. The sound differed on one frame, 10013, around 125 Hz on the right, the original 13.6 steps loud and the Dreamport 3.2. The work memory differed from frame 2019 to 2640 and from 3206 to the end.

Frame 2019's difference is 6 bytes of the stack. Watching the original write them, `animCmd_AddHitbox` (0x08003660) pushes r5 at 0x03007DF0, where `UpdateSpriteAnimation` keeps the animation's script, set in two places in the C, and `VramMalloc` (0x08006B54), called from `CreateEntity_HookRail`, pushes r5 at 0x03007DFC, where the hook rail keeps its task's data offset, which no local of the C holds. The stack tool left both as gaps: #2216 takes the first, and #2218 is the second. Frame 3206 runs `animCmd_AddHitbox` for the first time since 3205; what differs there isn't read yet.

Two calls the original's compiler merged were gaps too, and are written as the original has them now: `Task_EntitiesManager` makes its three early calls of `SpawnMapEntities` through the one further down, and `CreateEntity_HookRail` makes the hooks that move with one call of `TaskCreate` and the still ones with another.
