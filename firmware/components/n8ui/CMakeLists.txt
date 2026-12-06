# N8-Oberfläche (src/ui, C + LVGL 9.2) als ESP-IDF-Komponente für die Rust-Firmware.
# Dieselben Quellen wie Arduino-Firmware und Simulator – so sieht alles gleich aus.
get_filename_component(N8_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
file(GLOB UI_SRCS "${N8_ROOT}/src/ui/*.c" "${N8_ROOT}/src/ui/fonts/*.c")

idf_component_register(
    SRCS ${UI_SRCS}
    INCLUDE_DIRS "." "${N8_ROOT}/src/ui"
    REQUIRES lvgl__lvgl)

# lv_conf.h der Arduino-Firmware nehmen (nicht die Kconfig-Werte der LVGL-Komponente)
idf_component_get_property(lvgl_lib lvgl__lvgl COMPONENT_LIB)
target_compile_definitions(${lvgl_lib} PUBLIC "LV_CONF_PATH=${N8_ROOT}/include/lv_conf.h" LV_KCONFIG_IGNORE
                                              LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(${lvgl_lib} PRIVATE -w)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-unused-function -Wno-format-truncation)
