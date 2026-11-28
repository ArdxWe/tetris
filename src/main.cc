#include <SDL3/SDL_main.h>

#include "app.h"

int main(int, char**) {
  blockfall::App app;
  return app.Run();
}
