cmake_minimum_required(VERSION 3.20)

project(modlet VERSION 0.3.0 LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(modlet_build_options INTERFACE)
target_compile_options(
  modlet_build_options
  INTERFACE
    -Wall -Wextra -Wpedantic
    -ffunction-sections
    -fdata-sections
)

# -ffunction-sections / -fdata-sections place each function/object in its own
# section, enabling consumers to drop unused code with -Wl,--gc-sections at
# link time. The library itself does not force gc-sections; consumers add that
# flag to their own link step when they want the size reduction.

option(MODLET_ENABLE_CLIENT "Build the non-blocking client" ON)
option(MODLET_ENABLE_SERVER "Build the PDU server" ON)
option(MODLET_ENABLE_RTU "Build RTU framing and POSIX serial support" ON)
option(MODLET_ENABLE_TCP "Build TCP framing and POSIX socket support" ON)

if(MODLET_ENABLE_CLIENT AND NOT MODLET_ENABLE_RTU AND NOT MODLET_ENABLE_TCP)
  message(
    FATAL_ERROR
    "MODLET_ENABLE_CLIENT requires MODLET_ENABLE_RTU or MODLET_ENABLE_TCP"
  )
endif()

option(
  MODLET_SANITIZE
  "Build with AddressSanitizer and UndefinedBehaviorSanitizer"
  OFF
)
option(
  MODLET_WERROR
  "Treat compiler warnings as errors"
  OFF
)
if(MODLET_WERROR)
  target_compile_options(modlet_build_options INTERFACE -Werror)
endif()
option(
  MODLET_LTO
  "Enable link-time optimization"
  OFF
)
if(MODLET_SANITIZE)
  target_compile_options(modlet_build_options INTERFACE
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
  )
  target_link_options(
    modlet_build_options
    INTERFACE
      -fsanitize=address,undefined
  )
endif()

option(
  MODLET_ENABLE_FILE_RECORDS
  "Build FC 14/15 file-record codecs and server dispatch"
  ON
)

option(
  MODLET_ENABLE_DEVICE_ID
  "Build FC 2B/0E device-identification codec and server dispatch"
  ON
)

set(
  MODLET_CRC_MODE
  "nibble"
  CACHE STRING "CRC-16 mode: bitwise, nibble (32-byte table), or table (512-byte table)"
)

set_property(CACHE MODLET_CRC_MODE PROPERTY STRINGS "bitwise" "nibble" "table")

if(NOT MODLET_CRC_MODE STREQUAL "bitwise" AND NOT MODLET_CRC_MODE STREQUAL "nibble" AND NOT MODLET_CRC_MODE STREQUAL "table")
  message(FATAL_ERROR "Invalid MODLET_CRC_MODE '${MODLET_CRC_MODE}'; must be 'bitwise', 'nibble', or 'table'")
endif()

set(MODLET_SOURCES
  src/cursor.c
  src/validate.c
  src/pdu_read_registers.c
  src/pdu_read_bits.c
  src/pdu_write_single.c
  src/pdu_mask_write_register.c
  src/pdu_write_multiple.c
  src/pdu_read_write_registers.c
  src/pdu_exception.c
)

if(MODLET_ENABLE_DEVICE_ID)
  list(APPEND MODLET_SOURCES src/pdu_device_id.c)
endif()

if(MODLET_ENABLE_FILE_RECORDS)
  list(APPEND MODLET_SOURCES src/pdu_read_file_record.c src/pdu_write_file_record.c)
endif()

if(MODLET_ENABLE_SERVER)
  list(APPEND MODLET_SOURCES src/server.c)
endif()
if(MODLET_ENABLE_RTU)
  list(APPEND MODLET_SOURCES src/crc16.c src/rtu.c)
endif()
if(MODLET_ENABLE_TCP)
  list(APPEND MODLET_SOURCES src/tcp.c)
endif()
if(MODLET_ENABLE_CLIENT)
  list(APPEND MODLET_SOURCES src/client.c)
endif()

add_library(modlet STATIC ${MODLET_SOURCES})
target_compile_features(modlet PUBLIC c_std_99)
target_include_directories(modlet PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_definitions(modlet PUBLIC
  MODLET_ENABLE_CLIENT=$<BOOL:${MODLET_ENABLE_CLIENT}>
  MODLET_ENABLE_SERVER=$<BOOL:${MODLET_ENABLE_SERVER}>
  MODLET_ENABLE_RTU=$<BOOL:${MODLET_ENABLE_RTU}>
  MODLET_ENABLE_TCP=$<BOOL:${MODLET_ENABLE_TCP}>
  MODLET_ENABLE_FILE_RECORDS=$<BOOL:${MODLET_ENABLE_FILE_RECORDS}>
  MODLET_ENABLE_DEVICE_ID=$<BOOL:${MODLET_ENABLE_DEVICE_ID}>
)

if(MODLET_CRC_MODE STREQUAL "table")
  target_compile_definitions(modlet PUBLIC MODLET_CRC_MODE=2)
elseif(MODLET_CRC_MODE STREQUAL "nibble")
  target_compile_definitions(modlet PUBLIC MODLET_CRC_MODE=1)
else()
  target_compile_definitions(modlet PUBLIC MODLET_CRC_MODE=0)
endif()
target_link_libraries(modlet PRIVATE $<BUILD_INTERFACE:modlet_build_options>)

if(MODLET_LTO)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT modlet_ipo_supported LANGUAGES C)
  if(modlet_ipo_supported)
    set_target_properties(modlet PROPERTIES INTERPROCEDURAL_OPTIMIZATION TRUE)
  else()
    message(WARNING "MODLET_LTO=ON but interprocedural optimization is not supported by this compiler; ignoring.")
  endif()
endif()

option(MODLET_BUILD_BENCHMARKS "Build standalone codec benchmarks" OFF)
option(MODLET_BUILD_EXAMPLES "Build example server/client programs" OFF)
if(MODLET_BUILD_BENCHMARKS)
  add_executable(modlet_bench benchmarks/bench_codecs.c)
  target_link_libraries(modlet_bench PRIVATE modlet modlet_build_options)
endif()

option(MODLET_FUZZ "Build Clang libFuzzer harnesses" OFF)
if(MODLET_FUZZ)
  if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "MODLET_FUZZ requires Clang")
  endif()
  set(MODLET_FUZZ_FLAGS
    -fsanitize=fuzzer-no-link,address,undefined
    -fno-omit-frame-pointer
    -g
  )
  add_library(modlet_fuzz_support STATIC ${MODLET_SOURCES})
  target_include_directories(modlet_fuzz_support PUBLIC include)
  target_compile_definitions(modlet_fuzz_support PUBLIC
    MODLET_ENABLE_CLIENT=$<BOOL:${MODLET_ENABLE_CLIENT}>
    MODLET_ENABLE_SERVER=$<BOOL:${MODLET_ENABLE_SERVER}>
    MODLET_ENABLE_RTU=$<BOOL:${MODLET_ENABLE_RTU}>
    MODLET_ENABLE_TCP=$<BOOL:${MODLET_ENABLE_TCP}>
    MODLET_ENABLE_DEVICE_ID=$<BOOL:${MODLET_ENABLE_DEVICE_ID}>
  )
  target_link_libraries(modlet_fuzz_support PRIVATE modlet_build_options)
  target_compile_options(modlet_fuzz_support PRIVATE ${MODLET_FUZZ_FLAGS})

  set(MODLET_FUZZ_TARGETS pdu)
  if(MODLET_ENABLE_RTU)
    list(APPEND MODLET_FUZZ_TARGETS rtu)
  endif()
  if(MODLET_ENABLE_TCP)
    list(APPEND MODLET_FUZZ_TARGETS tcp)
  endif()
  foreach(name IN LISTS MODLET_FUZZ_TARGETS)
    add_executable(fuzz_${name} fuzz/fuzz_${name}.c)
    target_link_libraries(
      fuzz_${name}
      PRIVATE modlet_fuzz_support modlet_build_options
    )
    target_compile_options(fuzz_${name} PRIVATE ${MODLET_FUZZ_FLAGS})
    target_link_options(
      fuzz_${name}
      PRIVATE
        -fsanitize=fuzzer,address,undefined
    )
  endforeach()
endif()

if((MODLET_ENABLE_CLIENT OR MODLET_ENABLE_SERVER) AND
   (MODLET_ENABLE_RTU OR MODLET_ENABLE_TCP))
  add_library(modlet_posix STATIC src/port_posix.c)
  target_link_libraries(modlet_posix PUBLIC modlet)
  target_link_libraries(
    modlet_posix
    PRIVATE $<BUILD_INTERFACE:modlet_build_options>
  )
endif()

install(TARGETS modlet EXPORT modletTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
if(TARGET modlet_posix)
  install(TARGETS modlet_posix EXPORT modletTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  )
endif()
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

set(MODLET_CMAKE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/modlet")
configure_package_config_file(
  cmake/modletConfig.cmake.in
  "${CMAKE_CURRENT_BINARY_DIR}/modletConfig.cmake"
  INSTALL_DESTINATION "${MODLET_CMAKE_INSTALL_DIR}"
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/modletConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY SameMajorVersion
)
install(EXPORT modletTargets
  FILE modletTargets.cmake
  NAMESPACE modlet::
  DESTINATION "${MODLET_CMAKE_INSTALL_DIR}"
)
install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/modletConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/modletConfigVersion.cmake"
  DESTINATION "${MODLET_CMAKE_INSTALL_DIR}"
)
install(FILES LICENSE README.md CHANGELOG.md
  DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/modlet"
)
install(FILES
  docs/concepts/architecture.md
  docs/reference/api.md
  docs/benchmarks/README.md
  docs/reference/compatibility.md
  docs/decisions.md
  docs/reference/protocol.md
  docs/releases.md
  docs/guides/testing.md
  DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/modlet/docs"
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND MODLET_BUILD_EXAMPLES)
  if(MODLET_ENABLE_SERVER AND (MODLET_ENABLE_RTU OR MODLET_ENABLE_TCP))
    add_executable(modlet_example_server examples/server.c examples/example_utils.c)
    target_link_libraries(
      modlet_example_server
      PRIVATE modlet_posix modlet_build_options
    )
  endif()

  if(MODLET_ENABLE_CLIENT AND (MODLET_ENABLE_RTU OR MODLET_ENABLE_TCP))
    add_executable(modlet_example_client examples/client.c examples/example_utils.c)
    target_link_libraries(
      modlet_example_client
      PRIVATE modlet_posix modlet_build_options
    )
  endif()

  if(MODLET_ENABLE_SERVER AND MODLET_ENABLE_RTU)
    add_executable(modlet_example_bare_metal_server examples/bare_metal_server.c)
    target_link_libraries(
      modlet_example_bare_metal_server
      PRIVATE modlet modlet_build_options
    )
  endif()
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(CTest)
if(BUILD_TESTING)

function(modlet_add_test name)
    set(oneValueArgs TARGET SOURCE INCLUDE_DIRS LINK_LIBRARIES)
    cmake_parse_arguments(ARG "" "${oneValueArgs}" "NO_UNITY" ${ARGN})

    if(ARG_TARGET)
        set(_target ${ARG_TARGET})
    else()
        set(_target modlet_test_${name})
    endif()

    if(ARG_SOURCE)
        set(_source ${ARG_SOURCE})
    else()
        set(_source tests/test_${name}.c)
    endif()

    add_executable(${_target} ${_source})

    if(ARG_INCLUDE_DIRS)
        target_include_directories(${_target} PRIVATE ${ARG_INCLUDE_DIRS})
    endif()

    set(_libs modlet modlet_build_options)
    if(NOT ARG_NO_UNITY)
        list(APPEND _libs unity)
    endif()
    if(ARG_LINK_LIBRARIES)
        list(APPEND _libs ${ARG_LINK_LIBRARIES})
    endif()
    target_link_libraries(${_target} PRIVATE ${_libs})

    add_test(NAME ${name} COMMAND ${_target})
endfunction()

  add_executable(modlet_feature_config_probe tests/test_feature_config.c)
  target_link_libraries(
    modlet_feature_config_probe
    PRIVATE modlet modlet_build_options
  )
  if(TARGET modlet_posix)
    target_link_libraries(modlet_feature_config_probe PRIVATE modlet_posix)
  endif()
  add_test(NAME feature_config_probe COMMAND modlet_feature_config_probe)

  if(MODLET_FEATURE_MATRIX_CHILD)
    return()
  endif()

  include(FetchContent)
  FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.7.0
  )
  FetchContent_MakeAvailable(unity)

  modlet_add_test(bytes INCLUDE_DIRS src)

  if(MODLET_ENABLE_RTU)
    modlet_add_test(crc16)
  endif()

  modlet_add_test(cursor INCLUDE_DIRS src)

  modlet_add_test(pdu_read_registers)

  modlet_add_test(pdu_read_bits)

  modlet_add_test(pdu_write_single)

  modlet_add_test(pdu_mask_write_register)

  modlet_add_test(pdu_write_multiple)

  modlet_add_test(pdu_read_write_registers)

  if(MODLET_ENABLE_DEVICE_ID)
    modlet_add_test(pdu_device_id)
  endif()

  if(MODLET_ENABLE_FILE_RECORDS)
    modlet_add_test(pdu_read_file_record)

    modlet_add_test(pdu_write_file_record)
  endif()

  modlet_add_test(validation)

  if(MODLET_ENABLE_SERVER)
    modlet_add_test(server)

    if(MODLET_ENABLE_RTU AND MODLET_ENABLE_TCP)
      modlet_add_test(server_broadcast INCLUDE_DIRS examples)
    endif()
  endif()

  if(MODLET_ENABLE_RTU)
    modlet_add_test(rtu)
  endif()

  if(MODLET_ENABLE_TCP)
    modlet_add_test(tcp)
  endif()

  if(MODLET_ENABLE_CLIENT)
    modlet_add_test(client)
  endif()

  if(MODLET_ENABLE_CLIENT AND MODLET_ENABLE_SERVER
      AND MODLET_ENABLE_RTU AND MODLET_ENABLE_TCP)
    modlet_add_test(port LINK_LIBRARIES modlet_posix)

    if(MODLET_ENABLE_FILE_RECORDS AND MODLET_ENABLE_DEVICE_ID)
      add_executable(modlet_interop interop/modlet_interop.c)
      target_link_libraries(
        modlet_interop
        PRIVATE modlet_posix modlet_build_options
      )
    endif()

    add_test(NAME feature_matrix
      COMMAND ${CMAKE_COMMAND}
        "-DMODLET_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DMODLET_MATRIX_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}/feature-matrix"
        "-DMODLET_CMAKE_GENERATOR=${CMAKE_GENERATOR}"
        "-DMODLET_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/feature_matrix.cmake"
    )
  endif()
endif()
endif()

option(MODLET_ARM_COMPILE_CHECK "Compile-check port_posix.c for ARM bare-metal" OFF)
if(MODLET_ARM_COMPILE_CHECK)
  find_program(ARM_CC arm-none-eabi-gcc)
  if(ARM_CC)
    execute_process(
      COMMAND ${ARM_CC} -std=c99 -Wall -Wextra -Wpedantic -Werror
        -mcpu=cortex-m0plus -mthumb
        -DMODLET_ENABLE_RTU=1 -DMODLET_ENABLE_TCP=1
        -DMODLET_ENABLE_CLIENT=1 -DMODLET_ENABLE_SERVER=1
        -I ${CMAKE_CURRENT_SOURCE_DIR}/include
        -c ${CMAKE_CURRENT_SOURCE_DIR}/src/port_posix.c
        -o ${CMAKE_CURRENT_BINARY_DIR}/port_posix_arm.o
      OUTPUT_VARIABLE ARM_OUTPUT
      ERROR_VARIABLE ARM_ERROR
      RESULT_VARIABLE ARM_RESULT
      OUTPUT_QUIET ERROR_QUIET
    )
    if(NOT ARM_RESULT EQUAL 0)
      message(FATAL_ERROR "ARM compile check failed:\n${ARM_ERROR}")
    endif()
  else()
    message(WARNING "MODLET_ARM_COMPILE_CHECK=ON but arm-none-eabi-gcc not found; skipping.")
  endif()
endif()
