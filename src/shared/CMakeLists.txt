include(FetchContent)
find_package(Threads REQUIRED)
set(asio_archive "https://codeload.github.com/chriskohlhoff/asio/tar.gz/refs/tags/asio-1-32-0")
set(json_archive "https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.11.3")
foreach(dependency asio json)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../build/net-deps/${dependency}.tar.gz")
    set(${dependency}_archive "${CMAKE_CURRENT_SOURCE_DIR}/../../build/net-deps/${dependency}.tar.gz")
  endif()
endforeach()
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(asio
  URL "${asio_archive}"
  URL_HASH SHA256=F1B94B80EEB00BB63A3C8CEF5047D4E409DF4D8A3FE502305976965827D95672
)
FetchContent_Declare(json
  URL "${json_archive}"
  URL_HASH SHA256=0D8EF5AF7F9794E3263480193C491549B2BA6CC74BB018906202ADA498A79406
)
FetchContent_MakeAvailable(asio json)

add_library(blockfall_net STATIC net_protocol.cc)
target_compile_features(blockfall_net PUBLIC cxx_std_20)
target_include_directories(blockfall_net PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(blockfall_net PUBLIC ASIO_STANDALONE)
target_include_directories(blockfall_net SYSTEM PUBLIC "${asio_SOURCE_DIR}/asio/include")
target_link_libraries(blockfall_net PUBLIC nlohmann_json::nlohmann_json Threads::Threads)
if(WIN32)
  target_compile_definitions(blockfall_net PUBLIC _WIN32_WINNT=0x0A00)
  target_link_libraries(blockfall_net PUBLIC ws2_32 mswsock)
endif()
