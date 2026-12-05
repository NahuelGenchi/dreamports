# The USA copy numbers the Time Attack menu's bar two lower than the decompilation's European one.

About: Time Attack; time-attack-menu; time-attack-result; 0x08069C60

Proof: #550; #1902; time-attack-result

The decompilation gives the Time Attack menu's choice bar animations 882 and 881. In the USA copy they are 880 and 879, and every picture of time-attack-menu matches with those. Using the European numbers draws other text in place of the bar. The menu's frame is animation 860 in both. The Time Attack result's pictures are two lower too: CreateTimeAttackResult (0x08069C60) loads animation 882 for them, where the decompilation has 884, and with 884 its twin stopped in the function check, from time-attack-result's frame 9,412. How far the shift reaches among the other animations wasn't measured.
