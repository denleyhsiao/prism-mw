#include "prism-mw/prism-mw.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace prism_mw::testing {

namespace {

class MathServerImpl final : public AbstractImplementation {
public:
  explicit MathServerImpl(std::int64_t factor = 1) : factor_(factor) {}

  void handle(const Event& evt) override {
    if (evt.type() != EventType::Request) {
      return;
    }
    const auto a = evt.get_parameter<std::int64_t>("a").value_or(0);
    const auto b = evt.get_parameter<std::int64_t>("b").value_or(0);

    Event reply("MathReply", EventType::Reply);
    reply.set_correlation_id(evt.id());
    if (evt.name() == "Add") {
      reply.set_parameter("res", (a + b) * factor_);
    } else if (evt.name() == "Mul") {
      reply.set_parameter("res", (a * b) * factor_);
    }
    send(reply);
  }

private:
  std::int64_t factor_{1};
};

}  // namespace

TEST(ArchitectureStyleTest, C2TopologyEnforcesConnectorMediationAndRoutesAsyncEvents) {
  auto scaffold = Scaffold::create_default(128, 4, true);
  auto arch = StyleFactory::generate_architecture("C2Arch", ArchitectureStyle::C2);
  arch->set_scaffold(scaffold);

  auto client = StyleFactory::generate_component("ClientComp", BrickStyle::C2Component);
  client->set_synchronism(std::make_shared<CompSynchronism>());
  auto server = StyleFactory::generate_component(
      "ServerComp", BrickStyle::C2Component, std::make_unique<MathServerImpl>());
  auto conn = StyleFactory::generate_connector("Bus", BrickStyle::C2Connector);

  arch->add(client);
  arch->add(server);
  arch->add(conn);

  // Direct C2Component <-> C2Component weld must fail
  EXPECT_THROW(arch->weld(*client, *server), TopologyViolationError);

  // Valid C2 weld via Connector
  arch->weld(*client, *conn);
  arch->weld(*conn, *server);

  scaffold->start();
  arch->start();

  Event req("Add", EventType::Request);
  req.set_parameter("a", 19);
  req.set_parameter("b", 23);
  const auto reply = client->send_request_sync(req, std::chrono::seconds{2});
  ASSERT_TRUE(reply.has_value());
  EXPECT_EQ(reply->get_parameter<std::int64_t>("res"), 42);

  // Hot-swap server implementation at runtime (IEEE TSE 2005 Section 4.1)
  server->set_implementation(std::make_unique<MathServerImpl>(/*factor=*/10));
  const auto scaled_reply = client->send_request_sync(req, std::chrono::seconds{2});
  ASSERT_TRUE(scaled_reply.has_value());
  EXPECT_EQ(scaled_reply->get_parameter<std::int64_t>("res"), 420);

  auto mon = std::dynamic_pointer_cast<EvtFrequencyMonitor>(scaffold->monitor());
  ASSERT_NE(mon, nullptr);
  EXPECT_EQ(mon->total_sent_by("ClientComp"), 2U);
  EXPECT_EQ(mon->total_sent_by("ServerComp"), 2U);

  arch->stop();
  scaffold->shutdown();
}

TEST(ArchitectureStyleTest, ClientServerConcurrentSynchronousCallsAndRules) {
  auto scaffold = Scaffold::create_default(128, 4, false);
  auto arch = StyleFactory::generate_architecture("CSArch", ArchitectureStyle::ClientServer);
  arch->set_scaffold(scaffold);

  auto c1 = StyleFactory::generate_component("c1", BrickStyle::Client);
  auto c2 = StyleFactory::generate_component("c2", BrickStyle::Client);
  auto srv = StyleFactory::generate_component(
      "srv", BrickStyle::Server, std::make_unique<MathServerImpl>());

  arch->add(c1);
  arch->add(c2);
  arch->add(srv);

  EXPECT_THROW(arch->weld(*c1, *c2), TopologyViolationError);

  arch->weld(*c1, *srv);
  arch->weld(*c2, *srv);

  scaffold->start();
  arch->start();

  std::atomic<bool> ok1{false};
  std::atomic<bool> ok2{false};

  std::thread t1([&] {
    for (int i = 0; i < 25; ++i) {
      Event r("Add", EventType::Request);
      r.set_parameter("a", i);
      r.set_parameter("b", 100);
      auto rep = c1->send_request_sync(r, std::chrono::seconds{2});
      if (!rep || rep->get_parameter<int>("res") != i + 100) {
        return;
      }
    }
    ok1.store(true);
  });

  std::thread t2([&] {
    for (int i = 0; i < 25; ++i) {
      Event r("Mul", EventType::Request);
      r.set_parameter("a", i);
      r.set_parameter("b", 3);
      auto rep = c2->send_request_sync(r, std::chrono::seconds{2});
      if (!rep || rep->get_parameter<int>("res") != i * 3) {
        return;
      }
    }
    ok2.store(true);
  });

  t1.join();
  t2.join();
  EXPECT_TRUE(ok1.load());
  EXPECT_TRUE(ok2.load());

  arch->stop();
  scaffold->shutdown();
}

TEST(ArchitectureStyleTest, PipeAndFilterAndPeerToPeerStyles) {
  // 1. Pipe-and-Filter pipeline: SourceFilter -> Pipe1 -> DoubleFilter -> Pipe2 -> SinkFilter
  auto scaffold = Scaffold::create_default(64, 2);
  auto pf_arch = StyleFactory::generate_architecture("Pipeline", ArchitectureStyle::PipeAndFilter);
  pf_arch->set_scaffold(scaffold);

  class DoubleFilterImpl final : public AbstractImplementation {
  public:
    void handle(const Event& evt) override {
      Event next("Stage", EventType::Request);
      next.set_parameter("v", evt.get_parameter<int>("v").value_or(0) * 2);
      send(next);
    }
  };

  std::mutex sink_mtx;
  std::condition_variable sink_cv;
  std::optional<int> sink_value;

  class SinkFilterImpl final : public AbstractImplementation {
  public:
    SinkFilterImpl(std::mutex& m, std::condition_variable& cv, std::optional<int>& out)
        : m_(m), cv_(cv), out_(out) {}
    void handle(const Event& evt) override {
      std::scoped_lock lock(m_);
      out_ = evt.get_parameter<int>("v");
      cv_.notify_all();
    }

  private:
    std::mutex& m_;
    std::condition_variable& cv_;
    std::optional<int>& out_;
  };

  auto source = StyleFactory::generate_component("Source", BrickStyle::Filter);
  auto stage = StyleFactory::generate_component(
      "Doubler", BrickStyle::Filter, std::make_unique<DoubleFilterImpl>());
  auto sink = StyleFactory::generate_component(
      "Sink", BrickStyle::Filter, std::make_unique<SinkFilterImpl>(sink_mtx, sink_cv, sink_value));
  auto pipe1 = StyleFactory::generate_connector("Pipe1", BrickStyle::Pipe);
  auto pipe2 = StyleFactory::generate_connector("Pipe2", BrickStyle::Pipe);

  pf_arch->add(source);
  pf_arch->add(stage);
  pf_arch->add(sink);
  pf_arch->add(pipe1);
  pf_arch->add(pipe2);

  // Filter <-> Filter directly is forbidden in Pipe-and-Filter
  EXPECT_THROW(pf_arch->weld(*source, *stage), TopologyViolationError);

  pf_arch->weld(*source, *pipe1);
  pf_arch->weld(*pipe1, *stage);
  pf_arch->weld(*stage, *pipe2);
  pf_arch->weld(*pipe2, *sink);

  scaffold->start();
  pf_arch->start();

  Event input("Stage", EventType::Request);
  input.set_parameter("v", 21);
  source->send(input);

  {
    std::unique_lock lock(sink_mtx);
    ASSERT_TRUE(
        sink_cv.wait_for(lock, std::chrono::seconds{2}, [&] { return sink_value.has_value(); }));
    EXPECT_EQ(*sink_value, 42);
  }

  pf_arch->stop();

  // 2. Peer-to-Peer symmetric interaction
  auto p2p_arch = StyleFactory::generate_architecture("P2P", ArchitectureStyle::PeerToPeer);
  p2p_arch->set_scaffold(scaffold);

  std::atomic<int> peer_b_received{0};
  class PeerReceiverImpl final : public AbstractImplementation {
  public:
    explicit PeerReceiverImpl(std::atomic<int>& counter) : counter_(counter) {}
    void handle(const Event& evt) override {
      if (evt.type() == EventType::Peer) {
        counter_.fetch_add(evt.get_parameter<int>("ping").value_or(0));
      }
    }

  private:
    std::atomic<int>& counter_;
  };

  auto peer_a = StyleFactory::generate_component("PeerA", BrickStyle::PeerComponent);
  auto peer_b = StyleFactory::generate_component(
      "PeerB", BrickStyle::PeerComponent, std::make_unique<PeerReceiverImpl>(peer_b_received));
  auto peer_conn = StyleFactory::generate_connector("PeerBus", BrickStyle::PeerConnector);

  p2p_arch->add(peer_a);
  p2p_arch->add(peer_b);
  p2p_arch->add(peer_conn);

  p2p_arch->peer_weld(*peer_a, *peer_conn);
  p2p_arch->peer_weld(*peer_conn, *peer_b);
  p2p_arch->start();

  Event peer_evt("Gossip", EventType::Peer);
  peer_evt.set_parameter("ping", 99);
  peer_a->send(peer_evt);

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
  while (peer_b_received.load() < 99 && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
  }
  EXPECT_EQ(peer_b_received.load(), 99);

  p2p_arch->stop();
  scaffold->shutdown();
}

TEST(SocketDistributionTest, IpcSocketPairDistributedEventExchange) {
  auto [client_dist, server_dist] = SocketDistribution::create_connected_pair();

  auto server_scaffold = Scaffold::create_default(32, 2);
  Architecture server_arch("ServerSpace");
  server_arch.set_scaffold(server_scaffold);

  auto remote_server = std::make_shared<Component>("RemoteMath", std::make_unique<MathServerImpl>());
  auto server_port =
      std::make_shared<ExtensiblePort>("SrvDistPort", PortType::Reply, server_dist);
  remote_server->add_port(server_port);
  server_arch.add(remote_server);
  server_scaffold->start();
  server_arch.start();

  auto client_scaffold = Scaffold::create_default(32, 2);
  Architecture client_arch("ClientSpace");
  client_arch.set_scaffold(client_scaffold);

  auto local_client = StyleFactory::generate_component("LocalClient", BrickStyle::Client);
  auto client_port =
      std::make_shared<ExtensiblePort>("CliDistPort", PortType::Request, client_dist);
  local_client->add_port(client_port);
  client_arch.add(local_client);

  client_scaffold->start();
  client_arch.start();

  Event req("Add", EventType::Request);
  req.set_parameter("a", 300);
  req.set_parameter("b", 45);

  const auto reply = local_client->send_request_sync(req, std::chrono::seconds{2});
  ASSERT_TRUE(reply.has_value());
  EXPECT_EQ(reply->get_parameter<int>("res"), 345);

  client_arch.stop();
  client_scaffold->shutdown();
  server_arch.stop();
  server_scaffold->shutdown();
}

TEST(SocketDistributionTest, TcpLoopbackDistributedEventExchange) {
  auto server_dist = SocketDistribution::create_server(0, "127.0.0.1");
  try {
    server_dist->start();
  } catch (const std::runtime_error&) {
    GTEST_SKIP() << "TCP loopback socket bind restricted in current environment";
  }

  const auto port = server_dist->bound_port();
  ASSERT_GT(port, 0);

  auto server_scaffold = Scaffold::create_default(32, 2);
  Architecture server_arch("ServerSpace");
  server_arch.set_scaffold(server_scaffold);

  auto remote_server = std::make_shared<Component>("RemoteMath", std::make_unique<MathServerImpl>());
  auto server_port =
      std::make_shared<ExtensiblePort>("SrvDistPort", PortType::Reply, server_dist);
  remote_server->add_port(server_port);
  server_arch.add(remote_server);
  server_scaffold->start();

  auto client_scaffold = Scaffold::create_default(32, 2);
  Architecture client_arch("ClientSpace");
  client_arch.set_scaffold(client_scaffold);

  auto local_client = StyleFactory::generate_component("LocalClient", BrickStyle::Client);
  auto client_dist = SocketDistribution::create_client("127.0.0.1", port);
  auto client_port =
      std::make_shared<ExtensiblePort>("CliDistPort", PortType::Request, client_dist);
  local_client->add_port(client_port);
  client_arch.add(local_client);

  client_scaffold->start();
  try {
    client_arch.start();
  } catch (const std::runtime_error&) {
    server_arch.stop();
    server_scaffold->shutdown();
    client_scaffold->shutdown();
    GTEST_SKIP() << "TCP loopback connect restricted in current sandbox environment";
  }

  Event req("Add", EventType::Request);
  req.set_parameter("a", 300);
  req.set_parameter("b", 45);

  const auto reply = local_client->send_request_sync(req, std::chrono::seconds{2});
  ASSERT_TRUE(reply.has_value());
  EXPECT_EQ(reply->get_parameter<int>("res"), 345);

  client_arch.stop();
  client_scaffold->shutdown();
  server_arch.stop();
  server_scaffold->shutdown();
}

}  // namespace prism_mw::testing
