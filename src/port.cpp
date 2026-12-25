#include "prism_mw/port.hpp"

#include "prism_mw/event.hpp"
#include "prism_mw/scaffold.hpp"

namespace prism_mw {

Port::Port(std::string name, PortType type, Brick* owner)
    : Brick(std::move(name)), port_type_(type), owner_(owner) {}

void Port::set_mutual_port(Port* port) noexcept {
  mutual_port_.store(port, std::memory_order_release);
}

Port* Port::mutual_port() const noexcept {
  return mutual_port_.load(std::memory_order_acquire);
}

bool Port::can_send(EventType event_type) const noexcept {
  switch (event_type) {
    case EventType::Request:
      return port_type_ == PortType::Request;
    case EventType::Reply:
      return port_type_ == PortType::Reply;
    case EventType::Peer:
      return port_type_ == PortType::Peer;
  }
  return false;
}

bool Port::send_outgoing(const Event& event, bool enqueue_locally) {
  auto* peer = mutual_port();
  if (!peer) {
    return false;
  }

  Brick* target = peer->owner() != nullptr ? peer->owner() : static_cast<Brick*>(peer);
  auto copy = event.clone();
  copy->set_originating_brick(owner_ != nullptr ? owner_ : static_cast<Brick*>(this));
  copy->set_handling_brick(target);
  copy->set_ingress_port(peer);

  if (enqueue_locally) {
    auto target_scaffold = target->scaffold() ? target->scaffold() : scaffold();
    if (!target_scaffold && owner_) {
      target_scaffold = owner_->scaffold();
    }
    if (!target_scaffold) {
      return false;
    }
    return target_scaffold->dispatch(std::move(copy));
  }

  // Synchronous shepherd-thread traversal from Connector to attached Brick (Fig. 3b)
  auto target_scaffold = target->scaffold() ? target->scaffold() : scaffold();
  if (target_scaffold) {
    target_scaffold->record_handled(target->name(), *copy);
  }
  target->handle(*copy);
  return true;
}

void Port::handle(const Event& event) {
  if (owner_ != nullptr) {
    owner_->handle(event);
  }
}

}  // namespace prism_mw
