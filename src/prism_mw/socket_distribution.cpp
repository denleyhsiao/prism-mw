#include "prism_mw/socket_distribution.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace prism_mw {

namespace {
constexpr std::uint32_t kMaxFrameSize = 16U * 1024U * 1024U;  // 16 MiB safety cap

void set_nosigpipe_if_available([[maybe_unused]] int fd) noexcept {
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
}  // namespace

SocketDistribution::SocketDistribution(Mode mode, std::string address, std::uint16_t port)
    : mode_(mode), address_(std::move(address)), configured_port_(port) {}

SocketDistribution::SocketDistribution(int preconnected_fd)
    : mode_(Mode::ConnectedSocket) {
  if (preconnected_fd >= 0) {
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
  int sv[2] = {-1, -1};
  if (::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
    throw std::runtime_error(std::string("SocketDistribution: socketpair failed: ") +
                             std::strerror(errno));
  }
  return {
      std::shared_ptr<SocketDistribution>(new SocketDistribution(sv[0])),
      std::shared_ptr<SocketDistribution>(new SocketDistribution(sv[1])),
  };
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
    for (int fd : peer_fds_) {
      reader_threads_.emplace_back(&SocketDistribution::reader_loop, this, fd);
    }
    return;
  }

  if (mode_ == Mode::Server) {
    const int sfd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) {
      throw std::runtime_error("SocketDistribution: failed to create server socket");
    }
    int reuse = 1;
    ::setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    set_nosigpipe_if_available(sfd);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(configured_port_);
    if (address_.empty() || address_ == "0.0.0.0") {
      addr.sin_addr.s_addr = htonl(INADDR_ANY);
    } else if (::inet_pton(AF_INET, address_.c_str(), &addr.sin_addr) != 1) {
      ::close(sfd);
      throw std::runtime_error("SocketDistribution: invalid IPv4 bind address: " + address_);
    }

    if (::bind(sfd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 ||
        ::listen(sfd, 16) < 0) {
      ::close(sfd);
      throw std::runtime_error("SocketDistribution: bind/listen failed");
    }

    sockaddr_in actual{};
    socklen_t len = sizeof(actual);
    if (::getsockname(sfd, reinterpret_cast<sockaddr*>(&actual), &len) == 0) {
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

    int cfd = -1;
    int last_err = 0;
    for (auto* p = res; p != nullptr; p = p->ai_next) {
      cfd = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
      if (cfd < 0) {
        last_err = errno;
        continue;
      }
      set_nosigpipe_if_available(cfd);
      if (::connect(cfd, p->ai_addr, p->ai_addrlen) == 0) {
        break;
      }
      last_err = errno;
      ::close(cfd);
      cfd = -1;
    }
    ::freeaddrinfo(res);

    if (cfd < 0) {
      throw std::runtime_error("SocketDistribution: failed to connect to " + address_ + ":" +
                               port_str + " (" + std::strerror(last_err) + ")");
    }

    bound_port_.store(configured_port_, std::memory_order_release);
    peer_fds_.push_back(cfd);
    running_.store(true, std::memory_order_release);
    reader_threads_.emplace_back(&SocketDistribution::reader_loop, this, cfd);
  }
}

void SocketDistribution::stop() {
  int lfd = -1;
  std::vector<int> fds;
  std::thread accept_thr;
  std::vector<std::thread> readers;

  {
    std::scoped_lock lock(mutex_);
    if (!running_.exchange(false, std::memory_order_acq_rel) && listen_fd_ < 0 &&
        peer_fds_.empty() && !accept_thread_.joinable() && reader_threads_.empty()) {
      return;
    }
    lfd = listen_fd_;
    listen_fd_ = -1;
    fds = std::move(peer_fds_);
    accept_thr = std::move(accept_thread_);
    readers = std::move(reader_threads_);
  }

  if (lfd >= 0) {
    ::shutdown(lfd, SHUT_RDWR);
    ::close(lfd);
  }
  for (int fd : fds) {
    if (fd >= 0) {
      ::shutdown(fd, SHUT_RDWR);
      ::close(fd);
    }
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

  std::vector<int> snapshot;
  {
    std::scoped_lock lock(mutex_);
    snapshot = peer_fds_;
  }
  if (snapshot.empty()) {
    return false;
  }

  bool any_ok = false;
  for (int fd : snapshot) {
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
    int lfd = -1;
    {
      std::scoped_lock lock(mutex_);
      lfd = listen_fd_;
    }
    if (lfd < 0) {
      break;
    }

    pollfd pfd{};
    pfd.fd = lfd;
    pfd.events = POLLIN;
    const int pr = ::poll(&pfd, 1, 50);
    if (pr <= 0) {
      continue;
    }

    sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);
    const int cfd = ::accept(lfd, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
    if (cfd < 0) {
      if (errno == EINTR) {
        continue;
      }
      if (!running_.load(std::memory_order_acquire)) {
        break;
      }
      continue;
    }

    set_nosigpipe_if_available(cfd);
    std::scoped_lock lock(mutex_);
    if (!running_.load(std::memory_order_acquire)) {
      ::close(cfd);
      break;
    }
    peer_fds_.push_back(cfd);
    reader_threads_.emplace_back(&SocketDistribution::reader_loop, this, cfd);
  }
}

void SocketDistribution::reader_loop(int fd) {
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

void SocketDistribution::remove_peer_fd(int fd) {
  bool should_close = false;
  {
    std::scoped_lock lock(mutex_);
    const auto it = std::find(peer_fds_.begin(), peer_fds_.end(), fd);
    if (it != peer_fds_.end()) {
      peer_fds_.erase(it);
      should_close = true;
    }
  }
  if (should_close && fd >= 0) {
    ::shutdown(fd, SHUT_RDWR);
    ::close(fd);
  }
}

bool SocketDistribution::write_all(int fd, const std::byte* data, std::size_t len) noexcept {
  std::size_t offset = 0;
  while (offset < len) {
    const ssize_t n = ::send(fd, data + offset, len - offset, send_flags());
    if (n < 0) {
      if (errno == EINTR) {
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

bool SocketDistribution::read_exact(int fd,
                                    std::byte* out,
                                    std::size_t len,
                                    const std::atomic<bool>& running) noexcept {
  std::size_t offset = 0;
  while (offset < len && running.load(std::memory_order_acquire)) {
    pollfd pfd{};
    pfd.fd = fd;
    pfd.events = POLLIN;
    const int pr = ::poll(&pfd, 1, 50);
    if (pr == 0) {
      continue;
    }
    if (pr < 0) {
      if (errno == EINTR) {
        continue;
      }
      return false;
    }
    const ssize_t n = ::recv(fd, out + offset, len - offset, 0);
    if (n < 0) {
      if (errno == EINTR) {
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
