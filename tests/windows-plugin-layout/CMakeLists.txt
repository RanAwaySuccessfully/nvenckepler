cmake_minimum_required(VERSION 3.28...3.30)
project(windows_plugin_layout_test LANGUAGES C)

list(
  PREPEND
  CMAKE_MODULE_PATH
  "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/windows"
  "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/common"
)
include(helpers)

# Install real fixture build artifacts with the production layout helper.
# On non-Windows hosts these binaries are only named like Windows files.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/plugin.c" "int fixture(void) { return 0; }\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/tester.c" "int main(void) { return 0; }\n")
add_library(nvenckepler MODULE "${CMAKE_CURRENT_BINARY_DIR}/plugin.c")
set_target_properties(nvenckepler PROPERTIES PREFIX "" SUFFIX ".dll")
add_executable(nvenckepler-test "${CMAKE_CURRENT_BINARY_DIR}/tester.c")
set_target_properties(nvenckepler-test PROPERTIES SUFFIX ".exe")

if(MSVC)
  nvenckepler_install_windows_binary(nvenckepler nvenckepler WITH_PDB)
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/pdb-expected" "")
else()
  nvenckepler_install_windows_binary(nvenckepler nvenckepler)
endif()
nvenckepler_install_windows_binary(nvenckepler-test nvenckepler)
target_install_resources(nvenckepler)
