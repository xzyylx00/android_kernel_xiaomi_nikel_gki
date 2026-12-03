cmake_minimum_required(VERSION 3.20)

project(nikel_lights CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Filled in by build-lights.sh.
if(NOT NIKEL_AIDL_GEN_VINTF)
    message(FATAL_ERROR "NIKEL_AIDL_GEN_VINTF must point at the generated vintf AIDL tree")
endif()
if(NOT NIKEL_AIDL_GEN_SYSTEM)
    message(FATAL_ERROR "NIKEL_AIDL_GEN_SYSTEM must point at the generated system AIDL tree")
endif()
if(NOT NIKEL_BINDER_NDK)
    message(FATAL_ERROR "NIKEL_BINDER_NDK must point at libbinder_ndk.so")
endif()
if(NOT NIKEL_BINDER_PLATFORM_INCLUDE)
    message(FATAL_ERROR "NIKEL_BINDER_PLATFORM_INCLUDE is required")
endif()
if(NOT NIKEL_BINDER_CPP_INCLUDE)
    message(FATAL_ERROR "NIKEL_BINDER_CPP_INCLUDE is required")
endif()

file(GLOB_RECURSE AIDL_SOURCES_VINTF "${NIKEL_AIDL_GEN_VINTF}/android/hardware/light/*.cpp")
file(GLOB_RECURSE AIDL_SOURCES_SYSTEM "${NIKEL_AIDL_GEN_SYSTEM}/android/hardware/light/*.cpp")
if(NOT AIDL_SOURCES_VINTF)
    message(FATAL_ERROR "no generated vintf AIDL sources under ${NIKEL_AIDL_GEN_VINTF}")
endif()
if(NOT AIDL_SOURCES_SYSTEM)
    message(FATAL_ERROR "no generated system AIDL sources under ${NIKEL_AIDL_GEN_SYSTEM}")
endif()

# The generated AIDL tree is compiled once per stability flavour and linked into
# the matching executable.  The production service is vintf-stable; the
# -runtime flavour exists only so the HAL can be exercised on a booted device
# whose servicemanager already cached a VINTF manifest without this HAL.
add_library(nikel_light_aidl_vintf STATIC ${AIDL_SOURCES_VINTF})
add_library(nikel_light_aidl_system STATIC ${AIDL_SOURCES_SYSTEM})

target_include_directories(nikel_light_aidl_vintf PUBLIC
    "${NIKEL_AIDL_GEN_VINTF}"
    "${NIKEL_BINDER_CPP_INCLUDE}"
    "${NIKEL_BINDER_PLATFORM_INCLUDE}"
)
target_include_directories(nikel_light_aidl_system PUBLIC
    "${NIKEL_AIDL_GEN_SYSTEM}"
    "${NIKEL_BINDER_CPP_INCLUDE}"
    "${NIKEL_BINDER_PLATFORM_INCLUDE}"
)
foreach(lib nikel_light_aidl_vintf nikel_light_aidl_system)
    target_compile_definitions(${lib} PUBLIC BINDER_STABILITY_SUPPORT)
    target_compile_options(${lib} PRIVATE
        -Wall
        -Wextra
        -Wno-unused-parameter
        -Wno-unused-private-field
        -Wno-missing-field-initializers
        -Wno-deprecated-declarations
    )
endforeach()

set(NIKEL_LIGHTS_COMMON_SOURCES
    src/Led.cpp
    src/Lights.cpp
    src/Main.cpp
)

add_executable(android.hardware.light-service.nikel ${NIKEL_LIGHTS_COMMON_SOURCES})
target_include_directories(android.hardware.light-service.nikel PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(android.hardware.light-service.nikel PRIVATE
    BINDER_STABILITY_SUPPORT
)
target_compile_options(android.hardware.light-service.nikel PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-private-field
    -Wno-missing-field-initializers
    -Wno-deprecated-declarations
)
target_link_libraries(android.hardware.light-service.nikel PRIVATE
    nikel_light_aidl_vintf
    "${NIKEL_BINDER_NDK}"
    log
)

add_executable(android.hardware.light-service.nikel-runtime ${NIKEL_LIGHTS_COMMON_SOURCES})
target_include_directories(android.hardware.light-service.nikel-runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(android.hardware.light-service.nikel-runtime PRIVATE
    BINDER_STABILITY_SUPPORT
)
target_compile_options(android.hardware.light-service.nikel-runtime PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-private-field
    -Wno-missing-field-initializers
    -Wno-deprecated-declarations
)
target_link_libraries(android.hardware.light-service.nikel-runtime PRIVATE
    nikel_light_aidl_system
    "${NIKEL_BINDER_NDK}"
    log
)

add_executable(nikel-light-test test/LightTest.cpp)
target_include_directories(nikel-light-test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(nikel-light-test PRIVATE
    BINDER_STABILITY_SUPPORT
)
target_compile_options(nikel-light-test PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-private-field
    -Wno-missing-field-initializers
    -Wno-deprecated-declarations
)
target_link_libraries(nikel-light-test PRIVATE
    nikel_light_aidl_vintf
    "${NIKEL_BINDER_NDK}"
    log
)

add_executable(nikel-light-test-runtime test/LightTest.cpp)
target_include_directories(nikel-light-test-runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(nikel-light-test-runtime PRIVATE
    BINDER_STABILITY_SUPPORT
)
target_compile_options(nikel-light-test-runtime PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-private-field
    -Wno-missing-field-initializers
    -Wno-deprecated-declarations
)
target_link_libraries(nikel-light-test-runtime PRIVATE
    nikel_light_aidl_system
    "${NIKEL_BINDER_NDK}"
    log
)

install(TARGETS android.hardware.light-service.nikel
        RUNTIME DESTINATION bin/hw)
install(TARGETS nikel-light-test
        RUNTIME DESTINATION bin)
