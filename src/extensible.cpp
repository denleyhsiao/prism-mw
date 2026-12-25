#include "prism_mw/extensible.hpp"
#include "prism_mw/scaffold.hpp"

#include <algorithm>

namespace prism_mw {

// --- ExtensiblePort ---

ExtensiblePort::ExtensiblePort(std::string name,
                               PortType type,
                               std::shared_ptr<AbstractDistribution> distribution,
                               Brick* owner)
    : Port(std::move(name), type, owner) {
  set_distribution(std::move(distribution));
}

ExtensiblePort::~ExtensiblePort() {
  if (distribution_) {
    distribution_->stop();
  }
}

void ExtensiblePort::start() {
  if (distribution_) {
    distribution_->start();
  }
}

void ExtensiblePort::stop() {
  if (distribution_) {
    distribution_->stop();
  }
}

void ExtensiblePort::set_distribution(std::shared_ptr<AbstractDistribution> distribution) {
  if (distribution_) {
    distribution_->bind_port(nullptr);
  }
  distribution_ = std::move(distribution);
  if (distribution_) {
    distribution_->bind_port(this);
  }
}

bool ExtensiblePort::send_outgoing(const Event& event, bool enqueue_locally) {
  bool sent = false;
  if (distribution_) {
    sent = distribution_->send_event(event) || sent;
  }
  if (mutual_port() != nullptr) {
    sent = Port::send_outgoing(event, enqueue_locally) || sent;
  }
  return sent;
}

bool ExtensiblePort::on_remote_event_received(const Event& event) {
  Brick* target = owner() != nullptr ? owner() : static_cast<Brick*>(this);
  auto copy = event.clone();
  copy->set_originating_brick(this);
  copy->set_handling_brick(target);
  copy->set_ingress_port(this);

  auto target_scaffold = target->scaffold() ? target->scaffold() : scaffold();
  if (!target_scaffold) {
    return false;
  }
  return target_scaffold->dispatch(std::move(copy));
}

// --- CompSynchronism & ExtensibleComponent ---

std::optional<Event> CompSynchronism::send_synchronous(Component& sender,
                                                       const Event& request,
                                                       std::chrono::milliseconds timeout) {
  auto waiter = std::make_shared<PendingWaiter>();
  {
    std::scoped_lock lock(mutex_);
    pending_[request.id()] = waiter;
  }

  sender.send(request);

  std::unique_lock lock(mutex_);
  const bool ok = cv_.wait_for(lock, timeout, [&waiter] { return waiter->completed; });
  pending_.erase(request.id());
  if (!ok) {
    return std::nullopt;
  }
  return std::move(waiter->reply);
}

bool CompSynchronism::on_potential_reply(const Event& event) {
  if (event.type() != EventType::Reply) {
    return false;
  }

  std::unique_lock lock(mutex_);
  if (pending_.empty()) {
    return false;
  }

  auto it = pending_.end();
  if (event.correlation_id().has_value()) {
    it = pending_.find(*event.correlation_id());
  } else if (pending_.size() == 1) {
    it = pending_.begin();
  }

  if (it == pending_.end()) {
    return false;
  }

  it->second->reply = event;
  it->second->completed = true;
  lock.unlock();
  cv_.notify_all();
  return true;
}

ExtensibleComponent::ExtensibleComponent(std::string name,
                                         std::unique_ptr<AbstractImplementation> impl,
                                         BrickStyle style)
    : Component(std::move(name), std::move(impl), style) {}

void ExtensibleComponent::set_synchronism(std::shared_ptr<AbstractComponentSynchronism> sync) {
  synchronism_ = std::move(sync);
}

std::optional<Event> ExtensibleComponent::send_request_sync(Event request,
                                                            std::chrono::milliseconds timeout) {
  request.set_type(EventType::Request);
  if (!synchronism_) {
    synchronism_ = std::make_shared<CompSynchronism>();
  }
  return synchronism_->send_synchronous(*this, request, timeout);
}

void ExtensibleComponent::handle(const Event& event) {
  if (synchronism_ && synchronism_->on_potential_reply(event)) {
    // Also notify implementation if present so component state stays consistent.
  }
  Component::handle(event);
}

// --- PolicyRoutingHandler & ExtensibleConnector ---

void PolicyRoutingHandler::route(const Event& event,
                                 const std::vector<std::shared_ptr<Port>>& ports) {
  std::vector<std::shared_ptr<Port>> candidates;
  candidates.reserve(ports.size());

  for (const auto& port : ports) {
    if (!port || port.get() == event.ingress_port()) {
      continue;
    }

    switch (policy_) {
      case RoutingPolicy::Default:
      case RoutingPolicy::Unicast:
        if (port->can_send(event.type())) {
          candidates.push_back(port);
        }
        break;
      case RoutingPolicy::UnidirectionalBroadcast:
        // Pipe forwards only Request events downstream through Request ports.
        if (event.type() == EventType::Request && port->port_type() == PortType::Request) {
          candidates.push_back(port);
        }
        break;
      case RoutingPolicy::BidirectionalBroadcast:
        candidates.push_back(port);
        break;
    }
  }

  if (candidates.empty()) {
    return;
  }

  if (policy_ == RoutingPolicy::Unicast) {
    const auto idx = unicast_cursor_.fetch_add(1, std::memory_order_relaxed) % candidates.size();
    candidates[idx]->send_outgoing(event, /*enqueue_locally=*/false);
    return;
  }

  for (const auto& target_port : candidates) {
    target_port->send_outgoing(event, /*enqueue_locally=*/false);
  }
}

ExtensibleConnector::ExtensibleConnector(std::string name,
                                         BrickStyle style,
                                         std::shared_ptr<AbstractHandler> handler)
    : Connector(std::move(name), style), handler_(std::move(handler)) {}

void ExtensibleConnector::set_routing_handler(std::shared_ptr<AbstractHandler> handler) {
  handler_ = std::move(handler);
}

void ExtensibleConnector::handle(const Event& event) {
  if (handler_) {
    handler_->route(event, ports());
    return;
  }
  Connector::handle(event);
}

// --- Architectural Style Topologies ---

void C2Topology::validate_weld(const Port& port_a, const Port& port_b) const {
  const auto* owner_a = port_a.owner();
  const auto* owner_b = port_b.owner();
  if (!owner_a || !owner_b) {
    throw TopologyViolationError("C2 style requires ports attached to components or connectors");
  }
  if (port_a.port_type() == PortType::Peer || port_b.port_type() == PortType::Peer) {
    throw TopologyViolationError("C2 style does not allow symmetric Peer ports");
  }
  const bool a_is_comp = dynamic_cast<const Component*>(owner_a) != nullptr;
  const bool b_is_comp = dynamic_cast<const Component*>(owner_b) != nullptr;
  if (a_is_comp && b_is_comp) {
    throw TopologyViolationError(
        "C2 style forbids direct component-to-component welding without a C2Connector");
  }
}

void ClientServerTopology::validate_weld(const Port& port_a, const Port& port_b) const {
  const auto* owner_a = port_a.owner();
  const auto* owner_b = port_b.owner();
  if (!owner_a || !owner_b) {
    throw TopologyViolationError("Client-Server style requires owned ports");
  }

  const auto style_a = owner_a->style();
  const auto style_b = owner_b->style();

  if (style_a == BrickStyle::Client && style_b == BrickStyle::Client) {
    throw TopologyViolationError("Client-Server style forbids welding two Clients together");
  }
  if (style_a == BrickStyle::Server && style_b == BrickStyle::Server) {
    throw TopologyViolationError("Client-Server style forbids welding two Servers together");
  }
  if (style_a == BrickStyle::Client && port_a.port_type() != PortType::Request) {
    throw TopologyViolationError("Client component in Client-Server style can only own Request ports");
  }
  if (style_b == BrickStyle::Client && port_b.port_type() != PortType::Request) {
    throw TopologyViolationError("Client component in Client-Server style can only own Request ports");
  }
  if (style_a == BrickStyle::Server && port_a.port_type() != PortType::Reply) {
    throw TopologyViolationError("Server component in Client-Server style can only own Reply ports");
  }
  if (style_b == BrickStyle::Server && port_b.port_type() != PortType::Reply) {
    throw TopologyViolationError("Server component in Client-Server style can only own Reply ports");
  }
}

void PipeAndFilterTopology::validate_weld(const Port& port_a, const Port& port_b) const {
  const auto* owner_a = port_a.owner();
  const auto* owner_b = port_b.owner();
  if (!owner_a || !owner_b) {
    throw TopologyViolationError("Pipe-and-Filter style requires owned ports");
  }
  const bool valid_pair =
      (owner_a->style() == BrickStyle::Filter && owner_b->style() == BrickStyle::Pipe) ||
      (owner_a->style() == BrickStyle::Pipe && owner_b->style() == BrickStyle::Filter);
  if (!valid_pair) {
    throw TopologyViolationError(
        "Pipe-and-Filter style only permits welding a Filter to a Pipe");
  }
}

void P2PTopology::validate_weld(const Port& port_a, const Port& port_b) const {
  if (port_a.port_type() != PortType::Peer || port_b.port_type() != PortType::Peer) {
    throw TopologyViolationError("Peer-to-Peer style requires symmetric Peer ports");
  }
}

// --- ExtensibleArchitecture ---

ExtensibleArchitecture::ExtensibleArchitecture(std::string name,
                                               std::shared_ptr<AbstractTopology> topology)
    : Architecture(std::move(name)), topology_(std::move(topology)) {}

void ExtensibleArchitecture::set_topology(std::shared_ptr<AbstractTopology> topology) {
  topology_ = std::move(topology);
}

void ExtensibleArchitecture::weld(Port& port_a, Port& port_b) {
  if (topology_) {
    topology_->validate_weld(port_a, port_b);
  }
  Architecture::weld(port_a, port_b);
}

std::shared_ptr<Port> ExtensibleArchitecture::add_external_port(std::shared_ptr<Port> port) {
  if (!port) {
    return nullptr;
  }
  port->set_owner(this);
  if (!port->scaffold() && scaffold()) {
    port->set_scaffold(scaffold());
  }
  std::unique_lock lock(ext_mutex_);
  external_ports_.push_back(port);
  return port;
}

std::shared_ptr<Port> ExtensibleArchitecture::create_external_port(std::string port_name,
                                                                   PortType type) {
  return add_external_port(std::make_shared<Port>(std::move(port_name), type, this));
}

bool ExtensibleArchitecture::remove_external_port(const std::shared_ptr<Port>& port) {
  if (!port) {
    return false;
  }
  std::unique_lock lock(ext_mutex_);
  const auto it = std::find(external_ports_.begin(), external_ports_.end(), port);
  if (it == external_ports_.end()) {
    return false;
  }
  if (auto* peer = (*it)->mutual_port()) {
    peer->set_mutual_port(nullptr);
    (*it)->set_mutual_port(nullptr);
  }
  port_bindings_.erase(it->get());
  (*it)->set_owner(nullptr);
  external_ports_.erase(it);
  return true;
}

std::vector<std::shared_ptr<Port>> ExtensibleArchitecture::external_ports() const {
  std::shared_lock lock(ext_mutex_);
  return external_ports_;
}

void ExtensibleArchitecture::bind_external_port(const std::shared_ptr<Port>& external_port,
                                                const std::shared_ptr<Brick>& internal_target) {
  if (!external_port || !internal_target) {
    return;
  }
  std::unique_lock lock(ext_mutex_);
  port_bindings_[external_port.get()] = internal_target;
}

void ExtensibleArchitecture::send(const Event& event) {
  std::vector<std::shared_ptr<Port>> matching;
  {
    std::shared_lock lock(ext_mutex_);
    for (const auto& port : external_ports_) {
      if (port && port->can_send(event.type())) {
        matching.push_back(port);
      }
    }
  }
  for (const auto& port : matching) {
    port->send_outgoing(event, /*enqueue_locally=*/true);
  }
}

void ExtensibleArchitecture::handle(const Event& event) {
  std::shared_ptr<Brick> target;
  {
    std::shared_lock lock(ext_mutex_);
    if (auto* ingress = event.ingress_port()) {
      const auto it = port_bindings_.find(ingress);
      if (it != port_bindings_.end()) {
        target = it->second.lock();
      }
    }
  }
  if (target) {
    auto forwarded = event.clone();
    forwarded->set_handling_brick(target.get());
    target->handle(*forwarded);
  }
}

// --- StyleFactory ---

std::shared_ptr<ExtensibleArchitecture> StyleFactory::generate_architecture(
    std::string name,
    ArchitectureStyle style) {
  std::shared_ptr<AbstractTopology> topo;
  switch (style) {
    case ArchitectureStyle::Default:
      break;
    case ArchitectureStyle::C2:
      topo = std::make_shared<C2Topology>();
      break;
    case ArchitectureStyle::ClientServer:
      topo = std::make_shared<ClientServerTopology>();
      break;
    case ArchitectureStyle::PipeAndFilter:
      topo = std::make_shared<PipeAndFilterTopology>();
      break;
    case ArchitectureStyle::PeerToPeer:
      topo = std::make_shared<P2PTopology>();
      break;
  }
  return std::make_shared<ExtensibleArchitecture>(std::move(name), std::move(topo));
}

std::shared_ptr<ExtensibleComponent> StyleFactory::generate_component(
    std::string name,
    BrickStyle style,
    std::unique_ptr<AbstractImplementation> impl) {
  auto comp = std::make_shared<ExtensibleComponent>(std::move(name), std::move(impl), style);
  if (style == BrickStyle::Client) {
    comp->set_synchronism(std::make_shared<CompSynchronism>());
  }
  return comp;
}

std::shared_ptr<ExtensibleConnector> StyleFactory::generate_connector(std::string name,
                                                                      BrickStyle style,
                                                                      RoutingPolicy policy) {
  if (style == BrickStyle::Pipe && policy == RoutingPolicy::Default) {
    policy = RoutingPolicy::UnidirectionalBroadcast;
  }
  std::shared_ptr<AbstractHandler> handler;
  if (policy != RoutingPolicy::Default) {
    handler = std::make_shared<PolicyRoutingHandler>(policy);
  }
  return std::make_shared<ExtensibleConnector>(std::move(name), style, std::move(handler));
}

}  // namespace prism_mw
