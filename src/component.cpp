#include "prism-mw/component.hpp"

#include "prism-mw/event.hpp"
#include "prism-mw/port.hpp"
#include "prism-mw/scaffold.hpp"

#include <algorithm>
#include <mutex>

namespace prism_mw {

void AbstractImplementation::send(const Event& event) {
  if (host_ != nullptr) {
    host_->send(event);
  }
}

Component::Component(std::string name,
                     std::unique_ptr<AbstractImplementation> impl,
                     BrickStyle style)
    : Brick(std::move(name), style), impl_(std::move(impl)) {
  if (impl_) {
    impl_->bind_component(this);
  }
}

void Component::start() {
  std::vector<std::shared_ptr<Port>> port_snapshot;
  AbstractImplementation* impl_ptr = nullptr;
  {
    std::shared_lock lock(mutex_);
    port_snapshot = ports_;
    impl_ptr = impl_.get();
  }
  for (auto& port : port_snapshot) {
    port->start();
  }
  if (impl_ptr != nullptr) {
    impl_ptr->start();
  }
}

void Component::stop() {
  std::vector<std::shared_ptr<Port>> port_snapshot;
  AbstractImplementation* impl_ptr = nullptr;
  {
    std::shared_lock lock(mutex_);
    port_snapshot = ports_;
    impl_ptr = impl_.get();
  }
  if (impl_ptr != nullptr) {
    impl_ptr->stop();
  }
  for (auto& port : port_snapshot) {
    port->stop();
  }
}

void Component::send(const Event& event) {
  if (auto sc = scaffold()) {
    sc->record_sent(name(), event);
  }

  std::vector<std::shared_ptr<Port>> matching_ports;
  {
    std::shared_lock lock(mutex_);
    for (const auto& port : ports_) {
      if (port && port->can_send(event.type())) {
        matching_ports.push_back(port);
      }
    }
  }

  for (const auto& port : matching_ports) {
    port->send_outgoing(event, /*enqueue_locally=*/true);
  }
}

void Component::handle(const Event& event) {
  AbstractImplementation* impl_ptr = nullptr;
  {
    std::shared_lock lock(mutex_);
    impl_ptr = impl_.get();
  }
  if (impl_ptr != nullptr) {
    impl_ptr->handle(event);
  } else {
    on_event(event);
  }
}

void Component::set_scaffold(std::shared_ptr<Scaffold> sc) {
  Brick::set_scaffold(sc);
  std::shared_lock lock(mutex_);
  for (auto& port : ports_) {
    if (port && !port->scaffold()) {
      port->set_scaffold(sc);
    }
  }
}

void Component::set_implementation(std::unique_ptr<AbstractImplementation> impl) {
  std::unique_lock lock(mutex_);
  if (impl_) {
    impl_->bind_component(nullptr);
  }
  impl_ = std::move(impl);
  if (impl_) {
    impl_->bind_component(this);
  }
}

AbstractImplementation* Component::implementation() const noexcept {
  std::shared_lock lock(mutex_);
  return impl_.get();
}

std::shared_ptr<Port> Component::add_port(std::shared_ptr<Port> port) {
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

std::shared_ptr<Port> Component::create_port(std::string port_name, PortType type) {
  return add_port(std::make_shared<Port>(std::move(port_name), type, this));
}

bool Component::remove_port(const std::shared_ptr<Port>& port) {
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

std::vector<std::shared_ptr<Port>> Component::ports() const {
  std::shared_lock lock(mutex_);
  return ports_;
}

}  // namespace prism_mw
