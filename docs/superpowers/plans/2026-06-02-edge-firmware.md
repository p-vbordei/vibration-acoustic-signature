# Edge Firmware Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the ESP32-S3 firmware that samples an ADXL345 at 1600 Hz, computes a 1024-point FFT via `esp-dsp`, extracts an 18-element harmonic feature vector, compares it to a stored healthy baseline via z-score, signals status (LED + MQTT), and proves the signal-processing/diagnostic core correct with host-runnable unit tests.

**Architecture:** A **portable C core** (`dsp_core`, `features`, `diagnostic`, `baseline_blob`, `telemetry_json`) depends only on the C standard library and operates on plain float arrays — so it compiles and is unit-tested on the host (macOS/Linux) with a reference FFT. **Platform modules** (`adxl345`, `acquisition`, `dsp_pipeline`, `wifi`, `telemetry`, `main`) are ESP-IDF-specific, compile-verified, and validated during hardware bring-up. The FFT sits behind a one-function boundary: `esp-dsp` on target, a radix-2 reference FFT in host tests.

**Tech Stack:** ESP-IDF 5.x, `esp-dsp` component, FreeRTOS, ADXL345 over SPI-DMA, MQTT (`esp-mqtt`), NVS; host tests in plain C with a Makefile + minimal assert harness.

---

## File Structure

```
firmware/
  CMakeLists.txt              # ESP-IDF top-level
  sdkconfig.defaults          # default config (PSRAM off, etc.)
  main/
    CMakeLists.txt            # component registration + esp-dsp dep
    idf_component.yml         # managed dep: espressif/esp-dsp
    config.h                  # pins, ODR, N, thresholds, harmonics
    dsp_core.c / dsp_core.h         # PORTABLE: hann, dc removal, magnitude
    features.c / features.h         # PORTABLE: spectrum -> 18 features
    diagnostic.c / diagnostic.h     # PORTABLE: baseline accumulate, z-score, status
    baseline_blob.c / baseline_blob.h # PORTABLE: serialize/deserialize baseline
    telemetry_json.c / telemetry_json.h # PORTABLE: build JSON payloads
    adxl345.c / adxl345.h           # TARGET: SPI driver + FIFO
    acquisition.c / acquisition.h   # TARGET: IRQ + ring buffer
    dsp_pipeline.c / dsp_pipeline.h # TARGET: esp-dsp FFT wiring
    baseline_store.c / baseline_store.h # TARGET: NVS persistence
    wifi.c / wifi.h                 # TARGET: STA connect
    telemetry.c / telemetry.h       # TARGET: MQTT publish
    main.c                          # TARGET: task orchestration + LED
test/
  Makefile                  # builds + runs host tests with system cc
  test_assert.h             # tiny assert macros + main runner pattern
  ref_fft.c / ref_fft.h     # radix-2 reference FFT (TEST ONLY)
  test_dsp_core.c
  test_features.c
  test_diagnostic.c
  test_baseline_blob.c
  test_telemetry_json.c
tools/
  serial_plot.py            # host spectrum visualizer + learn trigger
```

**Portability rule:** files in `main/` listed as PORTABLE include only `<stdint.h>`,
`<stddef.h>`, `<math.h>`, `<string.h>` — never `esp_*`. Host tests `#include` these
`.c`/`.h` directly from `../firmware/main/`.

---

## Conventions

- `FS = 1600.0f` Hz, `N = 1024`, `NBINS = N/2 = 512`, `BIN_HZ = FS/N = 1.5625`.
- Harmonics: `f_k = 50*(k+1)` Hz for `k = 0..15` → 50..800 Hz. Bin of harmonic k:
  `round(f_k / BIN_HZ)`; window ±2 bins.
- Feature vector index map: `feat[0..15]=H`, `feat[16]=rms`, `feat[17]=nonharm`.
  `NFEAT = 18`.
- Thresholds: `K_WARN = 3.0f`, `K_ALARM = 6.0f`, `EPS_SIGMA = 1e-6f`.
- Status enum: `STATUS_OK=0, STATUS_WARN=1, STATUS_ALARM=2`.

---

## Task 0: Host test harness + reference FFT

**Files:**
- Create: `test/Makefile`
- Create: `test/test_assert.h`
- Create: `test/ref_fft.h`
- Create: `test/ref_fft.c`

- [ ] **Step 1: Write `test/test_assert.h`**

```c
#ifndef TEST_ASSERT_H
#define TEST_ASSERT_H
#include <stdio.h>
#include <math.h>
static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { \
  g_failures++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while(0)
#define CHECK_NEAR(a,b,tol) do { g_checks++; double _d=fabs((double)(a)-(double)(b)); \
  if (_d > (tol)) { g_failures++; \
  printf("  FAIL %s:%d: |%g - %g|=%g > %g\n", __FILE__, __LINE__, (double)(a),(double)(b),_d,(double)(tol)); } } while(0)
#define RUN(test) do { printf("RUN  %s\n", #test); test(); } while(0)
#define TEST_MAIN_END() do { \
  printf("\n%d checks, %d failures\n", g_checks, g_failures); \
  return g_failures ? 1 : 0; } while(0)
#endif
```

- [ ] **Step 2: Write `test/ref_fft.h`**

```c
#ifndef REF_FFT_H
#define REF_FFT_H
// In-place iterative radix-2 FFT. n must be a power of 2.
// re/im are length-n arrays; transforms in place (forward, no scaling).
void ref_fft(float *re, float *im, int n);
#endif
```

- [ ] **Step 3: Write `test/ref_fft.c`**

```c
#include "ref_fft.h"
#include <math.h>
void ref_fft(float *re, float *im, int n) {
    // bit reversal
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t; t=re[i];re[i]=re[j];re[j]=t; t=im[i];im[i]=im[j];im[j]=t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        double ang = -2.0 * M_PI / len;
        float wr = (float)cos(ang), wi = (float)sin(ang);
        for (int i = 0; i < n; i += len) {
            float cr = 1.0f, ci = 0.0f;
            for (int k = 0; k < len/2; k++) {
                float ur = re[i+k],            ui = im[i+k];
                float vr = re[i+k+len/2]*cr - im[i+k+len/2]*ci;
                float vi = re[i+k+len/2]*ci + im[i+k+len/2]*cr;
                re[i+k]=ur+vr; im[i+k]=ui+vi;
                re[i+k+len/2]=ur-vr; im[i+k+len/2]=ui-vi;
                float ncr = cr*wr - ci*wi; ci = cr*wi + ci*wr; cr = ncr;
            }
        }
    }
}
```

- [ ] **Step 4: Write `test/Makefile`**

```make
CC ?= cc
CFLAGS = -std=c11 -O2 -Wall -Wextra -I../firmware/main -I.
LDLIBS = -lm
SRC = ../firmware/main
TESTS = test_dsp_core test_features test_diagnostic test_baseline_blob test_telemetry_json

all: $(TESTS) run

test_dsp_core: test_dsp_core.c ref_fft.c $(SRC)/dsp_core.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_features: test_features.c ref_fft.c $(SRC)/dsp_core.c $(SRC)/features.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_diagnostic: test_diagnostic.c $(SRC)/diagnostic.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_baseline_blob: test_baseline_blob.c $(SRC)/baseline_blob.c $(SRC)/diagnostic.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_telemetry_json: test_telemetry_json.c $(SRC)/telemetry_json.c $(SRC)/diagnostic.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

run: $(TESTS)
	@set -e; for t in $(TESTS); do echo "== $$t =="; ./$$t; done

clean:
	rm -f $(TESTS)
.PHONY: all run clean
```

- [ ] **Step 5: Commit**

```bash
git add test/Makefile test/test_assert.h test/ref_fft.c test/ref_fft.h
git commit -m "test: add host test harness and reference FFT"
```

---

## Task 1: `dsp_core` (portable) — DC removal, Hann window, magnitude

**Files:**
- Create: `firmware/main/dsp_core.h`, `firmware/main/dsp_core.c`
- Test: `test/test_dsp_core.c`

- [ ] **Step 1: Write `firmware/main/dsp_core.h`**

```c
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
```

- [ ] **Step 2: Write failing test `test/test_dsp_core.c`**

```c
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
```

- [ ] **Step 3: Run to verify it fails**

Run: `cd test && make test_dsp_core`
Expected: link error (undefined `dsp_*`) — i.e. FAIL.

- [ ] **Step 4: Implement `firmware/main/dsp_core.c`**

```c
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
```

- [ ] **Step 5: Run to verify pass**

Run: `cd test && make test_dsp_core`
Expected: `3 ... 0 failures` and exit 0.

- [ ] **Step 6: Commit**

```bash
git add firmware/main/dsp_core.c firmware/main/dsp_core.h test/test_dsp_core.c
git commit -m "feat(dsp): portable DC removal, Hann window, amplitude spectrum"
```

---

## Task 2: `features` (portable) — spectrum → 18-element vector

**Files:**
- Create: `firmware/main/features.h`, `firmware/main/features.c`
- Test: `test/test_features.c`

- [ ] **Step 1: Write `firmware/main/features.h`**

```c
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
```

- [ ] **Step 2: Write failing test `test/test_features.c`**

```c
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
```

- [ ] **Step 3: Run to verify it fails**

Run: `cd test && make test_features`
Expected: link error (undefined `features_*`) — FAIL.

- [ ] **Step 4: Implement `firmware/main/features.c`**

```c
#include "features.h"
#include <math.h>

const char *FEATURE_NAMES[NFEAT] = {
  "h50","h100","h150","h200","h250","h300","h350","h400",
  "h450","h500","h550","h600","h650","h700","h750","h800",
  "rms","nonharm"
};

void features_extract(const float *mag, size_t nbins, float bin_hz, float *feat) {
    const int WIN = 2; // +/- bins summed per harmonic
    char is_harm_bin[1024]; // nbins <= 512 in practice; guard below
    for (size_t i=0;i<=nbins && i<1024;i++) is_harm_bin[i]=0;

    for (int k=0;k<NHARM;k++) {
        float fk = 50.0f*(float)(k+1);
        int center = (int)lroundf(fk / bin_hz);
        float acc = 0;
        for (int b=center-WIN;b<=center+WIN;b++) {
            if (b<0 || (size_t)b>nbins) continue;
            float v = mag[b]; acc += v*v;       // sum power, report amplitude
            if ((size_t)b < 1024) is_harm_bin[b]=1;
        }
        feat[k] = sqrtf(acc);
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
```

- [ ] **Step 5: Run to verify pass**

Run: `cd test && make test_features`
Expected: `0 failures`, exit 0.

- [ ] **Step 6: Commit**

```bash
git add firmware/main/features.c firmware/main/features.h test/test_features.c
git commit -m "feat(features): 18-element harmonic feature vector from spectrum"
```

---

## Task 3: `diagnostic` (portable) — baseline accumulate, z-score, status

**Files:**
- Create: `firmware/main/diagnostic.h`, `firmware/main/diagnostic.c`
- Test: `test/test_diagnostic.c`

- [ ] **Step 1: Write `firmware/main/diagnostic.h`**

```c
#ifndef DIAGNOSTIC_H
#define DIAGNOSTIC_H
#include <stdint.h>
#include "features.h"
typedef enum { STATUS_OK=0, STATUS_WARN=1, STATUS_ALARM=2 } diag_status_t;

typedef struct {          // persisted baseline
    float mu[NFEAT];
    float sigma[NFEAT];
    uint32_t frame_count;
} baseline_t;

typedef struct {          // online accumulator (Welford)
    double mean[NFEAT];
    double m2[NFEAT];
    uint32_t count;
} baseline_acc_t;

typedef struct {
    diag_status_t status;
    float score;          // max |z|
    int   top_idx[3];     // indices of top-3 |z| contributors
    float top_z[3];
    float z[NFEAT];
} diag_result_t;

void baseline_acc_init(baseline_acc_t *a);
void baseline_acc_add(baseline_acc_t *a, const float *feat);
void baseline_acc_finalize(const baseline_acc_t *a, baseline_t *out);

// Compute z-scores + status. k_warn/k_alarm are |z| thresholds.
void diagnostic_eval(const baseline_t *base, const float *feat,
                     float k_warn, float k_alarm, diag_result_t *res);
#endif
```

- [ ] **Step 2: Write failing test `test/test_diagnostic.c`**

```c
#include "test_assert.h"
#include "diagnostic.h"
#include <math.h>

static void test_baseline_mean_std(void){
    baseline_acc_t a; baseline_acc_init(&a);
    float f1[NFEAT]={0}, f2[NFEAT]={0};
    f1[1]=1.0f; f2[1]=3.0f;            // h100: values 1 and 3 -> mean 2, std 1 (population)
    baseline_acc_add(&a,f1); baseline_acc_add(&a,f2);
    baseline_t b; baseline_acc_finalize(&a,&b);
    CHECK_NEAR(b.mu[1],2.0f,1e-5); CHECK_NEAR(b.sigma[1],1.0f,1e-5);
    CHECK_EQ_OK: CHECK(b.frame_count==2);
}

static void test_alarm_on_inflated_harmonic(void){
    baseline_t b={0};
    for(int i=0;i<NFEAT;i++){ b.mu[i]=1.0f; b.sigma[i]=0.1f; }
    float f[NFEAT]; for(int i=0;i<NFEAT;i++) f[i]=1.0f;
    f[5]=2.0f; // h300: (2-1)/0.1 = 10 sigma
    diag_result_t r; diagnostic_eval(&b,f,3.0f,6.0f,&r);
    CHECK(r.status==STATUS_ALARM);
    CHECK_NEAR(r.score,10.0f,1e-4);
    CHECK(r.top_idx[0]==5);
}

static void test_ok_within_band(void){
    baseline_t b={0};
    for(int i=0;i<NFEAT;i++){ b.mu[i]=1.0f; b.sigma[i]=0.1f; }
    float f[NFEAT]; for(int i=0;i<NFEAT;i++) f[i]=1.05f; // 0.5 sigma
    diag_result_t r; diagnostic_eval(&b,f,3.0f,6.0f,&r);
    CHECK(r.status==STATUS_OK);
}

int main(void){ RUN(test_baseline_mean_std); RUN(test_alarm_on_inflated_harmonic); RUN(test_ok_within_band); TEST_MAIN_END(); }
```

Note: remove the stray `CHECK_EQ_OK:` label when implementing — replaced by a plain
`CHECK(b.frame_count==2);` (kept here to flag the intent).

- [ ] **Step 3: Run to verify it fails**

Run: `cd test && make test_diagnostic`
Expected: compile/link error — FAIL. (Also fix the `CHECK_EQ_OK:` line to just `CHECK(b.frame_count==2);`.)

- [ ] **Step 4: Implement `firmware/main/diagnostic.c`**

```c
#include "diagnostic.h"
#include <math.h>
#include <string.h>

void baseline_acc_init(baseline_acc_t *a){ memset(a,0,sizeof(*a)); }

void baseline_acc_add(baseline_acc_t *a, const float *feat){
    a->count++;
    for(int i=0;i<NFEAT;i++){
        double d = feat[i] - a->mean[i];
        a->mean[i] += d / (double)a->count;
        a->m2[i]   += d * (feat[i] - a->mean[i]);
    }
}

void baseline_acc_finalize(const baseline_acc_t *a, baseline_t *out){
    out->frame_count = a->count;
    for(int i=0;i<NFEAT;i++){
        out->mu[i] = (float)a->mean[i];
        double var = a->count>0 ? a->m2[i]/(double)a->count : 0.0; // population
        out->sigma[i] = (float)sqrt(var);
    }
}

void diagnostic_eval(const baseline_t *base, const float *feat,
                     float k_warn, float k_alarm, diag_result_t *res){
    const float EPS = 1e-6f;
    res->score = 0;
    for(int i=0;i<NFEAT;i++){
        float s = base->sigma[i] < EPS ? EPS : base->sigma[i];
        float z = (feat[i]-base->mu[i])/s;
        res->z[i] = z;
        float az = fabsf(z);
        if (az > res->score) res->score = az;
    }
    // top-3 by |z|
    for(int t=0;t<3;t++){ res->top_idx[t]=-1; res->top_z[t]=0; }
    for(int i=0;i<NFEAT;i++){
        float az = fabsf(res->z[i]);
        for(int t=0;t<3;t++){
            if (az > fabsf(res->top_z[t])){
                for(int s=2;s>t;s--){ res->top_z[s]=res->top_z[s-1]; res->top_idx[s]=res->top_idx[s-1]; }
                res->top_z[t]=res->z[i]; res->top_idx[t]=i; break;
            }
        }
    }
    res->status = res->score>=k_alarm ? STATUS_ALARM
                : res->score>=k_warn  ? STATUS_WARN : STATUS_OK;
}
```

- [ ] **Step 5: Run to verify pass**

Run: `cd test && make test_diagnostic`
Expected: `0 failures`, exit 0.

- [ ] **Step 6: Commit**

```bash
git add firmware/main/diagnostic.c firmware/main/diagnostic.h test/test_diagnostic.c
git commit -m "feat(diagnostic): Welford baseline, z-score eval, status + top-3"
```

---

## Task 4: `baseline_blob` (portable) — serialize/deserialize for NVS

**Files:**
- Create: `firmware/main/baseline_blob.h`, `firmware/main/baseline_blob.c`
- Test: `test/test_baseline_blob.c`

- [ ] **Step 1: Write `firmware/main/baseline_blob.h`**

```c
#ifndef BASELINE_BLOB_H
#define BASELINE_BLOB_H
#include <stdint.h>
#include <stddef.h>
#include "diagnostic.h"
#define BASELINE_MAGIC 0x56494231u /* "VIB1" */
typedef struct {
    uint32_t magic;
    uint32_t version;     // 1
    uint32_t sample_rate; // 1600
    uint32_t fft_size;    // 1024
    baseline_t base;
} baseline_record_t;
// Serialize record into buf (size>=sizeof(baseline_record_t)). Returns bytes written or 0.
size_t baseline_blob_pack(const baseline_record_t *rec, uint8_t *buf, size_t cap);
// Parse buf into rec. Returns 1 on success (magic+version+size ok), 0 otherwise.
int    baseline_blob_unpack(const uint8_t *buf, size_t len, baseline_record_t *rec);
#endif
```

- [ ] **Step 2: Write failing test `test/test_baseline_blob.c`**

```c
#include "test_assert.h"
#include "baseline_blob.h"
#include <string.h>

static void test_roundtrip(void){
    baseline_record_t in={0};
    in.magic=BASELINE_MAGIC; in.version=1; in.sample_rate=1600; in.fft_size=1024;
    in.base.frame_count=64;
    for(int i=0;i<NFEAT;i++){ in.base.mu[i]=i*0.5f; in.base.sigma[i]=0.1f+i*0.01f; }
    uint8_t buf[512]; size_t n = baseline_blob_pack(&in,buf,sizeof(buf));
    CHECK(n==sizeof(baseline_record_t));
    baseline_record_t out={0};
    CHECK(baseline_blob_unpack(buf,n,&out)==1);
    CHECK(out.sample_rate==1600);
    CHECK_NEAR(out.base.mu[3],1.5f,1e-6);
    CHECK_NEAR(out.base.sigma[0],0.1f,1e-6);
}

static void test_reject_bad_magic(void){
    uint8_t buf[512]={0};
    baseline_record_t out;
    CHECK(baseline_blob_unpack(buf,sizeof(buf),&out)==0);
}

int main(void){ RUN(test_roundtrip); RUN(test_reject_bad_magic); TEST_MAIN_END(); }
```

- [ ] **Step 3: Run to verify fail**

Run: `cd test && make test_baseline_blob`
Expected: link error — FAIL.

- [ ] **Step 4: Implement `firmware/main/baseline_blob.c`**

```c
#include "baseline_blob.h"
#include <string.h>
// POD struct, fixed layout on a single MCU/host -> memcpy is sufficient.
size_t baseline_blob_pack(const baseline_record_t *rec, uint8_t *buf, size_t cap){
    if (cap < sizeof(*rec)) return 0;
    memcpy(buf, rec, sizeof(*rec));
    return sizeof(*rec);
}
int baseline_blob_unpack(const uint8_t *buf, size_t len, baseline_record_t *rec){
    if (len < sizeof(*rec)) return 0;
    memcpy(rec, buf, sizeof(*rec));
    if (rec->magic != BASELINE_MAGIC || rec->version != 1) return 0;
    return 1;
}
```

- [ ] **Step 5: Run to verify pass**

Run: `cd test && make test_baseline_blob`
Expected: `0 failures`.

- [ ] **Step 6: Commit**

```bash
git add firmware/main/baseline_blob.c firmware/main/baseline_blob.h test/test_baseline_blob.c
git commit -m "feat(baseline): packed record serialization for NVS"
```

---

## Task 5: `telemetry_json` (portable) — build MQTT payloads

**Files:**
- Create: `firmware/main/telemetry_json.h`, `firmware/main/telemetry_json.c`
- Test: `test/test_telemetry_json.c`

- [ ] **Step 1: Write `firmware/main/telemetry_json.h`**

```c
#ifndef TELEMETRY_JSON_H
#define TELEMETRY_JSON_H
#include <stddef.h>
#include "diagnostic.h"
#include "features.h"
// Build telemetry JSON into out (cap bytes). Returns length (excl NUL) or 0 on overflow.
size_t telemetry_json_build(char *out, size_t cap,
                            const char *device_id, const char *fw,
                            uint64_t ts_ms, int sample_rate, int fft_size,
                            const char *axis, const float *feat,
                            const diag_result_t *r);
#endif
```

- [ ] **Step 2: Write failing test `test/test_telemetry_json.c`**

```c
#include "test_assert.h"
#include "telemetry_json.h"
#include <string.h>
#include <stdio.h>

static void test_contains_fields(void){
    baseline_t b={0}; for(int i=0;i<NFEAT;i++){b.mu[i]=1;b.sigma[i]=0.1f;}
    float f[NFEAT]; for(int i=0;i<NFEAT;i++) f[i]=1.0f; f[1]=1.3f;
    diag_result_t r; diagnostic_eval(&b,f,3.0f,6.0f,&r);
    char buf[2048];
    size_t n = telemetry_json_build(buf,sizeof(buf),"txfmr-001","1.0.0",
                                    1717000000000ULL,1600,1024,"z",f,&r);
    CHECK(n>0);
    CHECK(strstr(buf,"\"device_id\":\"txfmr-001\"")!=NULL);
    CHECK(strstr(buf,"\"status\":\"WARN\"")!=NULL); // 3 sigma -> WARN
    CHECK(strstr(buf,"\"sample_rate\":1600")!=NULL);
    CHECK(strstr(buf,"\"h\":[")!=NULL);
}

static void test_overflow_returns_zero(void){
    baseline_t b={0}; for(int i=0;i<NFEAT;i++){b.mu[i]=1;b.sigma[i]=0.1f;}
    float f[NFEAT]={0}; diag_result_t r; diagnostic_eval(&b,f,3.0f,6.0f,&r);
    char small[16];
    CHECK(telemetry_json_build(small,sizeof(small),"d","1",0,1600,1024,"z",f,&r)==0);
}

int main(void){ RUN(test_contains_fields); RUN(test_overflow_returns_zero); TEST_MAIN_END(); }
```

- [ ] **Step 3: Run to verify fail**

Run: `cd test && make test_telemetry_json`
Expected: link error — FAIL.

- [ ] **Step 4: Implement `firmware/main/telemetry_json.c`**

```c
#include "telemetry_json.h"
#include <stdio.h>
#include <string.h>

static const char *status_str(diag_status_t s){
    return s==STATUS_ALARM?"ALARM":s==STATUS_WARN?"WARN":"OK";
}

size_t telemetry_json_build(char *out, size_t cap,
                            const char *device_id, const char *fw,
                            uint64_t ts_ms, int sample_rate, int fft_size,
                            const char *axis, const float *feat,
                            const diag_result_t *r){
    int n = snprintf(out, cap,
        "{\"schema\":1,\"device_id\":\"%s\",\"ts\":%llu,\"fw\":\"%s\","
        "\"sample_rate\":%d,\"fft_size\":%d,\"axis\":\"%s\","
        "\"status\":\"%s\",\"score\":%.3f,"
        "\"features\":{\"rms\":%.5f,\"nonharm\":%.5f,\"h\":[",
        device_id,(unsigned long long)ts_ms,fw,sample_rate,fft_size,axis,
        status_str(r->status), r->score, feat[16], feat[17]);
    if (n<0 || (size_t)n>=cap) return 0;
    size_t off=(size_t)n;
    for(int i=0;i<NHARM;i++){
        int w = snprintf(out+off, cap-off, "%s%.5f", i?",":"", feat[i]);
        if (w<0 || (size_t)w>=cap-off) return 0; off+=(size_t)w;
    }
    int w = snprintf(out+off, cap-off, "]},\"top\":[");
    if (w<0 || (size_t)w>=cap-off) return 0; off+=(size_t)w;
    int first=1;
    for(int t=0;t<3;t++){
        if (r->top_idx[t]<0) continue;
        w = snprintf(out+off, cap-off, "%s{\"name\":\"%s\",\"z\":%.3f}",
                     first?"":",", FEATURE_NAMES[r->top_idx[t]], r->top_z[t]);
        if (w<0 || (size_t)w>=cap-off) return 0; off+=(size_t)w; first=0;
    }
    w = snprintf(out+off, cap-off, "]}");
    if (w<0 || (size_t)w>=cap-off) return 0; off+=(size_t)w;
    return off;
}
```

- [ ] **Step 5: Run to verify pass**

Run: `cd test && make test_telemetry_json`
Expected: `0 failures`.

- [ ] **Step 6: Commit**

```bash
git add firmware/main/telemetry_json.c firmware/main/telemetry_json.h test/test_telemetry_json.c
git commit -m "feat(telemetry): portable JSON payload builder"
```

---

## Task 6: ESP-IDF project scaffolding

**Files:**
- Create: `firmware/CMakeLists.txt`, `firmware/sdkconfig.defaults`
- Create: `firmware/main/CMakeLists.txt`, `firmware/main/idf_component.yml`
- Create: `firmware/main/config.h`

- [ ] **Step 1: `firmware/CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(vibration_signature)
```

- [ ] **Step 2: `firmware/sdkconfig.defaults`**

```
CONFIG_FREERTOS_HZ=1000
CONFIG_ESP_MAIN_TASK_STACK_SIZE=6144
CONFIG_COMPILER_OPTIMIZATION_PERF=y
```

- [ ] **Step 3: `firmware/main/idf_component.yml`**

```yaml
dependencies:
  espressif/esp-dsp: "^1.4.0"
  idf: ">=5.0"
```

- [ ] **Step 4: `firmware/main/CMakeLists.txt`**

```cmake
idf_component_register(
  SRCS "main.c" "adxl345.c" "acquisition.c" "dsp_pipeline.c"
       "dsp_core.c" "features.c" "diagnostic.c"
       "baseline_blob.c" "baseline_store.c"
       "wifi.c" "telemetry.c" "telemetry_json.c"
  INCLUDE_DIRS "."
  REQUIRES driver esp_wifi mqtt nvs_flash esp_timer esp-dsp)
```

- [ ] **Step 5: `firmware/main/config.h`**

```c
#ifndef CONFIG_H
#define CONFIG_H
#define FW_VERSION   "1.0.0"
#define DEVICE_ID    "txfmr-001"
// Sampling / DSP
#define SAMPLE_RATE_HZ   1600
#define FFT_SIZE         1024
#define FFT_BINS         (FFT_SIZE/2)
#define BIN_HZ           ((float)SAMPLE_RATE_HZ/(float)FFT_SIZE)
#define PRIMARY_AXIS     'z'
// Diagnostic thresholds
#define K_WARN   3.0f
#define K_ALARM  6.0f
#define BASELINE_FRAMES  64
// SPI pins (adjust to wiring)
#define PIN_SPI_MOSI  11
#define PIN_SPI_MISO  13
#define PIN_SPI_SCLK  12
#define PIN_SPI_CS    10
#define PIN_ADXL_INT1 4
#define PIN_LED       48   // on-board WS2812 on many S3 devkits
// Networking (override via menuconfig or NVS in production)
#define WIFI_SSID     "your-ssid"
#define WIFI_PASS     "your-pass"
#define MQTT_URI      "mqtt://192.168.1.10:1883"
#endif
```

- [ ] **Step 6: Commit**

```bash
git add firmware/CMakeLists.txt firmware/sdkconfig.defaults firmware/main/CMakeLists.txt firmware/main/idf_component.yml firmware/main/config.h
git commit -m "build(firmware): ESP-IDF scaffold + esp-dsp dependency + config"
```

---

## Task 7: `adxl345` SPI driver (target; compile-verified)

**Files:** Create `firmware/main/adxl345.h`, `firmware/main/adxl345.c`

Key interface (full code written during implementation; verified by `idf.py build`):

```c
// adxl345.h
esp_err_t adxl345_init(spi_host_device_t host); // 4-wire SPI, ±4g, FULL_RES, ODR 1600Hz, FIFO stream wm=24, INT1=watermark
int       adxl345_read_fifo(int16_t (*xyz)[3], int max_samples); // burst-read available FIFO entries
```

Notes: register writes — `BW_RATE=0x0F` (1600 Hz), `DATA_FORMAT=0x0B` (FULL_RES,±16g)
or `0x09` (±4g FULL_RES), `FIFO_CTL=0x98` (stream, watermark=24), `INT_ENABLE`
watermark, `POWER_CTL=0x08` (measure). Read `FIFO_STATUS` for entries.
**Bring-up check:** read `DEVID` (0xE5) over SPI before configuring.

- [ ] Implement, then `idf.py build`. Commit `feat(adxl345): SPI driver + FIFO config`.

---

## Task 8: `acquisition` — IRQ + ring buffer (target)

**Files:** Create `firmware/main/acquisition.h`, `firmware/main/acquisition.c`

```c
// acquisition.h
void acquisition_start(void); // installs GPIO ISR on PIN_ADXL_INT1, creates acq_task
// dsp_pipeline pulls frames via:
int  acquisition_get_frame(float *dst, int n); // blocks until n primary-axis samples ready
```

ISR gives a semaphore; `acq_task` burst-reads FIFO, converts the primary axis to
float g (`LSB*0.0039f`), writes to a ring buffer. Commit `feat(acq): IRQ-driven
FIFO ring buffer`.

---

## Task 9: `dsp_pipeline` — esp-dsp FFT wiring (target)

**Files:** Create `firmware/main/dsp_pipeline.h`, `firmware/main/dsp_pipeline.c`

```c
// dsp_pipeline.h
void dsp_pipeline_init(void);  // dsps_fft2r_init_fc32, precompute Hann via dsp_hann()
// Process one frame: window+FFT (esp-dsp) -> mag[] -> features_extract()
void dsp_pipeline_process(const float *frame, float *mag, float *feat);
```

Uses `dsps_fft2r_fc32` on an interleaved complex buffer, `dsps_bit_rev_fc32`,
`dsps_cplx2real_fc32`; then reuse **portable** `dsp_magnitude()` + `features_extract()`
so the math matches the host tests. Commit `feat(dsp): esp-dsp FFT pipeline`.

---

## Task 10: `baseline_store` (NVS), `wifi`, `telemetry` (MQTT) (target)

**Files:** Create `baseline_store.{c,h}`, `wifi.{c,h}`, `telemetry.{c,h}`

- `baseline_store_save(const baseline_record_t*)` / `_load(...)` via NVS blob using
  `baseline_blob_pack/unpack`.
- `wifi_connect()` — standard `esp_wifi` STA bring-up.
- `telemetry_init()` / `telemetry_publish(topic_suffix, payload)` via `esp-mqtt`;
  builds payloads with portable `telemetry_json_build()`.

Commit `feat: NVS baseline store + wifi + mqtt telemetry`.

---

## Task 11: `main.c` orchestration + LED, and `tools/serial_plot.py`

**Files:** Create `firmware/main/main.c`, `tools/serial_plot.py`

`main.c`: init NVS/SPI/ADXL/wifi/mqtt/dsp; create `dsp_task` (loop:
`acquisition_get_frame` → `dsp_pipeline_process` → `diagnostic_eval` → set LED →
`telemetry_publish`) and `net_task` (command handling: `learn` builds a baseline
from `BASELINE_FRAMES` frames and saves it). LED: green/amber/red per status.

`tools/serial_plot.py`: pyserial reader + matplotlib live plot of the spectrum dump,
harmonic-bin markers, and a key to trigger `learn`.

- [ ] `idf.py build` succeeds; commit `feat: app orchestration + serial visualizer`.

---

## Self-Review

- **Spec coverage:** acquisition (T6-8), FFT (T9), features (T2), baseline+diagnostic
  (T3), NVS (T4,T10), telemetry/contract (T5,T10), LED (T11), host tests (T0-5),
  visualizer (T11). All §3 items mapped. ✓
- **Placeholders:** target tasks T6-11 specify interfaces + key register/API details;
  full bodies written at implementation (can't be unit-tested off-hardware anyway).
  Portable tasks T0-5 have complete code + tests. ✓
- **Type consistency:** `baseline_t`, `diag_result_t`, `NFEAT=18`, `NHARM=16`,
  `FEATURE_NAMES`, `baseline_record_t` used consistently across tasks. ✓

## Execution note

Portable core (Tasks 0–5) is fully TDD-verifiable in this environment. Target tasks
(6–11) are compile-verified with `idf.py build` and validated on hardware during
bring-up.
