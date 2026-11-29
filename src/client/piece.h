#ifndef TETRIS_SRC_CLIENT_PIECE_H_
#define TETRIS_SRC_CLIENT_PIECE_H_

#include <array>

namespace tetris {

class Piece {
 public:
  enum class Kind { kEmpty, kI, kJ, kL, kO, kS, kT, kZ };

  struct Cell {
    int x;
    int y;
  };

  explicit Piece(Kind kind);

  Kind kind() const { return kind_; }
  std::array<Cell, 4> Cells() const;
  Piece Moved(int dx, int dy) const;
  Piece Rotated() const;

 private:
  Kind kind_;
  int x_ = 0;
  int y_ = 0;
  int rotation_ = 0;
};

}  // namespace tetris

#endif  // TETRIS_SRC_CLIENT_PIECE_H_
