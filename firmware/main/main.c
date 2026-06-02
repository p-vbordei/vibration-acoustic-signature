#include "config.h"
#include "adxl345.h"
#include "acquisition.h"
#include "dsp_pipeline.h"
#include "diagnostic.h"
#include "features.h"
#include "baseline_blob.h"
#include "baseline_store.h"
#include "telemetry.h"
#include "telemetry_json.h"
#include "wifi.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "led_strip.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "main";
static const char *AXIS_NAMES[3] = { "x", "y", "z" };

static led_strip_handle_t s_led;
static baseline_record_t  s_baseline;
static bool               s_has_baseline;
static volatile bool      s_learn_requested;

// ---- LED helpers -----------------------------------------------------------
static void led_set(uint8_t r, uint8_t g, uint8_t b) {
    led_strip_set_pixel(s_led, 0, r, g, b);
    led_strip_refresh(s_led);
}
static void led_for_status(diag_status_t st) {
    switch (st) {
        case STATUS_OK:    led_set(0, 24, 0);  break;  // green
        case STATUS_WARN:  led_set(40, 24, 0); break;  // amber
        case STATUS_ALARM: led_set(48, 0, 0);  break;  // red
    }
}

// ---- MQTT command handler --------------------------------------------------
static void on_cmd(const char *cmd, int len) {
    if (len == 5 && strncmp(cmd, "learn", 5) == 0) {
        s_learn_requested = true;
        ESP_LOGI(TAG, "learn requested via MQTT");
    }
}

// ---- Hardware init ----------------------------------------------------------
static void init_led(void) {
    led_strip_config_t sc = { .strip_gpio_num = PIN_LED, .max_leds = 1 };
    led_strip_rmt_config_t rc = { .resolution_hz = 10 * 1000 * 1000 };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&sc, &rc, &s_led));
    led_set(0, 0, 24);  // blue: booting
}

static void init_spi(void) {
    spi_bus_config_t bus = {
        .mosi_io_num = PIN_SPI_MOSI,
        .miso_io_num = PIN_SPI_MISO,
        .sclk_io_num = PIN_SPI_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
}

static void init_button(void) {
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
}

// ---- Baseline learning ------------------------------------------------------
static void learn_baseline(void) {
    ESP_LOGI(TAG, "learning baseline over %d frames...", BASELINE_FRAMES);
    led_set(24, 0, 24);  // magenta: learning
    static float frame[FFT_SIZE], mag[FFT_BINS + 1], feat[NFEAT];
    baseline_acc_t acc; baseline_acc_init(&acc);
    for (int i = 0; i < BASELINE_FRAMES; i++) {
        acquisition_get_frame(frame, FFT_SIZE);
        dsp_pipeline_process(frame, mag, feat);
        baseline_acc_add(&acc, feat);
    }
    s_baseline.magic = BASELINE_MAGIC;
    s_baseline.version = 1;
    s_baseline.sample_rate = SAMPLE_RATE_HZ;
    s_baseline.fft_size = FFT_SIZE;
    baseline_acc_finalize(&acc, &s_baseline.base);
    s_has_baseline = true;
    if (baseline_store_save(&s_baseline) != ESP_OK)
        ESP_LOGE(TAG, "failed to persist baseline");
    ESP_LOGI(TAG, "baseline learned & saved");
}

// ---- Spectrum publishing ----------------------------------------------------
static void publish_spectrum(const float *mag) {
    static char buf[6144];
    int off = snprintf(buf, sizeof(buf),
        "{\"schema\":1,\"device_id\":\"%s\",\"bin_hz\":%.5f,\"mag\":[",
        DEVICE_ID, (double)BIN_HZ);
    for (int k = 0; k <= FFT_BINS && off > 0 && off < (int)sizeof(buf); k++) {
        int w = snprintf(buf + off, sizeof(buf) - off, "%s%.5f", k ? "," : "", (double)mag[k]);
        if (w < 0 || off + w >= (int)sizeof(buf)) { off = -1; break; }
        off += w;
    }
    if (off > 0) {
        snprintf(buf + off, sizeof(buf) - off, "]}");
        telemetry_publish(TOPIC_SPECTRUM, buf, 0);
        // Also dump over UART for tools/serial_plot.py
        printf("SPEC,%.5f", (double)BIN_HZ);
        for (int k = 0; k <= FFT_BINS; k++) printf(",%.5f", (double)mag[k]);
        printf("\n");
    }
}

// ---- Main DSP loop ----------------------------------------------------------
static void dsp_task(void *arg) {
    (void)arg;
    static float frame[FFT_SIZE], mag[FFT_BINS + 1], feat[NFEAT];
    static char payload[2048];
    diag_status_t prev = STATUS_OK;
    int prev_btn = 1, spec_counter = 0;

    for (;;) {
        // Button: falling edge (pressed) -> request learn.
        int btn = gpio_get_level(PIN_BUTTON);
        if (prev_btn == 1 && btn == 0) s_learn_requested = true;
        prev_btn = btn;

        if (s_learn_requested) { s_learn_requested = false; learn_baseline(); continue; }

        acquisition_get_frame(frame, FFT_SIZE);
        dsp_pipeline_process(frame, mag, feat);

        if (!s_has_baseline) {
            led_set(0, 0, 24);  // blue: awaiting baseline
            printf("STAT,NO_BASELINE\n");
            continue;
        }

        diag_result_t res;
        diagnostic_eval(&s_baseline.base, feat, K_WARN, K_ALARM, &res);
        led_for_status(res.status);

        uint64_t ts = (uint64_t)(esp_timer_get_time() / 1000);
        size_t n = telemetry_json_build(payload, sizeof(payload), DEVICE_ID, FW_VERSION,
                                        ts, SAMPLE_RATE_HZ, FFT_SIZE,
                                        AXIS_NAMES[PRIMARY_AXIS], feat, &res);
        if (n > 0) {
            telemetry_publish(TOPIC_TELEMETRY, payload, (int)n);
            if (res.status != STATUS_OK && res.status != prev)
                telemetry_publish(TOPIC_ALERT, payload, (int)n);
        }
        prev = res.status;

        printf("STAT,%d,%.3f", (int)res.status, (double)res.score);
        for (int t = 0; t < 3; t++)
            if (res.top_idx[t] >= 0) printf(",%s:%.2f", FEATURE_NAMES[res.top_idx[t]], (double)res.top_z[t]);
        printf("\n");

        if (++spec_counter >= SPECTRUM_EVERY_N_FRAMES || res.status == STATUS_ALARM) {
            spec_counter = 0;
            publish_spectrum(mag);
        }
    }
}

void app_main(void) {
    esp_err_t nv = nvs_flash_init();
    if (nv == ESP_ERR_NVS_NO_FREE_PAGES || nv == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    init_led();
    init_spi();
    ESP_ERROR_CHECK(adxl345_init(SPI2_HOST));
    dsp_pipeline_init();
    init_button();

    wifi_connect();
    telemetry_init(on_cmd);

    if (baseline_store_load(&s_baseline) == ESP_OK) s_has_baseline = true;
    else ESP_LOGW(TAG, "no baseline stored — press BOOT or publish 'learn' to %s", TOPIC_CMD);

    acquisition_start();
    xTaskCreate(dsp_task, "dsp", 8192, NULL, configMAX_PRIORITIES - 4, NULL);
}
