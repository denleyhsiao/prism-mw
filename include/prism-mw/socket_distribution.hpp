#ifndef PRISM_MW_SOCKET_DISTRIBUTION_HPP_
#define PRISM_MW_SOCKET_DISTRIBUTION_HPP_

#include "prism-mw/extensible.hpp"

#include <atomic>
#include <cstddef>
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
#ifdef _WIN32
  using NativeSocket = std::uintptr_t;
  static constexpr NativeSocket kInvalidSocket = ~static_cast<NativeSocket>(0);
#else
  using NativeSocket = int;
  static constexpr NativeSocket kInvalidSocket = -1;
#endif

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

  // Creates a pair of connected stream-socket distribution endpoints (POSIX AF_UNIX socketpair
  // on Unix, loopback TCP pair on Windows) for local IPC across Architecture instances.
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
  explicit SocketDistribution(NativeSocket preconnected_fd);

  void accept_loop();
  void reader_loop(NativeSocket fd);
  void remove_peer_fd(NativeSocket fd);
  static bool write_all(NativeSocket fd, const std::byte* data, std::size_t len) noexcept;
  static bool read_exact(NativeSocket fd,
                         std::byte* out,
                         std::size_t len,
                         const std::atomic<bool>& running) noexcept;

  Mode mode_;
  std::string address_;
  std::uint16_t configured_port_{0};
  std::atomic<std::uint16_t> bound_port_{0};

  std::atomic<bool> running_{false};
  NativeSocket listen_fd_{kInvalidSocket};

  mutable std::mutex mutex_;
  std::vector<NativeSocket> peer_fds_;
  std::thread accept_thread_;
  std::vector<std::thread> reader_threads_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_SOCKET_DISTRIBUTION_HPP_
