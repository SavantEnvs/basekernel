/*
 * Force-included (-include) into every kernel object built for the hosted
 * harnesses. basekernel's kernel/string.c and kernel/printf.c define
 * freestanding versions of libc names (memcpy, memset with a different
 * signature, strlen, printf...). Linked into a hosted process they would
 * replace libc's and the sanitizer runtime's own, so rename them in the
 * kernel objects only. The kernel code itself is unchanged.
 */
#define memcpy bk_memcpy
#define memset bk_memset
#define strcpy bk_strcpy
#define strncpy bk_strncpy
#define strcmp bk_strcmp
#define strncmp bk_strncmp
#define strlen bk_strlen
#define strcat bk_strcat
#define strrev bk_strrev
#define strtok bk_strtok
#define strdup bk_strdup
#define strndup bk_strndup
#define strchr bk_strchr
#define strtoupper bk_strtoupper
#define strtolower bk_strtolower
#define printf bk_printf
#define putchar bk_putchar
#define getchar bk_getchar
