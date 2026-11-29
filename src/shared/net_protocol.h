#pragma once

#include <array>
#include <asio.hpp>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace blockfall::net {

using asio::ip::tcp;
using Message = nlohmann::json;
inline constexpr auto kPort = "28440";

const std::string* StringField(const Message& message, const char* key);
bool IsBoardSnapshot(std::string_view cells);

class Connection : public std::enable_shared_from_this<Connection> {
 public:
  using Ptr = std::shared_ptr<Connection>;
  using Receive = std::function<void(const Ptr&, const Message&)>;
  using Closed = std::function<void(const Ptr&)>;

  Connection(asio::io_context& io, Receive receive, Closed closed);
  tcp::socket& socket() { return socket_; }
  void Start();
  void Send(const Message& message);
  void Close();

 private:
  static constexpr std::size_t kMaxPayload = 4096;
  void ReadHeader();
  void ReadBody(std::size_t size);
  void Write();

  tcp::socket socket_;
  Receive receive_;
  Closed closed_;
  std::array<unsigned char, 4> header_{};
  std::array<char, kMaxPayload> body_{};
  std::deque<std::string> outgoing_;
  bool open_ = true;
};

}  // namespace blockfall::net
