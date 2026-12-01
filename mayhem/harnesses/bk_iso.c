/*
 * Builds a small, valid ISO 9660 image (used for the cdromfs seed and the
 * selftest). Layout, 2048-byte sectors: 16 PVD, 17 terminator, 18 root dir
 * (HELLO.TXT;1, SUB), 19 SUB dir (NESTED.DAT;1), 20 HELLO.TXT, 21-22 NESTED.DAT.
 * libc only; compiled without the kernel headers.
 */
#include <string.h>

#define S 2048
#define BK_ISO_SECTORS 23

static void le32(unsigned char *p, unsigned v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void be32(unsigned char *p, unsigned v) { p[3] = v; p[2] = v >> 8; p[1] = v >> 16; p[0] = v >> 24; }

static int rec(unsigned char *p, unsigned sector, unsigned size, int dir, const char *id, int idlen)
{
	int len = 33 + idlen;
	if (len & 1) len++;
	memset(p, 0, len);
	p[0] = len;
	le32(p + 2, sector); be32(p + 6, sector);
	le32(p + 10, size); be32(p + 14, size);
	p[18] = 125; p[19] = 1; p[20] = 1;
	p[25] = dir ? 2 : 0;
	p[28] = 1; p[31] = 1;
	p[32] = idlen;
	memcpy(p + 33, id, idlen);
	return len;
}

static const char hello[] = "hello from basekernel\n";

int bk_iso_build(unsigned char *img)
{
	memset(img, 0, BK_ISO_SECTORS * S);
	unsigned char *pvd = img + 16 * S;
	pvd[0] = 1; memcpy(pvd + 1, "CD001", 5); pvd[6] = 1;
	memcpy(pvd + 8, "BASEKERNEL", 10);
	le32(pvd + 80, BK_ISO_SECTORS); be32(pvd + 84, BK_ISO_SECTORS);
	pvd[120] = 1; pvd[123] = 1; pvd[124] = 1; pvd[127] = 1;
	pvd[128] = 0x00; pvd[129] = 0x08; pvd[130] = 0x08; pvd[131] = 0x00;
	rec(pvd + 156, 18, S, 1, "\0", 1);
	unsigned char *term = img + 17 * S;
	term[0] = 255; memcpy(term + 1, "CD001", 5); term[6] = 1;

	unsigned char *p = img + 18 * S;
	p += rec(p, 18, S, 1, "\0", 1);
	p += rec(p, 18, S, 1, "\1", 1);
	p += rec(p, 20, sizeof(hello) - 1, 0, "HELLO.TXT;1", 11);
	p += rec(p, 19, S, 1, "SUB", 3);

	p = img + 19 * S;
	p += rec(p, 19, S, 1, "\0", 1);
	p += rec(p, 18, S, 1, "\1", 1);
	p += rec(p, 21, 3000, 0, "NESTED.DAT;1", 12);

	memcpy(img + 20 * S, hello, sizeof(hello) - 1);
	for (int i = 0; i < 3000; i++) img[21 * S + i] = 'a' + i % 26;
	return BK_ISO_SECTORS * S;
}

/* A two-sector volume (sectors 16-17, the rest zero) that fits a 4096-byte
 * fuzzer input once the 16-sector system area is dropped: the PVD, and a root
 * directory in sector 17 with a versioned file, a file whose name ends in a
 * dot, and a subdirectory that points back at sector 17 (nested lookups,
 * bounded by the walk's depth limit). The files' data is the PVD sector. */
int bk_iso_build_compact(unsigned char *img)
{
	memset(img, 0, 18 * S);
	unsigned char *pvd = img + 16 * S;
	pvd[0] = 1; memcpy(pvd + 1, "CD001", 5); pvd[6] = 1;
	memcpy(pvd + 8, "BKCOMPACT", 9);
	le32(pvd + 80, 18); be32(pvd + 84, 18);
	pvd[120] = 1; pvd[123] = 1; pvd[124] = 1; pvd[127] = 1;
	pvd[128] = 0x00; pvd[129] = 0x08; pvd[130] = 0x08; pvd[131] = 0x00;
	rec(pvd + 156, 17, S, 1, "\0", 1);

	unsigned char *p = img + 17 * S;
	p += rec(p, 17, S, 1, "\0", 1);
	p += rec(p, 17, S, 1, "\1", 1);
	p += rec(p, 16, 100, 0, "README.TXT;1", 12);
	p += rec(p, 16, S, 0, "NOTES.", 6);
	p += rec(p, 17, S, 1, "SUB", 3);
	return 18 * S;
}
