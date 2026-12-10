# Casino Paradise act 2's recording plays the menus in both, 370 frames later than older notes say.

About: Casino Paradise Zone act 2; sonic-casino-paradise-act-2

Proof: #1887; sonic-casino-paradise-act-2

Until #1887 `sonic-casino-paradise-act-2` left 371 frames out of the Dreamport, the character select and the act's title card, and started it from a start point. It now plays them in both, as `sonic-casino-paradise` does, so a frame an older note names in this recording is 370 later: the Egg Ball is made at frame 9571, not 9201, and the part runs from frame 5137 to 12811.

It is 370 and not 371 because every press, and the progress set at frame 3759, comes one frame earlier than before. The version in C gives the original its buttons after the V-blank (`keysAfterVBlank` in its `original.json`), a frame late, and with the presses where they were the original never beat the Egg Ball: the boss seeds the random numbers with the frame count, and the fight went another way. A frame earlier, the original clears the act from frame 12199 and the level goes from 5 to 6 at frame 12811.

The save written on the results' last frames ends its frames in the middle of the flash write, so the console's time has to be right to the cycle there: `animCmd_GetTiles_BG` with no time of its own, `UpdateSpriteAnimation_BG`'s loop timed from two bytes early and `IwramMalloc`'s four stores timed as one run each left one byte of the stack or of a timer different on frames 12797 to 12811.
