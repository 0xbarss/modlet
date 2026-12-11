cmake_minimum_required(VERSION 3.20)
project(modlet C)

add_executable(modlet_hello src/main.c)
set_target_properties(modlet_hello
  PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
)
target_compile_options(modlet_hello PRIVATE -Wall -Wextra -Wpedantic -Werror)

include(FetchContent)
FetchContent_Declare(unity
  GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
  GIT_TAG v2.7.0
)
FetchContent_MakeAvailable(unity)

add_executable(modlet_tests tests/test_smoke.c)
set_target_properties(modlet_tests
  PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
)
target_compile_options(modlet_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(modlet_tests PRIVATE unity)
enable_testing()
add_test(NAME smoke COMMAND modlet_tests)
