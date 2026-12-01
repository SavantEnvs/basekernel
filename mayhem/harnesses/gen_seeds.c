/*
 * Writes the committed seeds: a diskfs image made by the kernel's own
 * diskfs_volume_format + fs API, two ISO 9660 images from bk_iso.c (from
 * sector 16 on, the way fuzz_cdromfs reads them), and a
 * graphics command stream. Run by hand: gen_seeds <outdir-of-mayhem>.
 * Uses only the kernel's renamed string functions plus three libc calls.
 */
#include "fs.h"
#include "bcache.h"
#include "diskfs.h"
#include "string.h"
#include "kmalloc.h"
#include "bk_ramdisk.h"
#include "kernel/gfxstream.h"

typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
unsigned long fwrite(const void *, unsigned long, unsigned long, FILE *);
int fclose(FILE *);
int sprintf(char *, const char *, ...);
int bk_iso_build(unsigned char *img);
int bk_iso_build_compact(unsigned char *img);
int cdrom_init(void);
int bk_elf_build(unsigned char *b);

static void dump(const char *dir, const char *name, const void *p, unsigned long n)
{
	char path[512];
	sprintf(path, "%s/%s", dir, name);
	FILE *f = fopen(path, "wb");
	fwrite(p, 1, n, f);
	fclose(f);
}

int make_diskfs(unsigned char *out)
{
	static unsigned char zero[1];
	struct device *dev = ramdisk_open("ata", zero, 0);
	struct fs *fs = fs_lookup("diskfs");
	if (fs_volume_format(fs, dev) < 0) return -1;
	struct fs_volume *v = fs_volume_open(fs, dev);
	if (!v) return -1;
	struct fs_dirent *root = fs_volume_root(v);
	struct fs_dirent *d = fs_dirent_mkdir(root, "docs");
	struct fs_dirent *f = fs_dirent_mkfile(d, "readme.txt");
	fs_dirent_write(f, "basekernel diskfs\n", 18, 0);
	fs_dirent_close(f);
	f = fs_dirent_mkfile(root, "big.bin");
	char *buf = kmalloc(40000);
	for (int i = 0; i < 40000; i++) buf[i] = 'A' + i % 23;
	fs_dirent_write(f, buf, 40000, 0); /* past the 6 direct blocks: uses the indirect block */
	kfree(buf);
	fs_dirent_close(f);
	fs_dirent_close(d);
	fs_dirent_close(root);
	fs_volume_close(v);
	bcache_flush_all();
	unsigned char *img = ramdisk_image();
	int last = 0;
	for (int i = 0; i < RAMDISK_BYTES; i++) if (img[i]) last = i;
	int n = (last / 4096 + 1) * 4096;
	memcpy(out, img, n);
	return n;
}

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "mayhem";
	char dir[512];
	static unsigned char img[RAMDISK_BYTES];
	ramdisk_register();
	diskfs_init();
	cdrom_init();

	int n = make_diskfs(img);
	sprintf(dir, "%s/fuzz_diskfs/testsuite", m);
	dump(dir, "formatted.img", img, n);

	/* fuzz_cdromfs inputs start at sector 16: the system area is dropped */
	sprintf(dir, "%s/fuzz_cdromfs/testsuite", m);
	n = bk_iso_build(img);
	dump(dir, "tree.iso16", img + 16 * 2048, n - 16 * 2048);
	n = bk_iso_build_compact(img);
	dump(dir, "compact.iso16", img + 16 * 2048, n - 16 * 2048);

	int cmd[] = {
		GRAPHICS_FGCOLOR, 255, 0, 0,
		GRAPHICS_BGCOLOR, 0, 0, 64,
		GRAPHICS_CLEAR, 0, 0, 100, 100,
		GRAPHICS_RECT, 10, 10, 30, 20,
		GRAPHICS_LINE, 5, 5, 40, 10,
		GRAPHICS_LINE, 50, 50, -20, 30,
		GRAPHICS_LINE, 60, 60, 0, 25,
		GRAPHICS_TEXT, 2, 80, 5, 'h', 'e', 'l', 'l', 'o',
		GRAPHICS_END,
	};
	sprintf(dir, "%s/fuzz_graphics/testsuite", m);
	dump(dir, "draw.bin", cmd, sizeof(cmd));

	n = bk_elf_build(img);
	sprintf(dir, "%s/fuzz_elf/testsuite", m);
	dump(dir, "hello.elf", img, n);
	return 0;
}
