/*
 * basekernel graphics command stream: what a user process writes to a
 * window object (syscall_object_write on a KOBJECT_WINDOW ->
 * kobject_write -> window_write_graphics). The input is the int array of
 * commands (GRAPHICS_FGCOLOR / BGCOLOR / LINE / RECT / CLEAR / TEXT, see
 * include/kernel/gfxstream.h); it is drawn into a child window of the root
 * window over a hosted framebuffer. The length is passed in ints, as the
 * user library (library/nwindow.c) passes its command buffer index.
 */
#include <stddef.h>
#include "window.h"
#include "kmalloc.h"
#include "string.h"

void bk_video_init(void);

int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
	static struct window *root;
	if (!root) {
		bk_video_init();
		root = window_create_root();
	}

	int n = (int)(size / sizeof(int));
	int *cmd = kmalloc(n * (int)sizeof(int));
	memcpy(cmd, data, n * sizeof(int));

	struct window *w = window_create(root, 32, 24, 200, 160);
	window_write_graphics(w, cmd, n);
	window_delete(w);
	kfree(cmd);
	return 0;
}
