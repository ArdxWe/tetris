#ifndef BLOCKFALL_SRC_BOARD_H_
#define BLOCKFALL_SRC_BOARD_H_

#include <array>

#include "piece.h"

namespace blockfall {

class Board {
 public:
  static constexpr int kWidth = 12;
  static constexpr int kHeight = 24;

  Piece::Kind At(int x, int y) const { return rows_[y][x]; }
  bool Fits(const Piece& piece) const;
  bool IsRowFull(int y) const;

  // The caller must verify that the piece fits before placing it.
  void Place(const Piece& piece);
  int ClearFullRows();

 private:
  using Row = std::array<Piece::Kind, kWidth>;
  std::array<Row, kHeight> rows_{};
};

}  // namespace blockfall

#endif  // BLOCKFALL_SRC_BOARD_H_
