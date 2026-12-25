#include "prism_mw/prism_mw.hpp"

#include <iostream>
#include <memory>
#include <string>

namespace {

using namespace prism_mw;

// Implementation of IEEE TSE 2005 Fig. 7: Client-Server Architectural Style Example
class GreetingServerImpl final : public AbstractImplementation {
public:
  void handle(const Event& evt) override {
    if (evt.type() != EventType::Request || evt.name() != "Query") {
      return;
    }
    const auto client_name = evt.get_parameter<std::string>("client").value_or("unknown");
    const auto value = evt.get_parameter<std::int64_t>("payload").value_or(0);

    Event reply("QueryAck", EventType::Reply);
    reply.set_correlation_id(evt.id());
    reply.set_parameter("message", "Processed by Server for " + client_name);
    reply.set_parameter("doubled", value * 2);
    send(reply);
  }
};

}  // namespace

int main() {
  using namespace prism_mw;

  std::cout << "=== Prism-MW IEEE TSE 2005 Fig. 7 Client-Server Style Demo ===\n";

  auto scaffold = Scaffold::create_default(64, 4, true);
  auto arch = StyleFactory::generate_architecture("ClientServerArch",
                                                  ArchitectureStyle::ClientServer);
  arch->set_scaffold(scaffold);

  auto client1 = StyleFactory::generate_component("client1", BrickStyle::Client);
  auto client2 = StyleFactory::generate_component("client2", BrickStyle::Client);
  auto server = StyleFactory::generate_component(
      "server", BrickStyle::Server, std::make_unique<GreetingServerImpl>());

  arch->add(client1);
  arch->add(client2);
  arch->add(server);

  // Valid Client -> Server connections
  arch->weld(*client1, *server);
  arch->weld(*client2, *server);

  // Demonstrate compile/runtime architectural style enforcement: Client <-> Client is rejected!
  try {
    arch->weld(*client1, *client2);
  } catch (const TopologyViolationError& ex) {
    std::cout << "  [Topology Guard] Correctly rejected illegal weld(client1, client2): "
              << ex.what() << "\n";
  }

  scaffold->start();
  arch->start();

  Event req1("Query", EventType::Request);
  req1.set_parameter("client", "client1");
  req1.set_parameter("payload", 21);

  Event req2("Query", EventType::Request);
  req2.set_parameter("client", "client2");
  req2.set_parameter("payload", 50);

  if (const auto rep1 = client1->send_request_sync(req1)) {
    std::cout << "  [client1] Sync reply: "
              << rep1->get_parameter<std::string>("message").value_or("")
              << " (doubled=" << rep1->get_parameter<std::int64_t>("doubled").value_or(0)
              << ")\n";
  }

  if (const auto rep2 = client2->send_request_sync(req2)) {
    std::cout << "  [client2] Sync reply: "
              << rep2->get_parameter<std::string>("message").value_or("")
              << " (doubled=" << rep2->get_parameter<std::int64_t>("doubled").value_or(0)
              << ")\n";
  }

  arch->stop();
  scaffold->shutdown();
  return 0;
}
