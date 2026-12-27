# Windows OBS dependency builds must not share generator-specific caches.
include_guard(GLOBAL)

# OBS 31.1.1 reads the double member of a union for a boolean property.
# Correct only the known function in the extracted, pinned dependency.
function(_fix_windows_obs_bool source version)
  if(NOT version STREQUAL "31.1.1")
    return()
  endif()

  set(path "${source}/libobs/obs-properties.c")
  file(READ "${path}" contents)
  set(before [=[bool obs_property_list_item_bool(obs_property_t *p, size_t idx)
{
	struct list_data *data = get_list_fmt_data(p, OBS_COMBO_FORMAT_BOOL);
	return (data && idx < data->items.num) ? data->items.array[idx].d : false;
}]=])
  string(REPLACE "array[idx].d : false;" "array[idx].b : false;" after "${before}")
  string(FIND "${contents}" "${before}" old_pos)
  string(FIND "${contents}" "${after}" new_pos)
  if(NOT old_pos EQUAL -1 AND new_pos EQUAL -1)
    string(REPLACE "${before}" "${after}" contents "${contents}")
    file(WRITE "${path}" "${contents}")
    message(STATUS "Applied OBS 31.1.1 boolean property compatibility fix")
  elseif(NOT old_pos EQUAL -1 OR new_pos EQUAL -1)
    message(FATAL_ERROR "Unexpected OBS 31.1.1 boolean property implementation in ${path}")
  endif()
endfunction()

function(_prepare_windows_obs_source archive hash source version)
  set(marker "${source}/.nvenckepler-source-sha256")
  set(extracted_hash "")
  if(EXISTS "${marker}")
    file(READ "${marker}" extracted_hash)
  endif()
  if(NOT extracted_hash STREQUAL hash OR NOT EXISTS "${source}/CMakeLists.txt")
    file(SHA256 "${archive}" actual_hash)
    if(NOT actual_hash STREQUAL hash)
      message(FATAL_ERROR "OBS source archive checksum mismatch: ${archive}")
    endif()
    file(REMOVE_RECURSE "${source}")
    get_filename_component(parent "${source}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${parent}")
    if(NOT EXISTS "${source}/CMakeLists.txt")
      message(FATAL_ERROR "OBS source archive did not contain ${source}")
    endif()
    file(WRITE "${marker}" "${hash}")
  endif()
  _fix_windows_obs_bool("${source}" "${version}")
endfunction()

function(_windows_obs_generator_args out)
  set(platform "${CMAKE_GENERATOR_PLATFORM}")
  if(NOT platform)
    set(platform "${CMAKE_VS_PLATFORM_NAME}")
  endif()
  if(CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION AND NOT platform MATCHES "(^|,)version=")
    string(APPEND platform ",version=${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
  endif()
  set(args -G "${CMAKE_GENERATOR}" -A "${platform}")
  if(CMAKE_GENERATOR_TOOLSET)
    list(APPEND args -T "${CMAKE_GENERATOR_TOOLSET}")
  endif()
  if(CMAKE_GENERATOR_INSTANCE)
    list(APPEND args "-DCMAKE_GENERATOR_INSTANCE:INTERNAL=${CMAKE_GENERATOR_INSTANCE}")
  endif()
  set(${out} "${args}" PARENT_SCOPE)
endfunction()

function(_setup_windows_obs_studio source prefix version)
  # OBS also configures its 32-bit helper project inside the source tree.
  # A private extracted source directory isolates that cache as well.
  set(build "${source}/build_${CMAKE_VS_PLATFORM_NAME}")
  _windows_obs_generator_args(generator_args)

  message(STATUS "Configure OBS sources (${CMAKE_VS_PLATFORM_NAME})")
  execute_process(
    COMMAND
      "${CMAKE_COMMAND}" -S "${source}" -B "${build}" ${generator_args}
      -DOBS_CMAKE_VERSION:STRING=3.0.0 -DENABLE_PLUGINS:BOOL=OFF -DENABLE_FRONTEND:BOOL=OFF
      -DENABLE_SCRIPTING:BOOL=OFF "-DOBS_VERSION_OVERRIDE:STRING=${version}"
      "-DCMAKE_SYSTEM_VERSION:STRING=${CMAKE_SYSTEM_VERSION}" "-DCMAKE_PREFIX_PATH:STRING=${CMAKE_PREFIX_PATH}"
    COMMAND_ERROR_IS_FATAL ANY
  )
  foreach(config Debug Release)
    message(STATUS "Build OBS sources (${config} - ${CMAKE_VS_PLATFORM_NAME})")
    execute_process(
      COMMAND "${CMAKE_COMMAND}" --build "${build}" --target obs-frontend-api --config ${config} --parallel
      COMMAND_ERROR_IS_FATAL ANY
    )
    message(STATUS "Install OBS sources (${config} - ${CMAKE_VS_PLATFORM_NAME})")
    execute_process(
      COMMAND "${CMAKE_COMMAND}" --install "${build}" --component Development --config ${config} --prefix "${prefix}"
      COMMAND_ERROR_IS_FATAL ANY
    )
  endforeach()
  foreach(package libobs obs-frontend-api)
    if(NOT EXISTS "${prefix}/cmake/${package}Config.cmake")
      message(FATAL_ERROR "Missing bundled OBS package: ${package}")
    endif()
  endforeach()
endfunction()
