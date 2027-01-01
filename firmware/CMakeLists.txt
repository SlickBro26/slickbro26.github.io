cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(megasquirt_amoled_dash)

include(cmake/blank_boot.cmake)
dash_enable_blank_boot_bsp()

include(cmake/lvgl_mask_cache.cmake)
dash_enable_lvgl_mask_cache_fix()
