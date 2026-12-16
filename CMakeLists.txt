cmake_minimum_required(VERSION 3.20)

project(modlet VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(modlet_build_options INTERFACE)
target_compile_options(modlet_build_options INTERFACE -Wall -Wextra -Wpedantic -Werror)

option(MODLET_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(MODLET_SANITIZE)
  target_compile_options(modlet_build_options INTERFACE
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
  )
  target_link_options(modlet_build_options INTERFACE -fsanitize=address,undefined)
endif()

set(MODLET_SOURCES
  src/crc16.c
  src/cursor.c
  src/validate.c
  src/pdu_read_registers.c
  src/pdu_read_bits.c
  src/pdu_write_single.c
  src/pdu_mask_write_register.c
  src/pdu_write_multiple.c
  src/pdu_read_write_registers.c
  src/pdu_device_id.c
  src/pdu_exception.c
  src/server.c
  src/rtu.c
  src/tcp.c
  src/client.c
)

add_library(modlet STATIC ${MODLET_SOURCES})
target_include_directories(modlet PUBLIC include)
target_link_libraries(modlet PRIVATE modlet_build_options)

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
  target_link_libraries(modlet_fuzz_support PRIVATE modlet_build_options)
  target_compile_options(modlet_fuzz_support PRIVATE ${MODLET_FUZZ_FLAGS})

  foreach(name IN ITEMS rtu tcp pdu)
    add_executable(fuzz_${name} fuzz/fuzz_${name}.c)
    target_link_libraries(fuzz_${name} PRIVATE modlet_fuzz_support modlet_build_options)
    target_compile_options(fuzz_${name} PRIVATE ${MODLET_FUZZ_FLAGS})
    target_link_options(fuzz_${name} PRIVATE -fsanitize=fuzzer,address,undefined)
  endforeach()
endif()

add_library(modlet_posix STATIC
  src/port_posix.c
)
target_link_libraries(modlet_posix PUBLIC modlet)
target_link_libraries(modlet_posix PRIVATE modlet_build_options)

add_executable(modlet_example_server examples/server.c)
target_link_libraries(modlet_example_server PRIVATE modlet_posix modlet_build_options)

add_executable(modlet_example_client examples/client.c)
target_link_libraries(modlet_example_client PRIVATE modlet_posix modlet_build_options)

include(CTest)
if(BUILD_TESTING)
  include(FetchContent)
  FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.7.0
  )
  FetchContent_MakeAvailable(unity)

  add_executable(modlet_test_bytes tests/test_bytes.c)
  target_include_directories(modlet_test_bytes PRIVATE src)
  target_link_libraries(modlet_test_bytes PRIVATE unity modlet modlet_build_options)
  add_test(NAME bytes COMMAND modlet_test_bytes)

  add_executable(modlet_test_crc16 tests/test_crc16.c)
  target_link_libraries(modlet_test_crc16 PRIVATE unity modlet modlet_build_options)
  add_test(NAME crc16 COMMAND modlet_test_crc16)

  add_executable(modlet_test_cursor tests/test_cursor.c)
  target_include_directories(modlet_test_cursor PRIVATE src)
  target_link_libraries(modlet_test_cursor PRIVATE unity modlet modlet_build_options)
  add_test(NAME cursor COMMAND modlet_test_cursor)

  add_executable(modlet_test_pdu_read_registers tests/test_pdu_read_registers.c)
  target_link_libraries(modlet_test_pdu_read_registers PRIVATE unity modlet modlet_build_options)
  add_test(NAME pdu_read_registers COMMAND modlet_test_pdu_read_registers)

  add_executable(modlet_test_pdu_read_bits tests/test_pdu_read_bits.c)
  target_link_libraries(modlet_test_pdu_read_bits PRIVATE unity modlet modlet_build_options)
  add_test(NAME pdu_read_bits COMMAND modlet_test_pdu_read_bits)

  add_executable(modlet_test_pdu_write_single tests/test_pdu_write_single.c)
  target_link_libraries(modlet_test_pdu_write_single PRIVATE unity modlet modlet_build_options)
  add_test(NAME pdu_write_single COMMAND modlet_test_pdu_write_single)

  add_executable(modlet_test_pdu_mask_write_register tests/test_pdu_mask_write_register.c)
  target_link_libraries(modlet_test_pdu_mask_write_register PRIVATE unity modlet
                                                                    modlet_build_options)
  add_test(NAME pdu_mask_write_register COMMAND modlet_test_pdu_mask_write_register)

  add_executable(modlet_test_pdu_write_multiple tests/test_pdu_write_multiple.c)
  target_link_libraries(modlet_test_pdu_write_multiple PRIVATE unity modlet modlet_build_options)
  add_test(NAME pdu_write_multiple COMMAND modlet_test_pdu_write_multiple)

  add_executable(modlet_test_pdu_read_write_registers tests/test_pdu_read_write_registers.c)
  target_link_libraries(modlet_test_pdu_read_write_registers PRIVATE unity modlet
                                                                        modlet_build_options)
  add_test(NAME pdu_read_write_registers COMMAND modlet_test_pdu_read_write_registers)

  add_executable(modlet_test_pdu_device_id tests/test_pdu_device_id.c)
  target_link_libraries(modlet_test_pdu_device_id PRIVATE unity modlet modlet_build_options)
  add_test(NAME pdu_device_id COMMAND modlet_test_pdu_device_id)

  add_executable(modlet_test_validation tests/test_validation.c)
  target_link_libraries(modlet_test_validation PRIVATE unity modlet modlet_build_options)
  add_test(NAME validation COMMAND modlet_test_validation)

  add_executable(modlet_test_server tests/test_server.c)
  target_link_libraries(modlet_test_server PRIVATE unity modlet modlet_build_options)
  add_test(NAME server COMMAND modlet_test_server)

  add_executable(modlet_test_server_broadcast tests/test_server_broadcast.c)
  target_include_directories(modlet_test_server_broadcast PRIVATE examples)
  target_link_libraries(modlet_test_server_broadcast PRIVATE unity modlet modlet_build_options)
  add_test(NAME server_broadcast COMMAND modlet_test_server_broadcast)

  add_executable(modlet_test_rtu tests/test_rtu.c)
  target_link_libraries(modlet_test_rtu PRIVATE unity modlet modlet_build_options)
  add_test(NAME rtu COMMAND modlet_test_rtu)

  add_executable(modlet_test_tcp tests/test_tcp.c)
  target_link_libraries(modlet_test_tcp PRIVATE unity modlet modlet_build_options)
  add_test(NAME tcp COMMAND modlet_test_tcp)

  add_executable(modlet_test_client tests/test_client.c)
  target_link_libraries(modlet_test_client PRIVATE unity modlet modlet_build_options)
  add_test(NAME client COMMAND modlet_test_client)

  add_executable(modlet_test_port tests/test_port.c)
  target_link_libraries(modlet_test_port PRIVATE unity modlet_posix modlet_build_options)
  add_test(NAME port COMMAND modlet_test_port)

  add_executable(modlet_interop interop/modlet_interop.c)
  target_link_libraries(modlet_interop PRIVATE modlet_posix modlet_build_options)
endif()
