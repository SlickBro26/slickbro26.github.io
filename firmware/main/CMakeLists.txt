idf_component_register(
    SRCS
        "app_main.c"
        "dash_diag.c"
        "dash_diag_record.c"
        "dash_ui.c"
        "dash_screen_cache.c"
        "dash_health.c"
        "dash_system_diag.c"
        "dash_lvgl_memory.c"
        "splash_image.c"
        "gauge_config.c"
        "dash_preferences.c"
        "page_fonts.c"
        "dash_fonts_large.c"
        "dash_layout.c"
        "ble_config.c"
        "ble_session.c"
        "wifi_ota.c"
        "ota_policy.c"
        "ota_credentials.c"
        "settings_sync.c"
        "ecu_data.c"
        "custom_sensors.c"
        "can_interface.c"
        "remote_io.c"
    EMBED_FILES "splash.rgb565"
    INCLUDE_DIRS "."
    REQUIRES driver esp_driver_gpio esp_driver_twai esp_timer esp32_s3_touch_amoled_1_75 lvgl nvs_flash bt esp_wifi esp_netif esp_event esp_http_server app_update esp_partition esp_app_format bootloader_support esp_hw_support esp_system xtensa
)

# Preserve the native panic handler; capture only bounded PC/SP metadata first.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")

# CI writes this ignored file from a validated workflow input before compilation.
set(DASH_BUILD_SUFFIX "")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../build-candidate.txt")
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../build-candidate.txt" DASH_CANDIDATE LIMIT_COUNT 1)
    if(NOT DASH_CANDIDATE MATCHES "^rc\\.[1-9][0-9]*$")
        message(FATAL_ERROR "Invalid candidate identifier")
    endif()
    set(DASH_BUILD_SUFFIX "-${DASH_CANDIDATE}")
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE DASH_BUILD_SUFFIX="${DASH_BUILD_SUFFIX}")
