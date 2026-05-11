#include "cli.h"
#include "tcp_server.h"
#include "vfs_path.h"
#include "os_user_exec.h"
#include "usb_fs.h"
#include "pico/cyw43_arch.h"
#include "ff.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int str_eq_ic(const char *a, const char *b) {
    while (*a && *b) {
        unsigned ca = (unsigned char)*a++, cb = (unsigned char)*b++;
        if (tolower(ca) != tolower(cb))
            return 0;
    }
    return *a == *b;
}

#define EDIT_BUF_MAX 8192

static int edit_collecting = 0;
static char edit_target_path[280];
static char edit_accum[EDIT_BUF_MAX];
static unsigned edit_len;

static const char *skip_ws_front(const char *s) {
    while (*s && isspace((unsigned char)*s))
        s++;
    return s;
}

static bool parse_verb_rest(const char *cmd, char *verb, size_t verb_sz, const char **rest_out) {
    const char *p = skip_ws_front(cmd);
    if (!*p)
        return false;
    size_t v = 0;
    while (p[v] && !isspace((unsigned char)p[v]) && v + 1 < verb_sz)
        verb[v] = p[v], v++;
    verb[v >= verb_sz ? verb_sz - 1 : v] = '\0';
    p = skip_ws_front(p + v);
    *rest_out = p;
    return verb[0] != '\0';
}

static bool vfspath(char *resolved, size_t n, const char *arg_fragment) {
    if (!vfs_resolve_path(resolved, n, arg_fragment)) {
        tcp_printf("Invalid path.\r\n");
        return false;
    }
    return true;
}

static void cmd_ls(const char *arg) {
    TCHAR openpath[296];
    TCHAR cwd_ff[280];

    if (!arg || arg[0] == '\0') {
        if (FF_FS_RPATH >= 2 && f_getcwd(cwd_ff, sizeof cwd_ff / sizeof cwd_ff[0]) == FR_OK &&
            cwd_ff[0])
            snprintf((char *)openpath, sizeof openpath, "%s", (char *)cwd_ff);
        else
            snprintf((char *)openpath, sizeof openpath, "0:/");
    } else {
        char path_ff[284];
        if (!vfs_resolve_path(path_ff, sizeof path_ff, arg))
            return;
        snprintf((char *)openpath, sizeof openpath, "%s", path_ff);
        size_t ln = strlen((char *)openpath);
        if (ln && ((char *)openpath)[ln - 1] == '/')
            ((char *)openpath)[ln - 1] = '\0';
    }

    DIR dir;
    FILINFO fno;
    memset(&fno, 0, sizeof fno);

    if (f_opendir(&dir, openpath) != FR_OK) {
        tcp_printf("ls: failed to open \"%s\"\r\n", (char *)openpath);
        return;
    }
    for (;;) {
        if (f_readdir(&dir, &fno) != FR_OK || fno.fname[0] == 0)
            break;
        if (fno.fname[0] == '.' &&
            (!fno.fname[1] || (fno.fname[1] == '.' && fno.fname[2] == '\0')))
            continue;

        if (fno.fattrib & AM_DIR)
            tcp_printf("[dir ] %s/\r\n", fno.fname);
        else
            tcp_printf("[file] %s (%llu bytes)\r\n", fno.fname, (unsigned long long)fno.fsize);
    }
    f_closedir(&dir);
}

static void cmd_pwd(void) {
    TCHAR cwd_ff[296];
    if (FF_FS_RPATH >= 2 && f_getcwd(cwd_ff, sizeof cwd_ff / sizeof cwd_ff[0]) == FR_OK)
        tcp_printf("%s\r\n", (char *)cwd_ff);
    else
        tcp_printf("0:\r\n");
}

static void cmd_cd(const char *target) {
    char path_ff[296];
    if (!vfspath(path_ff, sizeof path_ff, target))
        return;
    if (f_chdir((const TCHAR *)path_ff) != FR_OK)
        tcp_printf("cd: failed\r\n");
}

static void cmd_cat(const char *target) {
    char path_ff[296];
    if (!vfspath(path_ff, sizeof path_ff, target))
        return;
    FIL f;
    if (f_open(&f, path_ff, FA_READ) != FR_OK) {
        tcp_printf("cat: cannot open\r\n");
        return;
    }
    char chunk[256];
    UINT br;
    for (;;) {
        if (f_read(&f, chunk, sizeof chunk - 1, &br) != FR_OK || br == 0)
            break;
        chunk[br] = '\0';
        tcp_printf("%s", chunk);
    }
    f_close(&f);
    tcp_printf("\r\n");
}

static void cmd_write_append(const char *rest, bool append) {
    const char *rp = skip_ws_front(rest);
    char name_ff[296];
    size_t ci = 0;
    while (rp[ci] && !isspace((unsigned char)rp[ci]) && ci + 1 < sizeof name_ff)
        name_ff[ci] = rp[ci], ci++;
    name_ff[ci >= sizeof name_ff ? sizeof name_ff - 1 : ci] = '\0';
    const char *text = skip_ws_front(rp + ci);
    if (!name_ff[0]) {
        tcp_printf("usage: %s <path> <text>\r\n", append ? "append" : "write");
        return;
    }
    char abs_path[306];
    if (!vfs_resolve_path(abs_path, sizeof abs_path, name_ff))
        return;

    FIL f;
    FRESULT o = append ? f_open(&f, abs_path, FA_WRITE | FA_OPEN_APPEND)
                         : f_open(&f, abs_path, FA_WRITE | FA_CREATE_ALWAYS);
    if (o != FR_OK) {
        tcp_printf("write: failed to open\r\n");
        return;
    }
    UINT bw;
    f_write(&f, text, (UINT)strlen(text), &bw);
    const char nl[] = "\r\n";
    f_write(&f, nl, 2, &bw);
    f_close(&f);
    tcp_printf("OK\r\n");
}

static void begin_edit(const char *target) {
    char path_ff[296];
    if (!vfspath(path_ff, sizeof path_ff, target))
        return;

    memset(edit_accum, 0, sizeof edit_accum);
    edit_len = 0;
    FIL f;
    if (f_open(&f, path_ff, FA_READ) == FR_OK) {
        UINT br;
        for (;;) {
            if (edit_len >= sizeof edit_accum - 4)
                break;
            UINT want = (UINT)(sizeof(edit_accum) - 1 - edit_len);
            if (f_read(&f, edit_accum + edit_len, want, &br) != FR_OK || br == 0)
                break;
            edit_len += br;
        }
        edit_accum[edit_len] = '\0';
        f_close(&f);
    }
    strncpy(edit_target_path, path_ff, sizeof edit_target_path - 1);
    edit_target_path[sizeof edit_target_path - 1] = '\0';
    edit_collecting = 1;
    tcp_printf("(edit) Replace \"%s\". End input with lone line .\r\n", edit_target_path);
    tcp_printf("--- Current ---\r\n%s\r\n--- New ---\r\n", edit_accum);
}

static void finish_edit(void) {
    edit_collecting = 0;
    FIL f;
    if (f_open(&f, edit_target_path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
        tcp_printf("edit: save failed\r\n");
        edit_len = 0;
        return;
    }
    UINT bw = 0;
    if (edit_len)
        f_write(&f, edit_accum, edit_len, &bw);
    f_close(&f);
    tcp_printf("saved (%lu bytes) %s\r\n", (unsigned long)bw, edit_target_path);
    edit_len = 0;
}

static void append_edit_line(const char *line) {
    size_t l = strlen(line);
    if (edit_len + l + 2 >= sizeof edit_accum) {
        tcp_printf("edit: buffer full\r\n");
        return;
    }
    memcpy(edit_accum + edit_len, line, l);
    edit_len += (unsigned)l;
    edit_accum[edit_len++] = '\n';
}

static void cmd_mkdir(const char *target) {
    char path_ff[296];
    if (!vfspath(path_ff, sizeof path_ff, target))
        return;
    if (f_mkdir(path_ff) != FR_OK)
        tcp_printf("mkdir failed\r\n");
}

static void cmd_rm(const char *target) {
    char path_ff[296];
    if (!vfspath(path_ff, sizeof path_ff, target))
        return;
    if (f_unlink(path_ff) != FR_OK)
        tcp_printf("rm failed\r\n");
}

static void exec_or_run_alias(const char *target) {
    char path_ff[296];
    if (!vfspath(path_ff, sizeof path_ff, target))
        return;
    (void)os_exec_file(path_ff);
}

void cli_process_command(const char *cmd) {
    if (edit_collecting) {
        if (strcmp(cmd, ".") == 0)
            finish_edit();
        else
            append_edit_line(cmd);
        return;
    }

    const char *rest_in;
    char verb[44];
    if (!parse_verb_rest(cmd, verb, sizeof verb, &rest_in)) {
        tcp_printf("Empty command\r\n");
        return;
    }

    if (!usb_is_mounted && strcmp(verb, "help") != 0) {
        tcp_printf("USB drive not mounted. Insert media (ls and file commands need FAT).\r\n");
        /* still allow wifi led help */
    }

    if (str_eq_ic(verb, "help")) {
        tcp_printf(
            "OS2350 commands:\r\n"
            " help              This list\r\n"
            " pwd, cd <dir>     Working directory\r\n"
            " ls [path]         List directory\r\n"
            " cat <file>        View file\r\n"
            " write/append <path> One line (remainder of line + newline)\r\n"
            " edit <path>       Replace file content (finish with lone . )\r\n"
            " mkdir, rm <path>\r\n"
            " run <file.bin>    Load Thumb-2 guest from USB RAM & execute\r\n"
            " exec <file.bin>   Same as run\r\n"
            " led on|off\r\n"
            " uptime\r\n"
            "\r\n"
            "'write PATH text...'  overwrites PATH with remainder of line + newline\r\n"
            "'append PATH text..' appends similarly\r\n"
            "'run examples/hello_os_app/hello_os_app.bin' (build example separately)\r\n");
        return;
    }

    if (str_eq_ic(verb, "pwd")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_pwd();
        return;
    }

    if (str_eq_ic(verb, "cd")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_cd(rest_in);
        return;
    }

    if (str_eq_ic(verb, "ls")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_ls(rest_in);
        return;
    }

    if (str_eq_ic(verb, "cat")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_cat(rest_in);
        return;
    }

    if (str_eq_ic(verb, "write")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_write_append(rest_in, false);
        return;
    }

    if (str_eq_ic(verb, "append")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_write_append(rest_in, true);
        return;
    }

    if (str_eq_ic(verb, "edit")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            begin_edit(rest_in);
        return;
    }

    if (str_eq_ic(verb, "mkdir")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_mkdir(rest_in);
        return;
    }

    if (str_eq_ic(verb, "rm")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            cmd_rm(rest_in);
        return;
    }

    if (str_eq_ic(verb, "run") || str_eq_ic(verb, "exec")) {
        if (!usb_is_mounted)
            tcp_printf("USB drive not mounted.\r\n");
        else
            exec_or_run_alias(rest_in);
        return;
    }

    if (str_eq_ic(verb, "led")) {
        const char *lr = skip_ws_front(rest_in);
        if (str_eq_ic(lr, "on")) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
            tcp_printf("LED ON\r\n");
        } else if (str_eq_ic(lr, "off")) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
            tcp_printf("LED OFF\r\n");
        } else
            tcp_printf("Try: led on  or  led off\r\n");
        return;
    }

    if (str_eq_ic(verb, "uptime")) {
        tcp_printf("%lu ms\r\n", (unsigned long)(time_us_32() / 1000));
        return;
    }

    tcp_printf("Unknown command. Type help\r\n");
}
