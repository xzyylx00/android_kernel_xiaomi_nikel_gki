cmake_minimum_required(VERSION 3.20)

project(nikel_sensors CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# All of these are provided by build-sensors.sh.
foreach(required
        NIKEL_AIDL_GEN
        NIKEL_BINDER_NDK
        NIKEL_BINDER_CPP_INCLUDE
        NIKEL_BINDER_PLATFORM_INCLUDE
        NIKEL_FMQ_INCLUDE
        NIKEL_FMQ_BASE
        NIKEL_LIBBASE_INCLUDE
        NIKEL_LIBCUTILS_INCLUDE
        NIKEL_LIBUTILS_INCLUDE
        NIKEL_LIBLOG_INCLUDE
        NIKEL_FMQ_SRC
        NIKEL_LIBCUTILS
        NIKEL_LIBUTILS)
    if(NOT ${required})
        message(FATAL_ERROR "${required} is required")
    endif()
endforeach()

file(GLOB_RECURSE AIDL_SOURCES "${NIKEL_AIDL_GEN}/android/*.cpp")
if(NOT AIDL_SOURCES)
    message(FATAL_ERROR "no generated AIDL sources under ${NIKEL_AIDL_GEN}")
endif()

set(NIKEL_SENSORS_INCLUDES
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${NIKEL_AIDL_GEN}"
    "${NIKEL_FMQ_INCLUDE}"
    "${NIKEL_FMQ_BASE}"
    "${NIKEL_LIBBASE_INCLUDE}"
    "${NIKEL_LIBCUTILS_INCLUDE}"
    "${NIKEL_LIBUTILS_INCLUDE}"
    "${NIKEL_LIBLOG_INCLUDE}"
    "${NIKEL_BINDER_CPP_INCLUDE}"
    "${NIKEL_BINDER_PLATFORM_INCLUDE}")

set(NIKEL_SENSORS_LIBS
    "${NIKEL_BINDER_NDK}"
    "${NIKEL_LIBCUTILS}"
    "${NIKEL_LIBUTILS}"
    log)

set(NIKEL_SENSORS_COMMON_SOURCES
    src/Sensors.cpp
    src/IioSensor.cpp
    src/FmqCompat.cpp
    "${NIKEL_FMQ_SRC}/EventFlag.cpp"
    ${AIDL_SOURCES})

# Production target: @VintfStability AIDL + AIBinder_markVintfStability().
add_executable(android.hardware.sensors-service.nikel
    src/Main.cpp
    ${NIKEL_SENSORS_COMMON_SOURCES})

target_include_directories(android.hardware.sensors-service.nikel PRIVATE
    ${NIKEL_SENSORS_INCLUDES})
target_compile_definitions(android.hardware.sensors-service.nikel PRIVATE
    BINDER_STABILITY_SUPPORT)
target_compile_options(android.hardware.sensors-service.nikel PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-private-field
    -Wno-missing-field-initializers
    -Wno-deprecated-declarations
    -Wno-deprecated-copy-with-user-provided-copy)
target_link_libraries(android.hardware.sensors-service.nikel PRIVATE
    ${NIKEL_SENSORS_LIBS})

# Runtime smoke-test variant: same code but WITHOUT BINDER_STABILITY_SUPPORT,
# so BnSensors::createBinder() does not call AIBinder_markVintfStability().
# When the binder is flattened, libbinder marks it with the local (system)
# stability, which servicemanager accepts without a VINTF declaration.  This
# is only for testing on an already-booted device; it is never staged.
add_executable(android.hardware.sensors-service.nikel-runtime
    src/Main.cpp
    ${NIKEL_SENSORS_COMMON_SOURCES})

target_include_directories(android.hardware.sensors-service.nikel-runtime PRIVATE
    ${NIKEL_SENSORS_INCLUDES})
target_compile_options(android.hardware.sensors-service.nikel-runtime PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-private-field
    -Wno-missing-field-initializers
    -Wno-deprecated-declarations
    -Wno-deprecated-copy-with-user-provided-copy)
target_link_libraries(android.hardware.sensors-service.nikel-runtime PRIVATE
    ${NIKEL_SENSORS_LIBS})

# Optional on-device smoke client used by test.sh.  It talks to the service
# directly (getSensorsList / initialize / activate / FMQ read) so the HAL can be
# validated without relying on sensorservice's binding path.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/sensors_hal_smoke.cpp")
    add_executable(sensors_hal_smoke
        tools/sensors_hal_smoke.cpp
        src/FmqCompat.cpp
        "${NIKEL_FMQ_SRC}/EventFlag.cpp"
        ${AIDL_SOURCES})
    target_include_directories(sensors_hal_smoke PRIVATE
        ${NIKEL_SENSORS_INCLUDES})
    target_compile_definitions(sensors_hal_smoke PRIVATE
        BINDER_STABILITY_SUPPORT)
    target_compile_options(sensors_hal_smoke PRIVATE
        -Wall
        -Wextra
        -Wno-unused-parameter
        -Wno-unused-private-field
        -Wno-missing-field-initializers
        -Wno-deprecated-declarations
        -Wno-deprecated-copy-with-user-provided-copy)
    target_link_libraries(sensors_hal_smoke PRIVATE
        ${NIKEL_SENSORS_LIBS})

    add_executable(sensors_hal_smoke-runtime
        tools/sensors_hal_smoke.cpp
        src/FmqCompat.cpp
        "${NIKEL_FMQ_SRC}/EventFlag.cpp"
        ${AIDL_SOURCES})
    target_include_directories(sensors_hal_smoke-runtime PRIVATE
        ${NIKEL_SENSORS_INCLUDES})
    target_compile_options(sensors_hal_smoke-runtime PRIVATE
        -Wall
        -Wextra
        -Wno-unused-parameter
        -Wno-unused-private-field
        -Wno-missing-field-initializers
        -Wno-deprecated-declarations
        -Wno-deprecated-copy-with-user-provided-copy)
    target_link_libraries(sensors_hal_smoke-runtime PRIVATE
        ${NIKEL_SENSORS_LIBS})
endif()

install(TARGETS android.hardware.sensors-service.nikel
        RUNTIME DESTINATION bin/hw)
