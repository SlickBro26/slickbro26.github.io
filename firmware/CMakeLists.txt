cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(megasquirt_amoled_dash)

include(cmake/blank_boot.cmake)
dash_enable_blank_boot_bsp()
