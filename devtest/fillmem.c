/*
 * Fills all free conventional memory with pseudo-random bytes and exits.
 * Real machines leave old data in memory while DOSBox starts with zeroes, so running this
 * before MicroWeb makes bugs that read uninitialised memory show up in the emulator.
 *
 *   FILLMEM [seed]
 *
 * Build: wcl -ml -bt=dos -0 fillmem.c
 */
#include <dos.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[])
{
	union REGS r;
	unsigned segment, paragraphs, n;
	unsigned seed = argc > 1 ? (unsigned)atoi(argv[1]) : 12345U;

	if (!seed)
	{
		seed = 1;
	}

	/* Ask for more than exists to learn the largest free block */
	r.h.ah = 0x48;
	r.x.bx = 0xffff;
	intdos(&r, &r);
	paragraphs = r.x.bx;

	r.h.ah = 0x48;
	r.x.bx = paragraphs;
	intdos(&r, &r);
	if (r.x.cflag)
	{
		printf("FILLMEM: allocation failed\n");
		return 1;
	}
	segment = r.x.ax;

	/* Leave the BIOS's extended data area alone if the free block runs into it */
	{
		unsigned ebda = *(unsigned far*)MK_FP(0x40, 0x0e);
		printf("FILLMEM: block %04X-%04X, EBDA %04X\n", segment, segment + paragraphs, ebda);
		if (ebda && ebda > segment && ebda < segment + paragraphs)
		{
			paragraphs = ebda - segment;
		}
	}

	for (n = 0; n < paragraphs; n++)
	{
		unsigned far* p = (unsigned far*)MK_FP(segment + n, 0);
		int i;
		for (i = 0; i < 8; i++)
		{
			/* 16 bit xorshift: cheap enough for an 8088 */
			seed ^= seed << 7;
			seed ^= seed >> 9;
			seed ^= seed << 8;
			p[i] = seed;
		}
	}

	r.h.ah = 0x49;
	{
		struct SREGS s;
		segread(&s);
		s.es = segment;
		intdosx(&r, &r, &s);
	}

	printf("FILLMEM: filled %uK\n", paragraphs / 64);
	return 0;
}
