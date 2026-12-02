#include "net_client.h"

#include <chrono>
#include <mutex>
#include <thread>
#include <utility>

#include "chat.h"
#include "net_protocol.h"

namespace tetris {
namespace {

using asio::ip::tcp;
using Message = nlohmann::json;

}  // namespace

struct NetClient::Impl {
  Impl(std::string address, std::string room_code) {
    std::string port = net::kPort;
    const auto colon = address.find(':');
    if (colon != std::string::npos && colon == address.rfind(':')) {
      port = address.substr(colon + 1);
      address.resize(colon);
    }
    connection = std::make_shared<net::Connection>(
        io, [this](const auto&, const auto& message) { Receive(message); },
        [this](const auto&) { Notify(OnlineUpdate::Event::kClosed); });
    timeout.expires_after(std::chrono::seconds(8));
    timeout.async_wait([this](asio::error_code error) {
      if (!error && !connected) {
        timed_out = true;
        resolver.cancel();
        connection->Close();
      }
    });
    resolver.async_resolve(
        address, port,
        [this, room_code = std::move(room_code)](
            asio::error_code error, tcp::resolver::results_type endpoints) {
          if (error || timed_out) {
            ConnectionFailed();
            return;
          }
          asio::async_connect(
              connection->socket(), endpoints,
              [this, room_code](asio::error_code connect_error,
                                const tcp::endpoint&) {
                timeout.cancel();
                if (connect_error || timed_out) {
                  ConnectionFailed();
                  return;
                }
                connected = true;
                connection->Start();
                if (room_code.empty()) {
                  connection->Send({{"type", "create"}});
                } else {
                  connection->Send({{"type", "join"}, {"code", room_code}});
                }
              });
        });
    thread = std::thread([this] { io.run(); });
  }

  ~Impl() {
    // Close on the I/O thread and let its handlers finish before members die.
    // io.stop() would abandon those handlers and destroy the socket inside
    // ~io_context.
    asio::post(io, [this] {
      timeout.cancel();
      resolver.cancel();
      connection->Close();
      work.reset();
    });
    thread.join();
  }

  void ConnectionFailed() {
    timeout.cancel();
    if (!timed_out) {
      connection->Close();
    }
  }

  void Notify(OnlineUpdate::Event event) {
    std::lock_guard lock(mutex);
    if (update.events.size() < 32) {
      update.events.push_back(event);
    }
  }

  void Receive(const Message& message) {
    using Event = OnlineUpdate::Event;
    const auto* type = net::StringField(message, "type");
    if (!type) {
      return;
    }
    if (*type == "created" || *type == "start") {
      const auto* code = net::StringField(message, "code");
      if (code && code->size() == 6 &&
          code->find_first_not_of("0123456789") == std::string::npos) {
        std::lock_guard lock(mutex);
        if (update.events.size() < 32) {
          update.room_code = *code;
          update.events.push_back(*type == "created" ? Event::kCreated
                                                     : Event::kStart);
        }
      }
    } else if (*type == "board") {
      const auto* cells = net::StringField(message, "cells");
      if (cells && net::IsBoardSnapshot(*cells)) {
        std::lock_guard lock(mutex);
        // The next UI frame only needs the latest complete board.
        update.board = *cells;
      }
    } else if (*type == "chat") {
      const auto* text = net::StringField(message, "text");
      if (text && IsChatText(*text)) {
        std::lock_guard lock(mutex);
        if (update.chat.size() == kChatHistorySize) {
          update.chat.erase(update.chat.begin());
        }
        update.chat.push_back(*text);
      }
    } else if (*type == "win") {
      Notify(Event::kWin);
    } else if (*type == "lose") {
      Notify(Event::kLose);
    } else if (*type == "peer_left") {
      Notify(Event::kPeerLeft);
    } else if (*type == "error") {
      Notify(Event::kError);
    }
  }

  void Send(Message message) {
    // Post SDL thread requests to the I/O thread that owns the connection.
    asio::post(io, [this, message = std::move(message)] {
      if (connected) {
        connection->Send(message);
      }
    });
  }

  asio::io_context io;
  asio::executor_work_guard<asio::io_context::executor_type> work{
      asio::make_work_guard(io)};
  tcp::resolver resolver{io};
  asio::steady_timer timeout{io};
  net::Connection::Ptr connection;
  bool timed_out = false;
  bool connected = false;
  std::mutex mutex;
  OnlineUpdate update;
  std::thread thread;
};

NetClient::NetClient(std::string address, std::string room_code)
    : impl_(std::make_unique<Impl>(std::move(address), std::move(room_code))) {}

NetClient::~NetClient() = default;

OnlineUpdate NetClient::Poll() {
  // Hand pending updates to the SDL thread as one batch.
  std::lock_guard lock(impl_->mutex);
  return std::exchange(impl_->update, {});
}

void NetClient::SendBoard(std::string cells) {
  impl_->Send({{"type", "board"}, {"cells", std::move(cells)}});
}

void NetClient::ReportTopOut() { impl_->Send({{"type", "top_out"}}); }

void NetClient::SendChat(std::string text) {
  if (IsChatText(text)) {
    impl_->Send({{"type", "chat"}, {"text", std::move(text)}});
  }
}

}  // namespace tetris
