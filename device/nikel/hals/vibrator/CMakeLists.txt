cmake_minimum_required(VERSION 3.20)

project(nikel_vibrator CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT NIKEL_AIDL_GEN)
    message(FATAL_ERROR "NIKEL_AIDL_GEN must point at the generated AIDL tree")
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

file(GLOB_RECURSE AIDL_SOURCES "${NIKEL_AIDL_GEN}/android/*.cpp")
if(NOT AIDL_SOURCES)
    message(FATAL_ERROR "no generated AIDL sources under ${NIKEL_AIDL_GEN}")
endif()

add_executable(android.hardware.vibrator-service.nikel
    src/Vibrator.cpp
    src/VibratorManager.cpp
    src/main.cpp
    ${AIDL_SOURCES}
)

target_include_directories(android.hardware.vibrator-service.nikel PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${NIKEL_AIDL_GEN}"
    "${NIKEL_BINDER_CPP_INCLUDE}"
    "${NIKEL_BINDER_PLATFORM_INCLUDE}"
)

target_compile_definitions(android.hardware.vibrator-service.nikel PRIVATE
    BINDER_STABILITY_SUPPORT
)

target_compile_options(android.hardware.vibrator-service.nikel PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-deprecated-declarations
)

target_link_libraries(android.hardware.vibrator-service.nikel PRIVATE
    "${NIKEL_BINDER_NDK}"
    log
)

install(TARGETS android.hardware.vibrator-service.nikel
        RUNTIME DESTINATION bin/hw)
