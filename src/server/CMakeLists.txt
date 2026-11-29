cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(BlockfallServer LANGUAGES CXX)
  add_subdirectory(../shared shared)
endif()

add_executable(blockfall_server room_server.cc)
target_link_libraries(blockfall_server PRIVATE blockfall_net)
set_target_properties(blockfall_server PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
