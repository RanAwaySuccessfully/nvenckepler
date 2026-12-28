# Cross-host packaging regression. No OBS, CUDA, NVENC or network needed.
cmake_minimum_required(VERSION 3.28...3.30)

if(NOT DEFINED TEST_BINARY_DIR)
  set(TEST_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/build_windows_layout_tests")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef test_id)
set(work "${TEST_BINARY_DIR}/${test_id}")
set(build "${work}/build")
file(MAKE_DIRECTORY "${work}")

function(check_layout layout)
  set(prefix "${work}/stage-${layout}")
  if(layout STREQUAL "default")
    # Test the default on a fresh cache, with no explicit layout option.
    set(args "")
    set(bin "${prefix}/nvenckepler/bin/64bit")
    set(other "${prefix}/nvenckepler")
  elseif(layout STREQUAL "modern")
    set(args "-DNVENCKEPLER_WINDOWS_PLUGIN_LAYOUT:STRING=modern")
    set(bin "${prefix}/nvenckepler")
    set(other "${prefix}/nvenckepler/bin/64bit")
  else()
    set(args "-DNVENCKEPLER_WINDOWS_PLUGIN_LAYOUT:STRING=legacy")
    set(bin "${prefix}/nvenckepler/bin/64bit")
    set(other "${prefix}/nvenckepler")
  endif()

  execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_LIST_DIR}" -B "${build}" -DCMAKE_BUILD_TYPE=RelWithDebInfo ${args}
    COMMAND_ERROR_IS_FATAL ANY
  )
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${build}" --config RelWithDebInfo
    COMMAND_ERROR_IS_FATAL ANY
  )
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${build}" --config RelWithDebInfo --prefix "${prefix}"
    COMMAND_ERROR_IS_FATAL ANY
  )

  foreach(binary nvenckepler.dll nvenckepler-test.exe)
    if(NOT EXISTS "${bin}/${binary}" OR EXISTS "${other}/${binary}")
      message(FATAL_ERROR "${layout}: wrong install location for ${binary}")
    endif()
  endforeach()

  if(EXISTS "${build}/pdb-expected")
    if(NOT EXISTS "${bin}/nvenckepler.pdb" OR EXISTS "${other}/nvenckepler.pdb")
      message(FATAL_ERROR "${layout}: wrong install location for plugin debug symbols")
    endif()
  endif()

  set(resource "data/locale/en-US.ini")
  if(NOT EXISTS "${prefix}/nvenckepler/${resource}")
    message(FATAL_ERROR "${layout}: missing installed resource")
  endif()
  execute_process(
    COMMAND
      "${CMAKE_COMMAND}" -E compare_files "${CMAKE_CURRENT_LIST_DIR}/${resource}" "${prefix}/nvenckepler/${resource}"
    RESULT_VARIABLE resource_compare
  )
  if(NOT resource_compare EQUAL 0)
    message(FATAL_ERROR "${layout}: installed resource changed")
  endif()

  message(STATUS "PASS: ${layout} layout; co-located plugin/tester and unchanged resource structure")
endfunction()

check_layout(default)
# Reconfigure the same build tree to verify the installed destinations change.
check_layout(modern)
check_layout(legacy)

execute_process(
  COMMAND
    "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_LIST_DIR}" -B "${build}" "-DNVENCKEPLER_WINDOWS_PLUGIN_LAYOUT:STRING=invalid"
  RESULT_VARIABLE invalid_result
  OUTPUT_VARIABLE invalid_stdout
  ERROR_VARIABLE invalid_stderr
)
if(invalid_result EQUAL 0 OR NOT invalid_stderr MATCHES "NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT must be")
  message(FATAL_ERROR "Invalid layout did not fail with the expected diagnostic: ${invalid_stdout}\n${invalid_stderr}")
endif()
message(STATUS "PASS: invalid layout rejected")
message(STATUS "All layout checks passed; files in ${work}")
