#ifndef TETRIS_SRC_CLIENT_SDL_SESSION_H_
#define TETRIS_SRC_CLIENT_SDL_SESSION_H_

namespace tetris {

class SdlSession {
 public:
  SdlSession();
  ~SdlSession();

  SdlSession(const SdlSession&) = delete;
  SdlSession& operator=(const SdlSession&) = delete;

  bool ready() const { return ready_; }

 private:
  bool ready_;
};

}  // namespace tetris

#endif  // TETRIS_SRC_CLIENT_SDL_SESSION_H_
