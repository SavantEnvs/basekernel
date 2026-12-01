/*
 * Builds a minimal i386 ELF executable (seed + selftest): one PT_LOAD
 * segment at 0x80001000 with 16 file bytes "basekernel-elf!\n" and 64 bytes
 * of memory, entry 0x80001004. libc only.
 */
#include <string.h>

static void w16(unsigned char *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void w32(unsigned char *p, unsigned v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

int bk_elf_build(unsigned char *b)
{
	memset(b, 0, 128);
	memcpy(b, "\177ELF", 4);
	b[4] = 1; b[5] = 1; b[6] = 1;          /* 32-bit, little endian, version 1 */
	w16(b + 16, 2);                         /* ET_EXEC */
	w16(b + 18, 3);                         /* EM_386 */
	w32(b + 20, 1);                         /* EV_CURRENT */
	w32(b + 24, 0x80001004);                /* entry */
	w32(b + 28, 52);                        /* phoff */
	w16(b + 40, 52);                        /* ehsize */
	w16(b + 42, 32);                        /* phentsize */
	w16(b + 44, 1);                         /* phnum */
	unsigned char *ph = b + 52;
	w32(ph + 0, 1);                         /* PT_LOAD */
	w32(ph + 4, 96);                        /* offset */
	w32(ph + 8, 0x80001000);                /* vaddr */
	w32(ph + 12, 0x80001000);               /* paddr */
	w32(ph + 16, 16);                       /* filesz */
	w32(ph + 20, 64);                       /* memsz */
	w32(ph + 24, 7);
	w32(ph + 28, 0x1000);
	memcpy(b + 96, "basekernel-elf!\n", 16);
	return 112;
}
