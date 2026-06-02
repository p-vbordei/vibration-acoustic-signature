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
