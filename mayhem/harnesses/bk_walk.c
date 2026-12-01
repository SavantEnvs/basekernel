#include "bk_walk.h"
#include "string.h"
#include "kmalloc.h"

#define LIST_BYTES 4096
#define READ_BYTES 8192

static void read_file(struct fs_dirent *f)
{
	char *buf = kmalloc(READ_BYTES);
	int size = fs_dirent_size(f);
	fs_dirent_read(f, buf, READ_BYTES, 0);
	if (size > READ_BYTES) {
		/* the tail and a block-unaligned middle chunk */
		fs_dirent_read(f, buf, READ_BYTES, size - READ_BYTES / 2);
		fs_dirent_read(f, buf, 1000, size / 2 + 13);
	}
	kfree(buf);
}

void bk_walk(struct fs_dirent *d, int depth)
{
	char *list = kmalloc(LIST_BYTES);
	memset(list, 0, LIST_BYTES);
	int n = fs_dirent_list(d, list, LIST_BYTES - 1);
	if (n > LIST_BYTES - 1) n = LIST_BYTES - 1;
	int pos = 0;
	int visited = 0;
	while (n > 0 && pos < n && visited < 64) {
		char *name = list + pos;
		int len = strlen(name);
		pos += len + 1;
		if (len == 0 || !strcmp(name, ".") || !strcmp(name, "..")) continue;
		visited++;
		struct fs_dirent *c = fs_dirent_traverse(d, name);
		if (!c) continue;
		if (fs_dirent_isdir(c)) {
			if (depth < 3) bk_walk(c, depth + 1);
		} else {
			read_file(c);
		}
		fs_dirent_close(c);
	}
	kfree(list);
}
