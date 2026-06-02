#include "baseline_store.h"
#include "nvs.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "baseline_store";
#define NS   "vib"
#define KEY  "baseline"

esp_err_t baseline_store_save(const baseline_record_t *rec) {
    uint8_t buf[sizeof(baseline_record_t)];
    size_t len = baseline_blob_pack(rec, buf, sizeof(buf));
    if (len == 0) return ESP_ERR_INVALID_SIZE;

    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, KEY, buf, len);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK) ESP_LOGI(TAG, "baseline saved (%u frames)", rec->base.frame_count);
    return err;
}

esp_err_t baseline_store_load(baseline_record_t *rec) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READONLY, &h);
    if (err != ESP_OK) return err;

    uint8_t buf[sizeof(baseline_record_t)];
    size_t len = sizeof(buf);
    err = nvs_get_blob(h, KEY, buf, &len);
    nvs_close(h);
    if (err != ESP_OK) return err;

    if (!baseline_blob_unpack(buf, len, rec)) return ESP_ERR_INVALID_CRC;
    ESP_LOGI(TAG, "baseline loaded (%u frames)", rec->base.frame_count);
    return ESP_OK;
}
