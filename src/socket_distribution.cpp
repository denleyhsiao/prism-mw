#include "prism_mw/socket_distribution.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace prism_mw {

namespace {

constexpr std::uint32_t kMaxFrameSize = 16U * 1024U * 1024U;  // 16 MiB safety cap

#ifdef _WIN32
void ensure_socket_runtime() {
  static const int kInit = []() {
    WSADATA wsa{};
    if (::WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
      throw std::runtime_error("SocketDistribution: WSAStartup failed");
    }
    return 0;
  }();
  (void)kInit;
}

void shutdown_and_close(SocketDistribution::NativeSocket fd) noexcept {
  if (fd != SocketDistribution::kInvalidSocket) {
    ::shutdown(static_cast<SOCKET>(fd), SD_BOTH);
    ::closesocket(static_cast<SOCKET>(fd));
  }
}

bool is_interrupted_error() noexcept {
  return ::WSAGetLastError() == WSAEINTR;
}

std::string last_socket_error_string() {
  return "WSAError=" + std::to_string(::WSAGetLastError());
}

int poll_readable(SocketDistribution::NativeSocket fd, int timeout_ms) noexcept {
  WSAPOLLFD pfd{};
  pfd.fd = static_cast<SOCKET>(fd);
  pfd.events = POLLRDNORM;
  return ::WSAPoll(&pfd, 1, timeout_ms);
}

void set_nosigpipe_if_available(SocketDistribution::NativeSocket) noexcept {}
int send_flags() noexcept { return 0; }
#else
void ensure_socket_runtime() {}

void shutdown_and_close(SocketDistribution::NativeSocket fd) noexcept {
  if (fd != SocketDistribution::kInvalidSocket) {
    ::shutdown(fd, SHUT_RDWR);
    ::close(fd);
  }
}

bool is_interrupted_error() noexcept {
  return errno == EINTR;
}

std::string last_socket_error_string() {
  return std::strerror(errno);
}

int poll_readable(SocketDistribution::NativeSocket fd, int timeout_ms) noexcept {
  pollfd pfd{};
  pfd.fd = fd;
  pfd.events = POLLIN;
  return ::poll(&pfd, 1, timeout_ms);
}

void set_nosigpipe_if_available([[maybe_unused]] SocketDistribution::NativeSocket fd) noexcept {
#ifdef SO_NOSIGPIPE
  int one = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
}

int send_flags() noexcept {
#ifdef MSG_NOSIGNAL
  return MSG_NOSIGNAL;
#else
  return 0;
#endif
}
#endif

}  // namespace

SocketDistribution::SocketDistribution(Mode mode, std::string address, std::uint16_t port)
    : mode_(mode), address_(std::move(address)), configured_port_(port) {
  ensure_socket_runtime();
}

SocketDistribution::SocketDistribution(NativeSocket preconnected_fd)
    : mode_(Mode::ConnectedSocket) {
  ensure_socket_runtime();
  if (preconnected_fd != kInvalidSocket) {
    set_nosigpipe_if_available(preconnected_fd);
    peer_fds_.push_back(preconnected_fd);
  }
}

std::shared_ptr<SocketDistribution> SocketDistribution::create_server(std::uint16_t listen_port,
                                                                      std::string bind_address) {
  return std::shared_ptr<SocketDistribution>(
      new SocketDistribution(Mode::Server, std::move(bind_address), listen_port));
}

std::shared_ptr<SocketDistribution> SocketDistribution::create_client(std::string remote_host,
                                                                      std::uint16_t remote_port) {
  return std::shared_ptr<SocketDistribution>(
      new SocketDistribution(Mode::Client, std::move(remote_host), remote_port));
}

std::pair<std::shared_ptr<SocketDistribution>, std::shared_ptr<SocketDistribution>>
SocketDistribution::create_connected_pair() {
  ensure_socket_runtime();
#ifdef _WIN32
  const SOCKET listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listener == INVALID_SOCKET) {
    throw std::runtime_error("SocketDistribution: loopback socket creation failed");
  }

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;

  if (::bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
      ::listen(listener, 1) == SOCKET_ERROR) {
    ::closesocket(listener);
    throw std::runtime_error("SocketDistribution: loopback bind/listen failed");
  }

  int addr_len = sizeof(addr);
  if (::getsockname(listener, reinterpret_cast<sockaddr*>(&addr), &addr_len) == SOCKET_ERROR) {
    ::closesocket(listener);
    throw std::runtime_error("SocketDistribution: getsockname failed");
  }

  const SOCKET client = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (client == INVALID_SOCKET ||
      ::connect(client, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
    if (client != INVALID_SOCKET) {
      ::closesocket(client);
    }
    ::closesocket(listener);
    throw std::runtime_error("SocketDistribution: loopback connect failed");
  }

  const SOCKET accepted = ::accept(listener, nullptr, nullptr);
  ::closesocket(listener);
  if (accepted == INVALID_SOCKET) {
    ::closesocket(client);
    throw std::runtime_error("SocketDistribution: loopback accept failed");
  }

  return {
      std::shared_ptr<SocketDistribution>(
          new SocketDistribution(static_cast<NativeSocket>(client))),
      std::shared_ptr<SocketDistribution>(
          new SocketDistribution(static_cast<NativeSocket>(accepted))),
  };
#else
  int sv[2] = {-1, -1};
  if (::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
    throw std::runtime_error("SocketDistribution: socketpair failed: " + last_socket_error_string());
  }
  return {
      std::shared_ptr<SocketDistribution>(new SocketDistribution(sv[0])),
      std::shared_ptr<SocketDistribution>(new SocketDistribution(sv[1])),
  };
#endif
}

SocketDistribution::~SocketDistribution() {
  stop();
}

void SocketDistribution::start() {
  std::scoped_lock lock(mutex_);
  if (running_.load(std::memory_order_acquire)) {
    return;
  }

  if (mode_ == Mode::ConnectedSocket) {
    if (peer_fds_.empty()) {
      throw std::runtime_error("SocketDistribution: connected socket already closed");
    }
    running_.store(true, std::memory_order_release);
    for (NativeSocket fd : peer_fds_) {
      reader_threads_.emplace_back(&SocketDistribution::reader_loop, this, fd);
    }
    return;
  }

  if (mode_ == Mode::Server) {
    const auto raw_sfd = ::socket(AF_INET, SOCK_STREAM, 0);
#ifdef _WIN32
    if (raw_sfd == INVALID_SOCKET) {
#else
    if (raw_sfd < 0) {
#endif
      throw std::runtime_error("SocketDistribution: failed to create server socket");
    }
    const auto sfd = static_cast<NativeSocket>(raw_sfd);

    const int reuse = 1;
    ::setsockopt(raw_sfd,
                 SOL_SOCKET,
                 SO_REUSEADDR,
                 reinterpret_cast<const char*>(&reuse),
                 sizeof(reuse));
    set_nosigpipe_if_available(sfd);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(configured_port_);
    if (address_.empty() || address_ == "0.0.0.0") {
      addr.sin_addr.s_addr = htonl(INADDR_ANY);
    } else if (::inet_pton(AF_INET, address_.c_str(), &addr.sin_addr) != 1) {
      shutdown_and_close(sfd);
      throw std::runtime_error("SocketDistribution: invalid IPv4 bind address: " + address_);
    }

    if (::bind(raw_sfd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 ||
        ::listen(raw_sfd, 16) < 0) {
      const auto err = last_socket_error_string();
      shutdown_and_close(sfd);
      throw std::runtime_error("SocketDistribution: bind/listen failed (" + err + ")");
    }

    sockaddr_in actual{};
    socklen_t len = sizeof(actual);
    if (::getsockname(raw_sfd, reinterpret_cast<sockaddr*>(&actual), &len) == 0) {
      bound_port_.store(ntohs(actual.sin_port), std::memory_order_release);
    } else {
      bound_port_.store(configured_port_, std::memory_order_release);
    }

    listen_fd_ = sfd;
    running_.store(true, std::memory_order_release);
    accept_thread_ = std::thread(&SocketDistribution::accept_loop, this);
  } else {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* res = nullptr;
    const auto port_str = std::to_string(configured_port_);
    if (::getaddrinfo(address_.c_str(), port_str.c_str(), &hints, &res) != 0 || res == nullptr) {
      throw std::runtime_error("SocketDistribution: unable to resolve host " + address_);
    }

    NativeSocket cfd = kInvalidSocket;
    std::string last_err;
    for (auto* p = res; p != nullptr; p = p->ai_next) {
      const auto raw_cfd = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
#ifdef _WIN32
      if (raw_cfd == INVALID_SOCKET) {
#else
      if (raw_cfd < 0) {
#endif
        last_err = last_socket_error_string();
        continue;
      }
      const auto candidate = static_cast<NativeSocket>(raw_cfd);
      set_nosigpipe_if_available(candidate);
      if (::connect(raw_cfd, p->ai_addr, static_cast<socklen_t>(p->ai_addrlen)) == 0) {
        cfd = candidate;
        break;
      }
      last_err = last_socket_error_string();
      shutdown_and_close(candidate);
    }
    ::freeaddrinfo(res);

    if (cfd == kInvalidSocket) {
      throw std::runtime_error("SocketDistribution: failed to connect to " + address_ + ":" +
                               port_str + " (" + last_err + ")");
    }

    bound_port_.store(configured_port_, std::memory_order_release);
    peer_fds_.push_back(cfd);
    running_.store(true, std::memory_order_release);
    reader_threads_.emplace_back(&SocketDistribution::reader_loop, this, cfd);
  }
}

void SocketDistribution::stop() {
  NativeSocket lfd = kInvalidSocket;
  std::vector<NativeSocket> fds;
  std::thread accept_thr;
  std::vector<std::thread> readers;

  {
    std::scoped_lock lock(mutex_);
    if (!running_.exchange(false, std::memory_order_acq_rel) && listen_fd_ == kInvalidSocket &&
        peer_fds_.empty() && !accept_thread_.joinable() && reader_threads_.empty()) {
      return;
    }
    lfd = listen_fd_;
    listen_fd_ = kInvalidSocket;
    fds = std::move(peer_fds_);
    accept_thr = std::move(accept_thread_);
    readers = std::move(reader_threads_);
  }

  shutdown_and_close(lfd);
  for (NativeSocket fd : fds) {
    shutdown_and_close(fd);
  }
  if (accept_thr.joinable()) {
    accept_thr.join();
  }
  for (auto& t : readers) {
    if (t.joinable()) {
      t.join();
    }
  }
}

bool SocketDistribution::send_event(const Event& event) {
  const auto payload = event.serialize();
  const auto net_len = htonl(static_cast<std::uint32_t>(payload.size()));

  std::vector<std::byte> frame(sizeof(net_len) + payload.size());
  std::memcpy(frame.data(), &net_len, sizeof(net_len));
  if (!payload.empty()) {
    std::memcpy(frame.data() + sizeof(net_len), payload.data(), payload.size());
  }

  std::vector<NativeSocket> snapshot;
  {
    std::scoped_lock lock(mutex_);
    snapshot = peer_fds_;
  }
  if (snapshot.empty()) {
    return false;
  }

  bool any_ok = false;
  for (NativeSocket fd : snapshot) {
    if (write_all(fd, frame.data(), frame.size())) {
      any_ok = true;
    }
  }
  return any_ok;
}

bool SocketDistribution::is_connected() const noexcept {
  return peer_count() > 0;
}

std::size_t SocketDistribution::peer_count() const noexcept {
  std::scoped_lock lock(mutex_);
  return peer_fds_.size();
}

void SocketDistribution::accept_loop() {
  while (running_.load(std::memory_order_acquire)) {
    NativeSocket lfd = kInvalidSocket;
    {
      std::scoped_lock lock(mutex_);
      lfd = listen_fd_;
    }
    if (lfd == kInvalidSocket) {
      break;
    }

    const int pr = poll_readable(lfd, 50);
    if (pr <= 0) {
      continue;
    }

    sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);
#ifdef _WIN32
    const SOCKET raw_cfd =
        ::accept(static_cast<SOCKET>(lfd), reinterpret_cast<sockaddr*>(&client_addr), &client_len);
    if (raw_cfd == INVALID_SOCKET) {
#else
    const int raw_cfd = ::accept(lfd, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
    if (raw_cfd < 0) {
#endif
      if (is_interrupted_error()) {
        continue;
      }
      if (!running_.load(std::memory_order_acquire)) {
        break;
      }
      continue;
    }

    const auto cfd = static_cast<NativeSocket>(raw_cfd);
    set_nosigpipe_if_available(cfd);

    std::scoped_lock lock(mutex_);
    if (!running_.load(std::memory_order_acquire)) {
      shutdown_and_close(cfd);
      break;
    }
    peer_fds_.push_back(cfd);
    reader_threads_.emplace_back(&SocketDistribution::reader_loop, this, cfd);
  }
}

void SocketDistribution::reader_loop(NativeSocket fd) {
  while (running_.load(std::memory_order_acquire)) {
    std::uint32_t net_len = 0;
    if (!read_exact(fd, reinterpret_cast<std::byte*>(&net_len), sizeof(net_len), running_)) {
      break;
    }
    const std::uint32_t frame_len = ntohl(net_len);
    if (frame_len == 0 || frame_len > kMaxFrameSize) {
      break;
    }

    std::vector<std::byte> payload(frame_len);
    if (!read_exact(fd, payload.data(), frame_len, running_)) {
      break;
    }

    if (auto evt = Event::deserialize(payload)) {
      if (auto* port = host_port()) {
        port->on_remote_event_received(*evt);
      }
    }
  }

  remove_peer_fd(fd);
}

void SocketDistribution::remove_peer_fd(NativeSocket fd) {
  bool should_close = false;
  {
    std::scoped_lock lock(mutex_);
    const auto it = std::find(peer_fds_.begin(), peer_fds_.end(), fd);
    if (it != peer_fds_.end()) {
      peer_fds_.erase(it);
      should_close = true;
    }
  }
  if (should_close) {
    shutdown_and_close(fd);
  }
}

bool SocketDistribution::write_all(NativeSocket fd,
                                   const std::byte* data,
                                   std::size_t len) noexcept {
  std::size_t offset = 0;
  while (offset < len) {
#ifdef _WIN32
    const auto chunk = static_cast<int>(std::min<std::size_t>(len - offset, 65536));
    const int n = ::send(
        static_cast<SOCKET>(fd), reinterpret_cast<const char*>(data + offset), chunk, send_flags());
#else
    const ssize_t n = ::send(fd, data + offset, len - offset, send_flags());
#endif
    if (n < 0) {
      if (is_interrupted_error()) {
        continue;
      }
      return false;
    }
    if (n == 0) {
      return false;
    }
    offset += static_cast<std::size_t>(n);
  }
  return true;
}

bool SocketDistribution::read_exact(NativeSocket fd,
                                    std::byte* out,
                                    std::size_t len,
                                    const std::atomic<bool>& running) noexcept {
  std::size_t offset = 0;
  while (offset < len && running.load(std::memory_order_acquire)) {
    const int pr = poll_readable(fd, 50);
    if (pr == 0) {
      continue;
    }
    if (pr < 0) {
      if (is_interrupted_error()) {
        continue;
      }
      return false;
    }
#ifdef _WIN32
    const auto chunk = static_cast<int>(std::min<std::size_t>(len - offset, 65536));
    const int n =
        ::recv(static_cast<SOCKET>(fd), reinterpret_cast<char*>(out + offset), chunk, 0);
#else
    const ssize_t n = ::recv(fd, out + offset, len - offset, 0);
#endif
    if (n < 0) {
      if (is_interrupted_error()) {
        continue;
      }
      return false;
    }
    if (n == 0) {
      return false;
    }
    offset += static_cast<std::size_t>(n);
  }
  return offset == len;
}

}  // namespace prism_mw
