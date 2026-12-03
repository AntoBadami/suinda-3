#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float azimut_deg;
    float confianza;     // 0..1
    float db;
    float freq_dom_hz;
    float duracion_s;
} evento_acustico_t;

// Llamar una vez al inicio (inicializa WiFi, hora NTP y cliente MQTT).
esp_err_t mqtt_suinda_iniciar(void);

// No bloqueante. Devuelve false si no hay conexión con el broker.
bool mqtt_suinda_publicar_evento(const evento_acustico_t *e);

#ifdef __cplusplus
}
#endif