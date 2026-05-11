#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "cyw43.h"
#include "lwip/netif.h"
#include "lwip/ip_addr.h"
#include "lwip/dhcp.h"
#include "kernel.h"
#include "tcp_server.h"
#include "config_store.h"
#include "usb_fs.h"
#include "ff.h"

static uint32_t print_last_wake = 0;
static const char LOG_FILE_PATH[] = "0:/boot.log";
static void boot_log(const char *fmt, ...);
static const char *wifi_link_status_name(int status);
static int parse_bssid(const char *bssid_str, uint8_t *bssid_bytes);
static int connect_wifi_verbose(const char *ssid, const uint8_t *bssid, const char *pw, uint32_t auth, uint32_t timeout_ms, bool use_dhcp, bool accept_noip);

void print_task(void) {
    uint32_t now = time_us_32() / 1000;
    if (now - print_last_wake >= 5000) {
        print_last_wake = now;
        boot_log("OS2350 heartbeat... Current time: %lu ms\n", now);
    }
}

void trim_newline(char *str) {
    int len = strlen(str);
    if (len > 0 && (str[len-1] == '\n' || str[len-1] == '\r')) str[len-1] = '\0';
    if (len > 1 && (str[len-2] == '\n' || str[len-2] == '\r')) str[len-2] = '\0';
}

static const char *wifi_link_status_name(int status) {
    switch (status) {
        case CYW43_LINK_JOIN: return "joining";
        case CYW43_LINK_NOIP: return "connected, no IP";
        case CYW43_LINK_UP: return "connected, IP acquired";
        case CYW43_LINK_FAIL: return "connection failed";
        case CYW43_LINK_NONET: return "SSID not found";
        case CYW43_LINK_BADAUTH: return "authentication failed";
        default: return "unknown";
    }
}

static int parse_bssid(const char *bssid_str, uint8_t *bssid_bytes) {
    if (!bssid_str || strlen(bssid_str) != 17) return -1; // XX:XX:XX:XX:XX:XX
    int ret = sscanf(bssid_str, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
                     &bssid_bytes[0], &bssid_bytes[1], &bssid_bytes[2],
                     &bssid_bytes[3], &bssid_bytes[4], &bssid_bytes[5]);
    return (ret == 6) ? 0 : -1;
}

static int connect_wifi_verbose(const char *ssid, const uint8_t *bssid, const char *pw, uint32_t auth, uint32_t timeout_ms, bool use_dhcp, bool accept_noip) {
    if (!pw) auth = CYW43_AUTH_OPEN;
    boot_log("Starting verbose Wi-Fi connect to '%s'%s with timeout %u ms (%s)\n", ssid, bssid ? " (BSSID specified)" : "", timeout_ms, use_dhcp ? "DHCP" : "static IP");

    int err;
    if (bssid) {
        err = cyw43_arch_wifi_connect_bssid_async(ssid, bssid, pw, auth);
    } else {
        err = cyw43_arch_wifi_connect_async(ssid, pw, auth);
    }
    if (err) {
        boot_log("cyw43_arch_wifi_connect_async returned %d\n", err);
        return err;
    }

    absolute_time_t until = make_timeout_time_ms(timeout_ms);
    int status = CYW43_LINK_UP + 1;
    uint32_t last_state_log_ms = time_us_32() / 1000;

    while (status >= 0 && status != CYW43_LINK_UP) {
        int new_status = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
        if (new_status == CYW43_LINK_NONET) {
            new_status = CYW43_LINK_JOIN;
            if (bssid) {
                err = cyw43_arch_wifi_connect_bssid_async(ssid, bssid, pw, auth);
            } else {
                err = cyw43_arch_wifi_connect_async(ssid, pw, auth);
            }
            if (err) {
                boot_log("cyw43_arch_wifi_connect_async retry returned %d\n", err);
                return err;
            }
        }
        uint32_t now_ms = time_us_32() / 1000;
        if (new_status != status) {
            status = new_status;
            last_state_log_ms = now_ms;
            boot_log("Wi-Fi connection state: %s\n", wifi_link_status_name(status));
            if (status == CYW43_LINK_NOIP && use_dhcp) {
                uint8_t bssid[6];
                cyw43_wifi_get_bssid(&cyw43_state, bssid);
                boot_log("DHCP status: IP=%s, GW=%s, BSSID=%02x:%02x:%02x:%02x:%02x:%02x\n", ip4addr_ntoa(netif_ip4_addr(netif_list)), ip4addr_ntoa(netif_ip4_gw(netif_list)), bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
            }
        } else if (now_ms - last_state_log_ms >= 5000) {
            last_state_log_ms = now_ms;
            boot_log("Wi-Fi connection state still: %s\n", wifi_link_status_name(status));
            if (status == CYW43_LINK_NOIP && use_dhcp) {
                uint8_t bssid[6];
                cyw43_wifi_get_bssid(&cyw43_state, bssid);
                boot_log("DHCP status: IP=%s, GW=%s, BSSID=%02x:%02x:%02x:%02x:%02x:%02x\n", ip4addr_ntoa(netif_ip4_addr(netif_list)), ip4addr_ntoa(netif_ip4_gw(netif_list)), bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
            }
        }
        
        if (time_reached(until)) {
            boot_log("Wi-Fi connect timeout reached after %u ms\n", timeout_ms);
            if (accept_noip && status == CYW43_LINK_NOIP) {
                boot_log("Timeout in NOIP state, but accept_noip is true; returning success\n");
                return PICO_OK;
            }
            return PICO_ERROR_TIMEOUT;
        }
        cyw43_arch_poll();
        cyw43_arch_wait_for_work_until(make_timeout_time_ms(1000));
    }

    boot_log("Wi-Fi connect finished with status: %s\n", wifi_link_status_name(status));
    if (status == CYW43_LINK_UP) {
        return PICO_OK;
    } else if (status == CYW43_LINK_BADAUTH) {
        return PICO_ERROR_BADAUTH;
    }
    return PICO_ERROR_CONNECT_FAILED;
}

static void boot_log(const char *fmt, ...) {
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    if (len < 0) return;
    if (len >= (int)sizeof(buffer)) {
        buffer[sizeof(buffer) - 1] = '\0';
        len = sizeof(buffer) - 1;
    }

    printf("%s", buffer);
    if (!usb_is_mounted) return;

    FIL file;
    if (f_open(&file, LOG_FILE_PATH, FA_OPEN_ALWAYS | FA_WRITE) != FR_OK) {
        return;
    }
    if (f_lseek(&file, f_size(&file)) != FR_OK) {
        f_close(&file);
        return;
    }
    UINT bw;
    f_write(&file, buffer, (UINT)len, &bw);
    f_close(&file);
}

static bool wait_for_usb_drive(uint32_t timeout_ms) {
    uint32_t start_ms = time_us_32() / 1000;
    boot_log("USB host initialized. Waiting for drive mount...\n");
    while (!usb_is_mounted && (time_us_32() / 1000 - start_ms) < timeout_ms) {
        usb_fs_task();
        sleep_ms(10);
    }
    if (!usb_is_mounted) {
        boot_log("ERROR: USB drive did not mount within %u ms.\n", timeout_ms);
        return false;
    }
    boot_log("USB drive mounted successfully.\n");
    return true;
}

static bool read_wifi_txt_from_drive(void) {
    FIL wifi_file;
    if (f_open(&wifi_file, "0:/wifi.txt", FA_READ) != FR_OK) {
        boot_log("wifi.txt not found on USB drive.\n");
        return false;
    }

    char line[64];
    int line_idx = 0;
    int char_idx = 0;
    UINT bytes_read;
    char ch;

    while (line_idx < 6 && f_read(&wifi_file, &ch, 1, &bytes_read) == FR_OK && bytes_read == 1) {
        if (ch == '\r') continue;
        if (ch == '\n' || char_idx >= (int)sizeof(line) - 1) {
            line[char_idx] = '\0';
            trim_newline(line);
            if (strlen(line) > 0) {
                if (line_idx == 0) {
                    strncpy(sys_config.wifi_ssid, line, sizeof(sys_config.wifi_ssid) - 1);
                    sys_config.wifi_ssid[sizeof(sys_config.wifi_ssid) - 1] = '\0';
                    boot_log("Read SSID from wifi.txt: %s\n", sys_config.wifi_ssid);
                } else if (line_idx == 1) {
                    strncpy(sys_config.wifi_password, line, sizeof(sys_config.wifi_password) - 1);
                    sys_config.wifi_password[sizeof(sys_config.wifi_password) - 1] = '\0';
                    boot_log("Read password from wifi.txt.\n");
                } else if (line_idx == 2) {
                    strncpy(sys_config.wifi_gateway, line, sizeof(sys_config.wifi_gateway) - 1);
                    sys_config.wifi_gateway[sizeof(sys_config.wifi_gateway) - 1] = '\0';
                    boot_log("Read gateway from wifi.txt: %s\n", sys_config.wifi_gateway);
                } else if (line_idx == 3) {
                    strncpy(sys_config.wifi_netmask, line, sizeof(sys_config.wifi_netmask) - 1);
                    sys_config.wifi_netmask[sizeof(sys_config.wifi_netmask) - 1] = '\0';
                    boot_log("Read netmask from wifi.txt: %s\n", sys_config.wifi_netmask);
                } else if (line_idx == 4) {
                    strncpy(sys_config.wifi_ip, line, sizeof(sys_config.wifi_ip) - 1);
                    sys_config.wifi_ip[sizeof(sys_config.wifi_ip) - 1] = '\0';
                    boot_log("Read IP from wifi.txt: %s\n", sys_config.wifi_ip);
                } else if (line_idx == 5) {
                    strncpy(sys_config.wifi_bssid, line, sizeof(sys_config.wifi_bssid) - 1);
                    sys_config.wifi_bssid[sizeof(sys_config.wifi_bssid) - 1] = '\0';
                    boot_log("Read BSSID from wifi.txt: %s\n", sys_config.wifi_bssid);
                }
                line_idx++;
            }
            char_idx = 0;
            continue;
        }
        line[char_idx++] = ch;
    }

    if (char_idx > 0 && line_idx < 2) {
        line[char_idx] = '\0';
        trim_newline(line);
        if (strlen(line) > 0) {
            if (line_idx == 0) {
                strncpy(sys_config.wifi_ssid, line, sizeof(sys_config.wifi_ssid) - 1);
                sys_config.wifi_ssid[sizeof(sys_config.wifi_ssid) - 1] = '\0';
                boot_log("Read SSID from wifi.txt: %s\n", sys_config.wifi_ssid);
            } else if (line_idx == 1) {
                strncpy(sys_config.wifi_password, line, sizeof(sys_config.wifi_password) - 1);
                sys_config.wifi_password[sizeof(sys_config.wifi_password) - 1] = '\0';
                boot_log("Read password from wifi.txt.\n");
            }
            line_idx++;
        }
    }

    f_close(&wifi_file);

    if (strlen(sys_config.wifi_ssid) > 0 && strlen(sys_config.wifi_password) > 0) {
        boot_log("Wi-Fi credentials successfully read from USB drive.\n");
        return true;
    }
    boot_log("wifi.txt did not contain valid SSID/password pair.\n");
    return false;
}

void load_default_wifi_config(void) {
    uint32_t current_marker = get_firmware_marker();

    /* USB wifi.txt always wins when present and valid, so updates on the drive replace flash. */
    if (usb_is_mounted && read_wifi_txt_from_drive()) {
        boot_log("Applied Wi-Fi settings from USB wifi.txt and saved to flash.\n");
        config_save();
        return;
    }

    if (sys_config.magic == CONFIG_MAGIC && sys_config.firmware_marker == current_marker && sys_config.wifi_gateway[0] != '\0') {
        boot_log("Using Wi-Fi config from flash (no valid wifi.txt on USB).\n");
        return;
    }

    if (sys_config.magic == CONFIG_MAGIC && sys_config.firmware_marker == current_marker && sys_config.wifi_gateway[0] == '\0') {
        boot_log("Wi-Fi config missing gateway field; reloading to populate new fields.\n");
    } else {
        boot_log("Fresh flash or new firmware detected; loading Wi-Fi config.\n");
    }

    boot_log("Falling back to embedded wifi.txt defaults.\n");

    extern const char _binary_wifi_txt_start[];
    extern const char _binary_wifi_txt_end[];

    const char *content = _binary_wifi_txt_start;
    size_t content_size = (size_t)(_binary_wifi_txt_end - _binary_wifi_txt_start);
    char line[64];
    int line_idx = 0;
    int char_idx = 0;

    for (size_t i = 0; i < content_size && i < sizeof(line) - 1; i++) {
        if (content[i] == '\n' || content[i] == '\r' || content[i] == 0) {
            line[char_idx] = '\0';
            if (line_idx == 0 && strlen(line) > 0) {
                strncpy(sys_config.wifi_ssid, line, sizeof(sys_config.wifi_ssid) - 1);
                sys_config.wifi_ssid[sizeof(sys_config.wifi_ssid) - 1] = '\0';
                boot_log("Default SSID: %s\n", sys_config.wifi_ssid);
            } else if (line_idx == 1 && strlen(line) > 0) {
                strncpy(sys_config.wifi_password, line, sizeof(sys_config.wifi_password) - 1);
                sys_config.wifi_password[sizeof(sys_config.wifi_password) - 1] = '\0';
                boot_log("Default Password loaded.\n");
            } else if (line_idx == 2 && strlen(line) > 0) {
                strncpy(sys_config.wifi_gateway, line, sizeof(sys_config.wifi_gateway) - 1);
                sys_config.wifi_gateway[sizeof(sys_config.wifi_gateway) - 1] = '\0';
                boot_log("Default Gateway: %s\n", sys_config.wifi_gateway);
            } else if (line_idx == 3 && strlen(line) > 0) {
                strncpy(sys_config.wifi_netmask, line, sizeof(sys_config.wifi_netmask) - 1);
                sys_config.wifi_netmask[sizeof(sys_config.wifi_netmask) - 1] = '\0';
                boot_log("Default Netmask: %s\n", sys_config.wifi_netmask);
            } else if (line_idx == 4 && strlen(line) > 0) {
                strncpy(sys_config.wifi_ip, line, sizeof(sys_config.wifi_ip) - 1);
                sys_config.wifi_ip[sizeof(sys_config.wifi_ip) - 1] = '\0';
                boot_log("Default IP: %s\n", sys_config.wifi_ip);
            } else if (line_idx == 5 && strlen(line) > 0) {
                strncpy(sys_config.wifi_bssid, line, sizeof(sys_config.wifi_bssid) - 1);
                sys_config.wifi_bssid[sizeof(sys_config.wifi_bssid) - 1] = '\0';
                boot_log("Default BSSID: %s\n", sys_config.wifi_bssid);
            }
            line_idx++;
            char_idx = 0;
            while (i + 1 < content_size && (content[i + 1] == '\n' || content[i + 1] == '\r')) {
                i++;
            }
        } else {
            line[char_idx++] = content[i];
        }
    }

    if (char_idx > 0 && line_idx < 5) {
        line[char_idx] = '\0';
        if (line_idx == 0) {
            strncpy(sys_config.wifi_ssid, line, sizeof(sys_config.wifi_ssid) - 1);
            sys_config.wifi_ssid[sizeof(sys_config.wifi_ssid) - 1] = '\0';
            boot_log("Default SSID: %s\n", sys_config.wifi_ssid);
        } else if (line_idx == 1) {
            strncpy(sys_config.wifi_password, line, sizeof(sys_config.wifi_password) - 1);
            sys_config.wifi_password[sizeof(sys_config.wifi_password) - 1] = '\0';
            boot_log("Default Password loaded.\n");
        } else if (line_idx == 2) {
            strncpy(sys_config.wifi_gateway, line, sizeof(sys_config.wifi_gateway) - 1);
            sys_config.wifi_gateway[sizeof(sys_config.wifi_gateway) - 1] = '\0';
            boot_log("Default Gateway: %s\n", sys_config.wifi_gateway);
        } else if (line_idx == 3) {
            strncpy(sys_config.wifi_netmask, line, sizeof(sys_config.wifi_netmask) - 1);
            sys_config.wifi_netmask[sizeof(sys_config.wifi_netmask) - 1] = '\0';
            boot_log("Default Netmask: %s\n", sys_config.wifi_netmask);
        } else if (line_idx == 4) {
            strncpy(sys_config.wifi_ip, line, sizeof(sys_config.wifi_ip) - 1);
            sys_config.wifi_ip[sizeof(sys_config.wifi_ip) - 1] = '\0';
            boot_log("Default IP: %s\n", sys_config.wifi_ip);
        }
    }

    if (strlen(sys_config.wifi_ssid) > 0) {
        boot_log("Default Wi-Fi credentials loaded successfully.\n");
        config_save();
    } else {
        boot_log("Failed to load default Wi-Fi credentials.\n");
    }
}

int main() {
    stdio_init_all();
    sleep_ms(2000);
    boot_log("\n\n--- Starting OS2350 (Pico 2 W Wi-Fi + internal flash profile) ---\n");

    // Initialize Config Store
    config_load();

    // Initialize USB host and wait for the removable drive.
    usb_fs_init();
    if (!wait_for_usb_drive(30000)) {
        boot_log("ERROR: USB drive mount timed out, aborting boot.\n");
        while (1) {
            sleep_ms(1000);
        }
    }

    // Load default Wi-Fi config from the drive or embedded fallback.
    load_default_wifi_config();

    if (sys_config.magic != CONFIG_MAGIC || strlen(sys_config.wifi_ssid) == 0) {
        boot_log("ERROR: No Wi-Fi credentials found!\n");
        boot_log("Please insert a USB drive with a 'wifi.txt' file (SSID on line 1, password on line 2) and reboot.\n");
        while (1) {
            usb_fs_task();
            sleep_ms(10);
        }
    }

    // Initialize the Wi-Fi chip
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_USA)) {
        boot_log("Failed to initialize cyw43_arch\n");
        return -1;
    }
    cyw43_arch_enable_sta_mode();

    bool accept_noip_as_success = (sys_config.wifi_gateway[0] != '\0');
    boot_log("Connecting to Wi-Fi SSID: '%s'...\n", sys_config.wifi_ssid);
    uint8_t bssid_bytes[6] = {0};
    const uint8_t *bssid_ptr = NULL;
    if (sys_config.wifi_bssid[0]) {
        if (parse_bssid(sys_config.wifi_bssid, bssid_bytes) == 0) {
            bssid_ptr = bssid_bytes;
            boot_log("Using BSSID: %s\n", sys_config.wifi_bssid);
        } else {
            boot_log("Invalid BSSID format: %s\n", sys_config.wifi_bssid);
        }
    }
    int wifi_connect_result = connect_wifi_verbose(sys_config.wifi_ssid, bssid_ptr, sys_config.wifi_password, CYW43_AUTH_WPA2_AES_PSK, 60000, true, accept_noip_as_success);
    if (wifi_connect_result != PICO_OK) {
        boot_log("Failed to connect to Wi-Fi. Error code: %d. Check your SSID and password.\n", wifi_connect_result);
        return -1;
    }

    /* If DHCP did not yield a usable address, apply static lines from wifi.txt (must stop DHCP client first). */
    struct netif *sta = &cyw43_state.netif[CYW43_ITF_STA];
    if ((ip_addr_cmp(&sta->ip_addr, &ip_addr_any) || ip_addr_cmp(&sta->ip_addr, &sta->gw)) && sys_config.wifi_ip[0]) {
        dhcp_stop(sta);
        ip_addr_t ip, nm, gw;
        ipaddr_aton(sys_config.wifi_ip, &ip);
        ipaddr_aton(sys_config.wifi_netmask, &nm);
        ipaddr_aton(sys_config.wifi_gateway, &gw);
        netif_set_addr(sta, &ip, &nm, &gw);
        boot_log("DHCP failed or gave invalid IP, set static IP: %s\n", sys_config.wifi_ip);
    }

    boot_log("Connected! IP Address: %s\n", ip4addr_ntoa(netif_ip4_addr(sta)));
    uint8_t connected_bssid[6];
    cyw43_wifi_get_bssid(&cyw43_state, connected_bssid);
    boot_log("Connected to BSSID: %02x:%02x:%02x:%02x:%02x:%02x\n", connected_bssid[0], connected_bssid[1], connected_bssid[2], connected_bssid[3], connected_bssid[4], connected_bssid[5]);
    boot_log("To connect, use PuTTY 'Raw' mode to this IP on port 1234.\n");

    // Start the TCP Command Line Server
    tcp_server_init();

    // Initialize OS and start tasks
    os_init();
    os_add_task(usb_fs_task);
    os_add_task(print_task);

    // Enter scheduler loop
    os_run();

    cyw43_arch_deinit(); // Never reached
    return 0;
}
