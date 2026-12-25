#ifndef PRISM_MW_DISPATCHER_HPP_
#define PRISM_MW_DISPATCHER_HPP_

namespace prism_mw {

class AbstractDispatcher {
public:
  virtual ~AbstractDispatcher() = default;

  virtual void start() = 0;
  virtual void stop() = 0;
  virtual void shutdown() = 0;
  [[nodiscard]] virtual bool is_running() const noexcept = 0;
};

using Dispatcher = AbstractDispatcher;

}  // namespace prism_mw

#endif  // PRISM_MW_DISPATCHER_HPP_
