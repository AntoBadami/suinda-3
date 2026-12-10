/**
 * @file main.c
 * @brief Punto de entrada de la aplicación Suindá-3. Orquesta colas y tareas entre núcleos.
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "mic_array.h"

static const char *TAG = "SUINDA_MAIN";

/**
 * @brief Tarea consumidora encargada del procesamiento digital de señales (Core 1).
 * @param[in] pvParameters Manejador de cola (`QueueHandle_t`) de recepción de bloques de audio.
 */
static void dsp_pipeline_task(void *pvParameters) {
    QueueHandle_t audio_queue = (QueueHandle_t)pvParameters;
    audio_block_t current_block;

    while (1) {
        if (xQueueReceive(audio_queue, &current_block, portMAX_DELAY) == pdTRUE) {
            /* Ejecución de etapas DSP (filtrado, FFT, GCC-PHAT y triangulación) */
            ESP_LOGD(TAG, "Bloque procesado. Muestra 0 Mic1: %.5f", current_block.mic1[0]);
        }
    }
}

void app_main(void) {
    /* Creación de la cola de comunicación inter-núcleo de longitud unitaria */
    QueueHandle_t audio_queue = xQueueCreate(1, sizeof(audio_block_t));
    if (audio_queue == NULL) {
        ESP_LOGE(TAG, "Fallo al asignar memoria para la cola de audio");
        return;
    }

    /* Inicialización del subsistema de hardware I2S */
    ESP_ERROR_CHECK(mic_array_init());

    /* Creación explícita de la tarea de captura utilizando los parámetros recomendados */
    xTaskCreatePinnedToCore(
        mic_array_capture_task,
        "mic_capture",
        MIC_TASK_REC_STACK_SIZE,
        (void *)audio_queue,
        MIC_TASK_REC_PRIORITY,
        NULL,
        MIC_TASK_REC_CORE_ID
    );

    /* Creación de la tarea consumidora de DSP en el núcleo opuesto (Core 1) */
    xTaskCreatePinnedToCore(
        dsp_pipeline_task,
        "dsp_pipeline",
        16384,
        (void *)audio_queue,
        5,
        NULL,
        1
    );
}