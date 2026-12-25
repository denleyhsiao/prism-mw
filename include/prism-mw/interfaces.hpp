#ifndef PRISM_MW_INTERFACES_HPP_
#define PRISM_MW_INTERFACES_HPP_

#include "prism-mw/types.hpp"

#include <memory>

namespace prism_mw {

class Brick;
class Event;
class Port;

class IPort {
public:
  virtual ~IPort() = default;

  virtual void set_mutual_port(Port* port) noexcept = 0;
  [[nodiscard]] virtual Port* mutual_port() const noexcept = 0;
  [[nodiscard]] virtual PortType port_type() const noexcept = 0;
};

class IComponent {
public:
  virtual ~IComponent() = default;

  virtual void send(const Event& event) = 0;
  virtual void handle(const Event& event) = 0;
};

class IConnector {
public:
  virtual ~IConnector() = default;

  virtual void handle(const Event& event) = 0;
};

class IArchitecture {
public:
  virtual ~IArchitecture() = default;

  virtual void add(std::shared_ptr<Brick> brick) = 0;
  virtual bool remove(const std::shared_ptr<Brick>& brick) = 0;
  virtual void weld(Port& port_a, Port& port_b) = 0;
  virtual void unweld(Port& port_a, Port& port_b) = 0;
};

}  // namespace prism_mw

#endif  // PRISM_MW_INTERFACES_HPP_
