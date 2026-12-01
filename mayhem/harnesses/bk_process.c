/* kernel/process.c stand-in for the ELF loader: grow the user data area to
 * `size` bytes past PROCESS_ENTRY_POINT, rounded up to a page as
 * process_data_size_set() does, backed by bk_user_map() (bk_stubs.c). */
#include "process.h"
#include "kernel/error.h"

int bk_user_map(unsigned long size);

int process_data_size_set(struct process *p, unsigned size)
{
	if (size % PAGE_SIZE) size += PAGE_SIZE - size % PAGE_SIZE;
	if (size > p->vm_data_size && bk_user_map(size) != 0) return KERROR_OUT_OF_MEMORY;
	p->vm_data_size = size;
	return 0;
}
