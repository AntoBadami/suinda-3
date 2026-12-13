/**
 * @file doa_solver.c
 * @brief Implementación geométrica del solver DOA mediante pseudoinversa de Moore-Penrose.
 */

#include "doa_solver.h"
#include <math.h>
#include "esp_log.h"

static const char *TAG = "DOA_SOLVER";

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define GEOM_EPSILON 1e-9f

static bool s_is_initialized = false;

/* Matriz pseudoinversa M = (A^T * A)^-1 * A^T de dimensión 2x3 precalculada */
static float s_pinv[2][3];

esp_err_t doa_solver_init(const doa_config_t *config) {
    if (config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Matriz A (3x2) de vectores base entre pares: p_j - p_i */
    float A[3][2] = {
        { config->mic_pos[1].x_m - config->mic_pos[0].x_m, config->mic_pos[1].y_m - config->mic_pos[0].y_m }, /* Par 1-2 */
        { config->mic_pos[2].x_m - config->mic_pos[0].x_m, config->mic_pos[2].y_m - config->mic_pos[0].y_m }, /* Par 1-3 */
        { config->mic_pos[2].x_m - config->mic_pos[1].x_m, config->mic_pos[2].y_m - config->mic_pos[1].y_m }  /* Par 2-3 */
    };

    /* Matriz de Gram G = A^T * A (simétrica 2x2) */
    float g00 = (A[0][0] * A[0][0]) + (A[1][0] * A[1][0]) + (A[2][0] * A[2][0]);
    float g01 = (A[0][0] * A[0][1]) + (A[1][0] * A[1][1]) + (A[2][0] * A[2][1]);
    float g11 = (A[0][1] * A[0][1]) + (A[1][1] * A[1][1]) + (A[2][1] * A[2][1]);

    /* Determinante: si es ~0, los sensores son colineales y el sistema no tiene solución única en 2D */
    float det = (g00 * g11) - (g01 * g01);
    if (fabsf(det) < GEOM_EPSILON) {
        ESP_LOGE(TAG, "Geometría inválida: los micrófonos son colineales.");
        return ESP_ERR_INVALID_ARG;
    }

    /* Inversa de G (2x2) */
    float inv_det = 1.0f / det;
    float inv_g00 =  g11 * inv_det;
    float inv_g01 = -g01 * inv_det;
    float inv_g11 =  g00 * inv_det;

    /* Pseudoinversa M = G^-1 * A^T (2x3) */
    for (int col = 0; col < 3; col++) {
        s_pinv[0][col] = (inv_g00 * A[col][0]) + (inv_g01 * A[col][1]);
        s_pinv[1][col] = (inv_g01 * A[col][0]) + (inv_g11 * A[col][1]);
    }

    s_is_initialized = true;
    ESP_LOGI(TAG, "DOA geométrico inicializado.");

    return ESP_OK;
}

esp_err_t doa_compute_azimuth(const dsp_tdoa_result_t *tdoa, float *out_azimuth_deg) {
    if (!s_is_initialized || tdoa == NULL || out_azimuth_deg == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Proyección lineal u = M * tau (la constante c se omite porque se cancela en atan2f) */
    float u_x = (s_pinv[0][0] * tdoa->tau_12_sec) +
                (s_pinv[0][1] * tdoa->tau_13_sec) +
                (s_pinv[0][2] * tdoa->tau_23_sec);

    float u_y = (s_pinv[1][0] * tdoa->tau_12_sec) +
                (s_pinv[1][1] * tdoa->tau_13_sec) +
                (s_pinv[1][2] * tdoa->tau_23_sec);

    /* Cálculo de azimut en grados [-180, +180] */
    *out_azimuth_deg = atan2f(u_y, u_x) * (180.0f / (float)M_PI);

    return ESP_OK;
}