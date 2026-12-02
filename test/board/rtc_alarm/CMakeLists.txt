# Essais de l'alarme du BM8563 (étape 9 : rafraîchissement toutes les 24 h,
# INK-22 ; mode d'emploi dans docs/verifications-carte.md, « Étape 9 »).
#   cd test/board/rtc_alarm
#   idf.py set-target esp32
#   idf.py build flash monitor
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../../../components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(retimer_rtc_alarm)
