#include "app.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "chat.h"
#include "game.h"
#include "net_client.h"

namespace tetris {
namespace {

std::string BoardSnapshot(const Game& game) {
  // Encode cells in row order and overlay the moving piece for the opponent.
  std::string cells(Board::kWidth * Board::kHeight, '0');
  for (int y = 0; y < Board::kHeight; ++y) {
    for (int x = 0; x < Board::kWidth; ++x) {
      cells[y * Board::kWidth + x] += static_cast<int>(game.board().At(x, y));
    }
  }
  if (game.state() == Game::State::kPlaying && !game.clearing_lines()) {
    for (const auto [x, y] : game.active_piece().Cells()) {
      if (x >= 0 && x < Board::kWidth && y >= 0 && y < Board::kHeight) {
        cells[y * Board::kWidth + x] =
            '0' + static_cast<int>(game.active_piece().kind());
      }
    }
  }
  return cells;
}

void AppendChatText(std::string& entry, std::string_view text) {
  // SDL provides UTF-8. Apply the chat limits at code point boundaries.
  auto characters = static_cast<std::size_t>(std::count_if(
      entry.begin(), entry.end(),
      [](unsigned char byte) { return !IsUtf8Continuation(byte); }));
  for (std::size_t offset = 0; offset < text.size();) {
    const auto lead = static_cast<unsigned char>(text[offset]);
    std::size_t next = offset + 1;
    while (next < text.size() && IsUtf8Continuation(text[next])) {
      ++next;
    }
    if (characters == kMaxChatCharacters ||
        entry.size() + next - offset > kMaxChatBytes) {
      break;
    }
    if (lead >= 32 && lead != 127 && !IsUtf8Continuation(lead)) {
      entry.append(text.substr(offset, next - offset));
      ++characters;
    }
    offset = next;
  }
}

}  // namespace

int App::Run() {
  if (!session_.ready() || !view_.Initialize()) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Startup failed: %s",
                 SDL_GetError());
    return EXIT_FAILURE;
  }
  if (!audio_.Initialize()) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Audio unavailable: %s",
                SDL_GetError());
  }

  enum class Phase { kSolo, kWaiting, kPlaying, kResult };
  enum class Input { kNone, kAddress, kCode, kChat };
  Phase phase = Phase::kSolo;
  Input input = Input::kNone;
  std::unique_ptr<NetClient> client;
  std::string address = "127.0.0.1";
  std::string entry;
  std::string status;
  std::string opponent;
  std::string last_board;
  std::vector<std::string> chat;
  std::string composition;
  Uint64 last_sync = 0;
  bool reported_top_out = false;

  const auto connect = [&](const std::string& code) {
    client = std::make_unique<NetClient>(address, code);
    opponent.clear();
    chat.clear();
    audio_.Stop();
    status = "Connecting...";
    phase = Phase::kWaiting;
  };
  const auto open_input = [&](Input mode, std::string value) {
    input = mode;
    entry = std::move(value);
    view_.SetTextInput(true);
  };
  const auto close_input = [&] {
    input = Input::kNone;
    composition.clear();
    view_.SetTextInput(false);
  };
  const auto add_chat = [&](std::string message) {
    if (chat.size() == kChatHistorySize) {
      chat.erase(chat.begin());
    }
    chat.push_back(std::move(message));
  };

  auto last_tick = SDL_GetTicks();
  while (true) {
    const auto now = SDL_GetTicks();
    auto elapsed =
        std::chrono::milliseconds{std::min<Uint64>(now - last_tick, 100)};
    last_tick = now;

    if (client) {
      auto update = client->Poll();
      for (const auto event : update.events) {
        switch (event) {
          case OnlineUpdate::Event::kCreated:
            status = "Share code " + update.room_code;
            break;
          case OnlineUpdate::Event::kStart:
            game_.Reset();
            elapsed = std::chrono::milliseconds::zero();
            last_board.clear();
            last_sync = 0;
            reported_top_out = false;
            status = "Room " + update.room_code;
            phase = Phase::kPlaying;
            opponent.assign(Board::kWidth * Board::kHeight, '0');
            break;
          case OnlineUpdate::Event::kWin:
            status = "You win";
            phase = Phase::kResult;
            break;
          case OnlineUpdate::Event::kLose:
            status = "You lose";
            phase = Phase::kResult;
            break;
          case OnlineUpdate::Event::kPeerLeft:
            status = "Opponent left";
            phase = Phase::kResult;
            break;
          case OnlineUpdate::Event::kClosed:
            status = "Connection closed";
            phase = Phase::kResult;
            break;
          case OnlineUpdate::Event::kError:
            status = "Room unavailable";
            phase = Phase::kResult;
            break;
        }
      }
      if (update.board && !opponent.empty()) {
        opponent = std::move(*update.board);
      }
      for (const auto& message : update.chat) {
        add_chat("Them: " + message);
      }
      if (phase == Phase::kResult) {
        client.reset();
        if (input == Input::kChat) {
          close_input();
        }
      }
    }

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        return EXIT_SUCCESS;
      }
      if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST && phase == Phase::kSolo &&
          game_.state() == Game::State::kPlaying) {
        game_.TogglePause();
        audio_.Stop();
      }
      if (input == Input::kChat && event.type == SDL_EVENT_TEXT_EDITING) {
        composition = event.edit.text;
      }
      if (input == Input::kChat && event.type == SDL_EVENT_TEXT_INPUT) {
        AppendChatText(entry, event.text.text);
        composition.clear();
      } else if (input != Input::kNone && event.type == SDL_EVENT_TEXT_INPUT) {
        for (const char character : std::string_view(event.text.text)) {
          constexpr std::string_view digits = "0123456789";
          constexpr std::string_view hostname =
              "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-.:";
          const bool is_digit =
              digits.find(character) != std::string_view::npos;
          if (input == Input::kCode && entry.size() < 6 && is_digit) {
            entry += character;
          } else if (input == Input::kAddress && entry.size() < 253 &&
                     (is_digit ||
                      hostname.find(character) != std::string_view::npos)) {
            entry += character;
          }
        }
      }
      if (event.type != SDL_EVENT_KEY_DOWN) {
        continue;
      }
      if (input != Input::kNone) {
        if (input == Input::kChat && !composition.empty()) {
          // Let the IME finish composition before handling chat shortcuts.
          continue;
        }
        if (input == Input::kChat && event.key.scancode == SDL_SCANCODE_V &&
            (event.key.mod & SDL_KMOD_CTRL)) {
          if (char* pasted = SDL_GetClipboardText()) {
            AppendChatText(entry, pasted);
            SDL_free(pasted);
          }
          continue;
        }
        if (event.key.scancode == SDL_SCANCODE_BACKSPACE && !entry.empty()) {
          while (input == Input::kChat && !entry.empty() &&
                 IsUtf8Continuation(entry.back())) {
            entry.pop_back();
          }
          if (!entry.empty()) {
            entry.pop_back();
          }
        } else if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
          close_input();
        } else if (event.key.scancode == SDL_SCANCODE_RETURN ||
                   event.key.scancode == SDL_SCANCODE_KP_ENTER) {
          if (input == Input::kAddress && !entry.empty()) {
            address = entry;
            status = "Address saved";
          } else if (input == Input::kCode && entry.size() == 6) {
            connect(entry);
          } else if (input == Input::kChat && !event.key.repeat) {
            if (IsChatText(entry)) {
              client->SendChat(entry);
              add_chat("You: " + entry);
            }
          } else {
            continue;
          }
          close_input();
        }
        continue;
      }
      if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
        return EXIT_SUCCESS;
      }
      if (!event.key.repeat) {
        if (event.key.scancode == SDL_SCANCODE_F5 && phase != Phase::kSolo) {
          client.reset();
          opponent.clear();
          chat.clear();
          status.clear();
          phase = Phase::kSolo;
          game_.Reset();
          audio_.Stop();
          elapsed = std::chrono::milliseconds::zero();
          continue;
        }
        if (phase == Phase::kPlaying && event.key.scancode == SDL_SCANCODE_F6) {
          open_input(Input::kChat, "");
          continue;
        }
        if (!client && event.key.scancode == SDL_SCANCODE_F2) {
          connect("");
          continue;
        }
        if (!client && event.key.scancode == SDL_SCANCODE_F3) {
          open_input(Input::kCode, "");
          continue;
        }
        if (!client && event.key.scancode == SDL_SCANCODE_F4) {
          open_input(Input::kAddress, address);
          continue;
        }
      }
      if (phase == Phase::kWaiting || phase == Phase::kResult) {
        continue;
      }

      switch (event.key.scancode) {
        case SDL_SCANCODE_LEFT:
          game_.Move(-1);
          break;
        case SDL_SCANCODE_RIGHT:
          game_.Move(1);
          break;
        case SDL_SCANCODE_UP:
          if (!event.key.repeat) {
            game_.Rotate();
          }
          break;
        case SDL_SCANCODE_SPACE:
          if (!event.key.repeat) {
            game_.HardDrop();
            elapsed = std::chrono::milliseconds::zero();
          }
          break;
        case SDL_SCANCODE_P:
          if (!event.key.repeat && phase == Phase::kSolo) {
            game_.TogglePause();
            if (game_.state() == Game::State::kPaused) {
              audio_.Stop();
            }
            elapsed = std::chrono::milliseconds::zero();
          }
          break;
        case SDL_SCANCODE_R:
          if (!event.key.repeat && phase == Phase::kSolo) {
            game_.Reset();
            audio_.Stop();
            elapsed = std::chrono::milliseconds::zero();
          }
          break;
        default:
          break;
      }
      audio_.Play(game_.TakeSound());
    }

    // Chat consumes gameplay input while online gravity keeps running.
    if ((phase == Phase::kSolo && input == Input::kNone) ||
        phase == Phase::kPlaying) {
      game_.Update(elapsed,
                   input != Input::kChat &&
                       SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_DOWN]);
    }
    audio_.Play(game_.TakeSound());
    if (phase == Phase::kPlaying && !reported_top_out) {
      // Limit board updates to once per 50 ms and send the final state immediately.
      if (now - last_sync >= 50 || game_.state() == Game::State::kOver) {
        auto cells = BoardSnapshot(game_);
        if (cells != last_board) {
          client->SendBoard(cells);
          last_board = std::move(cells);
        }
        last_sync = now;
      }
      if (game_.state() == Game::State::kOver) {
        client->ReportTopOut();
        reported_top_out = true;
        status = "Waiting for result";
      }
    }
    std::string prompt;
    if (input == Input::kAddress || input == Input::kCode) {
      prompt = (input == Input::kAddress ? "Server: " : "Room code: ");
      prompt +=
          entry.size() > 27 ? "..." + entry.substr(entry.size() - 27) : entry;
      prompt += '_';
    }
    const auto chat_prompt =
        input == Input::kChat ? entry + composition + '_' : "";
    if (!view_.Draw(game_, status, opponent, prompt, phase != Phase::kSolo,
                    chat, chat_prompt, phase == Phase::kPlaying)) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Drawing failed: %s",
                   SDL_GetError());
      return EXIT_FAILURE;
    }
    SDL_Delay(8);
  }
}

}  // namespace tetris
