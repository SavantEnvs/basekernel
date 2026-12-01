/*
 * kernel/bcache.c, compiled unchanged (this file includes it), plus a reset
 * for the harnesses. The kernel's block cache is keyed by device pointer and
 * only ever shrinks to max_cache_size (a static with no setter), so without
 * a reset the blocks of one input's device would stay cached into the next.
 * bk_bcache_reset() writes back and evicts every entry with the kernel's own
 * bcache_trim(), after which the input's device can be freed.
 */
#include "bcache.c"

void bk_bcache_reset(void)
{
	int keep = max_cache_size;
	bcache_flush_all();
	max_cache_size = 0;
	bcache_trim();
	max_cache_size = keep;
}
