#include "test_assert.h"
#include "features.h"
#include "dsp_core.h"
#include "ref_fft.h"
#include <math.h>
#include <string.h>

static void synth_spectrum(float *mag, int nbins, float bin_hz, float f, float amp){
    const int n = 2*nbins; const float fs = bin_hz * n;
    float re[1024], im[1024], w[1024];
    for (int i=0;i<n;i++){ re[i]=amp*sinf(2.0f*(float)M_PI*f*i/fs); im[i]=0; }
    dsp_remove_dc(re,n); dsp_hann(w,n); dsp_apply_window(re,w,n);
    ref_fft(re,im,n); dsp_magnitude(re,im,n,dsp_hann_coherent_gain(),mag);
}

static void test_harmonic_bin_capture(void){
    const int nbins=512; const float bin_hz=1.5625f;
    float mag[513]; synth_spectrum(mag,nbins,bin_hz,100.0f,1.0f); // 100Hz = H index 1
    float feat[NFEAT]; features_extract(mag,nbins,bin_hz,feat);
    CHECK_NEAR(feat[1], 1.0f, 0.08f);   // h100 captures the tone
    CHECK(feat[0] < 0.1f);              // h50 quiet
    CHECK(feat[2] < 0.1f);              // h150 quiet
    CHECK(feat[16] > 0.0f);             // rms positive
}

static void test_names_aligned(void){
    CHECK(strcmp(FEATURE_NAMES[1],"h100")==0);
    CHECK(strcmp(FEATURE_NAMES[16],"rms")==0);
    CHECK(strcmp(FEATURE_NAMES[17],"nonharm")==0);
}

int main(void){ RUN(test_harmonic_bin_capture); RUN(test_names_aligned); TEST_MAIN_END(); }
