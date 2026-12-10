# sub1 - Wi-Fi Control Panel (ESP-IDF project)
# Build:  idf.py build      Flash + watch:  idf.py -p COM5 flash monitor
cmake_minimum_required(VERSION 3.16)

# The firmware version comes from version.txt (ESP-IDF reads it automatically).
# Bump it before every over-the-air update so you can see the change in the web page.

# Build only "main" and what it needs (faster, smaller). Tested with ESP-IDF v5.4.4.
set(COMPONENTS main)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(wifi_panel)
