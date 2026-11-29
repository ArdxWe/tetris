#pragma once

#include <cstddef>
#include <string_view>

namespace blockfall {

inline constexpr std::size_t kMaxChatCharacters = 30;
inline constexpr std::size_t kMaxChatBytes = 4 * kMaxChatCharacters;
inline constexpr std::size_t kChatHistorySize = 6;

inline bool IsUtf8Continuation(unsigned char byte) {
  return (byte & 0xc0) == 0x80;
}

inline bool IsChatText(std::string_view text) {
  if (text.empty() || text.size() > kMaxChatBytes ||
      text.find_first_not_of(' ') == std::string_view::npos) {
    return false;
  }
  std::size_t characters = 0;
  for (unsigned char byte : text) {
    if (byte < 32 || byte == 127) {
      return false;
    }
    characters += !IsUtf8Continuation(byte);
  }
  return characters <= kMaxChatCharacters;
}

}  // namespace blockfall
