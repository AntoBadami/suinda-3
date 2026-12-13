/**
 * @file main.c
 * @brief Prueba unitaria y calibración de signos TDOA para el módulo dsp_engine (Suindá-3).
 */

#include <stdio.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "dsp_engine.h"

static const char *TAG = "DSP_TEST";

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Búferes de prueba para los 3 canales */
static float s_buf_mic1[DSP_BLOCK_SIZE];
static float s_buf_mic2[DSP_BLOCK_SIZE];
static float s_buf_mic3[DSP_BLOCK_SIZE];

/**
 * @brief Genera una señal de prueba (pulso + tonos en banda de voz) con retardo fraccionario exacto.
 * @param out Búfer de salida de longitud DSP_BLOCK_SIZE.
 * @param sample_delay Retardo en muestras (ej: 0.0f para Mic 1/3, +0.5f para simular atraso TDM de Mic 2).
 */
static void generate_test_signal(float *out, float sample_delay) {
    const float fs = DSP_SAMPLE_RATE;

    for (int i = 0; i < DSP_BLOCK_SIZE; i++) {
        /* Tiempo continuo evaluado en la grilla desplazada (i - sample_delay) */
        float t = ((float)i - sample_delay) / fs;

        /* Envolvente tipo impulso suave centrada en la mitad del bloque para evitar efectos de borde */
        float center_t = ((float)(DSP_BLOCK_SIZE / 2)) / fs;
        float dt = t - center_t;
        float env = expf(-(dt * dt) / (2.0f * 0.003f * 0.003f));

        /* Suma de frecuencias dentro de la banda útil (500 Hz, 1200 Hz, 2100 Hz) */
        float sig = 0.5f * sinf(2.0f * (float)M_PI * 500.0f  * t) +
                    0.3f * sinf(2.0f * (float)M_PI * 1200.0f * t) +
                    0.2f * sinf(2.0f * (float)M_PI * 2100.0f * t);

        out[i] = env * sig;
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "=== Iniciando test aislado de dsp_engine ===");

    /* 1. Configuración inicial: arrancamos con compensación en FALSE para ver valores crudos */
    dsp_config_t cfg = {
        .hp_cutoff_hz = 300.0f,
        .lp_cutoff_hz = 3400.0f,
        .filter_q = 0.707f,
        .compensate_mic2_delay = false
    };

    ESP_ERROR_CHECK(dsp_engine_init(&cfg));

    /* 2. Generar señales simulando un sonido equidistante (retardo acústico real = 0),
          pero con Mic 2 atrasado +0.5 muestras por el bus TDM */
    generate_test_signal(s_buf_mic1, 0.0f);
    generate_test_signal(s_buf_mic2, 0.5f);  /* +0.5 muestras = llega medio ciclo tarde */
    generate_test_signal(s_buf_mic3, 0.0f);

    /* 3. Pasar por la cadena de filtrado IIR y medir RMS */
    ESP_ERROR_CHECK(dsp_apply_bandpass_iir(s_buf_mic1, 0));
    ESP_ERROR_CHECK(dsp_apply_bandpass_iir(s_buf_mic2, 1));
    ESP_ERROR_CHECK(dsp_apply_bandpass_iir(s_buf_mic3, 2));

    float rms1 = dsp_measure_rms(s_buf_mic1);
    float rms2 = dsp_measure_rms(s_buf_mic2);
    float rms3 = dsp_measure_rms(s_buf_mic3);
    ESP_LOGI(TAG, "RMS post-filtro -> Mic1: %.4f | Mic2: %.4f | Mic3: %.4f", rms1, rms2, rms3);

    /* 4. Calcular GCC-PHAT crudo (sin compensar) */
    dsp_tdoa_result_t tdoa;
    ESP_ERROR_CHECK(dsp_compute_gcc_phat(s_buf_mic1, s_buf_mic2, s_buf_mic3, &tdoa));

    /* Convertir segundos a muestras para verificar fácilmente el desfase de 0.5 */
    float s_12 = tdoa.tau_12_sec * DSP_SAMPLE_RATE;
    float s_13 = tdoa.tau_13_sec * DSP_SAMPLE_RATE;
    float s_23 = tdoa.tau_23_sec * DSP_SAMPLE_RATE;

    ESP_LOGI(TAG, "------------------------------------------------------------");
    ESP_LOGI(TAG, "RESULTADOS CRUDOS (compensate_mic2_delay = false):");
    ESP_LOGI(TAG, "  Par 1-2: %+.3f muestras (%+.2f us) | Peak: %.3f", s_12, tdoa.tau_12_sec * 1e6f, tdoa.peak_12);
    ESP_LOGI(TAG, "  Par 1-3: %+.3f muestras (%+.2f us) | Peak: %.3f", s_13, tdoa.tau_13_sec * 1e6f, tdoa.peak_13);
    ESP_LOGI(TAG, "  Par 2-3: %+.3f muestras (%+.2f us) | Peak: %.3f", s_23, tdoa.tau_23_sec * 1e6f, tdoa.peak_23);
    ESP_LOGI(TAG, "------------------------------------------------------------");

    /* 5. Re-inicializar con compensación en TRUE para verificar que lleve todo a ~0.000 */
    cfg.compensate_mic2_delay = true;
    ESP_ERROR_CHECK(dsp_engine_init(&cfg));

    /* Regenerar señales limpias (para no refiltrar búferes ya filtrados) */
    generate_test_signal(s_buf_mic1, 0.0f);
    generate_test_signal(s_buf_mic2, 0.5f);
    generate_test_signal(s_buf_mic3, 0.0f);

    ESP_ERROR_CHECK(dsp_apply_bandpass_iir(s_buf_mic1, 0));
    ESP_ERROR_CHECK(dsp_apply_bandpass_iir(s_buf_mic2, 1));
    ESP_ERROR_CHECK(dsp_apply_bandpass_iir(s_buf_mic3, 2));

    ESP_ERROR_CHECK(dsp_compute_gcc_phat(s_buf_mic1, s_buf_mic2, s_buf_mic3, &tdoa));

    s_12 = tdoa.tau_12_sec * DSP_SAMPLE_RATE;
    s_13 = tdoa.tau_13_sec * DSP_SAMPLE_RATE;
    s_23 = tdoa.tau_23_sec * DSP_SAMPLE_RATE;

    ESP_LOGI(TAG, "RESULTADOS COMPENSADOS (compensate_mic2_delay = true):");
    ESP_LOGI(TAG, "  Par 1-2: %+.3f muestras (%+.2f us) | Peak: %.3f", s_12, tdoa.tau_12_sec * 1e6f, tdoa.peak_12);
    ESP_LOGI(TAG, "  Par 1-3: %+.3f muestras (%+.2f us) | Peak: %.3f", s_13, tdoa.tau_13_sec * 1e6f, tdoa.peak_13);
    ESP_LOGI(TAG, "  Par 2-3: %+.3f muestras (%+.2f us) | Peak: %.3f", s_23, tdoa.tau_23_sec * 1e6f, tdoa.peak_23);
    ESP_LOGI(TAG, "------------------------------------------------------------");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}