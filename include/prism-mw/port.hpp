#ifndef PRISM_MW_PORT_HPP_
#define PRISM_MW_PORT_HPP_

#include "prism-mw/brick.hpp"
#include "prism-mw/interfaces.hpp"

#include <atomic>

namespace prism_mw {

class Port : public Brick, public IPort {
public:
  Port(std::string name, PortType type, Brick* owner = nullptr);
  ~Port() override = default;

  void set_mutual_port(Port* port) noexcept override;
  [[nodiscard]] Port* mutual_port() const noexcept override;
  [[nodiscard]] PortType port_type() const noexcept override { return port_type_; }

  [[nodiscard]] Brick* owner() const noexcept { return owner_; }
  void set_owner(Brick* owner) noexcept { owner_ = owner; }

  [[nodiscard]] bool can_send(EventType event_type) const noexcept;

  // Sends an outgoing event placed on this port by its owner.
  // When enqueue_locally is true (Component::send), the event is queued onto the recipient's
  // Scaffold scheduler; when false (Connector::handle), it is delivered synchronously on the
  // current shepherd thread (see IEEE TSE 2005 Fig. 3b vs Fig. 3c).
  virtual bool send_outgoing(const Event& event, bool enqueue_locally);

  void handle(const Event& event) override;

private:
  PortType port_type_;
  Brick* owner_{nullptr};
  std::atomic<Port*> mutual_port_{nullptr};
};

}  // namespace prism_mw

#endif  // PRISM_MW_PORT_HPP_
