#ifndef PRISM_MW_SCHEDULER_HPP_
#define PRISM_MW_SCHEDULER_HPP_

#include <cstddef>
#include <memory>

namespace prism_mw {

class Event;

class AbstractScheduler {
public:
  virtual ~AbstractScheduler() = default;

  virtual bool add(std::shared_ptr<Event> event) = 0;
  virtual bool try_add(std::shared_ptr<Event> event) = 0;
  [[nodiscard]] virtual std::shared_ptr<Event> get() = 0;

  [[nodiscard]] virtual std::size_t size() const = 0;
  [[nodiscard]] virtual std::size_t capacity() const = 0;
  virtual void set_capacity(std::size_t capacity) = 0;

  virtual void close() = 0;
  virtual void reopen() = 0;
  [[nodiscard]] virtual bool is_closed() const noexcept = 0;
};

using Scheduler = AbstractScheduler;

}  // namespace prism_mw

#endif  // PRISM_MW_SCHEDULER_HPP_
