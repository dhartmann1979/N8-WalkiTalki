# PC-Simulator: rendert die Oberfläche ohne Hardware und speichert Bildschirmfotos (PNG).
#   cmake -S sim -B build/sim && cmake --build build/sim -j && build/sim/n8sim docs/screenshots
cmake_minimum_required(VERSION 3.16)
project(n8sim C)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(LVGL_DIR "" CACHE PATH "Pfad zu LVGL 9.2.2 (leer = automatisch laden)")
if(LVGL_DIR STREQUAL "")
  include(FetchContent)
  FetchContent_Declare(lvgl GIT_REPOSITORY https://github.com/lvgl/lvgl.git GIT_TAG v9.2.2 GIT_SHALLOW TRUE)
  FetchContent_GetProperties(lvgl)
  if(NOT lvgl_POPULATED)
    FetchContent_Populate(lvgl)
  endif()
  set(LVGL_DIR ${lvgl_SOURCE_DIR})
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
file(GLOB_RECURSE LVGL_SRC ${LVGL_DIR}/src/*.c)
file(GLOB UI_SRC ${ROOT}/src/ui/*.c ${ROOT}/src/ui/fonts/*.c ${ROOT}/src/app/*.c)

add_library(lvgl STATIC ${LVGL_SRC})
target_include_directories(lvgl PUBLIC ${LVGL_DIR} ${LVGL_DIR}/src ${ROOT}/include)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)

find_package(PNG REQUIRED)
add_executable(n8sim main.c ${UI_SRC})
target_link_libraries(n8sim lvgl PNG::PNG m)
target_compile_options(n8sim PRIVATE -Wall -Wno-unused-function)
