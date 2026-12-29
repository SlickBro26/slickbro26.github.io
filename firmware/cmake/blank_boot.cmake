# The Waveshare BSP enables the CO5300 before LVGL has drawn its first frame.
# Keep the exact upstream managed component intact: compile a generated copy
# with narrowly checked boot-sequence changes instead.
function(dash_replace_boot_anchor input_var old new)
    string(FIND "${${input_var}}" "${old}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Blank boot: Waveshare BSP changed; missing expected anchor: ${old}")
    endif()
    string(REPLACE "${old}" "" stripped "${${input_var}}")
    string(LENGTH "${${input_var}}" original_length)
    string(LENGTH "${stripped}" stripped_length)
    string(LENGTH "${old}" anchor_length)
    math(EXPR match_count "(${original_length} - ${stripped_length}) / ${anchor_length}")
    if(NOT match_count EQUAL 1)
        message(FATAL_ERROR "Blank boot: ambiguous upstream BSP anchor: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" result "${${input_var}}")
    set(${input_var} "${result}" PARENT_SCOPE)
endfunction()

function(dash_generate_blank_boot_bsp original generated)
    file(READ "${original}" source)
    dash_replace_boot_anchor(source
        "{0x51, (uint8_t[]){0xFF}, 1, 0}"
        "{0x51, (uint8_t[]){0x00}, 1, 0}")
    dash_replace_boot_anchor(source
        "{0x29, NULL, 0, 0}"
        "{0x28, NULL, 0, 0}")
    dash_replace_boot_anchor(source
        "esp_lcd_panel_disp_on_off(panel_handle, true);"
        "ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, false));")
    dash_replace_boot_anchor(source
        "bsp_display_brightness_set(100);\n    return ESP_OK;"
        "return bsp_display_brightness_set(0);")
    # The polling command waits for queued LCD color transfers to complete.
    # LVGL renders while the display is off, then calls this function once.
    string(APPEND source [=[

/* MicroSquirt dash: reveal the initialized panel after the first frame. */
esp_err_t dash_bsp_display_reveal(void);
esp_err_t dash_bsp_display_reveal(void)
{
    if (panel_handle == NULL) return ESP_ERR_INVALID_STATE;
    return esp_lcd_panel_disp_on_off(panel_handle, true);
}
]=])
    file(CONFIGURE OUTPUT "${generated}" CONTENT "${source}" @ONLY)
endfunction()

function(dash_enable_blank_boot_bsp)
    idf_component_get_property(bsp_lib waveshare__esp32_s3_touch_amoled_1_75 COMPONENT_LIB)
    idf_component_get_property(bsp_dir waveshare__esp32_s3_touch_amoled_1_75 COMPONENT_DIR)
    set(original "${bsp_dir}/esp32_s3_touch_amoled_1_75.c")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/dash_bsp/esp32_s3_touch_amoled_1_75.c")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${original}")
    dash_generate_blank_boot_bsp("${original}" "${generated}")
    get_target_property(sources "${bsp_lib}" SOURCES)
    set(replaced_sources "")
    set(matches 0)
    foreach(src IN LISTS sources)
        get_filename_component(name "${src}" NAME)
        if(name STREQUAL "esp32_s3_touch_amoled_1_75.c")
            list(APPEND replaced_sources "${generated}")
            math(EXPR matches "${matches} + 1")
        else()
            list(APPEND replaced_sources "${src}")
        endif()
    endforeach()
    if(NOT matches EQUAL 1)
        message(FATAL_ERROR "Blank boot: expected exactly one Waveshare BSP source, found ${matches}")
    endif()
    set_property(TARGET "${bsp_lib}" PROPERTY SOURCES "${replaced_sources}")
    message(STATUS "MicroSquirt dash: compiling dark-start Waveshare BSP")
endfunction()
