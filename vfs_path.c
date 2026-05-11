#include "vfs_path.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>

bool vfs_resolve_path(char *resolved, size_t resolved_sz, const char *arg) {
    if (!resolved || resolved_sz < 8 || !arg)
        return false;

    char tmp[252];
    strncpy(tmp, arg, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    size_t start = 0;
    while (tmp[start] == ' ')
        start++;
    if (!tmp[start])
        return false;
    size_t len = strlen(tmp + start);
    while (len > 0 && tmp[start + len - 1] == ' ')
        len--;
    tmp[start + len] = '\0';
    char *rp = tmp + start;

    if (rp[0] == '0' && rp[1] == ':') {
        strncpy(resolved, rp, resolved_sz - 1);
        resolved[resolved_sz - 1] = '\0';
        return true;
    }

    char cwd_ff[264];
    if (FF_FS_RPATH >= 2) {
        if (f_getcwd((TCHAR *)cwd_ff, sizeof(cwd_ff)) != FR_OK || cwd_ff[0] == '\0')
            strncpy(cwd_ff, "0:/", sizeof(cwd_ff));
    } else {
        strncpy(cwd_ff, "0:/", sizeof(cwd_ff));
    }
    cwd_ff[sizeof(cwd_ff) - 1] = '\0';

    if (rp[0] == '/') {
        if (rp[1])
            snprintf(resolved, resolved_sz, "0:%s", rp + 1);
        else
            strncpy(resolved, "0:", resolved_sz - 1);
        resolved[resolved_sz - 1] = '\0';
        return true;
    }

    size_t cl = strlen(cwd_ff);
    if (cl == 0 || cwd_ff[cl - 1] != '/')
        snprintf(resolved, resolved_sz, "%s/%s", cwd_ff, rp);
    else
        snprintf(resolved, resolved_sz, "%s%s", cwd_ff, rp);
    resolved[resolved_sz - 1] = '\0';
    return true;
}
