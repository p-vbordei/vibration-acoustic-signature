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
