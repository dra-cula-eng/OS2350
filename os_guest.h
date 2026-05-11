#ifndef OS_GUEST_H
#define OS_GUEST_H

/*
 * OS2350 guest executable layout (RP2350, Arm). USB-loaded .bin is copied here.
 * IPC buffer: guest NUL-terminates a short message here; shell prints it after return.
 */

#include <stdint.h>

#define OS_GUEST_RAM_BASE       0x20060000u
#define OS_GUEST_IPC_SIZE       256u
#define OS_GUEST_IMAGE_BASE     (OS_GUEST_RAM_BASE + OS_GUEST_IPC_SIZE) /* 0x20060100 */
#define OS_GUEST_RAM_BYTES      (128u * 1024u)
#define OS_GUEST_MAX_IMAGE_BYTES (OS_GUEST_RAM_BYTES - OS_GUEST_IPC_SIZE)

#define OS_GUEST_IPC_BUF ((volatile char *)OS_GUEST_RAM_BASE)

typedef void (*os_guest_entry_fn)(void);

#endif
