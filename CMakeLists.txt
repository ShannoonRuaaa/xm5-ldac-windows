cmake_minimum_required(VERSION 3.20)
project(ldac_a2dp C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
# Static CRT: tools and the service run on test machines without the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# --- libldac (AOSP external/libldac, Apache-2.0) ---------------------------
# ldaclib.c / ldacBT.c are "unity" files that #include the rest of src/.
set(LDAC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/libldac)

add_library(ldacBT_enc STATIC
    ${LDAC_DIR}/src/ldaclib.c
    ${LDAC_DIR}/src/ldacBT.c)
target_include_directories(ldacBT_enc PUBLIC ${LDAC_DIR}/inc PRIVATE ${LDAC_DIR}/src)
if(MSVC)
    # libldac is written for GCC/Clang: shim <unistd.h> and __attribute__((unused)).
    target_include_directories(ldacBT_enc PRIVATE third_party/compat)
    target_compile_options(ldacBT_enc PRIVATE /FI${CMAKE_CURRENT_SOURCE_DIR}/third_party/compat/msvc_compat.h)
    # Vendor code: silence warnings we are not going to fix upstream.
    target_compile_options(ldacBT_enc PRIVATE /W1 /wd4244 /wd4267)
endif()

add_library(ldacBT_abr STATIC ${LDAC_DIR}/abr/src/ldacBT_abr.c)
target_include_directories(ldacBT_abr PUBLIC ${LDAC_DIR}/abr/inc)
target_link_libraries(ldacBT_abr PUBLIC ldacBT_enc)
if(MSVC)
    target_compile_options(ldacBT_abr PRIVATE /W1)
endif()

# --- SBC encoder (AOSP system/embdrv/sbc/encoder, Apache-2.0) ---------------
set(SBC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sbc_encoder)
add_library(sbc_enc STATIC
    ${SBC_DIR}/srce/sbc_analysis.c
    ${SBC_DIR}/srce/sbc_dct.c
    ${SBC_DIR}/srce/sbc_dct_coeffs.c
    ${SBC_DIR}/srce/sbc_enc_bit_alloc_mono.c
    ${SBC_DIR}/srce/sbc_enc_bit_alloc_ste.c
    ${SBC_DIR}/srce/sbc_enc_coeffs.c
    ${SBC_DIR}/srce/sbc_encoder.c
    ${SBC_DIR}/srce/sbc_packing.c)
target_include_directories(sbc_enc PUBLIC ${SBC_DIR}/include)
if(MSVC)
    target_compile_options(sbc_enc PRIVATE /W1
        /FI${CMAKE_CURRENT_SOURCE_DIR}/third_party/compat/sbc_msvc_compat.h)
endif()

# --- AVDTP / A2DP protocol core --------------------------------------------
# Plain C, no heap, no CRT beyond memcpy/memset: the same sources are meant
# to be compiled into the KMDF driver later (stage 4).
add_library(avdtp STATIC
    avdtp/src/avdtp_msg.c
    avdtp/src/a2dp_codec.c
    avdtp/src/avdtp_source.c
    avdtp/src/avdtp_media.c
    avdtp/src/avrcp.c)
target_include_directories(avdtp PUBLIC avdtp/include)
if(MSVC)
    target_compile_options(avdtp PRIVATE /W4 /WX)
else()
    target_compile_options(avdtp PRIVATE -Wall -Wextra -Werror)
endif()

# --- tools ------------------------------------------------------------------
add_executable(ldacenc tools/ldacenc/ldacenc.c tools/ldacenc/wav.c)
target_link_libraries(ldacenc PRIVATE ldacBT_abr ldacBT_enc avdtp)

# --- encoder service (user mode) --------------------------------------------
add_library(ldacsvc_core STATIC
    service/settings.cpp service/capture.cpp service/resampler.cpp
    service/encoder.cpp service/sbc.cpp service/sinks.cpp service/session.cpp
    service/winsvc.cpp tools/ldacenc/wav.c)
target_compile_features(ldacsvc_core PUBLIC cxx_std_17)
target_compile_definitions(ldacsvc_core PUBLIC UNICODE _UNICODE NOMINMAX)
target_link_libraries(ldacsvc_core PUBLIC ldacBT_abr ldacBT_enc sbc_enc avdtp ole32 cfgmgr32 advapi32 bthprops avrt)
if(MSVC)
    target_compile_options(ldacsvc_core PUBLIC /W4 /utf-8)
endif()

add_executable(ldacsvc service/main.cpp)
target_link_libraries(ldacsvc PRIVATE ldacsvc_core)

# --- tests ------------------------------------------------------------------
enable_testing()
add_executable(avdtp_tests
    avdtp/tests/test_main.c
    avdtp/tests/test_msg.c
    avdtp/tests/test_codec.c
    avdtp/tests/test_loopback.c
    avdtp/tests/test_replay.c
    avdtp/tests/test_avrcp.c
    avdtp/tests/sim_sink.c)
target_link_libraries(avdtp_tests PRIVATE avdtp)
add_test(NAME avdtp_tests COMMAND avdtp_tests)

add_executable(service_tests service/tests/service_tests.cpp)
target_link_libraries(service_tests PRIVATE ldacsvc_core)
add_test(NAME service_tests COMMAND service_tests)

# Exercise the shipped Sony profile against the real libldac encoder/ABR.
add_executable(xm5_tests xm5/xm5_tests.cpp)
target_link_libraries(xm5_tests PRIVATE ldacsvc_core)
target_compile_definitions(xm5_tests PRIVATE XM5_PROFILE="${CMAKE_CURRENT_SOURCE_DIR}/xm5/settings.json")
add_test(NAME xm5_tests COMMAND xm5_tests)

# User-mode head tracking is isolated from the kernel/service and PCM path.
option(XM5_BUILD_HEAD_TRACKER "Build optional Sony head tracking tools" ON)
if(XM5_BUILD_HEAD_TRACKER)
    set(SHT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sony_head_tracker)
    add_library(sony_tracking_core STATIC ${SHT}/src/math.cpp ${SHT}/src/orientation.cpp
        ${SHT}/src/protocol.cpp ${SHT}/src/hid_descriptor.cpp)
    target_include_directories(sony_tracking_core PUBLIC ${SHT}/include)
    target_compile_features(sony_tracking_core PUBLIC cxx_std_20)
    add_library(xm5_pose STATIC tracking/pose.cpp)
    target_include_directories(xm5_pose PUBLIC tracking)
    target_link_libraries(xm5_pose PUBLIC sony_tracking_core)
    add_library(sony_tracking_windows STATIC ${SHT}/src/hid_backend.cpp
        ${SHT}/src/sensor_api_backend.cpp ${SHT}/src/logger.cpp ${SHT}/src/bluetooth_names.cpp)
    target_link_libraries(sony_tracking_windows PUBLIC xm5_pose)
    add_executable(xm5-headtrack tracking/main.cpp)
    target_link_libraries(xm5-headtrack PRIVATE sony_tracking_windows)
    if(MSVC)
        target_compile_options(xm5-headtrack PRIVATE /W4 /utf-8 /permissive-)
        target_compile_options(xm5_pose PRIVATE /W4 /WX)
    endif()
    add_executable(sony_tracking_tests ${SHT}/tests/test_main.cpp ${SHT}/tests/math_tests.cpp
        ${SHT}/tests/orientation_tests.cpp ${SHT}/tests/protocol_tests.cpp ${SHT}/tests/descriptor_tests.cpp)
    target_link_libraries(sony_tracking_tests PRIVATE sony_tracking_core)
    add_test(NAME sony_tracking_tests COMMAND sony_tracking_tests)
    add_executable(xm5_pose_tests tracking/tests.cpp)
    target_link_libraries(xm5_pose_tests PRIVATE xm5_pose)
    add_test(NAME xm5_pose_tests COMMAND xm5_pose_tests)
    # Simulation uses no Bluetooth, audio APIs, services or security changes.
    add_test(NAME xm5_tracking_simulation COMMAND xm5-headtrack --simulate --seconds 0.2)
    add_test(NAME xm5_tracking_controls COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass
        -File ${CMAKE_CURRENT_SOURCE_DIR}/tracking/smoke.ps1 -Executable $<TARGET_FILE:xm5-headtrack>)
    set_tests_properties(xm5_tracking_controls PROPERTIES TIMEOUT 20)
    add_library(xm5_spatial STATIC spatial/renderer.cpp)
    target_include_directories(xm5_spatial PUBLIC spatial PRIVATE third_party/openal_soft/include)
    target_link_libraries(xm5_spatial PUBLIC xm5_pose)
    target_compile_features(xm5_spatial PUBLIC cxx_std_20)
    if(MSVC)
        target_compile_options(xm5_spatial PRIVATE /W4 /WX)
    endif()
    add_executable(xm5_spatial_tests spatial/tests.cpp)
    target_link_libraries(xm5_spatial_tests PRIVATE xm5_spatial)
    add_test(NAME xm5_spatial_tests COMMAND xm5_spatial_tests)
    add_executable(xm5-spatial spatial/route.cpp tracking/input.cpp)
    target_link_libraries(xm5-spatial PRIVATE xm5_spatial sony_tracking_windows ole32 uuid avrt winmm)
    if(MSVC)
        target_compile_options(xm5-spatial PRIVATE /W4 /WX /utf-8)
    endif()
    add_executable(xm5_spatial_probe spatial/probe.cpp)
    target_link_libraries(xm5_spatial_probe PRIVATE ole32 uuid)
    target_compile_features(xm5_spatial_probe PRIVATE cxx_std_20)
    add_executable(xm5-sensor-recovery spatial/sensor-recovery.cpp)
    target_link_libraries(xm5-sensor-recovery PRIVATE setupapi newdev cfgmgr32)
endif()

# Manual hardware probe, deliberately excluded from unattended CTest runs.
add_executable(xm5_idle_probe xm5/idle_probe.cpp)
target_compile_features(xm5_idle_probe PRIVATE cxx_std_17)
target_link_libraries(xm5_idle_probe PRIVATE ole32 uuid)
if(MSVC)
    target_compile_options(xm5_idle_probe PRIVATE /W4 /WX)
endif()
