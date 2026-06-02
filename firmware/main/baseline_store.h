#ifndef BASELINE_STORE_H
#define BASELINE_STORE_H
#include "baseline_blob.h"
#include "esp_err.h"

// Persist a baseline record to NVS (namespace "vib", key "baseline").
esp_err_t baseline_store_save(const baseline_record_t *rec);

// Load the baseline record from NVS. Returns ESP_OK if a valid record exists,
// ESP_ERR_NVS_NOT_FOUND if none has been saved yet.
esp_err_t baseline_store_load(baseline_record_t *rec);

#endif
