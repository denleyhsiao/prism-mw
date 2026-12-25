#include "prism-mw/prism-mw.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <tuple>

namespace {

using namespace prism_mw;

// Modern C++23 port of BorderDemo using IEEE TSE 2005 DistributionEnabledPort
// (ExtensiblePort + SocketDistribution) bridging two independent Architecture address spaces.
class RemoteCalculatorImpl final : public AbstractImplementation {
public:
  void handle(const Event& evt) override {
    if (evt.type() != EventType::Request) {
      return;
    }
    const auto lhs = evt.get_parameter<std::int64_t>("left").value_or(0);
    const auto rhs = evt.get_parameter<std::int64_t>("right").value_or(0);

    Event reply("Result", EventType::Reply);
    reply.set_correlation_id(evt.id());

    if (evt.name() == "Add") {
      reply.set_parameter("result", lhs + rhs);
    } else if (evt.name() == "Sub") {
      reply.set_parameter("result", lhs - rhs);
    } else if (evt.name() == "Mul") {
      reply.set_parameter("result", lhs * rhs);
    } else {
      Event invalid("ResultInvalid", EventType::Reply);
      invalid.set_correlation_id(evt.id());
      send(invalid);
      return;
    }
    send(reply);
  }
};

}  // namespace

int main() {
  using namespace prism_mw;

  std::cout << "=== Prism-MW Modern C++23 Distributed BorderDemo (TCP) ===\n";

  // Use TCP loopback by default; fall back to POSIX AF_UNIX socketpair if running in a
  // network-restricted sandbox so the distributed two-address-space demo runs anywhere.
  std::shared_ptr<SocketDistribution> server_dist;
  std::shared_ptr<SocketDistribution> client_dist;
  bool using_tcp = false;

  try {
    auto tcp_srv = SocketDistribution::create_server(/*listen_port=*/0, "127.0.0.1");
    tcp_srv->start();
    const auto tcp_port = tcp_srv->bound_port();
    auto tcp_cli = SocketDistribution::create_client("127.0.0.1", tcp_port);
    tcp_cli->start();
    server_dist = std::move(tcp_srv);
    client_dist = std::move(tcp_cli);
    using_tcp = true;
    std::cout << "  [Transport] Connected over TCP 127.0.0.1:" << tcp_port << "\n";
  } catch (const std::runtime_error&) {
    std::tie(client_dist, server_dist) = SocketDistribution::create_connected_pair();
    std::cout << "  [Transport] Connected over POSIX AF_UNIX stream socketpair\n";
  }

  // --- Address Space 2 (Server Host: CompB + Server DistributionEnabledPort) ---
  auto server_scaffold = Scaffold::create_default(100, 2, true);
  Architecture server_arch("AddressSpace_Server");
  server_arch.set_scaffold(server_scaffold);

  auto comp_b = std::make_shared<Component>("CompB_Remote",
                                            std::make_unique<RemoteCalculatorImpl>());
  auto server_border_port =
      std::make_shared<ExtensiblePort>("ServerBorderReplyPort", PortType::Reply, server_dist);
  comp_b->add_port(server_border_port);
  server_arch.add(comp_b);

  server_scaffold->start();
  if (!using_tcp) {
    server_arch.start();
  }

  // --- Address Space 1 (Client Host: CompA + Client DistributionEnabledPort) ---
  auto client_scaffold = Scaffold::create_default(100, 2, true);
  Architecture client_arch("AddressSpace_Client");
  client_arch.set_scaffold(client_scaffold);

  auto comp_a = StyleFactory::generate_component("CompA_Local", BrickStyle::Client);
  auto client_border_port =
      std::make_shared<ExtensiblePort>("ClientBorderReqPort", PortType::Request, client_dist);
  comp_a->add_port(client_border_port);
  client_arch.add(comp_a);

  client_scaffold->start();
  if (!using_tcp) {
    client_arch.start();
  }

  auto run_op = [&](const std::string& op, std::int64_t a, std::int64_t b) {
    Event req(op, EventType::Request);
    req.set_parameter("left", a);
    req.set_parameter("right", b);
    const auto reply = comp_a->send_request_sync(req, std::chrono::seconds{3});
    if (reply && reply->name() == "Result") {
      std::cout << "  [Client AddressSpace] Remote " << op << "(" << a << ", " << b
                << ") = " << reply->get_parameter<std::int64_t>("result").value_or(0) << "\n";
    } else {
      std::cout << "  [Client AddressSpace] Remote " << op << " failed or timed out\n";
    }
  };

  run_op("Add", 125, 375);
  run_op("Sub", 900, 450);
  run_op("Mul", 16, 16);

  client_arch.stop();
  client_scaffold->shutdown();
  server_arch.stop();
  server_scaffold->shutdown();
  return 0;
}
