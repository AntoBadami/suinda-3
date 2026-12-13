/**
 * @file dsp_engine.h
 * @brief Motor de procesamiento digital de señales (DSP) para Suindá-3.
 *
 * Provee primitivas modulares para filtrado temporal pasa-banda (IIR Biquad en cascada),
 * medición de energía eficaz (RMS) y estimación de diferencia de tiempo de llegada (TDOA)
 * mediante GCC-PHAT con enmascaramiento espectral y compensación fraccionaria de fase.
 *
 * La planificación y ejecución secuencial dentro de una tarea FreeRTOS es responsabilidad
 * del módulo invocador (`main`).
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Frecuencia de muestreo del sistema en Hz. */
#define DSP_SAMPLE_RATE         16000.0f

/** @brief Longitud del bloque de procesamiento (potencia de 2 requerida por FFT). */
#define DSP_BLOCK_SIZE          512

/** @brief Tamaño de pila recomendado en bytes para la tarea DSP en Core 1. */
#define DSP_TASK_REC_STACK_SIZE 16384

/** @brief Prioridad FreeRTOS recomendada para la tarea de procesamiento. */
#define DSP_TASK_REC_PRIORITY   5

/** @brief Núcleo de procesador recomendado (Core 1) para aislar carga matemática de I/O. */
#define DSP_TASK_REC_CORE_ID    1

/**
 * @struct dsp_config_t
 * @brief Parámetros configurables del filtrado temporal y espectral del motor DSP.
 */
typedef struct {
    float hp_cutoff_hz;   /**< Frecuencia de corte inferior (Pasa-Altos) en Hz (ej. 300.0f). */
    float lp_cutoff_hz;   /**< Frecuencia de corte superior (Pasa-Bajos) en Hz (ej. 3400.0f). */
    float filter_q;       /**< Factor de calidad Q de las secciones Biquad (ej. 0.707f para Butterworth). */
    bool  compensate_mic2_delay; /**< Habilita compensación de fase de -0.5 muestras en Mic 2 (TDM I2S). */
} dsp_config_t;

/**
 * @struct dsp_tdoa_result_t
 * @brief Resultado de la estimación de retardos relativos entre los 3 pares de micrófonos.
 */
typedef struct {
    float tau_12_sec;     /**< Retardo entre Mic 1 y Mic 2 en segundos (positivo si llega antes a Mic 1). */
    float tau_13_sec;     /**< Retardo entre Mic 1 y Mic 3 en segundos (positivo si llega antes a Mic 1). */
    float tau_23_sec;     /**< Retardo entre Mic 2 y Mic 3 en segundos (positivo si llega antes a Mic 2). */
    float peak_12;        /**< Coherencia/altura del pico normalizado GCC-PHAT para el par 1-2 [0.0, 1.0]. */
    float peak_13;        /**< Coherencia/altura del pico normalizado GCC-PHAT para el par 1-3 [0.0, 1.0]. */
    float peak_23;        /**< Coherencia/altura del pico normalizado GCC-PHAT para el par 2-3 [0.0, 1.0]. */
} dsp_tdoa_result_t;

/**
 * @brief Inicializa las tablas FFT de esp-dsp, calcula coeficientes Biquad y prepara máscaras espectrales.
 *
 * @param[in] config Puntero a la estructura de configuración con las frecuencias de corte.
 * @return
 * - `ESP_OK`: Inicialización exitosa.
 * - `ESP_ERR_INVALID_ARG`: Puntero nulo o frecuencias fuera de rango válido (0 < hp < lp < Fs/2).
 * - `ESP_FAIL`: Error al inicializar las tablas internas de `esp-dsp`.
 */
esp_err_t dsp_engine_init(const dsp_config_t *config);

/**
 * @brief Aplica el filtrado pasa-banda IIR (HPF + LPF en cascada) sobre un canal de audio in-place.
 *
 * Mantiene líneas de retardo independientes por canal para preservar la continuidad de fase
 * entre bloques consecutivos de 512 muestras.
 *
 * @param[in,out] signal      Arreglo de `DSP_BLOCK_SIZE` muestras en punto flotante.
 * @param[in]     channel_idx Índice del canal (0 = Mic1, 1 = Mic2, 2 = Mic3) para estado de memoria IIR.
 * @return `ESP_OK` si el filtrado se ejecutó correctamente, `ESP_ERR_INVALID_ARG` si los parámetros fallan.
 */
esp_err_t dsp_apply_bandpass_iir(float *signal, uint8_t channel_idx);

/**
 * @brief Calcula la energía eficaz (E_RMS) de un bloque de señal utilizando instrucciones vectoriales.
 *
 * @param[in] signal Arreglo de `DSP_BLOCK_SIZE` muestras en punto flotante.
 * @return Valor E_RMS en el rango [0.0, 1.0], o 0.0f si `signal` es NULL.
 */
float dsp_measure_rms(const float *signal);

/**
 * @brief Ejecuta ventana de Hann, FFT, enmascaramiento espectral y GCC-PHAT para los tres pares.
 *
 * Filtra en el dominio de la frecuencia todos los bins fuera de `[hp_cutoff_hz, lp_cutoff_hz]`
 * antes de normalizar la magnitud espectral (PHAT), evitando la amplificación de ruido fuera de banda.
 * Incluye interpolación parabólica sub-muestra para precisión angular fina.
 *
 * @param[in]  mic1   Bloque filtrado de `DSP_BLOCK_SIZE` muestras del Micrófono 1.
 * @param[in]  mic2   Bloque filtrado de `DSP_BLOCK_SIZE` muestras del Micrófono 2.
 * @param[in]  mic3   Bloque filtrado de `DSP_BLOCK_SIZE` muestras del Micrófono 3.
 * @param[out] result Estructura donde se almacenarán los TDOA en segundos y picos de correlación.
 * @return `ESP_OK` si el cálculo finalizó correctamente, `ESP_ERR_INVALID_STATE` si no está inicializado.
 */
esp_err_t dsp_compute_gcc_phat(const float *mic1, const float *mic2, const float *mic3, dsp_tdoa_result_t *result);

#ifdef __cplusplus
}
#endif