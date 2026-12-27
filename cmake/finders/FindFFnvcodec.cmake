#[=======================================================================[.rst
FindFFnvcodec
-------------

Selects the pinned FFmpeg headers for the requested NVENC API version.
Both the plugin and its tester use FFnvcodec::FFnvcodec.

NVENCKEPLER_NVENC_API selects 11.0 (default) or 11.1.
NVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR permits an explicit local header
directory containing ffnvcodec/nvEncodeAPI.h for offline builds.
The API version is read from the selected header, not system pkg-config data.

#]=======================================================================]

include(FindPackageHandleStandardArgs)

if(NVENCKEPLER_NVENC_API STREQUAL "11.0")
  # nv-codec-headers n11.0.10.3
  set(_nvcodec_revision "625b3199e94db49e3bb0dc797fc4cffbf7115d81")
  set(_nvcodec_content nvcodec_11_0)
elseif(NVENCKEPLER_NVENC_API STREQUAL "11.1")
  # nv-codec-headers n11.1.5.3
  set(_nvcodec_revision "43d91706e097565f57b311e567f0219838bcc2f6")
  set(_nvcodec_content nvcodec_11_1)
else()
  message(FATAL_ERROR "NVENCKEPLER_NVENC_API must be 11.0 or 11.1 (got '${NVENCKEPLER_NVENC_API}').")
endif()

if(NVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR)
  set(FFnvcodec_INCLUDE_DIR "${NVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR}")
else()
  include(FetchContent)
  FetchContent_Declare(
    ${_nvcodec_content}
    GIT_REPOSITORY "https://github.com/FFmpeg/nv-codec-headers.git"
    GIT_TAG "${_nvcodec_revision}"
  )
  FetchContent_MakeAvailable(${_nvcodec_content})
  FetchContent_GetProperties(${_nvcodec_content} SOURCE_DIR _nvcodec_source_dir)
  set(FFnvcodec_INCLUDE_DIR "${_nvcodec_source_dir}/include")
endif()

# Do not accidentally use a different API from an installed obs-deps package,
# a previous CMake cache or pkg-config. Check all headers needed by the project.
foreach(
  _header
  nvEncodeAPI.h
  dynlink_cuda.h
  dynlink_cuviddec.h
  dynlink_loader.h
  dynlink_nvcuvid.h
)
  if(NOT EXISTS "${FFnvcodec_INCLUDE_DIR}/ffnvcodec/${_header}")
    message(FATAL_ERROR "Missing ffnvcodec/${_header} in '${FFnvcodec_INCLUDE_DIR}'.")
  endif()
endforeach()

file(
  STRINGS
  "${FFnvcodec_INCLUDE_DIR}/ffnvcodec/nvEncodeAPI.h"
  _nvcodec_major
  REGEX "^#define[ \t]+NVENCAPI_MAJOR_VERSION[ \t]+[0-9]+[ \t]*$"
)
file(
  STRINGS
  "${FFnvcodec_INCLUDE_DIR}/ffnvcodec/nvEncodeAPI.h"
  _nvcodec_minor
  REGEX "^#define[ \t]+NVENCAPI_MINOR_VERSION[ \t]+[0-9]+[ \t]*$"
)
string(REGEX REPLACE ".*[ \t]+([0-9]+)[ \t]*$" "\\1" _nvcodec_major "${_nvcodec_major}")
string(REGEX REPLACE ".*[ \t]+([0-9]+)[ \t]*$" "\\1" _nvcodec_minor "${_nvcodec_minor}")
set(FFnvcodec_VERSION "${_nvcodec_major}.${_nvcodec_minor}")

if(NOT FFnvcodec_VERSION STREQUAL NVENCKEPLER_NVENC_API)
  message(
    FATAL_ERROR
    "Selected NVENC API ${NVENCKEPLER_NVENC_API}, but '${FFnvcodec_INCLUDE_DIR}' contains API ${FFnvcodec_VERSION}."
  )
endif()

find_package_handle_standard_args(
  FFnvcodec
  REQUIRED_VARS FFnvcodec_INCLUDE_DIR
  VERSION_VAR FFnvcodec_VERSION
  HANDLE_VERSION_RANGE
)

if(FFnvcodec_FOUND AND NOT TARGET FFnvcodec::FFnvcodec)
  add_library(FFnvcodec::FFnvcodec INTERFACE IMPORTED)
  # The selected include directory must precede system/OBS dependency headers.
  set_target_properties(
    FFnvcodec::FFnvcodec
    PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${FFnvcodec_INCLUDE_DIR}" SYSTEM FALSE
  )
endif()

message(STATUS "nvenckepler NVENC API: ${FFnvcodec_VERSION} (${FFnvcodec_INCLUDE_DIR})")

include(FeatureSummary)
set_package_properties(
  FFnvcodec
  PROPERTIES
    URL "https://github.com/FFmpeg/nv-codec-headers/"
    DESCRIPTION "FFmpeg version of headers required to interface with NVIDIA's codec APIs."
)
