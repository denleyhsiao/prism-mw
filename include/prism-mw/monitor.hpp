#ifndef PRISM_MW_MONITOR_HPP_
#define PRISM_MW_MONITOR_HPP_

#include <cstdint>
#include <map>
#include <shared_mutex>
#include <string>
#include <string_view>

namespace prism_mw {

class Event;

class AbstractMonitor {
public:
  virtual ~AbstractMonitor() = default;

  virtual void record_event_sent(std::string_view brick_name, const Event& event) = 0;
  virtual void record_event_handled(std::string_view brick_name, const Event& event) = 0;
};

class EvtFrequencyMonitor : public AbstractMonitor {
public:
  EvtFrequencyMonitor() = default;
  ~EvtFrequencyMonitor() override = default;

  void record_event_sent(std::string_view brick_name, const Event& event) override;
  void record_event_handled(std::string_view brick_name, const Event& event) override;

  [[nodiscard]] std::uint64_t total_sent_by(std::string_view brick_name) const;
  [[nodiscard]] std::uint64_t total_handled_by(std::string_view brick_name) const;
  [[nodiscard]] std::uint64_t event_sent_count(std::string_view brick_name,
                                               std::string_view event_name) const;
  void reset();

private:
  mutable std::shared_mutex mutex_;
  std::map<std::string, std::uint64_t, std::less<>> sent_totals_;
  std::map<std::string, std::uint64_t, std::less<>> handled_totals_;
  std::map<std::string, std::map<std::string, std::uint64_t, std::less<>>, std::less<>>
      sent_by_event_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_MONITOR_HPP_
