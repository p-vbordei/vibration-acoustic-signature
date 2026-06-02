#include "test_assert.h"
#include "telemetry_json.h"
#include <string.h>
#include <stdio.h>

static void test_contains_fields(void){
    baseline_t b={0}; for(int i=0;i<NFEAT;i++){b.mu[i]=1;b.sigma[i]=0.1f;}
    float f[NFEAT]; for(int i=0;i<NFEAT;i++) f[i]=1.0f; f[1]=1.4f;
    diag_result_t r; diagnostic_eval(&b,f,3.0f,6.0f,&r);
    char buf[2048];
    size_t n = telemetry_json_build(buf,sizeof(buf),"txfmr-001","1.0.0",
                                    1717000000000ULL,1600,1024,"z",f,&r);
    CHECK(n>0);
    CHECK(strstr(buf,"\"device_id\":\"txfmr-001\"")!=NULL);
    CHECK(strstr(buf,"\"status\":\"WARN\"")!=NULL); // ~4 sigma -> WARN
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
