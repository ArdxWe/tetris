cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(BlockfallClient LANGUAGES CXX)
  add_subdirectory(../shared shared)
endif()

find_package(SDL3 3.2 CONFIG REQUIRED)

add_executable(blockfall
  main.cc
  board.cc
  game.cc
  piece.cc
  piece_bag.cc
  app.cc
  audio.cc
  game_view.cc
  net_client.cc
  sdl_session.cc
)
set_target_properties(blockfall PROPERTIES
  OUTPUT_NAME Tetris
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF
)
target_link_libraries(blockfall PRIVATE SDL3::SDL3 blockfall_net)

set(icon_pixels "${CMAKE_CURRENT_SOURCE_DIR}/assets/blockfall.rgba")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${icon_pixels}")
file(READ "${icon_pixels}" icon_hex HEX)
string(REGEX REPLACE "(..)" "0x\\1," icon_bytes "${icon_hex}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/window_icon.h" CONTENT
  "#include <array>\ninline constexpr std::array kWindowIcon = std::to_array<unsigned char>({${icon_bytes}});\n"
)
target_include_directories(blockfall PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

if(WIN32)
  set_target_properties(blockfall PROPERTIES WIN32_EXECUTABLE ON)
  target_link_libraries(blockfall PRIVATE gdi32 user32)
  enable_language(RC)
  target_sources(blockfall PRIVATE assets/blockfall.rc)
  target_include_directories(blockfall PRIVATE assets)
  set_property(SOURCE assets/blockfall.rc APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/blockfall.ico"
  )
endif()

if(WIN32 AND TARGET SDL3::SDL3-shared)
  add_custom_command(TARGET blockfall POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:blockfall>"
    VERBATIM
  )
endif()
