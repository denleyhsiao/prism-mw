#include "prism-mw/fifo_scheduler.hpp"
#include "prism-mw/event.hpp"

#include <algorithm>

namespace prism_mw {

FIFOScheduler::FIFOScheduler(std::size_t max_capacity)
    : ring_buffer_(std::max<std::size_t>(1, max_capacity)) {}

bool FIFOScheduler::add(std::shared_ptr<Event> event) {
  if (!event) {
    return false;
  }
  std::unique_lock lock(mutex_);
  not_full_.wait(lock, [this] { return closed_ || count_ < ring_buffer_.size(); });
  if (closed_) {
    return false;
  }

  ring_buffer_[tail_] = std::move(event);
  tail_ = (tail_ + 1) % ring_buffer_.size();
  ++count_;
  lock.unlock();
  not_empty_.notify_one();
  return true;
}

bool FIFOScheduler::try_add(std::shared_ptr<Event> event) {
  if (!event) {
    return false;
  }
  std::unique_lock lock(mutex_);
  if (closed_ || count_ >= ring_buffer_.size()) {
    return false;
  }

  ring_buffer_[tail_] = std::move(event);
  tail_ = (tail_ + 1) % ring_buffer_.size();
  ++count_;
  lock.unlock();
  not_empty_.notify_one();
  return true;
}

std::shared_ptr<Event> FIFOScheduler::get() {
  std::unique_lock lock(mutex_);
  not_empty_.wait(lock, [this] { return closed_ || count_ > 0; });
  if (count_ == 0) {
    return nullptr;
  }

  auto event = std::move(ring_buffer_[head_]);
  head_ = (head_ + 1) % ring_buffer_.size();
  --count_;
  lock.unlock();
  not_full_.notify_one();
  return event;
}

std::size_t FIFOScheduler::size() const {
  std::scoped_lock lock(mutex_);
  return count_;
}

std::size_t FIFOScheduler::capacity() const {
  std::scoped_lock lock(mutex_);
  return ring_buffer_.size();
}

void FIFOScheduler::set_capacity(std::size_t new_capacity) {
  std::unique_lock lock(mutex_);
  const auto target = std::max({std::size_t{1}, new_capacity, count_});
  if (target == ring_buffer_.size()) {
    return;
  }

  std::vector<std::shared_ptr<Event>> resized(target);
  for (std::size_t i = 0; i < count_; ++i) {
    resized[i] = std::move(ring_buffer_[(head_ + i) % ring_buffer_.size()]);
  }
  ring_buffer_ = std::move(resized);
  head_ = 0;
  tail_ = count_ % ring_buffer_.size();
  lock.unlock();
  not_full_.notify_all();
}

void FIFOScheduler::close() {
  {
    std::scoped_lock lock(mutex_);
    closed_ = true;
  }
  not_empty_.notify_all();
  not_full_.notify_all();
}

void FIFOScheduler::reopen() {
  std::scoped_lock lock(mutex_);
  closed_ = false;
}

bool FIFOScheduler::is_closed() const noexcept {
  std::scoped_lock lock(mutex_);
  return closed_;
}

}  // namespace prism_mw
