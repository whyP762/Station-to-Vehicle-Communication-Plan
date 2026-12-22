# LVGL PC simulator (Win32 GDI backend, no SDL dependency)
#
# By default LVGL v8.3.11 is fetched from GitHub with FetchContent.
# If you are offline or have an existing LVGL 8.3.x tree, pass:
#   -DLVGL_DIR=C:/learnlib/ZK_Lib/LVGL_H7/LVGL
# (LVGL_DIR must contain lvgl.h and the src/ directory.)

set(LVGL_DIR "" CACHE PATH "Local LVGL v8.3.x source tree (contains lvgl.h and src/)")

if(LVGL_DIR)
    if(NOT EXISTS "${LVGL_DIR}/lvgl.h" OR NOT EXISTS "${LVGL_DIR}/src")
        message(FATAL_ERROR "LVGL_DIR='${LVGL_DIR}' does not look like an LVGL v8 source tree")
    endif()
    set(LVGL_ROOT "${LVGL_DIR}")
else()
    include(FetchContent)
    FetchContent_Declare(
        lvgl
        GIT_REPOSITORY https://github.com/lvgl/lvgl.git
        GIT_TAG        v8.3.11
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(lvgl)
    set(LVGL_ROOT "${lvgl_SOURCE_DIR}")
endif()

file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_ROOT}/src/*.c")

add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"   # lv_conf.h must come before LVGL's own lv_conf.h
    "${LVGL_ROOT}"
    "${LVGL_ROOT}/src"
)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)

add_executable(lvgl_sim
    src/main.c
    src/win32_backend.c
)

target_include_directories(lvgl_sim PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(lvgl_sim PRIVATE lvgl gdi32 user32 m)

if(MINGW)
    target_link_options(lvgl_sim PRIVATE -mconsole)
endif()
