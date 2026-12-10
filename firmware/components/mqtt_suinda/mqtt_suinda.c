#include "mqtt_suinda.h"
#include "mqtt_config.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "mqtt_client.h"

static const char *TAG = "mqtt_suinda";

#define TOPIC_EVENTO "suinda3/" DEVICE_ID "/evento"
#define TOPIC_ESTADO "suinda3/" DEVICE_ID "/estado"

static esp_mqtt_client_handle_t s_client = NULL;
static volatile bool s_conectado = false;
static bool s_mqtt_iniciado = false;

static int64_t ahora_ms(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    if (tv.tv_sec < 1700000000) {
        return 0;   // hora aún no sincronizada por NTP
    }
    return (int64_t)tv.tv_sec * 1000LL + tv.tv_usec / 1000;
}

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi desconectado, reintentando...");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "WiFi conectado, iniciando MQTT");
        if (!s_mqtt_iniciado) {
            esp_mqtt_client_start(s_client);   // desde acá reconecta solo
            s_mqtt_iniciado = true;
        }
    }
}

static void mqtt_event_handler(void *args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Conectado al broker");
        s_conectado = true;
        esp_mqtt_client_publish(s_client, TOPIC_ESTADO, "online", 0, 1, 1);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "Desconectado del broker");
        s_conectado = false;
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "Error MQTT");
        break;
    default:
        break;
    }
}

esp_err_t mqtt_suinda_iniciar(void)
{
    // NVS (lo necesita el WiFi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    // Hora por NTP (para el timestamp de los eventos)
    esp_sntp_config_t sntp_cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    ESP_ERROR_CHECK(esp_netif_sntp_init(&sntp_cfg));

    // Cliente MQTT (se crea ahora, se inicia al obtener IP)
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_URI,
        .credentials.client_id = DEVICE_ID,
        .session.keepalive = 30,
        .session.last_will = {
            .topic = TOPIC_ESTADO,
            .msg = "offline",
            .msg_len = 7,
            .qos = 1,
            .retain = 1,
        },
        .network.reconnect_timeout_ms = 3000,
    };
    s_client = esp_mqtt_client_init(&mqtt_cfg);
    if (s_client == NULL) {
        return ESP_FAIL;
    }
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));

    // WiFi
    wifi_init_config_t wifi_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wifi_cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));

    wifi_config_t sta = { 0 };
    strncpy((char *)sta.sta.ssid, WIFI_SSID, sizeof(sta.sta.ssid) - 1);
    strncpy((char *)sta.sta.password, WIFI_PASS, sizeof(sta.sta.password) - 1);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    ESP_ERROR_CHECK(esp_wifi_start());

    return ESP_OK;
}

bool mqtt_suinda_publicar_evento(const evento_acustico_t *e)
{
    if (!s_conectado || e == NULL) {
        return false;
    }

    char buf[256];
    int n = snprintf(buf, sizeof(buf),
        "{\"ts_ms\":%lld,\"azimut_deg\":%.1f,\"confianza\":%.2f,"
        "\"db\":%.1f,\"freq_dom_hz\":%.1f,\"duracion_s\":%.1f}",
        (long long)ahora_ms(), e->azimut_deg, e->confianza,
        e->db, e->freq_dom_hz, e->duracion_s);
    if (n <= 0 || n >= (int)sizeof(buf)) {
        return false;
    }

    // enqueue no bloquea: el cliente MQTT lo envía desde su propia tarea (QoS 1)
    return esp_mqtt_client_enqueue(s_client, TOPIC_EVENTO, buf, n, 1, 0, true) >= 0;
}