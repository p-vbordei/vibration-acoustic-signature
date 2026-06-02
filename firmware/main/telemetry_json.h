#ifndef TELEMETRY_JSON_H
#define TELEMETRY_JSON_H
#include <stddef.h>
#include <stdint.h>
#include "diagnostic.h"
#include "features.h"
// Build telemetry JSON into out (cap bytes). Returns length (excl NUL) or 0 on overflow.
size_t telemetry_json_build(char *out, size_t cap,
                            const char *device_id, const char *fw,
                            uint64_t ts_ms, int sample_rate, int fft_size,
                            const char *axis, const float *feat,
                            const diag_result_t *r);
#endif
