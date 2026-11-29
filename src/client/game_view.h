#ifndef TETRIS_SRC_CLIENT_GAME_VIEW_H_
#define TETRIS_SRC_CLIENT_GAME_VIEW_H_

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

#include "game.h"

namespace tetris {

class GameView {
 public:
  bool Initialize();
  bool Draw(const Game& game, const std::string& online_status,
            const std::string& opponent_board, const std::string& input_prompt,
            bool online, const std::vector<std::string>& chat,
            const std::string& chat_prompt, bool can_chat);
  void SetTextInput(bool enabled) const;

 private:
  std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_{
      nullptr, SDL_DestroyWindow};
  std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_{
      nullptr, SDL_DestroyRenderer};
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> chat_texture_{
      nullptr, SDL_DestroyTexture};
  std::vector<std::string> chat_cache_;
  bool chat_visible_ = false;
};

}  // namespace tetris

#endif  // TETRIS_SRC_CLIENT_GAME_VIEW_H_
