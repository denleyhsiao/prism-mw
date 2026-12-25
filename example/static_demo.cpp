#include "prism-mw/prism-mw.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace prism_mw;

// Modern C++23 port of legacy src/StaticDemo/CompA & CompB
class CompA final : public Component {
public:
  CompA() : Component("CompA", nullptr, BrickStyle::C2Component) {}

  std::optional<std::int64_t> compute(const std::string& op,
                                      std::int64_t left,
                                      std::int64_t right) {
    {
      std::scoped_lock lock(mutex_);
      done_ = false;
      valid_ = false;
      last_result_ = 0;
    }

    Event req(op, EventType::Request);
    req.set_parameter("left", left);
    req.set_parameter("right", right);
    send(req);

    std::unique_lock lock(mutex_);
    cv_.wait_for(lock, std::chrono::seconds{3}, [this] { return done_; });
    if (!done_ || !valid_) {
      return std::nullopt;
    }
    return last_result_;
  }

protected:
  void on_event(const Event& evt) override {
    if (evt.type() != EventType::Reply) {
      return;
    }
    std::scoped_lock lock(mutex_);
    if (evt.name() == "Result") {
      if (auto val = evt.get_parameter<std::int64_t>("result")) {
        last_result_ = *val;
        valid_ = true;
      }
      done_ = true;
    } else if (evt.name() == "ResultInvalid") {
      valid_ = false;
      done_ = true;
    }
    cv_.notify_all();
  }

private:
  std::mutex mutex_;
  std::condition_variable cv_;
  bool done_{false};
  bool valid_{false};
  std::int64_t last_result_{0};
};

class CompB final : public Component {
public:
  CompB() : Component("CompB", nullptr, BrickStyle::C2Component) {}

protected:
  void on_event(const Event& evt) override {
    if (evt.type() != EventType::Request) {
      return;
    }
    const auto left = evt.get_parameter<std::int64_t>("left");
    const auto right = evt.get_parameter<std::int64_t>("right");
    if (!left || !right) {
      send(Event{"ResultInvalid", EventType::Reply});
      return;
    }

    std::optional<std::int64_t> res;
    if (evt.name() == "Add") {
      res = *left + *right;
    } else if (evt.name() == "Sub") {
      res = *left - *right;
    } else if (evt.name() == "Mul") {
      res = (*left) * (*right);
    } else if (evt.name() == "Div") {
      if (*right != 0) {
        res = *left / *right;
      }
    }

    if (res.has_value()) {
      Event reply("Result", EventType::Reply);
      reply.set_correlation_id(evt.id());
      reply.set_parameter("result", *res);
      send(reply);
    } else {
      Event invalid("ResultInvalid", EventType::Reply);
      invalid.set_correlation_id(evt.id());
      send(invalid);
    }
  }
};

}  // namespace

int main() {
  using namespace prism_mw;

  auto scaffold = Scaffold::create_default(/*queue_capacity=*/100,
                                           /*thread_count=*/4,
                                           /*enable_monitor=*/true);

  auto arch = StyleFactory::generate_architecture("StaticDemoArch", ArchitectureStyle::C2);
  arch->set_scaffold(scaffold);

  auto comp_a = std::make_shared<CompA>();
  auto comp_b = std::make_shared<CompB>();
  auto conn = StyleFactory::generate_connector("CalcConnector", BrickStyle::C2Connector);

  arch->add(comp_a);
  arch->add(comp_b);
  arch->add(conn);

  // Weld C2 topology: CompA (requester) -> CalcConnector -> CompB (responder)
  arch->weld(*comp_a, *conn);
  arch->weld(*conn, *comp_b);

  scaffold->start();
  arch->start();

  struct TestCase {
    std::string op;
    std::string symbol;
    std::int64_t lhs;
    std::int64_t rhs;
  };

  const std::vector<TestCase> cases = {
      {"Add", "+", 42, 18},
      {"Sub", "-", 42, 18},
      {"Mul", "*", 7, 9},
      {"Div", "/", 84, 7},
      {"Div", "/", 10, 0},
  };

  std::cout << "=== Prism-MW Modern C++23 StaticDemo ===\n";
  for (const auto& tc : cases) {
    const auto result = comp_a->compute(tc.op, tc.lhs, tc.rhs);
    std::cout << "  " << tc.lhs << " " << tc.symbol << " " << tc.rhs << " => ";
    if (result.has_value()) {
      std::cout << *result << "\n";
    } else {
      std::cout << "INVALID (division by zero)\n";
    }
  }

  if (auto mon = std::dynamic_pointer_cast<EvtFrequencyMonitor>(scaffold->monitor())) {
    std::cout << "--- Runtime Event Monitor ---\n"
              << "  CompA sent   : " << mon->total_sent_by("CompA") << " requests\n"
              << "  CompB sent   : " << mon->total_sent_by("CompB") << " replies\n"
              << "  Conn handled : " << mon->total_handled_by("CalcConnector") << " events\n";
  }

  arch->stop();
  scaffold->shutdown();
  return 0;
}
