#include "features.h"
#include <math.h>

const char *FEATURE_NAMES[NFEAT] = {
  "h50","h100","h150","h200","h250","h300","h350","h400",
  "h450","h500","h550","h600","h650","h700","h750","h800",
  "rms","nonharm"
};

void features_extract(const float *mag, size_t nbins, float bin_hz, float *feat) {
    const int WIN = 2; // +/- bins summed per harmonic
    char is_harm_bin[1024];
    for (size_t i=0;i<=nbins && i<1024;i++) is_harm_bin[i]=0;

    for (int k=0;k<NHARM;k++) {
        float fk = 50.0f*(float)(k+1);
        int center = (int)lroundf(fk / bin_hz);
        float peak = 0;                         // amplitude = peak bin in window
        for (int b=center-WIN;b<=center+WIN;b++) {
            if (b<0 || (size_t)b>nbins) continue;
            if (mag[b] > peak) peak = mag[b];    // robust to small freq drift
            if ((size_t)b < 1024) is_harm_bin[b]=1; // mark lobe for nonharm exclusion
        }
        feat[k] = peak;
    }
    double total_pow = 0, harm_pow = 0;
    for (size_t b=0;b<=nbins;b++) {
        double p = (double)mag[b]*mag[b];
        total_pow += p;
        if (b<1024 && is_harm_bin[b]) harm_pow += p;
    }
    feat[16] = sqrtf((float)total_pow);                 // rms (spectral)
    double nh = total_pow - harm_pow; if (nh<0) nh=0;
    feat[17] = sqrtf((float)nh);                        // nonharm
}
