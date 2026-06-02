#ifndef WIFI_H
#define WIFI_H
// Connect to the configured WiFi AP in STA mode and block until an IP is
// obtained (or retries are exhausted). Requires nvs_flash_init() beforehand.
void wifi_connect(void);
#endif
