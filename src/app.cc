#include "app.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>

#include "game.h"

namespace blockfall {

int App::Run() {
  if (!session_.ready() || !view_.Initialize()) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Startup failed: %s",
                 SDL_GetError());
    return EXIT_FAILURE;
  }
  if (!audio_.Initialize()) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Audio unavailable: %s",
                SDL_GetError());
  }

  auto last_tick = SDL_GetTicks();
  while (true) {
    const auto now = SDL_GetTicks();
    auto elapsed =
        std::chrono::milliseconds{std::min<Uint64>(now - last_tick, 100)};
    last_tick = now;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        return EXIT_SUCCESS;
      }
      if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST &&
          game_.state() == Game::State::kPlaying) {
        game_.TogglePause();
        audio_.Stop();
      }
      if (event.type != SDL_EVENT_KEY_DOWN) {
        continue;
      }

      switch (event.key.scancode) {
        case SDL_SCANCODE_ESCAPE:
          return EXIT_SUCCESS;
        case SDL_SCANCODE_LEFT:
          game_.Move(-1);
          break;
        case SDL_SCANCODE_RIGHT:
          game_.Move(1);
          break;
        case SDL_SCANCODE_UP:
          if (!event.key.repeat) {
            game_.Rotate();
          }
          break;
        case SDL_SCANCODE_SPACE:
          if (!event.key.repeat) {
            game_.HardDrop();
            elapsed = std::chrono::milliseconds::zero();
          }
          break;
        case SDL_SCANCODE_P:
          if (!event.key.repeat) {
            game_.TogglePause();
            if (game_.state() == Game::State::kPaused) {
              audio_.Stop();
            }
            elapsed = std::chrono::milliseconds::zero();
          }
          break;
        case SDL_SCANCODE_R:
          if (!event.key.repeat) {
            game_.Reset();
            audio_.Stop();
            elapsed = std::chrono::milliseconds::zero();
          }
          break;
        default:
          break;
      }
      audio_.Play(game_.TakeSound());
    }

    game_.Update(elapsed, SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_DOWN]);
    audio_.Play(game_.TakeSound());
    if (!view_.Draw(game_)) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Drawing failed: %s",
                   SDL_GetError());
      return EXIT_FAILURE;
    }
    SDL_Delay(8);
  }
}

}  // namespace blockfall
