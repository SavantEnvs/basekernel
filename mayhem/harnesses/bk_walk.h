#ifndef BK_WALK_H
#define BK_WALK_H
#include "fs.h"
/* List a directory with the kernel's fs_dirent_list, then traverse every
 * listed name and read files / recurse into directories (depth-limited). */
void bk_walk(struct fs_dirent *d, int depth);
#endif
