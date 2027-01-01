# 2027-01-01 15:16 - Claude: moved to imagotag/esp32_sender, updated path to radio_rx
# 2027-01-01 14:52 - Claude: created; GFSK image sender for the CC2510 e-ink tag (zsdr on ESP32-S3)
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(tag_sender)
set(ZSDR ${ZEPHYR_ZSDR_MODULE_DIR})
target_sources(app PRIVATE src/main.c)
target_include_directories(app PRIVATE src ${ZSDR}/include ${ZSDR}/lib/gfsk
  ${CMAKE_CURRENT_LIST_DIR}/../../radio_rx)
