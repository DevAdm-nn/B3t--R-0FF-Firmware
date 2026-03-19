cmake_minimum_required(VERSION 3.16)

# Set target before project declaration
set(IDF_TARGET esp32p4)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(HYDRA_Hub_P4)

# Copy web UI to SPIFFS partition
spiffs_create_partition_image(www ${CMAKE_CURRENT_SOURCE_DIR}/web-ui/build FLASH_IN_PROJECT)
