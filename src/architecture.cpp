#include "prism-mw/architecture.hpp"

#include "prism-mw/component.hpp"
#include "prism-mw/connector.hpp"
#include "prism-mw/extensible.hpp"
#include "prism-mw/port.hpp"
#include "prism-mw/scaffold.hpp"

#include <algorithm>
#include <mutex>

namespace prism_mw {

namespace {

bool are_ports_compatible(PortType a, PortType b) noexcept {
  if (a == PortType::Peer || b == PortType::Peer) {
    return a == PortType::Peer && b == PortType::Peer;
  }
  return (a == PortType::Request && b == PortType::Reply) ||
         (a == PortType::Reply && b == PortType::Request);
}

}  // namespace

Architecture::Architecture(std::string name) : Brick(std::move(name)) {}

void Architecture::start() {
  std::vector<std::shared_ptr<Brick>> snapshot;
  {
    std::shared_lock lock(mutex_);
    snapshot = bricks_;
  }
  for (auto& b : snapshot) {
    if (b) {
      b->start();
    }
  }
}

void Architecture::stop() {
  std::vector<std::shared_ptr<Brick>> snapshot;
  {
    std::shared_lock lock(mutex_);
    snapshot = bricks_;
  }
  for (auto& b : snapshot) {
    if (b) {
      b->stop();
    }
  }
}

void Architecture::handle(const Event&) {}

void Architecture::set_scaffold(std::shared_ptr<Scaffold> sc) {
  Brick::set_scaffold(sc);
  std::shared_lock lock(mutex_);
  for (auto& b : bricks_) {
    if (b && !b->scaffold()) {
      b->set_scaffold(sc);
    }
  }
}

void Architecture::add(std::shared_ptr<Brick> brick) {
  if (!brick) {
    return;
  }
  if (!brick->scaffold() && scaffold()) {
    brick->set_scaffold(scaffold());
  }
  std::unique_lock lock(mutex_);
  if (std::find(bricks_.begin(), bricks_.end(), brick) == bricks_.end()) {
    bricks_.push_back(std::move(brick));
  }
}

bool Architecture::remove(const std::shared_ptr<Brick>& brick) {
  if (!brick) {
    return false;
  }
  std::unique_lock lock(mutex_);
  const auto it = std::find(bricks_.begin(), bricks_.end(), brick);
  if (it == bricks_.end()) {
    return false;
  }
  for (const auto& port : ports_of_brick(**it)) {
    if (port && port->mutual_port() != nullptr) {
      throw TopologyViolationError(
          "Cannot remove brick '" + (*it)->name() + "' while its ports are still welded");
    }
  }
  bricks_.erase(it);
  return true;
}

void Architecture::weld(Port& port_a, Port& port_b) {
  if (&port_a == &port_b) {
    throw TopologyViolationError("Cannot weld a port to itself");
  }
  if (!are_ports_compatible(port_a.port_type(), port_b.port_type())) {
    throw TopologyViolationError(
        "Incompatible port types for weld: " + std::string(to_string(port_a.port_type())) +
        " and " + std::string(to_string(port_b.port_type())));
  }
  if (port_a.mutual_port() != nullptr || port_b.mutual_port() != nullptr) {
    throw TopologyViolationError("Port is already welded to another port");
  }

  port_a.set_mutual_port(&port_b);
  port_b.set_mutual_port(&port_a);
}

void Architecture::unweld(Port& port_a, Port& port_b) {
  if (port_a.mutual_port() != &port_b || port_b.mutual_port() != &port_a) {
    throw TopologyViolationError("Ports are not mutually welded to each other");
  }
  port_a.set_mutual_port(nullptr);
  port_b.set_mutual_port(nullptr);
}

std::pair<std::shared_ptr<Port>, std::shared_ptr<Port>> Architecture::weld(Brick& requester,
                                                                           Brick& responder) {
  std::size_t seq = 0;
  {
    std::unique_lock lock(mutex_);
    seq = ++auto_port_seq_;
  }
  auto req_port = attach_port_to_brick(
      requester, requester.name() + ".req." + std::to_string(seq), PortType::Request);
  auto rep_port = attach_port_to_brick(
      responder, responder.name() + ".rep." + std::to_string(seq), PortType::Reply);
  if (!req_port || !rep_port) {
    throw TopologyViolationError("Bricks do not support port attachment for weld");
  }
  try {
    weld(*req_port, *rep_port);
  } catch (...) {
    detach_port_from_brick(requester, req_port);
    detach_port_from_brick(responder, rep_port);
    throw;
  }
  return {std::move(req_port), std::move(rep_port)};
}

std::pair<std::shared_ptr<Port>, std::shared_ptr<Port>> Architecture::peer_weld(Brick& peer_a,
                                                                                Brick& peer_b) {
  std::size_t seq = 0;
  {
    std::unique_lock lock(mutex_);
    seq = ++auto_port_seq_;
  }
  auto port_a = attach_port_to_brick(
      peer_a, peer_a.name() + ".peer." + std::to_string(seq), PortType::Peer);
  auto port_b = attach_port_to_brick(
      peer_b, peer_b.name() + ".peer." + std::to_string(seq), PortType::Peer);
  if (!port_a || !port_b) {
    throw TopologyViolationError("Bricks do not support peer port attachment");
  }
  try {
    weld(*port_a, *port_b);
  } catch (...) {
    detach_port_from_brick(peer_a, port_a);
    detach_port_from_brick(peer_b, port_b);
    throw;
  }
  return {std::move(port_a), std::move(port_b)};
}

void Architecture::unweld(Brick& brick_a, Brick& brick_b) {
  const auto ports_a = ports_of_brick(brick_a);
  for (const auto& pa : ports_a) {
    if (!pa) {
      continue;
    }
    auto* pb = pa->mutual_port();
    if (pb != nullptr && pb->owner() == &brick_b) {
      unweld(*pa, *pb);
      for (const auto& candidate : ports_of_brick(brick_b)) {
        if (candidate.get() == pb) {
          detach_port_from_brick(brick_b, candidate);
          break;
        }
      }
      detach_port_from_brick(brick_a, pa);
    }
  }
}

std::shared_ptr<Brick> Architecture::find_brick(std::string_view brick_name) const {
  std::shared_lock lock(mutex_);
  for (const auto& b : bricks_) {
    if (b && b->name() == brick_name) {
      return b;
    }
  }
  return nullptr;
}

std::vector<std::shared_ptr<Brick>> Architecture::bricks() const {
  std::shared_lock lock(mutex_);
  return bricks_;
}

std::shared_ptr<Port> Architecture::attach_port_to_brick(Brick& brick,
                                                         std::string port_name,
                                                         PortType type) {
  if (auto* comp = dynamic_cast<Component*>(&brick)) {
    return comp->create_port(std::move(port_name), type);
  }
  if (auto* conn = dynamic_cast<Connector*>(&brick)) {
    return conn->create_port(std::move(port_name), type);
  }
  if (auto* sub_arch = dynamic_cast<ExtensibleArchitecture*>(&brick)) {
    return sub_arch->create_external_port(std::move(port_name), type);
  }
  return nullptr;
}

std::vector<std::shared_ptr<Port>> Architecture::ports_of_brick(const Brick& brick) {
  if (const auto* comp = dynamic_cast<const Component*>(&brick)) {
    return comp->ports();
  }
  if (const auto* conn = dynamic_cast<const Connector*>(&brick)) {
    return conn->ports();
  }
  if (const auto* sub_arch = dynamic_cast<const ExtensibleArchitecture*>(&brick)) {
    return sub_arch->external_ports();
  }
  return {};
}

void Architecture::detach_port_from_brick(Brick& brick, const std::shared_ptr<Port>& port) {
  if (auto* comp = dynamic_cast<Component*>(&brick)) {
    comp->remove_port(port);
  } else if (auto* conn = dynamic_cast<Connector*>(&brick)) {
    conn->remove_port(port);
  } else if (auto* sub_arch = dynamic_cast<ExtensibleArchitecture*>(&brick)) {
    sub_arch->remove_external_port(port);
  }
}

}  // namespace prism_mw
