#ifndef DSP_PIPELINE_H
#define DSP_PIPELINE_H

// Initialise esp-dsp FFT tables and precompute the Hann window. Call once.
void dsp_pipeline_init(void);

// Process one FFT_SIZE frame of primary-axis samples (float g):
//   DC removal -> Hann window -> esp-dsp FFT -> amplitude spectrum -> features.
// Writes mag[0..FFT_BINS] (single-sided amplitude) and feat[0..NFEAT-1].
void dsp_pipeline_process(const float *frame, float *mag, float *feat);

#endif
