# An act's save starts after the stage's own work of its frame, so the frames during it end where that work took the time.

About: Neo Green Hill Zone act 1; sonic-neo-green-hill

Proof: #1902; sonic-neo-green-hill

At an act's end the results' task calls GoToNextLevel (0x0803D6F0), which writes the save with the interrupts off, so the frames during the write end in the middle of it, where the console's time says. Every stage task that runs in that frame before GoToNextLevel (including the camera's, the background's ROM reads, the rings' and entities' managers', and the act's objects), H-blank and V-blank DMA on the clock, stack pairing in ProgramByte (0x080992E4), and split TIME runs around gTimerReg in StartFlashTimer (0x08098DDC) and StopFlashTimer (0x08098E84) keep the Dreamport aligned with the original's cycles. In `sonic-neo-green-hill`, every frame of the recording (all 7,745 frames, including save frames 7351 to 7364 and the Neo Green Hill Zone act 2 handover from frame 7365 on) matches the original in picture, sound, and work memory.
