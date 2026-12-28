# Offline regression checks for the pinned Windows prebuilt dependency.
cmake_minimum_required(VERSION 3.28...3.30)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/common/buildspec_common.cmake")

if(DEFINED fixture)
  # Exercise the real package loop without building OBS or downloading anything.
  function(_setup_obs_studio)
  endfunction()
  set(OS_WINDOWS FALSE)
  set(CMAKE_CURRENT_SOURCE_DIR "${fixture}")
  set(dependencies_dir "${fixture}/.deps")
  set(dependencies_list prebuilt)
  set(arch x64)
  set(platform windows-x64)
  set(prebuilt_filename "windows-deps-VERSION-ARCH.zip")
  set(prebuilt_destination "obs-deps-VERSION-ARCH")
  set(CMAKE_PREFIX_PATH "${fixture}/unrelated")
  _check_dependencies()
  get_property(prefixes CACHE CMAKE_PREFIX_PATH PROPERTY VALUE)
  if(NOT "${dependencies_dir}/obs-deps-v0.2.0-x64" IN_LIST prefixes)
    message(FATAL_ERROR "Pinned package missing from search paths")
  endif()
  return()
endif()

file(READ "${CMAKE_CURRENT_LIST_DIR}/../../buildspec.json" spec)
string(JSON tag GET "${spec}" dependencies prebuilt version)
string(JSON internal GET "${spec}" dependencies prebuilt contentVersion windows-x64)
if(NOT tag STREQUAL "v0.2.0" OR NOT internal STREQUAL "2025.07.11")
  message(FATAL_ERROR "Expected separate package and content versions")
endif()
message(STATUS "PASS: pinned release tag and internal VERSION are separate")

string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef test_id)
set(work "${CMAKE_CURRENT_BINARY_DIR}/build_obs_deps_version_tests/${test_id}")
set(deps "${work}/.deps")
set(destination "${deps}/obs-deps-v0.2.0-x64")
set(archive "${deps}/windows-deps-v0.2.0-x64.zip")
set(stamp "${deps}/.dependency_prebuilt_x64.sha256")
set(internal_file "${destination}/share/obs-deps/VERSION")
file(MAKE_DIRECTORY "${deps}" "${work}/source/share/obs-deps")
file(WRITE "${work}/unrelated/share/obs-deps/VERSION" "2025.07.11\n")

function(make_archive version)
  file(WRITE "${work}/source/share/obs-deps/VERSION" "${version}\n")
  file(WRITE "${work}/source/payload.txt" "fixture payload")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${archive}" --format=zip share payload.txt
    WORKING_DIRECTORY "${work}/source"
    COMMAND_ERROR_IS_FATAL ANY
  )
  file(SHA256 "${archive}" hash)
  string(
    JSON fixture_spec
    SET "${spec}"
    dependencies
    prebuilt
    hashes
    windows-x64
    "\"${hash}\""
  )
  file(WRITE "${work}/buildspec.json" "${fixture_spec}")
  set(hash "${hash}" PARENT_SCOPE)
endfunction()

function(run_check expected)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" "-Dfixture=${work}" -P "${CMAKE_CURRENT_LIST_FILE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
  )
  set(log "${output}\n${error}")
  if(expected STREQUAL "success")
    if(NOT result EQUAL 0 OR log MATCHES "Newer|Older")
      message(FATAL_ERROR "Unexpected result: ${log}")
    endif()
  elseif(result EQUAL 0 OR NOT log MATCHES "${expected}")
    message(FATAL_ERROR "Expected rejection '${expected}': ${log}")
  endif()
  set(last_log "${log}" PARENT_SCOPE)
endfunction()

make_archive("2025.07.11")
run_check(success)
file(READ "${stamp}" actual_stamp)
if(NOT actual_stamp STREQUAL hash OR NOT EXISTS "${destination}/payload.txt")
  message(FATAL_ERROR "Fresh extraction did not produce expected marker and files")
endif()
message(STATUS "PASS: fresh pinned archive extracts and records its hash")

# Prove the valid extraction does not need an archive, even with a different prefix first.
file(RENAME "${archive}" "${archive}.saved")
run_check(success)
if(NOT last_log MATCHES "skipped")
  message(FATAL_ERROR "Valid cache was not reused")
endif()
file(RENAME "${archive}.saved" "${archive}")
message(STATUS "PASS: matching pinned extraction reused without false version warning")

# An unrelated prefix must not mask damaged or outdated pinned contents.
file(WRITE "${internal_file}" "2024.01.01\n")
run_check(success)
file(READ "${internal_file}" actual)
if(NOT actual STREQUAL "2025.07.11\n" OR last_log MATCHES "skipped")
  message(FATAL_ERROR "Incorrect extracted version was not repaired")
endif()
message(STATUS "PASS: wrong internal version re-extracted despite unrelated valid prefix")

file(REMOVE "${internal_file}")
run_check(success)
if(NOT EXISTS "${internal_file}")
  message(FATAL_ERROR "Missing VERSION was not restored")
endif()
message(STATUS "PASS: missing VERSION repaired from verified archive")

file(WRITE "${stamp}" "stale")
run_check(success)
file(READ "${stamp}" actual_stamp)
if(NOT actual_stamp STREQUAL hash OR last_log MATCHES "skipped")
  message(FATAL_ERROR "Stale hash marker did not force repair")
endif()
message(STATUS "PASS: stale hash marker forces verified extraction")

# Corruption must not replace the existing extraction.
file(WRITE "${stamp}" "stale")
file(APPEND "${archive}" "corrupted")
run_check("Invalid SHA256")
if(NOT EXISTS "${destination}/payload.txt")
  message(FATAL_ERROR "Existing extraction removed before archive verification")
endif()
message(STATUS "PASS: corrupt cached archive rejected before replacing extraction")

make_archive("2024.01.01")
run_check("Invalid internal VERSION")
if(EXISTS "${stamp}")
  message(FATAL_ERROR "Incorrect archive version was marked as valid")
endif()
message(STATUS "PASS: hash-valid archive with unexpected internal version rejected")

file(REMOVE_RECURSE "${work}")
