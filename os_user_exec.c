#include "os_user_exec.h"
#include "os_guest.h"
#include "usb_fs.h"
#include "tcp_server.h"
#include <string.h>
#include <stdbool.h>
#include "ff.h"

bool os_exec_file(const char *path) {
    if (!usb_is_mounted) {
        tcp_printf("USB drive is not mounted.\r\n");
        return false;
    }

    FIL f;
    if (f_open(&f, path, FA_READ) != FR_OK) {
        tcp_printf("exec: cannot open '%s'\r\n", path);
        return false;
    }

    FSIZE_t fsz = f_size(&f);
    if (fsz > OS_GUEST_MAX_IMAGE_BYTES) {
        tcp_printf("exec: file too large (%llu bytes max %lu)\r\n", (unsigned long long)fsz, (unsigned long)OS_GUEST_MAX_IMAGE_BYTES);
        f_close(&f);
        return false;
    }

    memset((void *)OS_GUEST_RAM_BASE, 0, OS_GUEST_RAM_BYTES);

    UINT br_total = 0;
    BYTE *dst = (BYTE *)OS_GUEST_IMAGE_BASE;
    for (;;) {
        UINT br = 0;
        if (f_read(&f, dst + br_total, (UINT)(fsz - br_total), &br) != FR_OK) {
            tcp_printf("exec: read error\r\n");
            f_close(&f);
            return false;
        }
        if (br == 0) break;
        br_total += br;
        if ((FSIZE_t)br_total >= fsz) break;
    }
    f_close(&f);

    if (((unsigned)OS_GUEST_IMAGE_BASE & 3u) != 0) {
        tcp_printf("exec: internal error (misaligned guest base)\r\n");
        return false;
    }

#if defined(__GNUC__)
    __builtin___clear_cache((char *)OS_GUEST_IMAGE_BASE, (char *)(OS_GUEST_IMAGE_BASE + (unsigned)fsz));
#endif

    uintptr_t pc = OS_GUEST_IMAGE_BASE | 1u; /* Thumb */
    os_guest_entry_fn entry = (os_guest_entry_fn)pc;

    tcp_printf("(guest) jumping to %#08lx...\r\n", (unsigned long)pc);
    entry();

    tcp_printf("(guest) returned.\r\n");
    if (((volatile unsigned char *)OS_GUEST_IPC_BUF)[0] != '\0') {
        tcp_printf("ipc: %s\r\n", (const char *)OS_GUEST_IPC_BUF);
    }
    return true;
}
