#ifndef TETRIS_SRC_CLIENT_APP_H_
#define TETRIS_SRC_CLIENT_APP_H_

#include "audio.h"
#include "game.h"
#include "game_view.h"
#include "sdl_session.h"

namespace tetris {

class App {
 public:
  int Run();

 private:
  SdlSession session_;
  GameView view_;
  Audio audio_;
  Game game_;
};

}  // namespace tetris

#endif  // TETRIS_SRC_CLIENT_APP_H_
