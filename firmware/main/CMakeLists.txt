idf_component_register(
  SRCS "main.c" "adxl345.c" "acquisition.c" "dsp_pipeline.c"
       "dsp_core.c" "features.c" "diagnostic.c"
       "baseline_blob.c" "baseline_store.c"
       "wifi.c" "telemetry.c" "telemetry_json.c"
  INCLUDE_DIRS "."
  REQUIRES driver esp_wifi esp_event esp_netif mqtt nvs_flash esp_timer esp-dsp led_strip)
