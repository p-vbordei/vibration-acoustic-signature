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
