#ifndef PRISM_MW_SCAFFOLD_HPP_
#define PRISM_MW_SCAFFOLD_HPP_

#include <cstddef>
#include <memory>
#include <string_view>

namespace prism_mw {

class AbstractDispatcher;
class AbstractMonitor;
class AbstractScheduler;
class Event;

class Scaffold {
public:
  Scaffold() = default;
  Scaffold(std::shared_ptr<AbstractScheduler> scheduler,
           std::shared_ptr<AbstractDispatcher> dispatcher,
           std::shared_ptr<AbstractMonitor> monitor = nullptr);

  [[nodiscard]] static std::shared_ptr<Scaffold> create_default(
      std::size_t queue_capacity = 250,
      std::size_t thread_count = 4,
      bool enable_monitor = false);

  void set_scheduler(std::shared_ptr<AbstractScheduler> scheduler);
  [[nodiscard]] std::shared_ptr<AbstractScheduler> scheduler() const noexcept { return scheduler_; }

  void set_dispatcher(std::shared_ptr<AbstractDispatcher> dispatcher);
  [[nodiscard]] std::shared_ptr<AbstractDispatcher> dispatcher() const noexcept {
    return dispatcher_;
  }

  void set_monitor(std::shared_ptr<AbstractMonitor> monitor);
  [[nodiscard]] std::shared_ptr<AbstractMonitor> monitor() const noexcept { return monitor_; }

  bool dispatch(std::shared_ptr<Event> event) const;
  void record_sent(std::string_view brick_name, const Event& event) const;
  void record_handled(std::string_view brick_name, const Event& event) const;

  void start();
  void stop();
  void shutdown();

private:
  std::shared_ptr<AbstractScheduler> scheduler_;
  std::shared_ptr<AbstractDispatcher> dispatcher_;
  std::shared_ptr<AbstractMonitor> monitor_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_SCAFFOLD_HPP_
