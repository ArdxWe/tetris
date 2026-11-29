#ifndef BLOCKFALL_SRC_SDL_SESSION_H_
#define BLOCKFALL_SRC_SDL_SESSION_H_

namespace blockfall {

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

}  // namespace blockfall

#endif  // BLOCKFALL_SRC_SDL_SESSION_H_
