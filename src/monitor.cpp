#include "prism-mw/monitor.hpp"
#include "prism-mw/event.hpp"

#include <mutex>

namespace prism_mw {

void EvtFrequencyMonitor::record_event_sent(std::string_view brick_name, const Event& event) {
  std::unique_lock lock(mutex_);
  auto& total = sent_totals_[std::string(brick_name)];
  ++total;
  auto& by_evt = sent_by_event_[std::string(brick_name)][event.name()];
  ++by_evt;
}

void EvtFrequencyMonitor::record_event_handled(std::string_view brick_name, const Event&) {
  std::unique_lock lock(mutex_);
  auto& total = handled_totals_[std::string(brick_name)];
  ++total;
}

std::uint64_t EvtFrequencyMonitor::total_sent_by(std::string_view brick_name) const {
  std::shared_lock lock(mutex_);
  const auto it = sent_totals_.find(brick_name);
  return it != sent_totals_.end() ? it->second : 0;
}

std::uint64_t EvtFrequencyMonitor::total_handled_by(std::string_view brick_name) const {
  std::shared_lock lock(mutex_);
  const auto it = handled_totals_.find(brick_name);
  return it != handled_totals_.end() ? it->second : 0;
}

std::uint64_t EvtFrequencyMonitor::event_sent_count(std::string_view brick_name,
                                                    std::string_view event_name) const {
  std::shared_lock lock(mutex_);
  const auto brick_it = sent_by_event_.find(brick_name);
  if (brick_it == sent_by_event_.end()) {
    return 0;
  }
  const auto evt_it = brick_it->second.find(event_name);
  return evt_it != brick_it->second.end() ? evt_it->second : 0;
}

void EvtFrequencyMonitor::reset() {
  std::unique_lock lock(mutex_);
  sent_totals_.clear();
  handled_totals_.clear();
  sent_by_event_.clear();
}

}  // namespace prism_mw
