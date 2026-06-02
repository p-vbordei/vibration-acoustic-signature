#ifndef TELEMETRY_H
#define TELEMETRY_H
#include <stdbool.h>

// Callback invoked when a command arrives on TOPIC_CMD (payload, e.g. "learn").
typedef void (*telemetry_cmd_cb_t)(const char *cmd, int len);

// Start the MQTT client (connects to MQTT_URI, subscribes to TOPIC_CMD).
void telemetry_init(telemetry_cmd_cb_t cmd_cb);

// True once the broker connection is established.
bool telemetry_connected(void);

// Publish a payload to an absolute topic. QoS 1, no retain. Returns msg id or -1.
int  telemetry_publish(const char *topic, const char *payload, int len);

#endif
