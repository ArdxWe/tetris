#include "board.h"

#include <algorithm>

namespace tetris {

bool Board::Fits(const Piece& piece) const {
  for (const auto [x, y] : piece.Cells()) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight ||
        At(x, y) != Piece::Kind::kEmpty) {
      return false;
    }
  }
  return true;
}

void Board::Place(const Piece& piece) {
  for (const auto [x, y] : piece.Cells()) {
    rows_[y][x] = piece.kind();
  }
}

bool Board::IsRowFull(int y) const {
  return std::ranges::all_of(
      rows_[y], [](Piece::Kind cell) { return cell != Piece::Kind::kEmpty; });
}

int Board::ClearFullRows() {
  // Compact surviving rows from the bottom, then clear the vacated top rows.
  int write = kHeight - 1;
  for (int read = kHeight - 1; read >= 0; --read) {
    if (!IsRowFull(read)) {
      rows_[write] = rows_[read];
      --write;
    }
  }
  const int cleared = write + 1;
  std::fill_n(rows_.begin(), cleared, Row{});
  return cleared;
}

}  // namespace tetris
