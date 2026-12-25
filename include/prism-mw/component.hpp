#ifndef PRISM_MW_COMPONENT_HPP_
#define PRISM_MW_COMPONENT_HPP_

#include "prism-mw/brick.hpp"
#include "prism-mw/interfaces.hpp"

#include <memory>
#include <shared_mutex>
#include <string>
#include <vector>

namespace prism_mw {

class Component;

class AbstractImplementation {
public:
  virtual ~AbstractImplementation() = default;

  virtual void start() {}
  virtual void stop() {}
  virtual void handle(const Event& event) = 0;

  void send(const Event& event);

  [[nodiscard]] Component* component() const noexcept { return host_; }
  void bind_component(Component* host) noexcept { host_ = host; }

private:
  Component* host_{nullptr};
};

class Component : public Brick, public IComponent {
public:
  explicit Component(std::string name,
                     std::unique_ptr<AbstractImplementation> impl = nullptr,
                     BrickStyle style = BrickStyle::Default);
  ~Component() override = default;

  void start() override;
  void stop() override;

  void send(const Event& event) override;
  void handle(const Event& event) override;

  void set_scaffold(std::shared_ptr<Scaffold> scaffold) override;

  void set_implementation(std::unique_ptr<AbstractImplementation> impl);
  [[nodiscard]] AbstractImplementation* implementation() const noexcept;

  std::shared_ptr<Port> add_port(std::shared_ptr<Port> port);
  std::shared_ptr<Port> create_port(std::string port_name, PortType type);
  bool remove_port(const std::shared_ptr<Port>& port);
  [[nodiscard]] std::vector<std::shared_ptr<Port>> ports() const;

protected:
  // Optional hook for subclasses that prefer direct inheritance over AbstractImplementation.
  virtual void on_event(const Event&) {}

private:
  mutable std::shared_mutex mutex_;
  std::unique_ptr<AbstractImplementation> impl_;
  std::vector<std::shared_ptr<Port>> ports_;
};

}  // namespace prism_mw

#endif  // PRISM_MW_COMPONENT_HPP_
