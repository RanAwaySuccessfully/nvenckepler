# Windows third-party OBS plugin installation layout.
include_guard(GLOBAL)

set(NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT "legacy" CACHE STRING "Windows plugin layout (legacy or modern)")
set_property(CACHE NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT PROPERTY STRINGS legacy modern)

if(NOT NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT STREQUAL "legacy" AND NOT NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT STREQUAL "modern")
  message(FATAL_ERROR "NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT must be 'legacy' or 'modern'.")
endif()

message(STATUS "nvenckepler Windows plugin layout: ${NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT}")

# Install all binaries in the same directory. The plugin resolves its tester
# relative to its own module path, regardless of the chosen layout.
function(nvenckepler_install_windows_binary target plugin)
  cmake_parse_arguments(PARSE_ARGV 2 _INSTALL "WITH_PDB" "" "")

  set(destination "${plugin}")
  if(NVENCKEPLER_WINDOWS_PLUGIN_LAYOUT STREQUAL "legacy")
    string(APPEND destination "/bin/64bit")
  endif()

  install(TARGETS ${target} RUNTIME DESTINATION "${destination}" LIBRARY DESTINATION "${destination}")

  if(_INSTALL_WITH_PDB)
    install(
      FILES "$<TARGET_PDB_FILE:${target}>"
      CONFIGURATIONS RelWithDebInfo Debug Release
      DESTINATION "${destination}"
      OPTIONAL
    )
  endif()
endfunction()
