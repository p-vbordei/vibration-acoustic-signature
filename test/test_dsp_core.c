#include "test_assert.h"
#include "dsp_core.h"
#include "ref_fft.h"
#include <math.h>
#include <string.h>

static void test_remove_dc(void) {
    float b[4] = {1,2,3,4};
    float m = dsp_remove_dc(b, 4);
    CHECK_NEAR(m, 2.5, 1e-6);
    CHECK_NEAR(b[0], -1.5, 1e-6); CHECK_NEAR(b[3], 1.5, 1e-6);
}

static void test_hann_endpoints(void) {
    float w[8]; dsp_hann(w, 8);
    CHECK_NEAR(w[0], 0.0, 1e-6);
    CHECK_NEAR(w[4], 1.0, 1e-6); // peak near center
}

static void test_magnitude_recovers_tone(void) {
    const int n = 1024; const float fs = 1600.0f;
    const float amp = 2.0f; const float f = 100.0f; // bin 64
    float re[1024], im[1024], w[1024], mag[513];
    for (int i=0;i<n;i++){ re[i]=amp*sinf(2.0f*(float)M_PI*f*i/fs); im[i]=0; }
    dsp_remove_dc(re, n);
    dsp_hann(w, n); dsp_apply_window(re, w, n);
    ref_fft(re, im, n);
    dsp_magnitude(re, im, n, dsp_hann_coherent_gain(), mag);
    int bin = (int)lroundf(f / (fs/n)); // 64
    CHECK_NEAR(mag[bin], amp, 0.05f); // recovers ~2.0
    CHECK(mag[10] < 0.1f);            // quiet away from the tone
}

int main(void){ RUN(test_remove_dc); RUN(test_hann_endpoints); RUN(test_magnitude_recovers_tone); TEST_MAIN_END(); }
