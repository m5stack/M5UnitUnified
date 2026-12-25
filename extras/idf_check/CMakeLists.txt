# ESP-IDF build check for M5UnitUnified. Not part of the library package.
#
#   idf.py -C extras/idf_check set-target esp32
#   idf.py -C extras/idf_check build
#   (esp32p4 needs the board: idf.py -C extras/idf_check -DM5_BOARD=tab5 build, see m5_board.cmake)
#
# The check is that the build succeeds AND that adapter_i2c.cpp reports
# "Support I2C_Class"; see main/main.cpp.
cmake_minimum_required(VERSION 3.16)
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# esp32p4: the board (-DM5_BOARD=tab5 / corep4x) adds its settings
include(${CMAKE_CURRENT_LIST_DIR}/m5_board.cmake)
project(m5unitunified_idf_check)
