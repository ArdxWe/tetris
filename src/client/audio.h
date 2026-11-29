#ifndef BLOCKFALL_SRC_AUDIO_H_
#define BLOCKFALL_SRC_AUDIO_H_

#include <SDL3/SDL.h>

#include <memory>

#include "game.h"

namespace blockfall {

class Audio {
 public:
  bool Initialize();
  void Play(Game::Sound sound) const;
  void Stop() const;

 private:
  std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream_{
      nullptr, SDL_DestroyAudioStream};
};

}  // namespace blockfall

#endif  // BLOCKFALL_SRC_AUDIO_H_
