#include <SDL3/SDL_main.h>

#include "app.h"

int main(int, char**) {
  tetris::App app;
  return app.Run();
}
