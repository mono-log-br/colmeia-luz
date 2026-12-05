# Firmware da luz da colmeia (ESP-IDF v5.5, alvo esp32c6).
# A versão vem do version.txt (o IDF o lê sozinho como PROJECT_VER): é o único lugar dela.
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(colmeia-luz)
