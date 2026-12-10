/**
 * @file mic_array.c
 * @brief Implementación interna del driver I2S dual sincronizado y rutina de lectura DMA.
 */

#include "mic_array.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "esp_check.h"

static const char *TAG = "MIC_ARRAY";

/** @brief Cantidad de descriptores en el anillo DMA para tolerar latencias del planificador. */
#define DMA_DESC_COUNT          4

/** @brief Factor de escala para normalizar enteros de 24 bits con signo a rango [-1.0, 1.0]. */
#define PCM_24BIT_SCALE_FACTOR  (1.0f / 8388608.0f) /* 1 / 2^23 */

/** @brief Manejador interno del canal receptor I2S_0 (Maestro). */
static i2s_chan_handle_t s_rx_chan_0 = NULL;

/** @brief Manejador interno del canal receptor I2S_1 (Esclavo). */
static i2s_chan_handle_t s_rx_chan_1 = NULL;

esp_err_t mic_array_init(void) {
    if (s_rx_chan_0 != NULL || s_rx_chan_1 != NULL) {
        ESP_LOGW(TAG, "Los canales I2S ya se encuentran inicializados");
        return ESP_ERR_INVALID_STATE;
    }

    /* Configuración estándar: 32 bits por ranura de canal, muestreo a 16 kHz */
    i2s_std_config_t std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(MIC_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = MIC_PIN_BCLK,
            .ws   = MIC_PIN_WS,
            .dout = I2S_GPIO_UNUSED,
            .din  = MIC_PIN_DIN_01,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };

    /* Configuración del bus Maestro (I2S_NUM_0: Micrófonos 1 y 2 en modo estéreo) */
    i2s_chan_config_t chan0_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan0_cfg.dma_desc_num  = DMA_DESC_COUNT;
    chan0_cfg.dma_frame_num = MIC_BLOCK_SAMPLES;

    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan0_cfg, NULL, &s_rx_chan_0), TAG, "Fallo al asignar canal I2S_0");
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx_chan_0, &std_cfg), TAG, "Fallo al configurar modo std I2S_0");

    /* Configuración del bus Esclavo (I2S_NUM_1: Micrófono 3 en modo mono izquierdo) */
    i2s_chan_config_t chan1_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_SLAVE);
    chan1_cfg.dma_desc_num  = DMA_DESC_COUNT;
    chan1_cfg.dma_frame_num = MIC_BLOCK_SAMPLES;

    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan1_cfg, NULL, &s_rx_chan_1), TAG, "Fallo al asignar canal I2S_1");

    /* Reasignación del pin de datos y filtrado exclusivo del semiciclo izquierdo (WS = 0) */
    std_cfg.gpio_cfg.din = MIC_PIN_DIN_2;
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx_chan_1, &std_cfg), TAG, "Fallo al configurar modo std I2S_1");

    /* Habilitación secuencial: el receptor esclavo debe armarse antes de iniciar el reloj maestro */
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx_chan_1), TAG, "Fallo al habilitar esclavo I2S_1");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx_chan_0), TAG, "Fallo al habilitar maestro I2S_0");

    ESP_LOGI(TAG, "Hardware I2S dual inicializado (%d Hz, bloques de %d muestras)",
             MIC_SAMPLE_RATE, MIC_BLOCK_SAMPLES);

    return ESP_OK;
}

void mic_array_capture_task(void *pvParameters) {
    QueueHandle_t output_queue = (QueueHandle_t)pvParameters;

    if (output_queue == NULL || s_rx_chan_0 == NULL || s_rx_chan_1 == NULL) {
        ESP_LOGE(TAG, "Parametros invalidos o hardware no inicializado; abortando tarea");
        vTaskDelete(NULL);
        return;
    }

    /* Búferes temporales en pila para recepción cruda de palabras de 32 bits desde DMA */
    int32_t raw_bus0[MIC_BLOCK_SAMPLES * 2]; /* Tramas estéreo intercaladas: [Mic1, Mic2, ...] */
    int32_t raw_bus1[MIC_BLOCK_SAMPLES];     /* Tramas mono: [Mic3, Mic3, ...] */

    size_t bytes_read_0 = 0;
    size_t bytes_read_1 = 0;
    audio_block_t block_out;

    while (1) {
        /* Lectura bloqueante: cede el control del CPU al planificador hasta completar el descriptor DMA */
        esp_err_t ret0 = i2s_channel_read(s_rx_chan_0, raw_bus0, sizeof(raw_bus0), &bytes_read_0, portMAX_DELAY);
        esp_err_t ret1 = i2s_channel_read(s_rx_chan_1, raw_bus1, sizeof(raw_bus1), &bytes_read_1, portMAX_DELAY);

        if (ret0 == ESP_OK && ret1 == ESP_OK) {
            /* Desintercalado, desplazamiento aritmético de 8 bits de relleno y normalización */
            for (int i = 0; i < MIC_BLOCK_SAMPLES; i++) {
                block_out.mic1[i] = (float)(raw_bus0[i * 2]     >> 8) * PCM_24BIT_SCALE_FACTOR;
                block_out.mic2[i] = (float)(raw_bus0[i * 2 + 1] >> 8) * PCM_24BIT_SCALE_FACTOR;
                block_out.mic3[i] = (float)(raw_bus1[i]         >> 8) * PCM_24BIT_SCALE_FACTOR;
            }

            /* Actualización atómica del último bloque disponible sin bloquear el productor */
            xQueueOverwrite(output_queue, &block_out);
        } else {
            ESP_LOGW(TAG, "Lectura DMA incompleta (err0=0x%x, err1=0x%x)", ret0, ret1);
        }
    }
}