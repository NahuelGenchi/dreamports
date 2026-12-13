# Angel Island act 1's recording plays the menus in both, 166 frames later than older notes say.

About: Angel Island Zone act 1; sonic-angel-island

Proof: #1890; sonic-angel-island

Until this step `sonic-angel-island` left 166 frames out of the Dreamport, the character select, and started it from a start point that skipped naming them. It now plays them in both, as `sonic-ice-mountain` does, with `unlocked=8&character=0&select=1&given=1710`, so a frame an older note names in this recording is 166 later, and the part runs from frame 2243 to 9555. All 9,556 frames match the original in C, pictures, sound and work memory.

The last 14 frames are the save at the act's end, written with the interrupts off, so each ends where the console's time says. After frame 9542 one byte differed, `gFlashNumRemainingBytes` at 0x03006420, 0xB5 in the original and 0xB4 in the Dreamport, until `StageBgUpdate_Zone5Acts12` (0x0803F88C), which the camera's task calls every frame, said the time of its three runs.
