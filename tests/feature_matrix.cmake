function(check_configuration name client server rtu tcp filerecords deviceid)
  if(NOT filerecords)
    set(filerecords ON)
  endif()
  if(NOT deviceid)
    set(deviceid ON)
  endif()
  set(binary_dir "${MODLET_MATRIX_BINARY_DIR}/${name}")
  execute_process(
    COMMAND "${CMAKE_COMMAND}"
      -S "${MODLET_SOURCE_DIR}"
      -B "${binary_dir}"
      -G "${MODLET_CMAKE_GENERATOR}"
      "-DMODLET_ENABLE_CLIENT=${client}"
      "-DMODLET_ENABLE_SERVER=${server}"
      "-DMODLET_ENABLE_RTU=${rtu}"
      "-DMODLET_ENABLE_TCP=${tcp}"
      "-DMODLET_ENABLE_FILE_RECORDS=${filerecords}"
      "-DMODLET_ENABLE_DEVICE_ID=${deviceid}"
      -DMODLET_BUILD_EXAMPLES=ON
      -DBUILD_TESTING=ON
      -DMODLET_FEATURE_MATRIX_CHILD=ON
    RESULT_VARIABLE configure_result
    OUTPUT_VARIABLE configure_output
    ERROR_VARIABLE configure_error
  )
  if(NOT configure_result EQUAL 0)
    message(FATAL_ERROR
      "Feature configuration '${name}' failed:\n${configure_output}\n${configure_error}")
  endif()

  execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${binary_dir}" --config Release
      --target modlet_feature_config_probe ${ARGN}
    RESULT_VARIABLE build_result
    OUTPUT_VARIABLE build_output
    ERROR_VARIABLE build_error
  )
  if(NOT build_result EQUAL 0)
    message(FATAL_ERROR
      "Feature build '${name}' failed:\n${build_output}\n${build_error}")
  endif()

  execute_process(
    COMMAND "${MODLET_CTEST_COMMAND}" --test-dir "${binary_dir}" --output-on-failure
      -C Release -R "^feature_config_probe$"
    RESULT_VARIABLE probe_result
  )
  if(NOT probe_result EQUAL 0)
    message(FATAL_ERROR "Feature probe '${name}' failed with exit code ${probe_result}")
  endif()
endfunction()

check_configuration(client_rtu ON OFF ON OFF ON ON modlet_example_client)
check_configuration(client_tcp ON OFF OFF ON ON ON modlet_example_client)
check_configuration(server_rtu OFF ON ON OFF ON ON modlet_example_server)
check_configuration(server_tcp OFF ON OFF ON ON ON modlet_example_server)
check_configuration(rtu_only OFF OFF ON OFF ON ON)
check_configuration(tcp_only OFF OFF OFF ON ON ON)
check_configuration(server_pdu_only OFF ON OFF OFF ON ON)
check_configuration(pdu_only OFF OFF OFF OFF ON ON)
check_configuration(server_no_file_records OFF ON OFF OFF OFF ON)
check_configuration(server_no_device_id OFF ON OFF OFF ON OFF)

set(invalid_dir "${MODLET_MATRIX_BINARY_DIR}/client_without_transport")
execute_process(
  COMMAND "${CMAKE_COMMAND}"
    -S "${MODLET_SOURCE_DIR}"
    -B "${invalid_dir}"
    -G "${MODLET_CMAKE_GENERATOR}"
    -DMODLET_ENABLE_CLIENT=ON
    -DMODLET_ENABLE_SERVER=ON
    -DMODLET_ENABLE_RTU=OFF
    -DMODLET_ENABLE_TCP=OFF
    -DBUILD_TESTING=OFF
  RESULT_VARIABLE invalid_result
  OUTPUT_QUIET
  ERROR_QUIET
)
if(invalid_result EQUAL 0)
  message(FATAL_ERROR "Client configuration without a transport unexpectedly succeeded")
endif()
