/**
 * @file main.c
 * @brief Prueba unitaria del módulo geométrico doa_solver (Suindá-3).
 */

#include <stdio.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "doa_solver.h"

static const char *TAG = "DOA_TEST";

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SPEED_OF_SOUND_MPS  343.0f

/**
 * @brief Simula los TDOA teóricos en segundos para una fuente ubicada en angle_deg.
 */
static dsp_tdoa_result_t simulate_tdoa_from_angle(const doa_config_t *cfg, float angle_deg) {
    float rad = angle_deg * ((float)M_PI / 180.0f);
    float ux = cosf(rad);
    float uy = sinf(rad);

    /* tau_ij = ((p_j - p_i) · u) / c */
    float dx12 = cfg->mic_pos[1].x_m - cfg->mic_pos[0].x_m;
    float dy12 = cfg->mic_pos[1].y_m - cfg->mic_pos[0].y_m;

    float dx13 = cfg->mic_pos[2].x_m - cfg->mic_pos[0].x_m;
    float dy13 = cfg->mic_pos[2].y_m - cfg->mic_pos[0].y_m;

    float dx23 = cfg->mic_pos[2].x_m - cfg->mic_pos[1].x_m;
    float dy23 = cfg->mic_pos[2].y_m - cfg->mic_pos[1].y_m;

    dsp_tdoa_result_t tdoa = {
        .tau_12_sec = ((dx12 * ux) + (dy12 * uy)) / SPEED_OF_SOUND_MPS,
        .tau_13_sec = ((dx13 * ux) + (dy13 * uy)) / SPEED_OF_SOUND_MPS,
        .tau_23_sec = ((dx23 * ux) + (dy23 * uy)) / SPEED_OF_SOUND_MPS,
        .peak_12 = 1.0f,
        .peak_13 = 1.0f,
        .peak_23 = 1.0f
    };

    return tdoa;
}

void app_main(void) {
    ESP_LOGI(TAG, "=== Iniciando test aislado de doa_solver ===");

    /* 1. Definir geometría: triángulo equilátero de 50 mm de lado centrado en (0, 0) */
    const float side = 0.050f;
    const float r = side / sqrtf(3.0f);

    doa_config_t doa_cfg = {
        .mic_pos = {
            { .x_m =  r,        .y_m =  0.0f        }, /* Mic 1: 0° (+X) */
            { .x_m = -r * 0.5f, .y_m =  side * 0.5f }, /* Mic 2: +120° */
            { .x_m = -r * 0.5f, .y_m = -side * 0.5f }  /* Mic 3: -120° */
        }
    };

    ESP_ERROR_CHECK(doa_solver_init(&doa_cfg));

    /* 2. Barrido de ángulos de prueba */
    const float test_angles[] = { 0.0f, 30.0f, 90.0f, 120.0f, 180.0f, -120.0f, -45.0f };
    const int num_tests = sizeof(test_angles) / sizeof(test_angles[0]);

    ESP_LOGI(TAG, "------------------------------------------------------------------");
    for (int i = 0; i < num_tests; i++) {
        float expected_deg = test_angles[i];
        dsp_tdoa_result_t tdoa = simulate_tdoa_from_angle(&doa_cfg, expected_deg);

        float calculated_deg = 0.0f;
        ESP_ERROR_CHECK(doa_compute_azimuth(&tdoa, &calculated_deg));

        ESP_LOGI(TAG, "Esperado: %+7.2f deg | Calculado: %+7.2f deg | taus (us): [%+6.1f, %+6.1f, %+6.1f]",
                 expected_deg,
                 calculated_deg,
                 tdoa.tau_12_sec * 1e6f,
                 tdoa.tau_13_sec * 1e6f,
                 tdoa.tau_23_sec * 1e6f);
    }
    ESP_LOGI(TAG, "------------------------------------------------------------------");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}