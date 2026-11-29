#include "piece_bag.h"

#include <algorithm>

namespace blockfall {

PieceBag::PieceBag() { Reset(); }

Piece::Kind PieceBag::Take() {
  const auto kind = Peek();
  ++next_;
  if (next_ == pieces_.size()) {
    Reset();
  }
  return kind;
}

void PieceBag::Reset() {
  using Kind = Piece::Kind;
  pieces_ = {Kind::kI, Kind::kJ, Kind::kL, Kind::kO,
             Kind::kS, Kind::kT, Kind::kZ};
  std::ranges::shuffle(pieces_, random_);
  next_ = 0;
}

}  // namespace blockfall
