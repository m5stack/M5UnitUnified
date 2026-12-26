# The board of the esp32p4 target. M5Tab5 and CoreP4X are both esp32p4 but need other settings (the chip revision),
# and one image cannot run on both.
# Choose the board with -DM5_BOARD=<board>: the build stops without it. Give each board a build directory of its own:
#   idf.py -B build_tab5 -DSDKCONFIG=build_tab5/sdkconfig -DIDF_TARGET=esp32p4 -DM5_BOARD=tab5 build
#   idf.py -B build_corep4x -DSDKCONFIG=build_corep4x/sdkconfig -DIDF_TARGET=esp32p4 -DM5_BOARD=corep4x build
# The settings are applied in this order: sdkconfig.defaults(.esp32p4) -> sdkconfig.<board>
# Include this after project.cmake (which sets IDF_TARGET) and before project().
# To add a board: add it to M5_BOARDS_ESP32P4 and add sdkconfig.<board>.
# The same scheme as the examples of the M5Unit-* libraries (common/m5_board.cmake).
set(M5_BOARDS_ESP32P4 tab5 corep4x)
if(IDF_TARGET STREQUAL "esp32p4")
    if(NOT M5_BOARD)
        message(FATAL_ERROR "esp32p4 needs the board: add -DM5_BOARD=<board> (${M5_BOARDS_ESP32P4})")
    endif()
    if(NOT M5_BOARD IN_LIST M5_BOARDS_ESP32P4)
        message(FATAL_ERROR "Unknown M5_BOARD '${M5_BOARD}' for esp32p4 (${M5_BOARDS_ESP32P4})")
    endif()
    list(APPEND SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.${M5_BOARD}")
elseif(M5_BOARD)
    message(FATAL_ERROR "M5_BOARD is for esp32p4 only, and the target is ${IDF_TARGET}")
endif()
