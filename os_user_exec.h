#ifndef OS_USER_EXEC_H
#define OS_USER_EXEC_H

#include <stdbool.h>

/* Load a flat Thumb-2 blob from FAT path into guest RAM and run it (returns to shell). */
bool os_exec_file(const char *path);

#endif
