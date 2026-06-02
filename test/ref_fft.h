#ifndef REF_FFT_H
#define REF_FFT_H
// In-place iterative radix-2 FFT. n must be a power of 2.
// re/im are length-n arrays; transforms in place (forward, no scaling).
void ref_fft(float *re, float *im, int n);
#endif
