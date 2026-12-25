#include "prism-mw/round_robin_dispatcher.hpp"

#include "prism-mw/brick.hpp"
#include "prism-mw/event.hpp"
#include "prism-mw/monitor.hpp"
#include "prism-mw/scheduler.hpp"

#include <algorithm>

namespace prism_mw {

RoundRobinDispatcher::RoundRobinDispatcher(std::shared_ptr<AbstractScheduler> scheduler,
                                           std::size_t thread_count)
    : scheduler_(std::move(scheduler)),
      desired_threads_(std::max<std::size_t>(1, thread_count)) {}

RoundRobinDispatcher::~RoundRobinDispatcher() {
  shutdown();
}

void RoundRobinDispatcher::start() {
  std::scoped_lock lock(mutex_);
  if (!scheduler_) {
    return;
  }

  if (started_.load(std::memory_order_acquire)) {
    paused_.store(false, std::memory_order_release);
    pause_cv_.notify_all();
    return;
  }

  shutting_down_.store(false, std::memory_order_release);
  paused_.store(false, std::memory_order_release);
  scheduler_->reopen();
  started_.store(true, std::memory_order_release);

  workers_.reserve(desired_threads_);
  for (std::size_t i = 0; i < desired_threads_; ++i) {
    workers_.emplace_back(&RoundRobinDispatcher::worker_loop, this, i);
  }
}

void RoundRobinDispatcher::stop() {
  std::scoped_lock lock(mutex_);
  if (!started_.load(std::memory_order_acquire)) {
    return;
  }
  paused_.store(true, std::memory_order_release);
}

void RoundRobinDispatcher::shutdown() {
  std::vector<std::thread> to_join;
  {
    std::scoped_lock lock(mutex_);
    if (!started_.load(std::memory_order_acquire) && workers_.empty()) {
      if (scheduler_) {
        scheduler_->close();
      }
      return;
    }
    shutting_down_.store(true, std::memory_order_release);
    paused_.store(false, std::memory_order_release);
    started_.store(false, std::memory_order_release);
    if (scheduler_) {
      scheduler_->close();
    }
    pause_cv_.notify_all();
    to_join = std::move(workers_);
  }

  for (auto& worker : to_join) {
    if (worker.joinable()) {
      worker.join();
    }
  }
}

bool RoundRobinDispatcher::is_running() const noexcept {
  return started_.load(std::memory_order_acquire) &&
         !paused_.load(std::memory_order_acquire) &&
         !shutting_down_.load(std::memory_order_acquire);
}

void RoundRobinDispatcher::set_thread_count(std::size_t count) {
  const auto clamped = std::max<std::size_t>(1, count);
  std::scoped_lock lock(mutex_);
  if (started_.load(std::memory_order_acquire) && clamped > workers_.size()) {
    const auto old_size = workers_.size();
    for (std::size_t i = old_size; i < clamped; ++i) {
      workers_.emplace_back(&RoundRobinDispatcher::worker_loop, this, i);
    }
  }
  desired_threads_ = clamped;
}

std::size_t RoundRobinDispatcher::thread_count() const noexcept {
  std::scoped_lock lock(mutex_);
  return started_.load(std::memory_order_acquire) ? workers_.size() : desired_threads_;
}

void RoundRobinDispatcher::set_time_step(std::chrono::milliseconds step) noexcept {
  time_step_ms_.store(std::max<std::int64_t>(0, step.count()), std::memory_order_relaxed);
}

std::chrono::milliseconds RoundRobinDispatcher::time_step() const noexcept {
  return std::chrono::milliseconds{time_step_ms_.load(std::memory_order_relaxed)};
}

void RoundRobinDispatcher::set_monitor(std::shared_ptr<AbstractMonitor> monitor) {
  std::scoped_lock lock(mutex_);
  monitor_ = std::move(monitor);
}

void RoundRobinDispatcher::worker_loop(std::size_t worker_index) {
  while (!shutting_down_.load(std::memory_order_acquire)) {
    {
      std::unique_lock lock(mutex_);
      pause_cv_.wait(lock, [this, worker_index] {
        return shutting_down_.load(std::memory_order_acquire) ||
               !paused_.load(std::memory_order_acquire) ||
               worker_index >= desired_threads_;
      });
      if (shutting_down_.load(std::memory_order_acquire) || worker_index >= desired_threads_) {
        return;
      }
    }

    auto event = scheduler_->get();
    if (!event) {
      if (shutting_down_.load(std::memory_order_acquire) || scheduler_->is_closed()) {
        return;
      }
      continue;
    }

    if (auto* target = event->handling_brick()) {
      std::shared_ptr<AbstractMonitor> mon;
      {
        std::scoped_lock lock(mutex_);
        mon = monitor_.lock();
      }
      if (mon) {
        mon->record_event_handled(target->name(), *event);
      }
      target->handle(*event);
    }

    const auto delay_ms = time_step_ms_.load(std::memory_order_relaxed);
    if (delay_ms > 0 && !shutting_down_.load(std::memory_order_acquire)) {
      std::this_thread::sleep_for(std::chrono::milliseconds{delay_ms});
    }
  }
}

}  // namespace prism_mw
