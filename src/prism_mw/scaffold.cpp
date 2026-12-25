#include "prism_mw/scaffold.hpp"

#include "prism_mw/dispatcher.hpp"
#include "prism_mw/event.hpp"
#include "prism_mw/fifo_scheduler.hpp"
#include "prism_mw/monitor.hpp"
#include "prism_mw/round_robin_dispatcher.hpp"
#include "prism_mw/scheduler.hpp"

namespace prism_mw {

Scaffold::Scaffold(std::shared_ptr<AbstractScheduler> scheduler,
                   std::shared_ptr<AbstractDispatcher> dispatcher,
                   std::shared_ptr<AbstractMonitor> monitor)
    : scheduler_(std::move(scheduler)),
      dispatcher_(std::move(dispatcher)),
      monitor_(std::move(monitor)) {
  if (auto rr = std::dynamic_pointer_cast<RoundRobinDispatcher>(dispatcher_)) {
    rr->set_monitor(monitor_);
  }
}

std::shared_ptr<Scaffold> Scaffold::create_default(std::size_t queue_capacity,
                                                   std::size_t thread_count,
                                                   bool enable_monitor) {
  auto sched = std::make_shared<FIFOScheduler>(queue_capacity);
  auto disp = std::make_shared<RoundRobinDispatcher>(sched, thread_count);
  std::shared_ptr<AbstractMonitor> mon;
  if (enable_monitor) {
    mon = std::make_shared<EvtFrequencyMonitor>();
  }
  return std::make_shared<Scaffold>(std::move(sched), std::move(disp), std::move(mon));
}

void Scaffold::set_scheduler(std::shared_ptr<AbstractScheduler> scheduler) {
  scheduler_ = std::move(scheduler);
}

void Scaffold::set_dispatcher(std::shared_ptr<AbstractDispatcher> dispatcher) {
  dispatcher_ = std::move(dispatcher);
  if (auto rr = std::dynamic_pointer_cast<RoundRobinDispatcher>(dispatcher_)) {
    rr->set_monitor(monitor_);
  }
}

void Scaffold::set_monitor(std::shared_ptr<AbstractMonitor> monitor) {
  monitor_ = std::move(monitor);
  if (auto rr = std::dynamic_pointer_cast<RoundRobinDispatcher>(dispatcher_)) {
    rr->set_monitor(monitor_);
  }
}

bool Scaffold::dispatch(std::shared_ptr<Event> event) const {
  if (!scheduler_ || !event) {
    return false;
  }
  return scheduler_->add(std::move(event));
}

void Scaffold::record_sent(std::string_view brick_name, const Event& event) const {
  if (monitor_) {
    monitor_->record_event_sent(brick_name, event);
  }
}

void Scaffold::record_handled(std::string_view brick_name, const Event& event) const {
  if (monitor_) {
    monitor_->record_event_handled(brick_name, event);
  }
}

void Scaffold::start() {
  if (dispatcher_) {
    dispatcher_->start();
  }
}

void Scaffold::stop() {
  if (dispatcher_) {
    dispatcher_->stop();
  }
}

void Scaffold::shutdown() {
  if (dispatcher_) {
    dispatcher_->shutdown();
  } else if (scheduler_) {
    scheduler_->close();
  }
}

}  // namespace prism_mw
