#ifndef BLOCKFALL_SRC_PIECE_BAG_H_
#define BLOCKFALL_SRC_PIECE_BAG_H_

#include <array>
#include <cstddef>
#include <random>

#include "piece.h"

namespace blockfall {

class PieceBag {
 public:
  PieceBag();
  Piece::Kind Peek() const { return pieces_[next_]; }
  Piece::Kind Take();
  void Reset();

 private:
  std::mt19937 random_{std::random_device{}()};
  std::array<Piece::Kind, 7> pieces_;
  std::size_t next_ = 0;
};

}  // namespace blockfall

#endif  // BLOCKFALL_SRC_PIECE_BAG_H_
