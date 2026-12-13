/**
 * @file doa_solver.h
 * @brief Módulo geométrico para estimación de azimut (DOA) mediante Mínimos Cuadrados (OLS).
 */

#ifndef DOA_SOLVER_H
#define DOA_SOLVER_H

#include "esp_err.h"
#include "dsp_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Coordenadas cartesianas 2D de un sensor en metros.
 */
typedef struct {
    float x_m;
    float y_m;
} doa_point_2d_t;

/**
 * @brief Configuración geométrica del arreglo triangular de micrófonos.
 */
typedef struct {
    doa_point_2d_t mic_pos[3];  /**< Posiciones (x, y) en metros de Mic 1, Mic 2 y Mic 3 */
} doa_config_t;

/**
 * @brief Inicializa el solver DOA y precalcula la matriz pseudoinversa de la geometría.
 *
 * @param config Puntero a la configuración con las coordenadas de los 3 sensores.
 * @return ESP_OK si la geometría permite triangular en 2D (sensores no colineales),
 *         ESP_ERR_INVALID_ARG en caso contrario.
 */
esp_err_t doa_solver_init(const doa_config_t *config);

/**
 * @brief Resuelve el sistema lineal sobredeterminado y calcula el azimut de la fuente sonora.
 *
 * @param tdoa Retardos TDOA en segundos (tau_12_sec, tau_13_sec, tau_23_sec).
 * @param out_azimuth_deg Puntero donde se escribe el ángulo en grados [-180.0, +180.0] respecto al eje +X.
 * @return ESP_OK si se resolvió correctamente, ESP_ERR_INVALID_STATE si no está inicializado.
 */
esp_err_t doa_compute_azimuth(const dsp_tdoa_result_t *tdoa, float *out_azimuth_deg);

#ifdef __cplusplus
}
#endif

#endif /* DOA_SOLVER_H */