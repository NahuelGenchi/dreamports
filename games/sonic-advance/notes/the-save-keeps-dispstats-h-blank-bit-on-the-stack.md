# The save keeps DISPSTAT whole in r9, so its H-blank bit, which the console's time decides, lands on the stack.

About: Casino Paradise Zone act 1; sonic-casino-paradise; 0x0803D6F0; 0x0806AA00; 0x08098DDC

Proof: #1886; sonic-casino-paradise

GoToNextLevel (0x0803D6F0) reads DISPSTAT whole at 0x0803D73A and keeps it in r9 through the save, and StartFlashTimer (0x08098DDC) pushes r9, so the stack the frames during the write end on holds it. In `sonic-casino-paradise` the original reads it inside a line's H-blank, as 0x1A, and the Dreamport, whose DISPSTAT never had bit 1, as 0x18: frame 6546 differed only at 0x03007D94 and 0x03007DE0. The clock now says whether the display is in a line's H-blank as the next instruction starts (`gba_clock_hblank`, from the H-blank's start to the next line's, as mGBA 0.10.5 sets and clears the bit), the game's DISPSTAT reads give it, and the save's run is split so the instructions before the read are told first, as the language screen's save (0x0806AA66) is too. With that, the act's background and fireworks timed (0x0803EA8C, 0x0803E9F0) and the effects' destructor timed (0x08040454), every frame of the act, 2145 to 6559, matched on 8 December 2026, pictures, sound and work memory.
