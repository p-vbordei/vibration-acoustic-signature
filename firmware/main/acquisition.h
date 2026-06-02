#ifndef ACQUISITION_H
#define ACQUISITION_H
#include <stddef.h>

// Install the INT1 GPIO ISR and start the acquisition task. The ADXL345 must
// already be initialised (see adxl345_init). Primary-axis samples (float g) are
// pushed into an internal stream buffer.
void acquisition_start(void);

// Block until n primary-axis samples are available; copy them into dst.
// Returns n. Used by the DSP task to assemble one FFT frame.
size_t acquisition_get_frame(float *dst, size_t n);

#endif
