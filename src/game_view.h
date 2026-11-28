#ifndef BLOCKFALL_SRC_GAME_VIEW_H_
#define BLOCKFALL_SRC_GAME_VIEW_H_

#include <SDL3/SDL.h>

#include <memory>

#include "game.h"

namespace blockfall {

class GameView {
 public:
  bool Initialize();
  bool Draw(const Game& game) const;

 private:
  std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_{
      nullptr, SDL_DestroyWindow};
  std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_{
      nullptr, SDL_DestroyRenderer};
};

}  // namespace blockfall

#endif  // BLOCKFALL_SRC_GAME_VIEW_H_
