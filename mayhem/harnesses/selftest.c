/*
 * Functional selftest of the kernel code the fuzz targets drive, built with
 * normal flags: diskfs format/write/reopen/read/remove round trip, cdromfs
 * reads of a known ISO, and the graphics command stream's pixel output.
 * Prints one "PASS <name>" / "FAIL <name>" line per test; mayhem/test.sh
 * counts them.
 */
/* before diskfs.h: its "#pragma pack()" resets types.h's pack(2), and struct
 * process must have the layout kernel/loader.c sees. */
#include "loader.h"
#include "fs.h"
#include "bcache.h"
#include "diskfs.h"
#include "window.h"
#include "string.h"
#include "kmalloc.h"
#include "bk_ramdisk.h"
#include "kernel/gfxstream.h"

int puts(const char *);
int bk_elf_build(unsigned char *b);
void bk_user_unmap(void);
int bk_iso_build(unsigned char *img);
int cdrom_init(void);
void bk_video_init(void);
extern unsigned char *video_buffer;
extern unsigned short video_xres;

static int memcmp_k(const char *a, const char *b, int n)
{
	for (int i = 0; i < n; i++) if (a[i] != b[i]) return 1;
	return 0;
}

static int failures;
static void result(const char *name, int ok)
{
	char line[128];
	strcpy(line, ok ? "PASS " : "FAIL ");
	strcat(line, name);
	puts(line);
	if (!ok) failures++;
}

static int in_list(struct fs_dirent *d, const char *name)
{
	char buf[1024];
	memset(buf, 0, sizeof(buf));
	int n = fs_dirent_list(d, buf, sizeof(buf) - 1);
	for (int p = 0; p < n && p < (int)sizeof(buf) - 1; p += strlen(buf + p) + 1)
		if (!strcmp(buf + p, name)) return 1;
	return 0;
}

static int read_is(struct fs_dirent *root, const char *path, const char *want, int len)
{
	struct fs_dirent *f = fs_dirent_traverse(root, path);
	if (!f) return 0;
	char *buf = kmalloc(len + 16);
	memset(buf, 0, len + 16);
	int r = fs_dirent_read(f, buf, len + 16, 0);
	int ok = r == len && fs_dirent_size(f) == len && !memcmp_k(buf, want, len);
	kfree(buf);
	fs_dirent_close(f);
	return ok;
}

static void pattern(char *b, int n) { for (int i = 0; i < n; i++) b[i] = 'A' + i % 23; }

static void test_diskfs(void)
{
	static unsigned char zero[1];
	struct device *dev = ramdisk_open("ata", zero, 0);
	struct fs *fs = fs_lookup("diskfs");
	result("diskfs_format", dev && fs && fs_volume_format(fs, dev) >= 0);
	struct fs_volume *v = fs_volume_open(fs, dev);
	result("diskfs_mount_formatted", v != 0);
	if (!v) return;
	struct fs_dirent *root = fs_volume_root(v);
	struct fs_dirent *d = fs_dirent_mkdir(root, "docs");
	struct fs_dirent *f = d ? fs_dirent_mkfile(d, "readme.txt") : 0;
	result("diskfs_create", d && f && fs_dirent_write(f, "basekernel diskfs\n", 18, 0) == 18);
	if (f) fs_dirent_close(f);
	char *big = kmalloc(40000);
	pattern(big, 40000);
	f = fs_dirent_mkfile(root, "big.bin");
	result("diskfs_write_indirect", f && fs_dirent_write(f, big, 40000, 0) == 40000);
	if (f) fs_dirent_close(f);
	result("diskfs_name_max", fs_dirent_mkfile(root, "abcdefghijklmnopqrstuvwxyz0") == 0);
	if (d) fs_dirent_close(d);
	fs_dirent_close(root);
	fs_volume_close(v);
	bcache_flush_all();

	/* remount the same image through a fresh device */
	static unsigned char copy[RAMDISK_BYTES];
	memcpy(copy, ramdisk_image(), RAMDISK_BYTES);
	dev = ramdisk_open("ata", copy, RAMDISK_BYTES);
	v = fs_volume_open(fs, dev);
	result("diskfs_remount", v != 0);
	if (!v) { kfree(big); return; }
	root = fs_volume_root(v);
	result("diskfs_list", in_list(root, "docs") && in_list(root, "big.bin") && !in_list(root, "nothere"));
	result("diskfs_read_small", read_is(root, "docs/readme.txt", "basekernel diskfs\n", 18));
	result("diskfs_read_indirect", read_is(root, "big.bin", big, 40000));
	result("diskfs_remove", fs_dirent_remove(root, "big.bin") >= 0 && !in_list(root, "big.bin"));
	f = fs_dirent_traverse(root, "big.bin");
	result("diskfs_removed_gone", f == 0);
	fs_dirent_close(root);
	fs_volume_close(v);
	bcache_flush_all();
	kfree(big);
}

static void test_cdromfs(void)
{
	static unsigned char iso[64 * 1024];
	int n = bk_iso_build(iso);
	struct device *dev = ramdisk_open("atapi", iso, n);
	struct fs_volume *v = fs_volume_open(fs_lookup("cdromfs"), dev);
	result("cdromfs_mount", v != 0);
	if (!v) return;
	struct fs_dirent *root = fs_volume_root(v);
	result("cdromfs_list", in_list(root, "hello.txt") && in_list(root, "sub"));
	result("cdromfs_read", read_is(root, "hello.txt", "hello from basekernel\n", 22));
	char want[3000];
	for (int i = 0; i < 3000; i++) want[i] = 'a' + i % 26;
	result("cdromfs_read_nested", read_is(root, "sub/nested.dat", want, 3000));
	result("cdromfs_missing", fs_dirent_traverse(root, "nope.txt") == 0);
	fs_dirent_close(root);
	fs_volume_close(v);
	bcache_flush_all();
}

static const unsigned char *pixel(int x, int y) { return video_buffer + (y * video_xres + x) * 3; }

static void test_graphics(void)
{
	bk_video_init();
	struct window *root = window_create_root();
	struct window *w = window_create(root, 32, 24, 200, 160);
	int cmd[] = {
		GRAPHICS_FGCOLOR, 10, 20, 30,
		GRAPHICS_RECT, 5, 5, 4, 4,
		GRAPHICS_RECT, 190, 50, 50, 4,
		GRAPHICS_LINE, 0, 100, 20, 0,
		GRAPHICS_END,
	};
	int r = window_write_graphics(w, cmd, sizeof(cmd) / sizeof(int));
	const unsigned char *p = pixel(32 + 6, 24 + 6);
	result("graphics_rect_color", p[0] == 30 && p[1] == 20 && p[2] == 10);
	p = pixel(32 + 10, 24 + 10);
	result("graphics_rect_bounds", p[0] == 0 && p[1] == 0 && p[2] == 0);
	p = pixel(32 + 199, 24 + 51);
	const unsigned char *q = pixel(32 + 202, 24 + 51);
	result("graphics_clip", p[0] == 30 && q[0] == 0);
	p = pixel(32 + 10, 24 + 100);
	result("graphics_line", p[0] == 30 && p[2] == 10);
	int bad[] = { 99, 1, 2, 3 };
	result("graphics_reject_unknown", r != 0 && window_write_graphics(w, bad, 4) != 0);
	window_delete(w);
}

static void test_loader(void)
{
	static unsigned char zero[1];
	unsigned char elf[128];
	int n = bk_elf_build(elf);
	struct device *dev = ramdisk_open("ata", zero, 0);
	struct fs *fs = fs_lookup("diskfs");
	fs_volume_format(fs, dev);
	struct fs_volume *v = fs_volume_open(fs, dev);
	if (!v) { result("loader_load", 0); return; }
	struct fs_dirent *root = fs_volume_root(v);
	struct fs_dirent *f = fs_dirent_mkfile(root, "prog.exe");
	fs_dirent_write(f, (const char *)elf, n, 0);
	struct process *p = kmalloc(sizeof(*p));
	memset(p, 0, sizeof(*p));
	addr_t entry = 0;
	int r = loader_load_process(p, f, &entry);
	result("loader_load", r == 0 && entry == 0x80001004);
	result("loader_segment", r == 0 && !memcmp_k((const char *)0x80001000UL, "basekernel-elf!\n", 16) && p->vm_data_size == 0x2000);
	bk_user_unmap();
	elf[18] = 62; /* EM_X86_64: not an i386 executable */
	fs_dirent_write(f, (const char *)elf, n, 0);
	memset(p, 0, sizeof(*p));
	result("loader_reject_machine", loader_load_process(p, f, &entry) != 0 && p->vm_data_size == 0);
	bk_user_unmap();
	kfree(p);
	fs_dirent_close(f);
	fs_dirent_close(root);
	fs_volume_close(v);
	bcache_flush_all();
}

int main(void)
{
	ramdisk_register();
	diskfs_init();
	cdrom_init();
	test_diskfs();
	test_cdromfs();
	test_graphics();
	test_loader();
	return failures ? 1 : 0;
}
