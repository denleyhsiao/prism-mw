#ifndef PRISM_MW_FIFO_SCHEDULER_HPP_
#define PRISM_MW_FIFO_SCHEDULER_HPP_

#include "prism_mw/scheduler.hpp"

#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

namespace prism_mw {

class FIFOScheduler : public AbstractScheduler {
public:
  static constexpr std::size_t kDefaultCapacity = 250;

  explicit FIFOScheduler(std::size_t max_capacity = kDefaultCapacity);
  ~FIFOScheduler() override = default;

  FIFOScheduler(const FIFOScheduler&) = delete;
  FIFOScheduler& operator=(const FIFOScheduler&) = delete;

  bool add(std::shared_ptr<Event> event) override;
  bool try_add(std::shared_ptr<Event> event) override;
  [[nodiscard]] std::shared_ptr<Event> get() override;

  [[nodiscard]] std::size_t size() const override;
  [[nodiscard]] std::size_t capacity() const override;
  void set_capacity(std::size_t new_capacity) override;

  void close() override;
  void reopen() override;
  [[nodiscard]] bool is_closed() const noexcept override;

private:
  mutable std::mutex mutex_;
  std::condition_variable not_empty_;
  std::condition_variable not_full_;
  std::vector<std::shared_ptr<Event>> ring_buffer_;
  std::size_t head_{0};
  std::size_t tail_{0};
  std::size_t count_{0};
  bool closed_{false};
};

}  // namespace prism_mw

#endif  // PRISM_MW_FIFO_SCHEDULER_HPP_
