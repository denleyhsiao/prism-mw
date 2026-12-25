#ifndef PRISM_MW_ROUND_ROBIN_DISPATCHER_HPP_
#define PRISM_MW_ROUND_ROBIN_DISPATCHER_HPP_

#include "prism-mw/dispatcher.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace prism_mw {

class AbstractMonitor;
class AbstractScheduler;

class RoundRobinDispatcher : public AbstractDispatcher {
public:
  static constexpr std::size_t kDefaultThreadCount = 4;

  explicit RoundRobinDispatcher(std::shared_ptr<AbstractScheduler> scheduler,
                                std::size_t thread_count = kDefaultThreadCount);
  ~RoundRobinDispatcher() override;

  RoundRobinDispatcher(const RoundRobinDispatcher&) = delete;
  RoundRobinDispatcher& operator=(const RoundRobinDispatcher&) = delete;

  void start() override;
  void stop() override;
  void shutdown() override;
  [[nodiscard]] bool is_running() const noexcept override;

  void set_thread_count(std::size_t count);
  [[nodiscard]] std::size_t thread_count() const noexcept;

  void set_time_step(std::chrono::milliseconds step) noexcept;
  [[nodiscard]] std::chrono::milliseconds time_step() const noexcept;

  void set_monitor(std::shared_ptr<AbstractMonitor> monitor);

private:
  void worker_loop(std::size_t worker_index);

  std::shared_ptr<AbstractScheduler> scheduler_;
  mutable std::mutex mutex_;
  std::condition_variable pause_cv_;
  std::vector<std::thread> workers_;
  std::size_t desired_threads_;
  std::atomic<bool> started_{false};
  std::atomic<bool> paused_{false};
  std::atomic<bool> shutting_down_{false};
  std::atomic<std::int64_t> time_step_ms_{0};
  std::weak_ptr<AbstractMonitor> monitor_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_ROUND_ROBIN_DISPATCHER_HPP_
