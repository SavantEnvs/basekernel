/*
 * basekernel cdromfs: the input is an ISO 9660 image, served from a RAM
 * block device registered like the kernel's "atapi" driver and mounted with
 * fs_volume_open(fs_lookup("cdromfs")), as the kernel mounts its boot CD.
 * The input starts at sector 16 (see ISO_SYSTEM_AREA).
 * The harness lists and reads the whole tree, which walks the volume
 * descriptors and the directory records (descriptor_length, ident_length,
 * extents) taken from the image.
 */
#include <stddef.h>
#include "fs.h"
#include "bcache.h"
#include "cdromfs.h"
#include "bk_ramdisk.h"
#include "bk_walk.h"

int cdrom_init(void);

/* ISO 9660's system area, sectors 0-15, which cdromfs never reads: the input
 * is the image from sector 16 (the volume descriptors) on, and the harness
 * zero-fills the area in front of it. A whole .iso file starts with 32 KB of
 * zeros, longer than the inputs a fuzzer mutates by default (4096 bytes in
 * the cloud run), and no truncated image reaches the volume descriptor. */
#define ISO_SYSTEM_AREA (16 * 2048)

int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
	static int ready;
	if (!ready) {
		ramdisk_register();
		cdrom_init();
		ready = 1;
	}

	struct device *dev = ramdisk_open_at("atapi", ISO_SYSTEM_AREA, data, size);
	if (!dev) return 0;
	struct fs_volume *v = fs_volume_open(fs_lookup("cdromfs"), dev);
	if (!v) {
		ramdisk_close(dev);
		return 0;
	}

	struct fs_dirent *root = fs_volume_root(v);
	if (root) {
		bk_walk(root, 0);
		fs_dirent_close(root);
	}
	fs_volume_close(v);
	ramdisk_close(dev);
	return 0;
}
