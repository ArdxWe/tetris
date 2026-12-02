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

class GameLoop {
 public:
  GameLoop(Game& game, GameView& view, Audio& audio)
      : game_(game), view_(view), audio_(audio) {}

  void PollNetwork(std::chrono::milliseconds& elapsed);
  bool ProcessEvents(std::chrono::milliseconds& elapsed);
  void UpdateGame(std::chrono::milliseconds elapsed);
  void SyncBoard(Uint64 now);
  bool Draw();

 private:
  enum class Phase { kSolo, kWaiting, kPlaying, kResult };
  enum class Input { kNone, kAddress, kCode, kChat };

  void Connect(const std::string& code);
  void HandleOnlineEvent(OnlineUpdate::Event event,
                         const std::string& room_code,
                         std::chrono::milliseconds& elapsed);
  void AddChat(std::string message);

  void OpenInput(Input mode, std::string value);
  void CloseInput();
  void AppendInputText(std::string_view text);
  void HandleInputKey(const SDL_KeyboardEvent& key);
  void SubmitInput(bool repeat);
  bool HandleShortcut(const SDL_KeyboardEvent& key,
                      std::chrono::milliseconds& elapsed);
  void HandleGameplayKey(const SDL_KeyboardEvent& key,
                         std::chrono::milliseconds& elapsed);

  Game& game_;
  GameView& view_;
  Audio& audio_;
  Phase phase_ = Phase::kSolo;
  Input input_ = Input::kNone;
  std::unique_ptr<NetClient> client_;
  std::string address_ = "127.0.0.1";
  std::string entry_;
  std::string composition_;
  std::string status_;
  std::string opponent_;
  std::vector<std::string> chat_;
  std::string last_board_;
  Uint64 last_sync_ = 0;
  bool reported_top_out_ = false;
};

void GameLoop::Connect(const std::string& code) {
  client_ = std::make_unique<NetClient>(address_, code);
  opponent_.clear();
  chat_.clear();
  audio_.Stop();
  status_ = "Connecting...";
  phase_ = Phase::kWaiting;
}

void GameLoop::PollNetwork(std::chrono::milliseconds& elapsed) {
  if (!client_) {
    return;
  }

  auto update = client_->Poll();
  for (const auto event : update.events) {
    HandleOnlineEvent(event, update.room_code, elapsed);
    if (phase_ == Phase::kResult) {
      // A result followed by socket closure still belongs on screen.
      break;
    }
  }
  if (update.board && !opponent_.empty()) {
    opponent_ = std::move(*update.board);
  }
  for (const auto& message : update.chat) {
    AddChat("Them: " + message);
  }
  if (phase_ == Phase::kResult) {
    client_.reset();
    if (input_ == Input::kChat) {
      CloseInput();
    }
  }
}

void GameLoop::HandleOnlineEvent(OnlineUpdate::Event event,
                                 const std::string& room_code,
                                 std::chrono::milliseconds& elapsed) {
  switch (event) {
    case OnlineUpdate::Event::kCreated:
      status_ = "Share code " + room_code;
      return;
    case OnlineUpdate::Event::kStart:
      game_.Reset();
      elapsed = std::chrono::milliseconds::zero();
      last_board_.clear();
      last_sync_ = 0;
      reported_top_out_ = false;
      status_ = "Room " + room_code;
      phase_ = Phase::kPlaying;
      opponent_.assign(Board::kWidth * Board::kHeight, '0');
      return;
    case OnlineUpdate::Event::kWin:
      status_ = "You win";
      break;
    case OnlineUpdate::Event::kLose:
      status_ = "You lose";
      break;
    case OnlineUpdate::Event::kPeerLeft:
      status_ = "Opponent left";
      break;
    case OnlineUpdate::Event::kClosed:
      status_ = "Connection closed";
      break;
    case OnlineUpdate::Event::kError:
      status_ = "Room unavailable";
      break;
    case OnlineUpdate::Event::kTimeout:
      status_ = "Server timed out";
      break;
  }
  phase_ = Phase::kResult;
}

void GameLoop::AddChat(std::string message) {
  if (chat_.size() == kChatHistorySize) {
    chat_.erase(chat_.begin());
  }
  chat_.push_back(std::move(message));
}

bool GameLoop::ProcessEvents(std::chrono::milliseconds& elapsed) {
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
      case SDL_EVENT_QUIT:
        return false;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        if (phase_ == Phase::kSolo && game_.state() == Game::State::kPlaying) {
          game_.TogglePause();
          audio_.Stop();
        }
        break;
      case SDL_EVENT_TEXT_EDITING:
        if (input_ == Input::kChat) {
          composition_ = event.edit.text;
        }
        break;
      case SDL_EVENT_TEXT_INPUT:
        if (input_ != Input::kNone) {
          AppendInputText(event.text.text);
        }
        break;
      case SDL_EVENT_KEY_DOWN:
        if (input_ != Input::kNone) {
          HandleInputKey(event.key);
        } else if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
          return false;
        } else if (!HandleShortcut(event.key, elapsed) &&
                   (phase_ == Phase::kSolo || phase_ == Phase::kPlaying)) {
          HandleGameplayKey(event.key, elapsed);
        }
        break;
    }
  }
  return true;
}

void GameLoop::OpenInput(Input mode, std::string value) {
  input_ = mode;
  entry_ = std::move(value);
  view_.SetTextInput(true);
}

void GameLoop::CloseInput() {
  input_ = Input::kNone;
  composition_.clear();
  view_.SetTextInput(false);
}

void GameLoop::AppendInputText(std::string_view text) {
  if (input_ == Input::kChat) {
    AppendChatText(entry_, text);
    composition_.clear();
    return;
  }

  constexpr std::string_view digits = "0123456789";
  constexpr std::string_view hostname =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-.:";
  for (const char character : text) {
    const bool is_digit = digits.find(character) != std::string_view::npos;
    if (input_ == Input::kCode && entry_.size() < 6 && is_digit) {
      entry_ += character;
    } else if (input_ == Input::kAddress && entry_.size() < 253 &&
               (is_digit ||
                hostname.find(character) != std::string_view::npos)) {
      entry_ += character;
    }
  }
}

void GameLoop::HandleInputKey(const SDL_KeyboardEvent& key) {
  if (input_ == Input::kChat && !composition_.empty()) {
    // Let the IME finish composition before handling chat shortcuts.
    return;
  }

  switch (key.scancode) {
    case SDL_SCANCODE_V:
      if (input_ == Input::kChat && (key.mod & SDL_KMOD_CTRL)) {
        if (char* pasted = SDL_GetClipboardText()) {
          AppendChatText(entry_, pasted);
          SDL_free(pasted);
        }
      }
      break;
    case SDL_SCANCODE_BACKSPACE:
      while (input_ == Input::kChat && !entry_.empty() &&
             IsUtf8Continuation(entry_.back())) {
        entry_.pop_back();
      }
      if (!entry_.empty()) {
        entry_.pop_back();
      }
      break;
    case SDL_SCANCODE_ESCAPE:
      CloseInput();
      break;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
      SubmitInput(key.repeat);
      break;
    default:
      break;
  }
}

void GameLoop::SubmitInput(bool repeat) {
  if (input_ == Input::kAddress && !entry_.empty()) {
    address_ = entry_;
    status_ = "Address saved";
  } else if (input_ == Input::kCode && entry_.size() == 6) {
    Connect(entry_);
  } else if (input_ == Input::kChat && !repeat) {
    if (IsChatText(entry_)) {
      client_->SendChat(entry_);
      AddChat("You: " + entry_);
    }
  } else {
    return;
  }
  CloseInput();
}

bool GameLoop::HandleShortcut(const SDL_KeyboardEvent& key,
                              std::chrono::milliseconds& elapsed) {
  if (key.repeat) {
    return false;
  }
  if (key.scancode == SDL_SCANCODE_F5 && phase_ != Phase::kSolo) {
    client_.reset();
    opponent_.clear();
    chat_.clear();
    status_.clear();
    phase_ = Phase::kSolo;
    game_.Reset();
    audio_.Stop();
    elapsed = std::chrono::milliseconds::zero();
    return true;
  }
  if (phase_ == Phase::kPlaying && key.scancode == SDL_SCANCODE_F6) {
    OpenInput(Input::kChat, "");
    return true;
  }
  if (!client_ && key.scancode == SDL_SCANCODE_F2) {
    Connect("");
    return true;
  }
  if (!client_ && key.scancode == SDL_SCANCODE_F3) {
    OpenInput(Input::kCode, "");
    return true;
  }
  if (!client_ && key.scancode == SDL_SCANCODE_F4) {
    OpenInput(Input::kAddress, address_);
    return true;
  }
  return false;
}

void GameLoop::HandleGameplayKey(const SDL_KeyboardEvent& key,
                                 std::chrono::milliseconds& elapsed) {
  switch (key.scancode) {
    case SDL_SCANCODE_LEFT:
      game_.Move(-1);
      break;
    case SDL_SCANCODE_RIGHT:
      game_.Move(1);
      break;
    case SDL_SCANCODE_UP:
      if (!key.repeat) {
        game_.Rotate();
      }
      break;
    case SDL_SCANCODE_SPACE:
      if (!key.repeat) {
        game_.HardDrop();
        elapsed = std::chrono::milliseconds::zero();
      }
      break;
    case SDL_SCANCODE_P:
      if (!key.repeat && phase_ == Phase::kSolo) {
        game_.TogglePause();
        if (game_.state() == Game::State::kPaused) {
          audio_.Stop();
        }
        elapsed = std::chrono::milliseconds::zero();
      }
      break;
    case SDL_SCANCODE_R:
      if (!key.repeat && phase_ == Phase::kSolo) {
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

void GameLoop::UpdateGame(std::chrono::milliseconds elapsed) {
  // Chat consumes gameplay input while online gravity keeps running.
  if ((phase_ == Phase::kSolo && input_ == Input::kNone) ||
      phase_ == Phase::kPlaying) {
    game_.Update(elapsed, input_ != Input::kChat &&
                              SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_DOWN]);
  }
  audio_.Play(game_.TakeSound());
}

void GameLoop::SyncBoard(Uint64 now) {
  if (phase_ != Phase::kPlaying || reported_top_out_) {
    return;
  }

  const bool topped_out = game_.state() == Game::State::kOver;
  // Limit board updates to once per 50 ms and send the final state immediately.
  if (now - last_sync_ >= 50 || topped_out) {
    auto cells = BoardSnapshot(game_);
    if (cells != last_board_) {
      client_->SendBoard(cells);
      last_board_ = std::move(cells);
    }
    last_sync_ = now;
  }
  if (topped_out) {
    client_->ReportTopOut();
    reported_top_out_ = true;
    status_ = "Waiting for result";
  }
}

bool GameLoop::Draw() {
  std::string prompt;
  if (input_ == Input::kAddress || input_ == Input::kCode) {
    prompt = input_ == Input::kAddress ? "Server: " : "Room code: ";
    constexpr std::size_t kVisibleEntryTail = 24;
    prompt += entry_.size() > kVisibleEntryTail
                  ? "..." + entry_.substr(entry_.size() - kVisibleEntryTail)
                  : entry_;
    prompt += '_';
  }
  const auto chat_prompt =
      input_ == Input::kChat ? entry_ + composition_ + '_' : "";
  return view_.Draw(game_, status_, opponent_, prompt, phase_ != Phase::kSolo,
                    chat_, chat_prompt, phase_ == Phase::kPlaying);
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

  GameLoop loop(game_, view_, audio_);
  auto last_tick = SDL_GetTicks();
  while (true) {
    const auto now = SDL_GetTicks();
    auto elapsed =
        std::chrono::milliseconds{std::min<Uint64>(now - last_tick, 100)};
    last_tick = now;

    loop.PollNetwork(elapsed);
    if (!loop.ProcessEvents(elapsed)) {
      return EXIT_SUCCESS;
    }
    loop.UpdateGame(elapsed);
    loop.SyncBoard(now);
    if (!loop.Draw()) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Drawing failed: %s",
                   SDL_GetError());
      return EXIT_FAILURE;
    }
    SDL_Delay(8);
  }
}

}  // namespace tetris
