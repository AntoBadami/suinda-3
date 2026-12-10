/**
 * @file mic_array.h
 * @brief Interfaz pública del módulo de adquisición acústica sincronizada de 3 canales.
 *
 * Provee las primitivas de inicialización del bus I2S dual sincronizado (Maestro/Esclavo)
 * y la rutina de lectura bloqueante desde los búferes DMA para tres micrófonos MEMS INMP441.
 * La instanciación y gestión del ciclo de vida de la tarea FreeRTOS es responsabilidad
 * del módulo invocador.
 *
 * Esquema de interconexión física requerido:
 * - BCLK (GPIO 26): Compartido entre I2S_0, I2S_1 y el pin SCK de los 3 micrófonos.
 * - WS   (GPIO 25): Compartido entre I2S_0, I2S_1 y el pin WS de los 3 micrófonos.
 * - DIN_01 (GPIO 33): Conectado a SD de Micrófono 1 (L/R a GND) y Micrófono 2 (L/R a 3.3V).
 * - DIN_2  (GPIO 32): Conectado a SD de Micrófono 3 (L/R a GND).
 */

#pragma once

#include "esp_err.h"
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Frecuencia de muestreo del sistema en Hertz. */
#define MIC_SAMPLE_RATE             16000

/** @brief Cantidad de muestras por canal en cada bloque de captura (32 ms a 16 kHz). */
#define MIC_BLOCK_SAMPLES           512

/** @brief Pin GPIO asignado a la señal de reloj de bits (Bit Clock - BCLK). */
#define MIC_PIN_BCLK                GPIO_NUM_26

/** @brief Pin GPIO asignado a la señal de selección de palabra/canal (Word Select - WS). */
#define MIC_PIN_WS                  GPIO_NUM_25

/** @brief Pin GPIO de entrada de datos para los micrófonos 1 y 2 (bus I2S_0). */
#define MIC_PIN_DIN_01              GPIO_NUM_33

/** @brief Pin GPIO de entrada de datos para el micrófono 3 (bus I2S_1). */
#define MIC_PIN_DIN_2               GPIO_NUM_32

/** @brief Tamaño de pila recomendado en bytes para la tarea de adquisición DMA. */
#define MIC_TASK_REC_STACK_SIZE     8192

/** @brief Prioridad FreeRTOS recomendada para evitar desbordamientos del anillo DMA. */
#define MIC_TASK_REC_PRIORITY       6

/** @brief Núcleo de procesador recomendado (Core 0) para aislar I/O del procesamiento DSP. */
#define MIC_TASK_REC_CORE_ID        0

/**
 * @struct audio_block_t
 * @brief Contenedor de un bloque temporal sincronizado de los tres canales de audio.
 *
 * Almacena muestras normalizadas en punto flotante de precisión simple dentro del
 * rango [-1.0, 1.0], correspondientes exactamente al mismo intervalo de captura.
 */
typedef struct {
    float mic1[MIC_BLOCK_SAMPLES]; /**< Muestras normalizadas del micrófono 1 (Canal Izquierdo, Bus 0). */
    float mic2[MIC_BLOCK_SAMPLES]; /**< Muestras normalizadas del micrófono 2 (Canal Derecho, Bus 0). */
    float mic3[MIC_BLOCK_SAMPLES]; /**< Muestras normalizadas del micrófono 3 (Canal Izquierdo, Bus 1). */
} audio_block_t;

/**
 * @brief Inicializa y habilita los periféricos I2S sincronizados en modo DMA.
 *
 * Configura el controlador `I2S_NUM_0` en modo Maestro (generador de relojes BCLK y WS)
 * y el controlador `I2S_NUM_1` en modo Esclavo (receptor sincronizado), asignando un
 * anillo de 4 descriptores DMA por cada bus. Habilita el canal esclavo previo al maestro
 * para garantizar el alineamiento de trama desde el primer flanco de reloj.
 *
 * @return
 * - `ESP_OK`: Inicialización y arranque de periféricos exitosos.
 * - `ESP_ERR_INVALID_STATE`: El módulo ya se encuentra inicializado.
 * - `ESP_ERR_NO_MEM`: Memoria RAM insuficiente para asignar los búferes DMA.
 * - `ESP_FAIL`: Error de hardware o configuración de pines GPIO.
 */
esp_err_t mic_array_init(void);

/**
 * @brief Punto de entrada de la tarea FreeRTOS encargada del vaciado de búferes DMA.
 *
 * Ejecuta un bucle infinito que permanece bloqueado mediante interrupciones DMA hasta
 * completar la recepción de `MIC_BLOCK_SAMPLES` muestras simultáneas en ambos buses.
 * Posteriormente desintercala los canales, descarta los 8 bits inferiores de relleno,
 * normaliza los valores de 24 bits con signo a punto flotante y deposita la estructura
 * `audio_block_t` resultante en la cola especificada.
 *
 * @param[in] pvParameters Manejador de cola FreeRTOS (`QueueHandle_t`) previamente creada
 *                         con capacidad de 1 elemento de tamaño `sizeof(audio_block_t)`.
 */
void mic_array_capture_task(void *pvParameters);

#ifdef __cplusplus
}
#endif