/*
 * Hosted stand-ins for the parts of basekernel that only exist on bare
 * metal: the page and kmalloc allocators, the console printf, interrupts,
 * the scheduler and the linear framebuffer. Nothing here is fuzzed code.
 * Compiled WITHOUT bk_rename.h, so the libc names below are libc's.
 */
#include <stdlib.h>
#include <string.h>

/* kernel/kmalloc.c: void *kmalloc(int length); void kfree(void *) */
void *kmalloc(int length) { return malloc(length > 0 ? (size_t)length : 1); }
void kfree(void *p) { free(p); }

/* kernel/page.c: one 4096-byte page (PAGE_SIZE), optionally zeroed.
 * Allocated exactly so ASan sees any overrun of a page buffer.
 *
 * The kernel's page_free() only sets the page's bit in the free map: the
 * page stays mapped and keeps its contents until a later page_alloc() hands
 * it out again. diskfs_dirent_lookup() relies on that (it reads the matching
 * directory item, diskfs.c:299-300, right after page_free()-ing the block
 * that holds it). To model the kernel's allocator rather than turn that read
 * into a crash on every successful name lookup, freed pages are released to
 * malloc at the next page_alloc(), the earliest point at which the
 * kernel could reuse it. Overruns of a live page are still caught. */
#define FREED_MAX 16
static void *freed[FREED_MAX];
static int nfreed;

static void release_freed(void)
{
	for (int i = 0; i < nfreed; i++) free(freed[i]);
	nfreed = 0;
}

void *page_alloc(unsigned char zeroit)
{
	release_freed();
	void *p = malloc(4096);
	if (p && zeroit) memset(p, 0, 4096);
	return p;
}

void page_free(void *p)
{
	if (!p) return;
	if (nfreed == FREED_MAX) release_freed();
	freed[nfreed++] = p;
}

/* kernel/printf.c console output: discarded. */
void bk_printf(const char *s, ...) { (void)s; }
void bk_putchar(char c) { (void)c; }
char bk_getchar(void) { return 0; }

/* kernel/process.c: only fs_resolve() (not used by the harnesses) reads these. */
void *current = 0;
int process_object_max(void *p) { (void)p; return 0; }
int kobject_get_type(void *k) { (void)k; return -1; }
void process_wait(void *q) { (void)q; }
void process_wakeup(void *q) { (void)q; }
void process_wakeup_all(void *q) { (void)q; }
void interrupt_block(void) {}
void interrupt_unblock(void) {}

/* kernel/kernelcore.S: the VESA framebuffer, 24-bit RGB. */
unsigned short video_xres = 320;
unsigned short video_yres = 240;
unsigned char *video_buffer = 0;

void bk_video_init(void)
{
	if (!video_buffer) video_buffer = calloc((size_t)video_xres * video_yres, 3);
}

/* User address space for the ELF loader target: the kernel maps a process's
 * data area at PROCESS_ENTRY_POINT (0x80000000, kernel/memorylayout.h), and
 * loader.c writes segments straight to their 32-bit virtual addresses. Map
 * the same range in this (64-bit) process so those writes land in real
 * memory; anything outside it faults, as an unmapped page would. */
#include <sys/mman.h>
#define BK_USER_BASE 0x80000000UL
#define BK_USER_MAX (160UL * 1024 * 1024)
static unsigned long user_mapped;

int bk_user_map(unsigned long size)
{
	if (size > BK_USER_MAX) return -1; /* more than this machine model has */
	if (size <= user_mapped) return 0;
	void *want = (void *)(BK_USER_BASE + user_mapped);
	void *p = mmap(want, size - user_mapped, PROT_READ | PROT_WRITE,
	               MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
	if (p != want) {
		if (p != MAP_FAILED) munmap(p, size - user_mapped);
		return -1;
	}
	user_mapped = size;
	return 0;
}

void bk_user_unmap(void)
{
	if (user_mapped) munmap((void *)BK_USER_BASE, user_mapped);
	user_mapped = 0;
}
