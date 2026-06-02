#ifndef CONFIG_H
#define CONFIG_H
#define FW_VERSION   "1.0.0"
#define DEVICE_ID    "txfmr-001"

// Sampling / DSP
#define SAMPLE_RATE_HZ   1600
#define FFT_SIZE         1024
#define FFT_BINS         (FFT_SIZE/2)
#define BIN_HZ           ((float)SAMPLE_RATE_HZ/(float)FFT_SIZE)
#define PRIMARY_AXIS     2          // 0=x, 1=y, 2=z (axis normal to tank wall)

// Diagnostic thresholds
#define K_WARN   3.0f
#define K_ALARM  6.0f
#define BASELINE_FRAMES  64

// How often to emit the full 512-bin spectrum (in frames). 1 frame ~= 0.64 s.
#define SPECTRUM_EVERY_N_FRAMES  48   // ~30 s

// SPI pins (adjust to wiring) — SPI2/FSPI on ESP32-S3
#define PIN_SPI_MOSI  11
#define PIN_SPI_MISO  13
#define PIN_SPI_SCLK  12
#define PIN_SPI_CS    10
#define PIN_ADXL_INT1 4
#define PIN_LED       48   // on-board WS2812 on ESP32-S3-DevKitC
#define PIN_BUTTON    0    // BOOT button: press to (re)learn baseline

// Networking (override via menuconfig or NVS in production)
#define WIFI_SSID     "your-ssid"
#define WIFI_PASS     "your-pass"
#define MQTT_URI      "mqtt://192.168.1.10:1883"

// MQTT topics
#define TOPIC_BASE        "transformers/" DEVICE_ID
#define TOPIC_TELEMETRY   TOPIC_BASE "/telemetry"
#define TOPIC_ALERT       TOPIC_BASE "/alert"
#define TOPIC_SPECTRUM    TOPIC_BASE "/spectrum"
#define TOPIC_CMD         TOPIC_BASE "/cmd"
#endif
