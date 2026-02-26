cmake_minimum_required(VERSION 3.22.1)

project(prismgl VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

set(PRISMGL_SOURCES
    src/prismgl.cpp
    src/gl_wrapper.cpp
    src/shader_cache.cpp
    src/upscaler.cpp
    src/instancing.cpp
    src/jni_bridge.cpp
)

add_library(prismgl SHARED ${PRISMGL_SOURCES})

target_include_directories(prismgl PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

find_library(LOG_LIB      log)
find_library(ANDROID_LIB  android)
find_library(EGL_LIB      EGL)
find_library(GLES3_LIB    GLESv3)

target_link_libraries(prismgl
    ${LOG_LIB}
    ${ANDROID_LIB}
    ${EGL_LIB}
    ${GLES3_LIB}
    m
)

target_compile_options(prismgl PRIVATE
    -Wall
    -Wextra
    -O3
    -ffast-math
    -fvisibility=hidden
)

target_compile_definitions(prismgl PRIVATE
    PRISMGL_BUILDING_SHARED
    $<$<CONFIG:Debug>:PRISMGL_DEBUG>
)

set_target_properties(prismgl PROPERTIES
    OUTPUT_NAME "prismgl"
    SOVERSION   ${PROJECT_VERSION_MAJOR}
)
