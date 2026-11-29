#include "sdl_session.h"

#include <SDL3/SDL.h>

namespace blockfall {

SdlSession::SdlSession() : ready_(SDL_Init(SDL_INIT_VIDEO)) {}

SdlSession::~SdlSession() { SDL_Quit(); }

}  // namespace blockfall
