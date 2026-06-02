#include "acquisition.h"
#include "adxl345.h"
#include "config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/stream_buffer.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "acq";

#define FIFO_MAX        32
#define STREAM_FRAMES   4
#define STREAM_BYTES    (STREAM_FRAMES * FFT_SIZE * sizeof(float))

static StreamBufferHandle_t s_stream;
static TaskHandle_t         s_task;

static void IRAM_ATTR int1_isr(void *arg) {
    (void)arg;
    BaseType_t hp = pdFALSE;
    vTaskNotifyGiveFromISR(s_task, &hp);
    portYIELD_FROM_ISR(hp);
}

static void acq_task(void *arg) {
    (void)arg;
    static int16_t raw[FIFO_MAX][3];
    for (;;) {
        // Wait for a watermark interrupt (with a timeout safety net).
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
        // Drain the FIFO fully; reading below the watermark clears INT1.
        int n;
        while ((n = adxl345_read_fifo(raw, FIFO_MAX)) > 0) {
            float buf[FIFO_MAX];
            for (int i = 0; i < n; i++)
                buf[i] = (float)raw[i][PRIMARY_AXIS] * ADXL345_LSB_TO_G;
            size_t sent = xStreamBufferSend(s_stream, buf, n * sizeof(float), 0);
            if (sent < n * sizeof(float))
                ESP_LOGW(TAG, "stream overflow, dropped samples");
            if (n < FIFO_MAX) break;  // FIFO drained
        }
    }
}

void acquisition_start(void) {
    s_stream = xStreamBufferCreate(STREAM_BYTES, sizeof(float));
    configASSERT(s_stream);
    xTaskCreate(acq_task, "acq", 4096, NULL, configMAX_PRIORITIES - 2, &s_task);

    gpio_config_t io = {
        .pin_bit_mask = 1ULL << PIN_ADXL_INT1,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_ADXL_INT1, int1_isr, NULL));
    ESP_LOGI(TAG, "acquisition started");
}

size_t acquisition_get_frame(float *dst, size_t n) {
    size_t got = 0;
    while (got < n) {
        size_t r = xStreamBufferReceive(s_stream, (uint8_t *)dst + got * sizeof(float),
                                        (n - got) * sizeof(float), portMAX_DELAY);
        got += r / sizeof(float);
    }
    return got;
}
