/*
 * basekernel ELF loader: what the exec/run syscalls do with a program file
 * (syscall_handler.c -> loader_load_process). The input is the executable.
 * It is stored as a file on a freshly formatted RAM diskfs volume, through
 * the kernel's fs API, and loaded into a new process with
 * loader_load_process(), which validates the ELF and program headers and
 * copies each segment to its user virtual address.
 */
#include <stddef.h>
/* before diskfs.h: its "#pragma pack()" resets types.h's pack(2), and struct
 * process must have the layout kernel/loader.c sees. */
#include "loader.h"
#include "fs.h"
#include "bcache.h"
#include "diskfs.h"
#include "string.h"
#include "kmalloc.h"
#include "memorylayout.h"
#include "bk_ramdisk.h"

void bk_user_unmap(void);

static unsigned char formatted[RAMDISK_BYTES];

int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
	static int ready;
	if (!ready) {
		static unsigned char zero[1];
		ramdisk_register();
		diskfs_init();
		struct device *dev = ramdisk_open("ata", zero, 0);
		fs_volume_format(fs_lookup("diskfs"), dev);
		bcache_flush_all();
		memcpy(formatted, ramdisk_image(), RAMDISK_BYTES);
		ramdisk_close(dev);
		ready = 1;
	}
	/* the file has to fit on the 512 KB volume next to its metadata */
	if (size > 256 * 1024) size = 256 * 1024;

	struct device *dev = ramdisk_open("ata", formatted, RAMDISK_BYTES);
	struct fs_volume *v = fs_volume_open(fs_lookup("diskfs"), dev);
	if (!v) {
		ramdisk_close(dev);
		return 0;
	}
	struct fs_dirent *root = fs_volume_root(v);
	struct fs_dirent *f = fs_dirent_mkfile(root, "prog.exe");
	if (f) {
		if (size) fs_dirent_write(f, (const char *)data, size, 0);
		struct process *p = kmalloc(sizeof(*p));
		memset(p, 0, sizeof(*p));
		addr_t entry = 0;
		loader_load_process(p, f, &entry);
		kfree(p);
		bk_user_unmap();
		fs_dirent_close(f);
	}
	fs_dirent_close(root);
	fs_volume_close(v);
	ramdisk_close(dev);
	return 0;
}
