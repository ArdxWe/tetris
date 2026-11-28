#ifndef BLOCKFALL_SRC_APP_H_
#define BLOCKFALL_SRC_APP_H_

#include "game.h"
#include "game_view.h"
#include "sdl_session.h"

namespace blockfall {

class App {
 public:
  int Run();

 private:
  SdlSession session_;
  GameView view_;
  Game game_;
};

}  // namespace blockfall

#endif  // BLOCKFALL_SRC_APP_H_
