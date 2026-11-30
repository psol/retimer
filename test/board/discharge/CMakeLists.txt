# Application de décharge du CoreInk (point d'attention de docs/EINK.md,
# section 12 ; mode d'emploi dans docs/verifications-carte.md, étape 8) :
# vide la batterie en quelques heures et note sa tension chaque minute.
#   cd test/board/discharge
#   idf.py set-target esp32
#   idf.py build flash monitor
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../../../components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(retimer_discharge)
