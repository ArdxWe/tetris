#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tetris {

struct OnlineUpdate {
  enum class Event {
    kCreated,
    kStart,
    kWin,
    kLose,
    kPeerLeft,
    kError,
    kTimeout,
    kClosed
  };
  std::vector<Event> events;
  std::string room_code;
  std::optional<std::string> board;
  std::vector<std::string> chat;
};

class NetClient {
 public:
  NetClient(std::string address, std::string room_code);
  ~NetClient();

  OnlineUpdate Poll();
  void SendBoard(std::string cells);
  void SendChat(std::string text);
  void ReportTopOut();

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace tetris
