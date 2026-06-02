#ifndef ADXL345_H
#define ADXL345_H
#include <stdint.h>
#include "driver/spi_master.h"
#include "esp_err.h"

// LSB -> g for FULL_RES mode (constant 3.9 mg/LSB across all ranges).
#define ADXL345_LSB_TO_G  0.0039f

// Initialise the ADXL345 on the given SPI host:
//   4-wire SPI mode 3, ±4g FULL_RES, ODR 1600 Hz, FIFO Stream (watermark=24),
//   watermark interrupt routed to INT1, measurement enabled.
// Verifies DEVID (0xE5) first. Returns ESP_OK on success.
esp_err_t adxl345_init(spi_host_device_t host);

// Number of samples currently in the FIFO (0..32).
int adxl345_fifo_count(void);

// Burst-read up to max_samples FIFO entries into xyz[][3] (raw int16 counts).
// Returns the number of samples read.
int adxl345_read_fifo(int16_t (*xyz)[3], int max_samples);

#endif
