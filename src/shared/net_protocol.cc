#include "net_protocol.h"

#include <exception>
#include <utility>

#include "board_dimensions.h"

namespace tetris::net {
namespace {

using asio::ip::tcp;
using Message = nlohmann::json;

}  // namespace

const std::string* StringField(const Message& message, const char* key) {
  const auto field = message.find(key);
  return field == message.end() ? nullptr
                                : field->get_ptr<const std::string*>();
}

bool IsBoardSnapshot(std::string_view cells) {
  return cells.size() == kBoardColumns * kBoardRows &&
         cells.find_first_not_of("01234567") == std::string_view::npos;
}

Connection::Connection(asio::io_context& io, Receive receive, Closed closed)
    : socket_(io), receive_(std::move(receive)), closed_(std::move(closed)) {}

void Connection::Start() {
  asio::error_code ignored;
  socket_.set_option(tcp::no_delay(true), ignored);
  ReadHeader();
}

void Connection::ReadHeader() {
  // Each frame starts with a 4-byte big-endian JSON payload length.
  // TCP can split or combine frames, so read exactly the declared size.
  asio::async_read(
      socket_, asio::buffer(header_),
      [self = shared_from_this()](asio::error_code error, std::size_t) {
        if (error || !self->open_) {
          self->Close();
          return;
        }
        std::uint32_t size = 0;
        for (auto byte : self->header_) {
          size = (size << 8) | byte;
        }
        if (size == 0 || size > kMaxPayload) {
          self->Close();
          return;
        }
        self->ReadBody(size);
      });
}

void Connection::ReadBody(std::size_t size) {
  asio::async_read(
      socket_, asio::buffer(body_.data(), size),
      [self = shared_from_this()](asio::error_code error, std::size_t count) {
        if (error || !self->open_) {
          self->Close();
          return;
        }
        const auto message = Message::parse(
            self->body_.data(), self->body_.data() + count, nullptr, false);
        if (!message.is_object()) {
          self->Close();
          return;
        }
        // Call the receive handler supplied when this connection was created,
        // passing the connection and the parsed JSON payload.
        self->receive_(self, message);
        if (self->open_) {
          self->ReadHeader();
        }
      });
}

void Connection::Send(const Message& message) {
  if (!open_) {
    return;
  }
  // dump() throws on ill-formed UTF-8. Drop that frame so one bad message
  // cannot escape the I/O handler and terminate the process.
  std::string payload;
  try {
    payload = message.dump();
  } catch (const std::exception&) {
    return;
  }
  // Disconnect slow peers before their pending writes grow without bound.
  if (payload.size() > kMaxPayload || outgoing_.size() >= 32) {
    Close();
    return;
  }
  std::string frame(4, '\0');
  for (std::size_t i = 0; i < frame.size(); ++i) {
    frame[i] = static_cast<char>((payload.size() >> (8 * (3 - i))) & 0xff);
  }
  frame += payload;
  outgoing_.push_back(std::move(frame));
  if (outgoing_.size() == 1) {
    Write();
  }
}

void Connection::Write() {
  // Keep the front buffer alive until completion and serialize socket writes.
  asio::async_write(
      socket_, asio::buffer(outgoing_.front()),
      [self = shared_from_this()](asio::error_code error, std::size_t) {
        if (error || !self->open_) {
          self->Close();
          return;
        }
        self->outgoing_.pop_front();
        if (!self->outgoing_.empty()) {
          self->Write();
        }
      });
}

void Connection::Close() {
  if (!open_) {
    return;
  }
  open_ = false;
  asio::error_code ignored;
  socket_.close(ignored);
  closed_(shared_from_this());
}

}  // namespace tetris::net
