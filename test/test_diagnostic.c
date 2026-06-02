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
    CHECK(b.frame_count==2);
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
