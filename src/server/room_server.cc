#include <charconv>
#include <iostream>
#include <random>
#include <string_view>
#include <unordered_map>

#include "chat.h"
#include "net_protocol.h"

namespace tetris::net {
namespace {

using asio::ip::tcp;
using Message = nlohmann::json;

struct Room {
  Connection::Ptr host;
  Connection::Ptr guest;
};

class Server {
 public:
  Server(asio::io_context& io, const tcp::endpoint& endpoint)
      : io_(io), listener_(io, endpoint) {
    Accept();
  }

 private:
  void Accept() {
    auto peer = std::make_shared<Connection>(
        io_,
        [this](const auto& sender, const auto& message) {
          Receive(sender, message);
        },
        [this](const auto& sender) {
          // Send can close a connection synchronously. Defer cleanup until
          // the current message handler releases its room references.
          asio::post(io_, [this, sender] {
            End(sender, "peer_left");
            players_.erase(sender);
          });
        });
    listener_.async_accept(peer->socket(),
                           [this, peer](asio::error_code error) {
                             if (!error && players_.size() < 128) {
                               players_.emplace(peer, "");
                               peer->Start();
                             }
                             Accept();
                           });
  }

  void Receive(const Connection::Ptr& peer, const Message& message) {
    const auto* type = StringField(message, "type");
    auto& code = players_.at(peer);
    if (!type) {
      peer->Close();
    } else if (*type == "create" && code.empty()) {
      do {
        code = std::to_string(code_distribution_(random_));
      } while (rooms_.contains(code));
      rooms_.emplace(code, Room{peer, {}});
      peer->Send({{"type", "created"}, {"code", code}});
    } else if (*type == "join" && code.empty()) {
      const auto* requested = StringField(message, "code");
      const auto room = requested ? rooms_.find(*requested) : rooms_.end();
      if (room == rooms_.end() || room->second.guest) {
        peer->Send({{"type", "error"}, {"text", "Room unavailable"}});
        return;
      }
      code = room->first;
      room->second.guest = peer;
      room->second.host->Send({{"type", "start"}, {"code", code}});
      peer->Send({{"type", "start"}, {"code", code}});
    } else if (!code.empty()) {
      const auto& room = rooms_.at(code);
      // A room becomes playable only after the second player joins.
      if (!room.guest) {
        return;
      }
      const auto& other = room.host == peer ? room.guest : room.host;
      if (*type == "board") {
        const auto* cells = StringField(message, "cells");
        if (!cells || !IsBoardSnapshot(*cells)) {
          peer->Close();
          return;
        }
        other->Send({{"type", "board"}, {"cells", *cells}});
      } else if (*type == "chat") {
        const auto* text = StringField(message, "text");
        if (text && IsChatText(*text)) {
          other->Send({{"type", "chat"}, {"text", *text}});
        }
      } else if (*type == "top_out") {
        End(peer, "win");
        peer->Send({{"type", "lose"}});
      }
    }
  }

  void End(const Connection::Ptr& peer, const char* result) {
    auto& code = players_.at(peer);
    if (code.empty()) {
      return;
    }
    const auto room = rooms_.at(code);
    const auto& other = room.host == peer ? room.guest : room.host;
    // Retire the room code and clear both memberships before notifying peers.
    rooms_.erase(code);
    code.clear();
    if (other) {
      players_.at(other).clear();
      other->Send({{"type", result}});
    }
  }

  asio::io_context& io_;
  tcp::acceptor listener_;
  // An empty room code represents a connected player outside a room.
  std::unordered_map<Connection::Ptr, std::string> players_;
  std::unordered_map<std::string, Room> rooms_;
  std::mt19937 random_{std::random_device{}()};
  std::uniform_int_distribution<int> code_distribution_{100000, 999999};
};

}  // namespace
}  // namespace tetris::net

// Run ./blockfall_server [bind-address] [port] from the build directory.
// With no arguments, the server listens on 127.0.0.1:28440.
int main(int argc, char** argv) {
  const std::string_view port_text = argc > 2 ? argv[2] : tetris::net::kPort;
  unsigned short port = 0;
  const auto [end, error] = std::from_chars(
      port_text.data(), port_text.data() + port_text.size(), port);
  if (argc > 3 || error != std::errc{} ||
      end != port_text.data() + port_text.size() || port == 0) {
    std::cerr << "Usage: blockfall_server [bind-address] [port]\n";
    return 1;
  }
  try {
    const auto address =
        asio::ip::make_address(argc > 1 ? argv[1] : "127.0.0.1");
    asio::io_context io;
    tetris::net::Server server(io, {address, port});
    std::cout << "Listening on " << address << ':' << port << std::endl;
    io.run();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
