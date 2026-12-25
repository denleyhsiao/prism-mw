#ifndef PRISM_MW_EDF_SCHEDULER_HPP_
#define PRISM_MW_EDF_SCHEDULER_HPP_

#include "prism_mw/event.hpp"
#include "prism_mw/scheduler.hpp"

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <queue>
#include <vector>

namespace prism_mw {

class EDFScheduler : public AbstractScheduler {
public:
  static constexpr std::size_t kDefaultCapacity = 250;

  explicit EDFScheduler(std::size_t max_capacity = kDefaultCapacity);
  ~EDFScheduler() override = default;

  EDFScheduler(const EDFScheduler&) = delete;
  EDFScheduler& operator=(const EDFScheduler&) = delete;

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
  struct ScheduledEntry {
    Event::TimePoint deadline;
    std::uint64_t sequence;
    std::shared_ptr<Event> event;

    bool operator>(const ScheduledEntry& other) const noexcept {
      if (deadline != other.deadline) {
        return deadline > other.deadline;
      }
      return sequence > other.sequence;
    }
  };

  mutable std::mutex mutex_;
  std::condition_variable not_empty_;
  std::condition_variable not_full_;
  std::priority_queue<ScheduledEntry, std::vector<ScheduledEntry>, std::greater<>> queue_;
  std::size_t capacity_;
  std::uint64_t sequence_counter_{0};
  bool closed_{false};
};

}  // namespace prism_mw

#endif  // PRISM_MW_EDF_SCHEDULER_HPP_
