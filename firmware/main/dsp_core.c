#include "dsp_core.h"
#include <math.h>

float dsp_remove_dc(float *buf, size_t n) {
    double s = 0; for (size_t i=0;i<n;i++) s += buf[i];
    float m = (float)(s / (double)n);
    for (size_t i=0;i<n;i++) buf[i] -= m;
    return m;
}
void dsp_hann(float *w, size_t n) {
    for (size_t i=0;i<n;i++) w[i] = 0.5f*(1.0f - cosf(2.0f*(float)M_PI*i/(float)n));
}
void dsp_apply_window(float *buf, const float *w, size_t n) {
    for (size_t i=0;i<n;i++) buf[i] *= w[i];
}
float dsp_hann_coherent_gain(void) { return 0.5f; }

void dsp_magnitude(const float *re, const float *im, size_t n,
                   float win_cg, float *mag) {
    size_t half = n/2;
    float scale = 2.0f / ((float)n * win_cg); // single-sided amplitude
    for (size_t k=0;k<=half;k++) {
        float m = sqrtf(re[k]*re[k] + im[k]*im[k]) * scale;
        if (k==0 || k==half) m *= 0.5f; // DC & Nyquist are single-sided already
        mag[k] = m;
    }
}
