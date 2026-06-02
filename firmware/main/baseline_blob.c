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
