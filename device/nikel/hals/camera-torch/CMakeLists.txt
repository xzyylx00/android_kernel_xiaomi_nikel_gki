cmake_minimum_required(VERSION 3.20)

project(nikel_camera_torch CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Filled in by build.sh.
foreach(var
        NIKEL_AIDL_GEN
        NIKEL_CAMERA_METADATA_IMPL_LIB
        NIKEL_BINDER_NDK
        NIKEL_BINDER_PLATFORM_INCLUDE
        NIKEL_BINDER_CPP_INCLUDE
        NIKEL_CAMERA_METADATA_INCLUDE
        NIKEL_CUTILS_INCLUDE)
    if(NOT ${var})
        message(FATAL_ERROR "${var} is required")
    endif()
endforeach()

file(GLOB_RECURSE AIDL_SOURCES "${NIKEL_AIDL_GEN}/android/*.cpp")
if(NOT AIDL_SOURCES)
    message(FATAL_ERROR "no generated AIDL sources under ${NIKEL_AIDL_GEN}")
endif()

add_executable(android.hardware.camera.provider-service.nikel
    src/main.cpp
    src/CameraProvider.cpp
    src/CameraDevice.cpp
    ${AIDL_SOURCES}
)

target_include_directories(android.hardware.camera.provider-service.nikel PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${NIKEL_AIDL_GEN}"
    "${NIKEL_CAMERA_METADATA_INCLUDE}"
    "${NIKEL_CUTILS_INCLUDE}"
    "${NIKEL_BINDER_CPP_INCLUDE}"
    "${NIKEL_BINDER_PLATFORM_INCLUDE}"
)

target_compile_definitions(android.hardware.camera.provider-service.nikel PRIVATE
    BINDER_STABILITY_SUPPORT
)

target_compile_options(android.hardware.camera.provider-service.nikel PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-deprecated-declarations
)

target_link_libraries(android.hardware.camera.provider-service.nikel PRIVATE
    "${NIKEL_CAMERA_METADATA_IMPL_LIB}"
    "${NIKEL_BINDER_NDK}"
    log
)

install(TARGETS android.hardware.camera.provider-service.nikel
        RUNTIME DESTINATION bin/hw)
