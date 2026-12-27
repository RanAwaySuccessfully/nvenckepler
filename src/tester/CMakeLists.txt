cmake_minimum_required(VERSION 3.28...3.30)

find_package(Threads REQUIRED)

add_executable(${CMAKE_PROJECT_NAME}-test)

target_sources(${CMAKE_PROJECT_NAME}-test PRIVATE tester.cpp)
target_include_directories(${CMAKE_PROJECT_NAME}-test BEFORE PRIVATE "${FFnvcodec_INCLUDE_DIR}")
target_link_libraries(${CMAKE_PROJECT_NAME}-test PRIVATE FFnvcodec::FFnvcodec Threads::Threads ${CMAKE_DL_LIBS})

# The tester is launched beside the plugin, including in the local rundir.
add_dependencies(${CMAKE_PROJECT_NAME} ${CMAKE_PROJECT_NAME}-test)
set_target_properties(
  ${CMAKE_PROJECT_NAME}-test
  PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/rundir/$<CONFIG>"
)

if(WIN32)
  install(TARGETS ${CMAKE_PROJECT_NAME}-test RUNTIME DESTINATION "${CMAKE_PROJECT_NAME}/bin/64bit")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  install(TARGETS ${CMAKE_PROJECT_NAME}-test RUNTIME DESTINATION "${CMAKE_INSTALL_LIBDIR}/obs-plugins")
endif()
