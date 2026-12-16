cmake_minimum_required(VERSION 3.20)

project(modlet_package_consumer LANGUAGES C)

find_package(modlet CONFIG REQUIRED)

add_executable(modlet_package_consumer main.c)
target_link_libraries(modlet_package_consumer PRIVATE modlet::modlet)
if(TARGET modlet::modlet_posix)
  target_link_libraries(modlet_package_consumer PRIVATE modlet::modlet_posix)
  target_compile_definitions(modlet_package_consumer PRIVATE MODLET_PACKAGE_HAS_POSIX=1)
else()
  target_compile_definitions(modlet_package_consumer PRIVATE MODLET_PACKAGE_HAS_POSIX=0)
endif()
