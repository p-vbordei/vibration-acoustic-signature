#include "dsp_pipeline.h"
#include "dsp_core.h"
#include "features.h"
#include "config.h"
#include "esp_dsp.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "dsp";

static float s_hann[FFT_SIZE];
static float s_tmp[FFT_SIZE];
static float s_cf[FFT_SIZE * 2];     // interleaved complex {re,im}
static float s_re[FFT_BINS + 1];
static float s_im[FFT_BINS + 1];

void dsp_pipeline_init(void) {
    esp_err_t err = dsps_fft2r_init_fc32(NULL, FFT_SIZE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "dsps_fft2r_init_fc32 failed: 0x%x (raise CONFIG_DSP_MAX_FFT_SIZE)", err);
        return;
    }
    dsp_hann(s_hann, FFT_SIZE);
    ESP_LOGI(TAG, "DSP pipeline ready (N=%d, bin=%.4f Hz)", FFT_SIZE, (double)BIN_HZ);
}

void dsp_pipeline_process(const float *frame, float *mag, float *feat) {
    memcpy(s_tmp, frame, sizeof(s_tmp));
    dsp_remove_dc(s_tmp, FFT_SIZE);
    dsp_apply_window(s_tmp, s_hann, FFT_SIZE);

    for (int i = 0; i < FFT_SIZE; i++) {
        s_cf[2 * i]     = s_tmp[i];   // real
        s_cf[2 * i + 1] = 0.0f;       // imag
    }
    dsps_fft2r_fc32(s_cf, FFT_SIZE);
    dsps_bit_rev_fc32(s_cf, FFT_SIZE);

    for (int k = 0; k <= FFT_BINS; k++) {
        s_re[k] = s_cf[2 * k];
        s_im[k] = s_cf[2 * k + 1];
    }
    // Reuse the host-tested portable math so on-target output matches the tests.
    dsp_magnitude(s_re, s_im, FFT_SIZE, dsp_hann_coherent_gain(), mag);
    features_extract(mag, FFT_BINS, BIN_HZ, feat);
}
