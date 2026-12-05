# An act's save starts after the stage's own work of its frame, so the frames during it end where that work took the time.

About: Neo Green Hill Zone act 1; sonic-neo-green-hill

Proof: #1902; sonic-neo-green-hill

At an act's end the results' task calls GoToNextLevel (0x0803D6F0), which writes the save with the interrupts off, so the frames during the write end in the middle of it, where the console's time says. The write starts after the stage's tasks that run before the results' task in that frame, such as the camera's, the rings' and the entities' managers' and the act's objects', and the Dreamport's C doesn't time those yet. In `sonic-neo-green-hill` the work memory first differs at frame 7351: the flash library's count of the bytes left to write, at 0x03006420, is 0xBB in the original and 0x96 in the Dreamport, whose write is 37 bytes further on as the frame ends, with five bytes of the stack beside it. The pictures stay the same through the write (frames 7352 and 7360). Act 2 then loads and plays to the recording's end, but from frame 7366 its registers, colours and sprites are those of a frame earlier or later than the original's, and the first picture that differs is frame 7369, the 8 pixels of the screen's left column.
