#ifndef PRISM_MW_SOCKET_DISTRIBUTION_HPP_
#define PRISM_MW_SOCKET_DISTRIBUTION_HPP_

#include "prism_mw/extensible.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace prism_mw {

class SocketDistribution : public AbstractDistribution {
public:
  enum class Mode : std::uint8_t {
    Server = 0,
    Client = 1,
    ConnectedSocket = 2,
  };

  [[nodiscard]] static std::shared_ptr<SocketDistribution> create_server(
      std::uint16_t listen_port,
      std::string bind_address = "127.0.0.1");

  [[nodiscard]] static std::shared_ptr<SocketDistribution> create_client(
      std::string remote_host,
      std::uint16_t remote_port);

  // Creates a pair of connected POSIX stream-socket distribution endpoints (AF_UNIX socketpair)
  // for zero-configuration local IPC across subsystem Architecture instances.
  [[nodiscard]] static std::pair<std::shared_ptr<SocketDistribution>,
                                 std::shared_ptr<SocketDistribution>>
  create_connected_pair();

  ~SocketDistribution() override;

  SocketDistribution(const SocketDistribution&) = delete;
  SocketDistribution& operator=(const SocketDistribution&) = delete;

  void start() override;
  void stop() override;
  bool send_event(const Event& event) override;

  [[nodiscard]] Mode mode() const noexcept { return mode_; }
  [[nodiscard]] std::uint16_t bound_port() const noexcept {
    return bound_port_.load(std::memory_order_acquire);
  }
  [[nodiscard]] bool is_connected() const noexcept;
  [[nodiscard]] std::size_t peer_count() const noexcept;

private:
  SocketDistribution(Mode mode, std::string address, std::uint16_t port);
  explicit SocketDistribution(int preconnected_fd);

  void accept_loop();
  void reader_loop(int fd);
  void remove_peer_fd(int fd);
  static bool write_all(int fd, const std::byte* data, std::size_t len) noexcept;
  static bool read_exact(int fd, std::byte* out, std::size_t len, const std::atomic<bool>& running) noexcept;

  Mode mode_;
  std::string address_;
  std::uint16_t configured_port_{0};
  std::atomic<std::uint16_t> bound_port_{0};

  std::atomic<bool> running_{false};
  int listen_fd_{-1};

  mutable std::mutex mutex_;
  std::vector<int> peer_fds_;
  std::thread accept_thread_;
  std::vector<std::thread> reader_threads_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_SOCKET_DISTRIBUTION_HPP_
