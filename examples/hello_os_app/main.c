#include "os_guest.h"

void os_app_main(void) {
    const char *msg = "[guest] Hello from OS2350 USB-loaded binary!\r\n";
    char *ipc = (char *)OS_GUEST_IPC_BUF;
    while (*msg)
        *ipc++ = *msg++;
    *ipc = '\0';
}
