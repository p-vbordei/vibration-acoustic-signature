#ifndef DSP_CORE_H
#define DSP_CORE_H
#include <stddef.h>
// Subtract the mean from buf[0..n-1] in place. Returns the removed mean.
float dsp_remove_dc(float *buf, size_t n);
// Fill w[0..n-1] with a periodic Hann window.
void  dsp_hann(float *w, size_t n);
// Multiply buf by window in place.
void  dsp_apply_window(float *buf, const float *w, size_t n);
// Coherent gain of a Hann window (= 0.5). Used to scale amplitudes.
float dsp_hann_coherent_gain(void);
// Given FFT outputs re/im (length n, n even), write single-sided amplitude
// spectrum mag[0..n/2] scaled so a pure tone reads its amplitude.
// win_cg is the window coherent gain (1.0 for rectangular).
void  dsp_magnitude(const float *re, const float *im, size_t n,
                    float win_cg, float *mag);
#endif
