#ifndef TETRIS_SRC_CLIENT_GAME_H_
#define TETRIS_SRC_CLIENT_GAME_H_

#include <chrono>
#include <cstdint>

#include "board.h"
#include "piece.h"
#include "piece_bag.h"

namespace tetris {

class Game {
 public:
  enum class State { kPlaying, kPaused, kOver };
  enum class Sound { kNone, kRotate, kLand, kClear, kGameOver };

  Game();
  void Reset();
  void TogglePause();
  void Move(int dx);
  void Rotate();
  void HardDrop();
  void Update(std::chrono::milliseconds elapsed, bool soft_drop);
  Sound TakeSound();

  const Board& board() const { return board_; }
  const Piece& active_piece() const { return active_piece_; }
  Piece::Kind next_kind() const { return bag_.Peek(); }
  std::int64_t score() const { return score_; }
  int lines() const { return lines_; }
  int level() const { return 1 + lines_ / 10; }
  State state() const { return state_; }
  bool clearing_lines() const { return clear_time_remaining_.count() > 0; }
  float clear_progress() const;

 private:
  bool CanControlPiece() const;
  bool TryMove(const Piece& candidate);
  void Spawn();
  void Lock();

  Board board_;
  PieceBag bag_;
  Piece active_piece_{Piece::Kind::kEmpty};
  State state_ = State::kPlaying;
  Sound pending_sound_ = Sound::kNone;
  std::int64_t score_ = 0;
  int lines_ = 0;
  bool soft_drop_ = false;
  std::chrono::milliseconds fall_time_{0};
  std::chrono::milliseconds clear_time_remaining_{0};
};

}  // namespace tetris

#endif  // TETRIS_SRC_CLIENT_GAME_H_
