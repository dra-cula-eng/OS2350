#ifndef CONFIG_STORE_H
#define CONFIG_STORE_H

#include <stdint.h>
#include <stdbool.h>

#define CONFIG_MAGIC 0x3332534Fu /* "OS23" little-endian (OS2350 identity) */

typedef struct {
    uint32_t magic;
    uint32_t firmware_marker;
    char wifi_ssid[32];
    char wifi_password[64];
    char wifi_gateway[16];
    char wifi_netmask[16];
    char wifi_ip[16];
    char wifi_bssid[18]; // XX:XX:XX:XX:XX:XX
    uint8_t usb_mode; // 0 = device (CDC), 1 = host
} sys_config_t;

extern sys_config_t sys_config;

uint32_t get_firmware_marker(void);

void config_load(void);
void config_save(void);

#endif
