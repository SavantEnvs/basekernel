#include "bk_ramdisk.h"
#include "string.h"
#include "kmalloc.h"

/* Image copies use libc's memcpy/memset (via the builtins): kernel/string.c's
 * byte loops, sanitized and coverage-instrumented, would spend most of each
 * execution copying the 512 KB image. */
#define img_copy(d, s, n) __builtin_memcpy((d), (s), (n))
#define img_zero(d, n) __builtin_memset((d), 0, (n))

static unsigned char ramdisk[RAMDISK_BYTES];
static int current_unit = -1;

static int ram_probe(int bs, int unit, int *nblocks, int *blocksize, char *info)
{
	if (unit != current_unit) return 0;
	*nblocks = RAMDISK_BYTES / bs;
	*blocksize = bs;
	info[0] = 0;
	return 1;
}

static int ram_io(int bs, int unit, void *buffer, int nblocks, int offset, int write)
{
	if (unit != current_unit || nblocks < 0 || offset < 0) return 0;
	if ((long)offset + nblocks > RAMDISK_BYTES / bs) return 0;
	if (write) img_copy(ramdisk + (long)offset * bs, buffer, nblocks * bs);
	else img_copy(buffer, ramdisk + (long)offset * bs, nblocks * bs);
	return nblocks;
}

static int ata_probe(int u, int *n, int *b, char *i) { return ram_probe(512, u, n, b, i); }
static int ata_read(int u, void *buf, int n, int o) { return ram_io(512, u, buf, n, o, 0); }
static int ata_write(int u, const void *buf, int n, int o) { return ram_io(512, u, (void *)buf, n, o, 1); }
static int atapi_probe(int u, int *n, int *b, char *i) { return ram_probe(2048, u, n, b, i); }
static int atapi_read(int u, void *buf, int n, int o) { return ram_io(2048, u, buf, n, o, 0); }

static struct device_driver ata_driver = {
	.name = "ata", .probe = ata_probe, .read = ata_read, .read_nonblock = ata_read,
	.write = ata_write, .multiplier = 8,
};
static struct device_driver atapi_driver = {
	.name = "atapi", .probe = atapi_probe, .read = atapi_read, .read_nonblock = atapi_read,
	.write = 0, .multiplier = 1,
};

void ramdisk_register(void)
{
	device_driver_register(&ata_driver);
	device_driver_register(&atapi_driver);
}

unsigned char *ramdisk_image(void) { return ramdisk; }

void bk_bcache_reset(void);

struct device *ramdisk_open_at(const char *driver, unsigned long at, const unsigned char *data, unsigned long size)
{
	if (at > RAMDISK_BYTES) at = RAMDISK_BYTES;
	if (size > RAMDISK_BYTES - at) size = RAMDISK_BYTES - at;
	img_zero(ramdisk, at);
	img_copy(ramdisk + at, data, size);
	img_zero(ramdisk + at + size, RAMDISK_BYTES - at - size);
	/* A new unit per input: ram_io rejects I/O for any other unit, so a
	 * write-back to an earlier input's device (selftest/gen_seeds, which
	 * don't ramdisk_close) can never land on this image. */
	current_unit++;
	return device_open(driver, current_unit);
}

struct device *ramdisk_open(const char *driver, const unsigned char *data, unsigned long size)
{
	return ramdisk_open_at(driver, 0, data, size);
}

void ramdisk_close(struct device *d)
{
	/* the bcache is keyed by device pointer: empty it before the pointer
	 * can be freed and reused by the next input's device */
	bk_bcache_reset();
	if (d) device_close(d);
}
