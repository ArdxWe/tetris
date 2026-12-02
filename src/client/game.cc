#include "game.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

namespace tetris {
namespace {

using std::chrono::milliseconds;
constexpr std::array kLinePoints = {0, 100, 300, 500, 800};
constexpr std::array kRotationOffsets = {0, -1, 1};
constexpr int kSpawnColumn = (Board::kWidth - 4) / 2;
constexpr milliseconds kLineClearDuration{280};

}  // namespace

Game::Game() { Spawn(); }

void Game::Reset() {
  board_ = Board{};
  bag_.Reset();
  state_ = State::kPlaying;
  pending_sound_ = Sound::kNone;
  score_ = 0;
  lines_ = 0;
  clear_time_remaining_ = milliseconds::zero();
  Spawn();
}

void Game::TogglePause() {
  if (state_ == State::kOver) {
    return;
  }
  state_ = state_ == State::kPlaying ? State::kPaused : State::kPlaying;
}

void Game::Move(int dx) {
  if (CanControlPiece()) {
    TryMove(active_piece_.Moved(dx, 0));
  }
}

void Game::Rotate() {
  if (!CanControlPiece() || active_piece_.kind() == Piece::Kind::kO) {
    return;
  }
  const Piece rotated = active_piece_.Rotated();
  for (const int offset : kRotationOffsets) {
    if (TryMove(rotated.Moved(offset, 0))) {
      pending_sound_ = Sound::kRotate;
      return;
    }
  }
}

void Game::HardDrop() {
  if (!CanControlPiece()) {
    return;
  }
  while (TryMove(active_piece_.Moved(0, 1))) {
  }
  Lock();
}

void Game::Update(milliseconds elapsed, bool soft_drop) {
  if (state_ != State::kPlaying) {
    return;
  }
  if (clearing_lines()) {
    // Keep full rows in place until the clear animation has finished.
    clear_time_remaining_ =
        std::max(milliseconds::zero(), clear_time_remaining_ - elapsed);
    if (!clearing_lines()) {
      const int cleared = board_.ClearFullRows();
      score_ += static_cast<std::int64_t>(kLinePoints[cleared]) * level();
      lines_ += cleared;
      Spawn();
    }
    return;
  }
  const auto interval =
      soft_drop ? milliseconds{40}
                : milliseconds{800 - 60 * std::min(level() - 1, 12)};
  // Preserve elapsed time across key changes, with at most one step carried
  // into the shorter interval when the player starts a soft drop.
  fall_time_ = std::min(fall_time_, interval) + elapsed;
  while (fall_time_ >= interval) {
    fall_time_ -= interval;
    if (!TryMove(active_piece_.Moved(0, 1))) {
      Lock();
      return;
    }
  }
}

Game::Sound Game::TakeSound() {
  return std::exchange(pending_sound_, Sound::kNone);
}

float Game::clear_progress() const {
  return 1.0f - static_cast<float>(clear_time_remaining_.count()) /
                    kLineClearDuration.count();
}

bool Game::CanControlPiece() const {
  return state_ == State::kPlaying && !clearing_lines();
}

bool Game::TryMove(const Piece& candidate) {
  if (!board_.Fits(candidate)) {
    return false;
  }
  active_piece_ = candidate;
  return true;
}

void Game::Spawn() {
  fall_time_ = milliseconds::zero();
  active_piece_ = Piece(bag_.Take()).Moved(kSpawnColumn, 0);
  if (!board_.Fits(active_piece_)) {
    state_ = State::kOver;
    pending_sound_ = Sound::kGameOver;
  }
}

void Game::Lock() {
  board_.Place(active_piece_);
  // Only rows touched by the newly locked piece can have become full.
  if (std::ranges::any_of(active_piece_.Cells(), [this](Piece::Cell cell) {
        return board_.IsRowFull(cell.y);
      })) {
    clear_time_remaining_ = kLineClearDuration;
    pending_sound_ = Sound::kClear;
  } else {
    pending_sound_ = Sound::kLand;
    Spawn();
  }
}

}  // namespace tetris
