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
