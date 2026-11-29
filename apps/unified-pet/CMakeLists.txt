cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "0.3.24-setup-preview")
if(PET_PRIVATE_MIC_DIAG)
    set(PROJECT_VER "0.3.24-setup-preview-micdiag")
    # Private configuration must never seed the normal sdkconfig.
    set(SDKCONFIG "${CMAKE_CURRENT_LIST_DIR}/build-bench/sdkconfig")
    set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults;${CMAKE_CURRENT_LIST_DIR}/sdkconfig.bench.defaults")
endif()
get_filename_component(PET_REPO "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
list(APPEND EXTRA_COMPONENT_DIRS
    "${PET_REPO}/components/pet_tls"
    "${PET_REPO}/components/pet_touch_calibration"
    "${PET_REPO}/components/tailtiny"
    "${PET_REPO}/components/tailtiny/components/wireguard_lwip")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(unified_pet)
idf_build_get_property(pet_idf_version IDF_VER)
if(NOT pet_idf_version STREQUAL "v5.5.4")
    message(FATAL_ERROR "Unified Pet requires the pinned IDF 5.5.4 SDK")
endif()
idf_component_get_property(touch_lib pet_touch_calibration COMPONENT_LIB)
target_compile_definitions(${touch_lib} PRIVATE PET_TOUCH_STORE_NAMESPACE="unified_pet")

# Board-scoped software-reset wait. The offline cache and the component
# manager use different target names for the same pinned Waveshare BSP.
if(TARGET __idf_waveshare__esp32_s3_touch_amoled_1_8)
    set(pet_bsp __idf_waveshare__esp32_s3_touch_amoled_1_8)
elseif(TARGET __idf_esp32_s3_touch_amoled_1_8)
    set(pet_bsp __idf_esp32_s3_touch_amoled_1_8)
else()
    message(FATAL_ERROR "Expected the Waveshare AMOLED 1.8 board component")
endif()
target_compile_definitions(${pet_bsp} PRIVATE esp_lcd_panel_reset=pet_amoled_panel_reset)
# The pinned port reserves a full strip even at zero rotation. Prefer PSRAM
# for that scratch alone. Keep the DMA-facing draw buffer on its original
# allocator. Generate a build-local copy, leaving both component caches intact.
get_target_property(port_dir lvgl_port_lib SOURCE_DIR)
set(display_src src/lvgl9/esp_lvgl_port_disp.c)
set(display_input "${port_dir}/${display_src}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${display_input}")
file(SHA256 "${display_input}" display_sha)
if(NOT display_sha STREQUAL "af81a6f58582fe8979029ded3b3d50558e1e427bf9d2e9f493193f1fa672cc30")
    message(FATAL_ERROR "Review scratch allocation when changing esp_lvgl_port")
endif()
file(READ "${display_input}" original_display)
string(REPLACE
    "disp_ctx->draw_buffs[2] = heap_caps_malloc(buffer_size * color_bytes, buff_caps);"
    "disp_ctx->draw_buffs[2] = buff_caps == MALLOC_CAP_DEFAULT
            ? heap_caps_malloc_prefer(buffer_size * color_bytes, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, buff_caps)
            : heap_caps_malloc(buffer_size * color_bytes, buff_caps);"
    app_display "${original_display}")
get_target_property(port_sources lvgl_port_lib SOURCES)
if(app_display STREQUAL original_display OR NOT display_src IN_LIST port_sources)
    message(FATAL_ERROR "Expected LVGL 9 display allocation was not found")
endif()
set(display_output "${CMAKE_CURRENT_BINARY_DIR}/pet_lvgl_port_disp.c")
file(CONFIGURE OUTPUT "${display_output}" CONTENT "${app_display}" @ONLY)
list(REMOVE_ITEM port_sources "${display_src}")
set_property(TARGET lvgl_port_lib PROPERTY SOURCES "${port_sources};${display_output}")
