#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace tetris {

inline constexpr std::size_t kMaxChatCharacters = 30;
inline constexpr std::size_t kMaxChatBytes = 4 * kMaxChatCharacters;
inline constexpr std::size_t kChatHistorySize = 6;

inline bool IsUtf8Continuation(unsigned char byte) {
  return (byte & 0xc0) == 0x80;
}

// Byte length of one strict UTF-8 code point, or 0 when the bytes at offset
// are truncated, overlong, a surrogate, or outside Unicode.
inline std::size_t Utf8SequenceLength(std::string_view text,
                                      std::size_t offset) {
  if (offset >= text.size()) {
    return 0;
  }
  const auto lead = static_cast<unsigned char>(text[offset]);
  std::size_t length = 0;
  if (lead < 0x80) {
    length = 1;
  } else if (lead >= 0xc2 && lead <= 0xdf) {
    length = 2;
  } else if (lead >= 0xe0 && lead <= 0xef) {
    length = 3;
  } else if (lead >= 0xf0 && lead <= 0xf4) {
    length = 4;
  } else {
    return 0;
  }
  if (offset + length > text.size()) {
    return 0;
  }
  for (std::size_t i = 1; i < length; ++i) {
    if (!IsUtf8Continuation(static_cast<unsigned char>(text[offset + i]))) {
      return 0;
    }
  }
  const auto second =
      length == 1 ? 0 : static_cast<unsigned char>(text[offset + 1]);
  if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second >= 0xa0) ||
      (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second >= 0x90)) {
    return 0;
  }
  return length;
}

inline bool IsChatText(std::string_view text) {
  if (text.empty() || text.size() > kMaxChatBytes ||
      text.find_first_not_of(' ') == std::string_view::npos) {
    return false;
  }
  std::size_t characters = 0;
  for (std::size_t offset = 0; offset < text.size();) {
    const auto length = Utf8SequenceLength(text, offset);
    const auto lead = static_cast<unsigned char>(text[offset]);
    if (length == 0 || (length == 1 && (lead < 32 || lead == 127))) {
      return false;
    }
    ++characters;
    offset += length;
  }
  return characters <= kMaxChatCharacters;
}

inline void AppendChatText(std::string& entry, std::string_view text) {
  // Keep the draft to well-formed code points so it stays inside IsChatText.
  std::size_t characters = 0;
  for (std::size_t offset = 0; offset < entry.size();) {
    const auto length = Utf8SequenceLength(entry, offset);
    if (length == 0) {
      break;
    }
    ++characters;
    offset += length;
  }
  for (std::size_t offset = 0; offset < text.size();) {
    const auto length = Utf8SequenceLength(text, offset);
    if (length == 0) {
      ++offset;
      continue;
    }
    const auto lead = static_cast<unsigned char>(text[offset]);
    if (length == 1 && (lead < 32 || lead == 127)) {
      offset += length;
      continue;
    }
    if (characters == kMaxChatCharacters ||
        entry.size() + length > kMaxChatBytes) {
      break;
    }
    entry.append(text.substr(offset, length));
    ++characters;
    offset += length;
  }
}

}  // namespace tetris
