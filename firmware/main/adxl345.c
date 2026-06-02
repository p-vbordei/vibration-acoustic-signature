#include "adxl345.h"
#include "config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"
#include "esp_log.h"

static const char *TAG = "adxl345";

// Register map
#define REG_DEVID        0x00
#define REG_BW_RATE      0x2C
#define REG_POWER_CTL    0x2D
#define REG_INT_ENABLE   0x2E
#define REG_INT_MAP      0x2F
#define REG_DATA_FORMAT  0x31
#define REG_DATAX0       0x32
#define REG_FIFO_CTL     0x38
#define REG_FIFO_STATUS  0x39

// SPI transaction flags for the ADXL345 protocol byte:
//   bit7 = R/W (1 = read), bit6 = MB (multibyte)
#define ADXL_READ   0x80
#define ADXL_MB     0x40

#define DEVID_EXPECTED   0xE5

static spi_device_handle_t s_dev;

static esp_err_t reg_write(uint8_t reg, uint8_t val) {
    uint8_t tx[2] = { reg, val };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx };
    return spi_device_polling_transmit(s_dev, &t);
}

static esp_err_t reg_read(uint8_t reg, uint8_t *val) {
    uint8_t tx[2] = { (uint8_t)(reg | ADXL_READ), 0x00 };
    uint8_t rx[2] = { 0, 0 };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx, .rx_buffer = rx };
    esp_err_t err = spi_device_polling_transmit(s_dev, &t);
    if (err == ESP_OK) *val = rx[1];
    return err;
}

esp_err_t adxl345_init(spi_host_device_t host) {
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 5 * 1000 * 1000,  // 5 MHz (ADXL345 max)
        .mode = 3,                          // CPOL=1, CPHA=1
        .spics_io_num = PIN_SPI_CS,
        .queue_size = 4,
    };
    esp_err_t err = spi_bus_add_device(host, &devcfg, &s_dev);
    if (err != ESP_OK) return err;

    uint8_t devid = 0;
    if (reg_read(REG_DEVID, &devid) != ESP_OK || devid != DEVID_EXPECTED) {
        ESP_LOGE(TAG, "DEVID mismatch: got 0x%02X, expected 0x%02X", devid, DEVID_EXPECTED);
        return ESP_ERR_NOT_FOUND;
    }

    // ODR 1600 Hz (rate code 0x0E). NOTE: 0x0F would be 3200 Hz.
    ESP_ERROR_CHECK(reg_write(REG_BW_RATE, 0x0E));
    // ±4g, FULL_RES (3.9 mg/LSB), 4-wire SPI.
    ESP_ERROR_CHECK(reg_write(REG_DATA_FORMAT, 0x09));
    // FIFO Stream mode, watermark = 24 samples.
    ESP_ERROR_CHECK(reg_write(REG_FIFO_CTL, 0x80 | 24));
    // Route all interrupts to INT1 (INT_MAP=0 => INT1).
    ESP_ERROR_CHECK(reg_write(REG_INT_MAP, 0x00));
    // Enable watermark interrupt (bit D1).
    ESP_ERROR_CHECK(reg_write(REG_INT_ENABLE, 0x02));
    // Start measurement.
    ESP_ERROR_CHECK(reg_write(REG_POWER_CTL, 0x08));
    ESP_LOGI(TAG, "initialised (ODR 1600 Hz, FIFO stream, wm=24)");
    return ESP_OK;
}

int adxl345_fifo_count(void) {
    uint8_t st = 0;
    if (reg_read(REG_FIFO_STATUS, &st) != ESP_OK) return 0;
    return st & 0x3F;  // entries in bits[5:0]
}

int adxl345_read_fifo(int16_t (*xyz)[3], int max_samples) {
    int n = adxl345_fifo_count();
    if (n > max_samples) n = max_samples;
    for (int i = 0; i < n; i++) {
        // Multibyte read of DATAX0..DATAZ1 (6 bytes) pops one FIFO entry.
        uint8_t tx[7] = { (uint8_t)(REG_DATAX0 | ADXL_READ | ADXL_MB), 0,0,0,0,0,0 };
        uint8_t rx[7] = { 0 };
        spi_transaction_t t = { .length = 7 * 8, .tx_buffer = tx, .rx_buffer = rx };
        if (spi_device_polling_transmit(s_dev, &t) != ESP_OK) return i;
        xyz[i][0] = (int16_t)((rx[2] << 8) | rx[1]);
        xyz[i][1] = (int16_t)((rx[4] << 8) | rx[3]);
        xyz[i][2] = (int16_t)((rx[6] << 8) | rx[5]);
        esp_rom_delay_us(6);  // datasheet: >=5 us between FIFO reads
    }
    return n;
}
