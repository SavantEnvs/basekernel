/*
 * basekernel diskfs: the input is a disk image. It is served from a RAM
 * block device registered like the kernel's "ata" driver and mounted with
 * the kernel's own filesystem API (fs_volume_open on fs_lookup("diskfs")),
 * exactly as kshell's "mount" does. The harness then lists and reads the
 * whole tree and modifies it (mkfile/write/mkdir/remove), which walks the
 * superblock, inode table, bitmap and direct/indirect block pointers taken
 * from the image.
 */
#include <stddef.h>
#include "fs.h"
#include "bcache.h"
#include "diskfs.h"
#include "string.h"
#include "bk_ramdisk.h"
#include "bk_walk.h"

int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
	static int ready;
	if (!ready) {
		ramdisk_register();
		diskfs_init();
		ready = 1;
	}

	struct device *dev = ramdisk_open("ata", data, size);
	if (!dev) return 0;
	struct fs_volume *v = fs_volume_open(fs_lookup("diskfs"), dev);
	if (!v) {
		ramdisk_close(dev);
		return 0;
	}

	struct fs_dirent *root = fs_volume_root(v);
	if (root) {
		bk_walk(root, 0);

		struct fs_dirent *f = fs_dirent_mkfile(root, "fuzzfile");
		if (f) {
			unsigned long n = size < 30000 ? size : 30000;
			fs_dirent_write(f, (const char *)data, n, 0);
			fs_dirent_write(f, (const char *)data, n < 100 ? n : 100, 4090);
			fs_dirent_close(f);
		}
		struct fs_dirent *dir = fs_dirent_mkdir(root, "fuzzdir");
		if (dir) {
			/* DISKFS_NAME_MAX (26) characters exactly, then one more */
			struct fs_dirent *g = fs_dirent_mkfile(dir, "abcdefghijklmnopqrstuvwxyz");
			if (g) fs_dirent_close(g);
			g = fs_dirent_mkfile(dir, "abcdefghijklmnopqrstuvwxyz0");
			if (g) fs_dirent_close(g);
			fs_dirent_close(dir);
		}
		bk_walk(root, 0);
		fs_dirent_remove(root, "fuzzfile");
		fs_dirent_close(root);
	}
	fs_volume_close(v);
	ramdisk_close(dev);
	return 0;
}
