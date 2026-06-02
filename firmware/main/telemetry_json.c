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
