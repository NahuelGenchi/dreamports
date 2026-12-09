# The carousel's idle and riding tasks keep ways no call can take, so twin can't take every path of them yet.

About: 0x08085408; 0x080858B4; 0x0807B13C; Casino Paradise Zone act 1

Proof: #1886; #2434

The riding task at 0x080858B4 goes on only when a rider's bit is clear, calls a collision check, and then tests the same bit again at 0x08085A04 and 0x08085A50, where it can only still be clear. The idle task at 0x08085408 holds the player within 8 pixels of the carousel, then divides that gap plus 48 through the BIOS, so the way below zero at 0x08085716 and the code up to 0x08085740 never run. Over seeds 1 to 5, `twin --memories` left the same memory for both and left these ways out, and `untouched --decided` can't rule them out yet (#2434). Those seeds also left ways a call could take: 0x080854C2, 0x080856AE and 0x080856B0 in the idle task, 0x08085EBA to 0x08085EC8 in the riding task, and 338 of the 1,142 ways in the run of three from 0x0807B13C. Neither carousel task matches by bytes: SAT-R/sa1 at fdd8956 keeps both unmatched too, and about twenty forms of the C kept the riding task's zero for the two bytes after its stand-up height in another register than the original's.
