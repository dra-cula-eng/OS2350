#ifndef VFS_PATH_H
#define VFS_PATH_H

#include <stddef.h>
#include <stdbool.h>

/*
 * Build FAT path usable with FatFs (prefix 0:, use current directory from f_getcwd).
 * `arg` is the user argument without command name.
 */
bool vfs_resolve_path(char *resolved, size_t resolved_sz, const char *arg);

#endif
