#include "prism-mw/prism-mw.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

namespace prism_mw::testing {

TEST(FIFOSchedulerTest, RingBufferWrapAroundAndResize) {
  FIFOScheduler sched(3);
  EXPECT_EQ(sched.capacity(), 3U);

  EXPECT_TRUE(sched.try_add(std::make_shared<Event>("e1")));
  EXPECT_TRUE(sched.try_add(std::make_shared<Event>("e2")));
  EXPECT_TRUE(sched.try_add(std::make_shared<Event>("e3")));
  EXPECT_FALSE(sched.try_add(std::make_shared<Event>("overflow")));

  EXPECT_EQ(sched.get()->name(), "e1");
  EXPECT_EQ(sched.get()->name(), "e2");

  // Wrap around circular indices
  EXPECT_TRUE(sched.try_add(std::make_shared<Event>("e4")));
  EXPECT_TRUE(sched.try_add(std::make_shared<Event>("e5")));
  EXPECT_EQ(sched.size(), 3U);

  // Resize while wrapped around and verify FIFO order is preserved
  sched.set_capacity(6);
  EXPECT_EQ(sched.capacity(), 6U);
  EXPECT_TRUE(sched.try_add(std::make_shared<Event>("e6")));

  EXPECT_EQ(sched.get()->name(), "e3");
  EXPECT_EQ(sched.get()->name(), "e4");
  EXPECT_EQ(sched.get()->name(), "e5");
  EXPECT_EQ(sched.get()->name(), "e6");
}

TEST(FIFOSchedulerTest, MultiProducerMultiConsumerBoundedStress) {
  constexpr int kProducers = 4;
  constexpr int kConsumers = 4;
  constexpr int kEventsPerProducer = 400;
  constexpr int kTotalEvents = kProducers * kEventsPerProducer;

  FIFOScheduler sched(16);  // Small capacity forces frequent blocking/waking
  std::atomic<int> produced_sum{0};
  std::atomic<int> consumed_sum{0};
  std::atomic<int> consumed_count{0};

  std::vector<std::thread> consumers;
  for (int c = 0; c < kConsumers; ++c) {
    consumers.emplace_back([&] {
      while (auto evt = sched.get()) {
        consumed_sum.fetch_add(evt->get_parameter<int>("v").value_or(0), std::memory_order_relaxed);
        if (consumed_count.fetch_add(1, std::memory_order_acq_rel) + 1 == kTotalEvents) {
          sched.close();
        }
      }
    });
  }

  std::vector<std::thread> producers;
  for (int p = 0; p < kProducers; ++p) {
    producers.emplace_back([&, p] {
      for (int i = 1; i <= kEventsPerProducer; ++i) {
        const int val = p * 10 + i;
        auto evt = std::make_shared<Event>("Work");
        evt->set_parameter("v", val);
        produced_sum.fetch_add(val, std::memory_order_relaxed);
        ASSERT_TRUE(sched.add(std::move(evt)));
      }
    });
  }

  for (auto& t : producers) {
    t.join();
  }
  for (auto& t : consumers) {
    t.join();
  }

  EXPECT_EQ(consumed_count.load(), kTotalEvents);
  EXPECT_EQ(consumed_sum.load(), produced_sum.load());
}

TEST(EDFSchedulerTest, OrdersByEarliestDeadlineFirst) {
  EDFScheduler edf(16);
  const auto now = Event::Clock::now();

  auto late = std::make_shared<Event>("late");
  late->set_deadline(now + std::chrono::milliseconds{500});

  auto urgent = std::make_shared<Event>("urgent");
  urgent->set_deadline(now + std::chrono::milliseconds{10});

  auto medium = std::make_shared<Event>("medium");
  medium->set_deadline(now + std::chrono::milliseconds{100});

  auto best_effort = std::make_shared<Event>("no_deadline");

  ASSERT_TRUE(edf.add(late));
  ASSERT_TRUE(edf.add(best_effort));
  ASSERT_TRUE(edf.add(urgent));
  ASSERT_TRUE(edf.add(medium));

  EXPECT_EQ(edf.get()->name(), "urgent");
  EXPECT_EQ(edf.get()->name(), "medium");
  EXPECT_EQ(edf.get()->name(), "late");
  EXPECT_EQ(edf.get()->name(), "no_deadline");
}

TEST(RoundRobinDispatcherTest, PauseResumeAndCleanShutdown) {
  class CounterBrick final : public Brick {
  public:
    CounterBrick() : Brick("Counter") {}
    void handle(const Event&) override {
      count.fetch_add(1, std::memory_order_acq_rel);
    }
    std::atomic<int> count{0};
  };

  auto sched = std::make_shared<FIFOScheduler>(64);
  auto disp = std::make_shared<RoundRobinDispatcher>(sched, 3);
  CounterBrick target;

  disp->start();
  EXPECT_TRUE(disp->is_running());

  disp->stop();  // Pause workers
  EXPECT_FALSE(disp->is_running());

  for (int i = 0; i < 20; ++i) {
    auto evt = std::make_shared<Event>("Tick");
    evt->set_handling_brick(&target);
    ASSERT_TRUE(sched->add(std::move(evt)));
  }

  // Resume workers and verify all queued events are processed
  disp->start();
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{3};
  while (target.count.load(std::memory_order_acquire) < 20 &&
         std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
  }

  EXPECT_EQ(target.count.load(), 20);
  disp->shutdown();
  EXPECT_FALSE(disp->is_running());
}

}  // namespace prism_mw::testing
