# Registro del componente mic_array en el sistema de compilación de ESP-IDF.
# Se declaran como dependencias públicas los drivers de I2S y GPIO requeridos
# por las definiciones expuestas en mic_array.h.
idf_component_register(
    SRCS "mic_array.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2s esp_driver_gpio
)