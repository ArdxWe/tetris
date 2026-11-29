#include "piece.h"

#include <array>
#include <cstddef>

namespace blockfall {
namespace {

using Shape = std::array<Piece::Cell, 4>;
constexpr std::array<Shape, 8> kShapes = {{
    {},
    {{{0, 1}, {1, 1}, {2, 1}, {3, 1}}},
    {{{0, 0}, {0, 1}, {1, 1}, {2, 1}}},
    {{{2, 0}, {0, 1}, {1, 1}, {2, 1}}},
    {{{1, 0}, {2, 0}, {1, 1}, {2, 1}}},
    {{{1, 0}, {2, 0}, {0, 1}, {1, 1}}},
    {{{1, 0}, {0, 1}, {1, 1}, {2, 1}}},
    {{{0, 0}, {1, 0}, {1, 1}, {2, 1}}},
}};

}  // namespace

Piece::Piece(Kind kind) : kind_(kind) {}

std::array<Piece::Cell, 4> Piece::Cells() const {
  Shape cells = kShapes[static_cast<std::size_t>(kind_)];
  const int last = kind_ == Kind::kI ? 3 : 2;
  for (auto& cell : cells) {
    for (int step = 0; step < rotation_; ++step) {
      cell = {last - cell.y, cell.x};
    }
    cell.x += x_;
    cell.y += y_;
  }
  return cells;
}

Piece Piece::Moved(int dx, int dy) const {
  Piece moved = *this;
  moved.x_ += dx;
  moved.y_ += dy;
  return moved;
}

Piece Piece::Rotated() const {
  Piece rotated = *this;
  if (kind_ != Kind::kO) {
    rotated.rotation_ = (rotation_ + 1) % 4;
  }
  return rotated;
}

}  // namespace blockfall
