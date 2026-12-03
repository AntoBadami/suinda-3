#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_suinda.h"

void app_main(void)
{
    ESP_ERROR_CHECK(mqtt_suinda_iniciar());

    while (1) {
        evento_acustico_t ev = {
            .azimut_deg = 45.0f,
            .confianza = 0.87f,
            .db = 74.2f,
            .freq_dom_hz = 820.0f,
            .duracion_s = 5.0f,
        };
        mqtt_suinda_publicar_evento(&ev);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}