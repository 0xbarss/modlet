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

add_executable(modlet_hello src/main.c)
target_link_libraries(modlet_hello PRIVATE modlet_build_options)

include(CTest)
if(BUILD_TESTING)
  include(FetchContent)
  FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.7.0
  )
  FetchContent_MakeAvailable(unity)

  add_executable(modlet_tests tests/test_smoke.c)
  target_link_libraries(modlet_tests PRIVATE unity modlet_build_options)

  add_test(NAME smoke COMMAND modlet_tests)
endif()
