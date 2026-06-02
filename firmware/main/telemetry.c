#include "telemetry.h"
#include "config.h"
#include "mqtt_client.h"
#include "esp_log.h"

static const char *TAG = "mqtt";
static esp_mqtt_client_handle_t s_client;
static volatile bool s_connected;
static telemetry_cmd_cb_t s_cmd_cb;

static void mqtt_event_handler(void *args, esp_event_base_t base,
                               int32_t event_id, void *event_data) {
    (void)args; (void)base;
    esp_mqtt_event_handle_t e = (esp_mqtt_event_handle_t)event_data;
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        s_connected = true;
        esp_mqtt_client_subscribe(s_client, TOPIC_CMD, 1);
        ESP_LOGI(TAG, "connected, subscribed to %s", TOPIC_CMD);
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_connected = false;
        ESP_LOGW(TAG, "disconnected");
        break;
    case MQTT_EVENT_DATA:
        if (s_cmd_cb && e->data_len > 0) s_cmd_cb(e->data, e->data_len);
        break;
    default:
        break;
    }
}

void telemetry_init(telemetry_cmd_cb_t cmd_cb) {
    s_cmd_cb = cmd_cb;
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = MQTT_URI,
    };
    s_client = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_client);
}

bool telemetry_connected(void) { return s_connected; }

int telemetry_publish(const char *topic, const char *payload, int len) {
    if (!s_connected) return -1;
    return esp_mqtt_client_publish(s_client, topic, payload, len, 1, 0);
}
