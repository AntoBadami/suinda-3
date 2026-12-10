cmake_minimum_required(VERSION 3.16)
# Ignora el componente mqtt_suinda durante la compilación
set(EXCLUDE_COMPONENTS mqtt_suinda)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(suinda3)