#include "prism-mw/connector.hpp"

#include "prism-mw/event.hpp"
#include "prism-mw/port.hpp"
#include "prism-mw/scaffold.hpp"

#include <algorithm>
#include <mutex>

namespace prism_mw {

Connector::Connector(std::string name, BrickStyle style)
    : Brick(std::move(name), style) {}

void Connector::start() {
  std::vector<std::shared_ptr<Port>> snapshot;
  {
    std::shared_lock lock(mutex_);
    snapshot = ports_;
  }
  for (auto& port : snapshot) {
    port->start();
  }
}

void Connector::stop() {
  std::vector<std::shared_ptr<Port>> snapshot;
  {
    std::shared_lock lock(mutex_);
    snapshot = ports_;
  }
  for (auto& port : snapshot) {
    port->stop();
  }
}

void Connector::handle(const Event& event) {
  std::vector<std::shared_ptr<Port>> targets;
  {
    std::shared_lock lock(mutex_);
    for (const auto& port : ports_) {
      if (!port || port.get() == event.ingress_port()) {
        continue;
      }
      if (port->can_send(event.type())) {
        targets.push_back(port);
      }
    }
  }

  for (const auto& port : targets) {
    port->send_outgoing(event, /*enqueue_locally=*/false);
  }
}

void Connector::set_scaffold(std::shared_ptr<Scaffold> sc) {
  Brick::set_scaffold(sc);
  std::shared_lock lock(mutex_);
  for (auto& port : ports_) {
    if (port && !port->scaffold()) {
      port->set_scaffold(sc);
    }
  }
}

std::shared_ptr<Port> Connector::add_port(std::shared_ptr<Port> port) {
  if (!port) {
    return nullptr;
  }
  port->set_owner(this);
  if (!port->scaffold() && scaffold()) {
    port->set_scaffold(scaffold());
  }
  std::unique_lock lock(mutex_);
  ports_.push_back(port);
  return port;
}

std::shared_ptr<Port> Connector::create_port(std::string port_name, PortType type) {
  return add_port(std::make_shared<Port>(std::move(port_name), type, this));
}

bool Connector::remove_port(const std::shared_ptr<Port>& port) {
  if (!port) {
    return false;
  }
  std::unique_lock lock(mutex_);
  const auto it = std::find(ports_.begin(), ports_.end(), port);
  if (it == ports_.end()) {
    return false;
  }
  if (auto* peer = (*it)->mutual_port()) {
    peer->set_mutual_port(nullptr);
    (*it)->set_mutual_port(nullptr);
  }
  (*it)->set_owner(nullptr);
  ports_.erase(it);
  return true;
}

std::vector<std::shared_ptr<Port>> Connector::ports() const {
  std::shared_lock lock(mutex_);
  return ports_;
}

}  // namespace prism_mw
