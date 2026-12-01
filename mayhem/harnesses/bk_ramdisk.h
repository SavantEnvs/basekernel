#ifndef BK_RAMDISK_H
#define BK_RAMDISK_H
#include "device.h"
/* RAM-backed block devices named like the kernel's ATA drivers:
 * "ata" (512-byte sectors, multiplier 8 = 4096-byte diskfs blocks) and
 * "atapi" (2048-byte CD sectors). */
#define RAMDISK_BYTES (512 * 1024)
void ramdisk_register(void);
/* Load an image (truncated / zero-filled to RAMDISK_BYTES) and open a fresh
 * device unit on it. */
struct device *ramdisk_open(const char *driver, const unsigned char *data, unsigned long size);
/* The same, with the input loaded at byte <at> of a zeroed image. */
struct device *ramdisk_open_at(const char *driver, unsigned long at, const unsigned char *data, unsigned long size);
/* End of an input: write back and evict every block cache entry, then drop
 * the reference ramdisk_open() took, freeing the device. */
void ramdisk_close(struct device *d);
unsigned char *ramdisk_image(void);
#endif
