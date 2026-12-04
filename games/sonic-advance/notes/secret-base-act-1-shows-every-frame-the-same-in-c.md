# Secret Base act 1 shows every frame the same in C, its sound and memory too.

About: Secret Base Zone act 1

Proof: #1884; #2216; #2218; #2224; #2226; secret-base-act-1

With C for the 69 functions `secret-base-act-1` runs from frame 1700 on that had none, such as `StageInit_Zone2Act1` (0x0803DD44), every picture of its 11,895 frames was the original's on 3 December 2026. Its stack differed from frame 2019: the animation's script, which `UpdateSpriteAnimation` sets in two places (#2216), and the hook rail's task data offset (#2218).

At frame 3206 `PlayerSensorCast` keeps `offset` in a word of its frame, stored only where it's set to `-step`; set to `step * 2`, it stays in r5 for the one call after, and the word keeps what an earlier call left. Since #2224 the stack tool writes the word only on the lines whose code stores it.

Frame 10013's sound was a square wave. The game restarts a sound effect every frame there: `CgbSound` starts its square wave near the top of the frame, and the restart's track stop silences it through `CgbOscOff` about 50 lines later, so the original sounds it for about 3.5 ms a frame, frames 10006 to 10014. The kit took each write to the chip at once, so the two cancelled. Since #2226 each is heard from the mix's step its time on the clock falls in, and all 11,895 frames were the same, sound and memory too. The clock doesn't count the sound library's mixing yet, so the wave sounds for less of each frame, and 10013 counts as a dip.

`Task_EntitiesManager`'s first calls of `SpawnMapEntities` and `CreateEntity_HookRail`'s calls of `TaskCreate`, which the original's compiler merged, are written as the original has them.
