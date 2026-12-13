/**
 * @file dsp_engine.c
 * @brief Implementación del motor DSP acelerado por hardware (esp-dsp) para Suindá-3.
 */

#include "dsp_engine.h"
#include <math.h>
#include <string.h>
#include "esp_dsp.h"
#include "esp_log.h"
#include "esp_check.h"

static const char *TAG = "DSP_ENGINE";

#define NUM_CHANNELS        3
#define PHAT_EPSILON        1e-12f
#define HALF_SAMPLE_DELAY   0.5f   /* Retardo hardware TDM de Mic 2 respecto a Mic 1/3 (31.25 us a 16 kHz) */

/* Estado interno del módulo */
static bool s_is_initialized = false;
static dsp_config_t s_cfg;

/* Coeficientes y líneas de retardo independientes por canal para filtros Biquad (HPF y LPF) */
static float s_coeffs_hpf[5];
static float s_coeffs_lpf[5];
static float s_delay_hpf[NUM_CHANNELS][2];
static float s_delay_lpf[NUM_CHANNELS][2];

/* Búferes alineados en memoria a 16 bytes requeridos por las instrucciones SIMD/AE32 de esp-dsp */
__attribute__((aligned(16))) static float s_hann_window[DSP_BLOCK_SIZE];
__attribute__((aligned(16))) static float s_fft_m1[DSP_BLOCK_SIZE * 2];
__attribute__((aligned(16))) static float s_fft_m2[DSP_BLOCK_SIZE * 2];
__attribute__((aligned(16))) static float s_fft_m3[DSP_BLOCK_SIZE * 2];
__attribute__((aligned(16))) static float s_cross_spec[DSP_BLOCK_SIZE * 2];
__attribute__((aligned(16))) static float s_work_buf[DSP_BLOCK_SIZE];

/* Límites de bins para el enmascaramiento espectral */
static int s_bin_min = 0;
static int s_bin_max = DSP_BLOCK_SIZE / 2;

/**
 * @brief Prepara una señal real en formato complejo intercalado con ventana de Hann y ejecuta FFT.
 */
static void compute_windowed_fft(const float *input, float *fft_complex_out) {
    /* Multiplicación vectorial por ventana de Hann para reducir fuga espectral */
    dsps_mul_f32(input, s_hann_window, s_work_buf, DSP_BLOCK_SIZE, 1, 1, 1);

    /* Empaquetado complejo intercalado: [Re_0, Im_0, Re_1, Im_1, ...] */
    for (int i = 0; i < DSP_BLOCK_SIZE; i++) {
        fft_complex_out[i * 2]     = s_work_buf[i];
        fft_complex_out[i * 2 + 1] = 0.0f;
    }

    dsps_fft2r_fc32(fft_complex_out, DSP_BLOCK_SIZE);
    dsps_bit_rev_fc32(fft_complex_out, DSP_BLOCK_SIZE);
}

/**
 * @brief Calcula la correlación cruzada GCC-PHAT entre dos espectros complejos ya calculados.
 */
static float gcc_phat_pair(const float *spec_a, const float *spec_b, float *out_peak) {
    const int half_n = DSP_BLOCK_SIZE / 2;

    /* Limpiar espectro cruzado (enmascaramiento espectral por defecto en 0) */
    memset(s_cross_spec, 0, sizeof(s_cross_spec));

    /* Producto cruzado A * conj(B), ponderación PHAT y enmascaramiento en banda [s_bin_min, s_bin_max] */
    for (int k = s_bin_min; k <= s_bin_max; k++) {
        float re_a = spec_a[k * 2];
        float im_a = spec_a[k * 2 + 1];
        float re_b = spec_b[k * 2];
        float im_b = spec_b[k * 2 + 1];

        /* G(k) = A(k) * conj(B(k)) */
        float g_re = (re_a * re_b) + (im_a * im_b);
        float g_im = (im_a * re_b) - (re_a * im_b);

        /* Blanqueo de magnitud PHAT: G(k) / (|G(k)| + eps) */
        float mag = sqrtf((g_re * g_re) + (g_im * g_im)) + PHAT_EPSILON;
        g_re /= mag;
        g_im /= mag;

        /* Asignación en frecuencia positiva y simetría hermítica en frecuencia negativa */
        s_cross_spec[k * 2]     = g_re;
        s_cross_spec[k * 2 + 1] = g_im;

        if (k > 0 && k < half_n) {
            int neg_k = DSP_BLOCK_SIZE - k;
            s_cross_spec[neg_k * 2]     = g_re;
            s_cross_spec[neg_k * 2 + 1] = -g_im;
        }
    }

    /* Transformada Inversa de Fourier (IFFT mediante conjugado complejo) */
    for (int i = 0; i < DSP_BLOCK_SIZE; i++) {
        s_cross_spec[i * 2 + 1] = -s_cross_spec[i * 2 + 1];
    }
    dsps_fft2r_fc32(s_cross_spec, DSP_BLOCK_SIZE);
    dsps_bit_rev_fc32(s_cross_spec, DSP_BLOCK_SIZE);

    /* Búsqueda del pico máximo en la parte real normalizada por N */
    int max_idx = 0;
    float max_val = -1e9f;
    const float inv_n = 1.0f / (float)DSP_BLOCK_SIZE;

    for (int i = 0; i < DSP_BLOCK_SIZE; i++) {
        float val = s_cross_spec[i * 2] * inv_n;
        if (val > max_val) {
            max_val = val;
            max_idx = i;
        }
    }

    if (out_peak != NULL) {
        *out_peak = max_val;
    }

    /* Interpolación parabólica de 3 puntos para resolución sub-muestra */
    int prev_idx = (max_idx - 1 + DSP_BLOCK_SIZE) % DSP_BLOCK_SIZE;
    int next_idx = (max_idx + 1) % DSP_BLOCK_SIZE;

    float y_prev = s_cross_spec[prev_idx * 2] * inv_n;
    float y_curr = max_val;
    float y_next = s_cross_spec[next_idx * 2] * inv_n;

    float denom = 2.0f * (y_prev - 2.0f * y_curr + y_next);
    float delta = (fabsf(denom) > PHAT_EPSILON) ? ((y_prev - y_next) / denom) : 0.0f;
    if (delta > 0.5f) delta = 0.5f;
    if (delta < -0.5f) delta = -0.5f;

    /* Conversión de índice circular [0..N-1] a retardo con signo [-N/2..N/2-1] */
    float lag_samples = (max_idx < half_n) ? (float)max_idx : (float)(max_idx - DSP_BLOCK_SIZE);
    lag_samples += delta;

    return lag_samples / DSP_SAMPLE_RATE;
}

esp_err_t dsp_engine_init(const dsp_config_t *config) {
    if (config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    const float nyquist = DSP_SAMPLE_RATE * 0.5f;
    if (config->hp_cutoff_hz <= 0.0f ||
        config->lp_cutoff_hz >= nyquist ||
        config->hp_cutoff_hz >= config->lp_cutoff_hz ||
        config->filter_q <= 0.0f) {
        ESP_LOGE(TAG, "Frecuencias de corte invalidas: HP=%.1f Hz, LP=%.1f Hz",
                 config->hp_cutoff_hz, config->lp_cutoff_hz);
        return ESP_ERR_INVALID_ARG;
    }

    s_cfg = *config;

    /* Inicialización de tablas Radix-2 FFT en esp-dsp */
    esp_err_t ret = dsps_fft2r_init_fc32(NULL, DSP_BLOCK_SIZE);
    ESP_RETURN_ON_ERROR(ret, TAG, "Fallo al inicializar tablas FFT de esp-dsp");

    /* Generación de ventana de Hann */
    dsps_wind_hann_f32(s_hann_window, DSP_BLOCK_SIZE);

    /* Cálculo de coeficientes Biquad IIR (frecuencias normalizadas respecto a Fs) */
    float norm_hp = s_cfg.hp_cutoff_hz / DSP_SAMPLE_RATE;
    float norm_lp = s_cfg.lp_cutoff_hz / DSP_SAMPLE_RATE;

    ESP_RETURN_ON_ERROR(dsps_biquad_gen_hpf_f32(s_coeffs_hpf, norm_hp, s_cfg.filter_q), TAG, "Error coef HPF");
    ESP_RETURN_ON_ERROR(dsps_biquad_gen_lpf_f32(s_coeffs_lpf, norm_lp, s_cfg.filter_q), TAG, "Error coef LPF");

    /* Limpieza de estados de memoria de los filtros */
    memset(s_delay_hpf, 0, sizeof(s_delay_hpf));
    memset(s_delay_lpf, 0, sizeof(s_delay_lpf));

    /* Cálculo de índices de bins para el enmascaramiento espectral */
    const float bin_res = DSP_SAMPLE_RATE / (float)DSP_BLOCK_SIZE;
    s_bin_min = (int)floorf(s_cfg.hp_cutoff_hz / bin_res);
    s_bin_max = (int)ceilf(s_cfg.lp_cutoff_hz / bin_res);

    if (s_bin_min < 1) s_bin_min = 1;
    if (s_bin_max >= (DSP_BLOCK_SIZE / 2)) s_bin_max = (DSP_BLOCK_SIZE / 2) - 1;

    s_is_initialized = true;
    ESP_LOGI(TAG, "DSP inicializado | Banda: %.1f - %.1f Hz (Bins %d..%d) | Comp Mic2: %s",
             s_cfg.hp_cutoff_hz, s_cfg.lp_cutoff_hz, s_bin_min, s_bin_max,
             s_cfg.compensate_mic2_delay ? "ON" : "OFF");

    return ESP_OK;
}

esp_err_t dsp_apply_bandpass_iir(float *signal, uint8_t channel_idx) {
    if (!s_is_initialized || signal == NULL || channel_idx >= NUM_CHANNELS) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Etapa 1: Pasa-Altos (elimina DC offset, viento y vibraciones) */
    dsps_biquad_f32(signal, signal, DSP_BLOCK_SIZE, s_coeffs_hpf, s_delay_hpf[channel_idx]);

    /* Etapa 2: Pasa-Bajos (elimina agudos fuera de banda) */
    dsps_biquad_f32(signal, signal, DSP_BLOCK_SIZE, s_coeffs_lpf, s_delay_lpf[channel_idx]);

    return ESP_OK;
}

float dsp_measure_rms(const float *signal) {
    if (signal == NULL) {
        return 0.0f;
    }

    float sum_sq = 0.0f;
    /* Producto punto vectorial acelerado: sum(signal[i] * signal[i]) */
    dsps_dotprod_f32(signal, signal, &sum_sq, DSP_BLOCK_SIZE);

    return sqrtf(sum_sq / (float)DSP_BLOCK_SIZE);
}

esp_err_t dsp_compute_gcc_phat(const float *mic1, const float *mic2, const float *mic3, dsp_tdoa_result_t *result) {
    if (!s_is_initialized || mic1 == NULL || mic2 == NULL || mic3 == NULL || result == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Transformada rápida de los 3 canales con ventana de Hann */
    compute_windowed_fft(mic1, s_fft_m1);
    compute_windowed_fft(mic2, s_fft_m2);
    compute_windowed_fft(mic3, s_fft_m3);

    /* Cálculo de retardos TDOA en banda enmascarada */
    result->tau_12_sec = gcc_phat_pair(s_fft_m1, s_fft_m2, &result->peak_12);
    result->tau_13_sec = gcc_phat_pair(s_fft_m1, s_fft_m3, &result->peak_13);
    result->tau_23_sec = gcc_phat_pair(s_fft_m2, s_fft_m3, &result->peak_23);

    /* Compensación uniforme en tiempo del retardo hardware TDM de Mic 2 (0.5 muestras) */
    if (s_cfg.compensate_mic2_delay) {
        const float half_sample_sec = HALF_SAMPLE_DELAY / DSP_SAMPLE_RATE;
        result->tau_12_sec += half_sample_sec;
        result->tau_23_sec -= half_sample_sec;
    }

    return ESP_OK;
}