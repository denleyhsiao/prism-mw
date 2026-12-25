#include "prism_mw/edf_scheduler.hpp"

#include <algorithm>

namespace prism_mw {

EDFScheduler::EDFScheduler(std::size_t max_capacity)
    : capacity_(std::max<std::size_t>(1, max_capacity)) {}

bool EDFScheduler::add(std::shared_ptr<Event> event) {
  if (!event) {
    return false;
  }
  std::unique_lock lock(mutex_);
  not_full_.wait(lock, [this] { return closed_ || queue_.size() < capacity_; });
  if (closed_) {
    return false;
  }

  const auto deadline = event->deadline().value_or(Event::TimePoint::max());
  queue_.push(ScheduledEntry{deadline, sequence_counter_++, std::move(event)});
  lock.unlock();
  not_empty_.notify_one();
  return true;
}

bool EDFScheduler::try_add(std::shared_ptr<Event> event) {
  if (!event) {
    return false;
  }
  std::unique_lock lock(mutex_);
  if (closed_ || queue_.size() >= capacity_) {
    return false;
  }

  const auto deadline = event->deadline().value_or(Event::TimePoint::max());
  queue_.push(ScheduledEntry{deadline, sequence_counter_++, std::move(event)});
  lock.unlock();
  not_empty_.notify_one();
  return true;
}

std::shared_ptr<Event> EDFScheduler::get() {
  std::unique_lock lock(mutex_);
  not_empty_.wait(lock, [this] { return closed_ || !queue_.empty(); });
  if (queue_.empty()) {
    return nullptr;
  }

  auto entry = queue_.top();
  queue_.pop();
  lock.unlock();
  not_full_.notify_one();
  return entry.event;
}

std::size_t EDFScheduler::size() const {
  std::scoped_lock lock(mutex_);
  return queue_.size();
}

std::size_t EDFScheduler::capacity() const {
  std::scoped_lock lock(mutex_);
  return capacity_;
}

void EDFScheduler::set_capacity(std::size_t new_capacity) {
  {
    std::scoped_lock lock(mutex_);
    capacity_ = std::max<std::size_t>(1, new_capacity);
  }
  not_full_.notify_all();
}

void EDFScheduler::close() {
  {
    std::scoped_lock lock(mutex_);
    closed_ = true;
  }
  not_empty_.notify_all();
  not_full_.notify_all();
}

void EDFScheduler::reopen() {
  std::scoped_lock lock(mutex_);
  closed_ = false;
}

bool EDFScheduler::is_closed() const noexcept {
  std::scoped_lock lock(mutex_);
  return closed_;
}

}  // namespace prism_mw
