#ifndef FEATURES_H
#define FEATURES_H
#include <stddef.h>
#define NFEAT 18
#define NHARM 16
// Names for reporting (index-aligned: h50..h800, rms, nonharm).
extern const char *FEATURE_NAMES[NFEAT];
// Extract features from single-sided amplitude spectrum mag[0..nbins].
// nbins = N/2. bin_hz = fs/N. Writes feat[0..NFEAT-1].
void features_extract(const float *mag, size_t nbins, float bin_hz, float *feat);
#endif
