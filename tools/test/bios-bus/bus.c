// A program of the project's own for npm run test:bios-bus: it reads the BIOS's addresses from the cartridge's code,
// at power-on, after a division the emulator works out by itself and after a fill its BIOS's own code does, as a
// word, a halfword and a byte from three places in them. Each function is at the address its comment names in the
// made-up cartridge.

// where the console keeps them, as the made-up cartridge places them: no file defines them
extern unsigned int gRead[9];
extern int gQuotient;
extern int gFilled[2];

// the cartridge's stubs for the BIOS's division and copy, swi 6 and swi 11 and back
int Div(int num, int denom);
void CpuSet(const void *src, void *dest, unsigned int control);

/** Read, 0x08000200: a word at 0x100, the halfword at 0x1002, the upper of its word's two, and the byte at 0x3FFD,
 *  the second of its word's four. */
void Read(unsigned int *to)
{
    to[0] = *(volatile unsigned int *)0x00000100;
    to[1] = *(volatile unsigned short *)0x00001002;
    to[2] = *(volatile unsigned char *)0x00003FFD;
}

/** Main, 0x08000240: the BIOS's addresses read at power-on, after a division and after a fill of two words. */
void Main(void)
{
    Read(&gRead[0]);
    gQuotient = Div(100, 7);
    Read(&gRead[3]);
    CpuSet(&gQuotient, gFilled, 2 | 0x01000000 | 0x04000000);
    Read(&gRead[6]);
}
